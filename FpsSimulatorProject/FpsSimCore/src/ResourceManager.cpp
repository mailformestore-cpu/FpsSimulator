#include "ResourceManager.h"
#include "Logger.h"

#include <Windows.h>
#include <d3dcompiler.h>
#include <algorithm>
#include <cstddef>
#include <cstring>
#include <iterator>
#include <vector>

namespace {
const char* kOverlayShaderSource = R"HLSL(
cbuffer ScreenCB : register(b0) {
    float4 g_screenParams; // (2/w, -2/h, -1, 1)
};

struct VSInput {
    float2 pos : POSITION;
    float2 uv  : TEXCOORD0;
    float4 col : COLOR0;
};

struct PSInput {
    float4 pos : SV_POSITION;
    float2 uv  : TEXCOORD0;
    float4 col : COLOR0;
};

PSInput VSMain(VSInput input) {
    PSInput output;
    float2 ndc;
    ndc.x = input.pos.x * g_screenParams.x + g_screenParams.z;
    ndc.y = input.pos.y * g_screenParams.y + g_screenParams.w;
    output.pos = float4(ndc, 0.0f, 1.0f);
    output.uv  = input.uv;
    output.col = input.col;
    return output;
}

Texture2D g_atlasTex : register(t0);
SamplerState g_sampler : register(s0);

float4 PSMain(PSInput input) : SV_TARGET {
    float4 tex = g_atlasTex.Sample(g_sampler, input.uv);
    return tex * input.col;
}
)HLSL";
} // namespace

ResourceManager::~ResourceManager() {
    Shutdown();
}

bool ResourceManager::Initialize(ID3D11Device* device, ID3D11DeviceContext* context, Logger* logger) {
    Shutdown();
    m_logger = logger;

    if (!device || !context) {
        if (m_logger) {
            m_logger->Log(LogLevel::Error, "ResourceManager::Initialize received null D3D11 device/context.");
        }
        return false;
    }

    m_device = device;
    m_context = context;

    if (!CreateShadersAndInputLayout() ||
        !CreatePipelineStates() ||
        !CreateBuffers() ||
        !CreateFontAtlas()) {
        Shutdown();
        return false;
    }

    m_initialized = true;
    if (m_logger) {
        m_logger->Log(LogLevel::Info, "ResourceManager initialized successfully.");
    }
    return true;
}

void ResourceManager::Shutdown() {
    m_fontAtlasSrv.Reset();
    m_fontAtlasTex.Reset();
    m_samplerState.Reset();
    m_depthStencilState.Reset();
    m_rasterizerState.Reset();
    m_blendState.Reset();
    m_vertexBuffer.Reset();
    m_constantBuffer.Reset();
    m_inputLayout.Reset();
    m_pixelShader.Reset();
    m_vertexShader.Reset();
    m_context.Reset();
    m_device.Reset();
    m_initialized = false;
}

bool ResourceManager::CreateShadersAndInputLayout() {
    Microsoft::WRL::ComPtr<ID3DBlob> vsBlob;
    Microsoft::WRL::ComPtr<ID3DBlob> psBlob;
    Microsoft::WRL::ComPtr<ID3DBlob> errBlob;

    UINT flags = D3DCOMPILE_ENABLE_STRICTNESS;
#ifdef _DEBUG
    flags |= D3DCOMPILE_DEBUG;
#endif

    HRESULT hr = D3DCompile(
        kOverlayShaderSource,
        std::strlen(kOverlayShaderSource),
        "OverlayShader",
        nullptr,
        nullptr,
        "VSMain",
        "vs_4_0",
        flags,
        0,
        vsBlob.GetAddressOf(),
        errBlob.GetAddressOf());
    if (FAILED(hr)) {
        if (m_logger) {
            const char* errMsg = errBlob ? static_cast<const char*>(errBlob->GetBufferPointer()) : "Unknown";
            m_logger->Log(LogLevel::Error, "Overlay VS compile failed: %s", errMsg);
        }
        return false;
    }

    errBlob.Reset();
    hr = D3DCompile(
        kOverlayShaderSource,
        std::strlen(kOverlayShaderSource),
        "OverlayShader",
        nullptr,
        nullptr,
        "PSMain",
        "ps_4_0",
        flags,
        0,
        psBlob.GetAddressOf(),
        errBlob.GetAddressOf());
    if (FAILED(hr)) {
        if (m_logger) {
            const char* errMsg = errBlob ? static_cast<const char*>(errBlob->GetBufferPointer()) : "Unknown";
            m_logger->Log(LogLevel::Error, "Overlay PS compile failed: %s", errMsg);
        }
        return false;
    }

    hr = m_device->CreateVertexShader(vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), nullptr, m_vertexShader.GetAddressOf());
    if (FAILED(hr)) {
        if (m_logger) m_logger->LogHResult(LogLevel::Error, "CreateVertexShader", hr);
        return false;
    }

    hr = m_device->CreatePixelShader(psBlob->GetBufferPointer(), psBlob->GetBufferSize(), nullptr, m_pixelShader.GetAddressOf());
    if (FAILED(hr)) {
        if (m_logger) m_logger->LogHResult(LogLevel::Error, "CreatePixelShader", hr);
        return false;
    }

    const D3D11_INPUT_ELEMENT_DESC layout[] = {
        { "POSITION", 0, DXGI_FORMAT_R32G32_FLOAT,       0, offsetof(OverlayVertex, x), D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT,       0, offsetof(OverlayVertex, u), D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "COLOR",    0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, offsetof(OverlayVertex, r), D3D11_INPUT_PER_VERTEX_DATA, 0 }
    };

    hr = m_device->CreateInputLayout(
        layout,
        static_cast<UINT>(std::size(layout)),
        vsBlob->GetBufferPointer(),
        vsBlob->GetBufferSize(),
        m_inputLayout.GetAddressOf());
    if (FAILED(hr)) {
        if (m_logger) m_logger->LogHResult(LogLevel::Error, "CreateInputLayout", hr);
        return false;
    }

    return true;
}

bool ResourceManager::CreatePipelineStates() {
    D3D11_BLEND_DESC blendDesc{};
    blendDesc.RenderTarget[0].BlendEnable = TRUE;
    blendDesc.RenderTarget[0].SrcBlend = D3D11_BLEND_SRC_ALPHA;
    blendDesc.RenderTarget[0].DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
    blendDesc.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
    blendDesc.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
    blendDesc.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
    blendDesc.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
    blendDesc.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;

    HRESULT hr = m_device->CreateBlendState(&blendDesc, m_blendState.GetAddressOf());
    if (FAILED(hr)) {
        if (m_logger) m_logger->LogHResult(LogLevel::Error, "CreateBlendState", hr);
        return false;
    }

    D3D11_RASTERIZER_DESC rastDesc{};
    rastDesc.FillMode = D3D11_FILL_SOLID;
    rastDesc.CullMode = D3D11_CULL_NONE;
    rastDesc.DepthClipEnable = TRUE;
    hr = m_device->CreateRasterizerState(&rastDesc, m_rasterizerState.GetAddressOf());
    if (FAILED(hr)) {
        if (m_logger) m_logger->LogHResult(LogLevel::Error, "CreateRasterizerState", hr);
        return false;
    }

    D3D11_DEPTH_STENCIL_DESC depthDesc{};
    depthDesc.DepthEnable = FALSE;
    depthDesc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
    depthDesc.DepthFunc = D3D11_COMPARISON_ALWAYS;
    hr = m_device->CreateDepthStencilState(&depthDesc, m_depthStencilState.GetAddressOf());
    if (FAILED(hr)) {
        if (m_logger) m_logger->LogHResult(LogLevel::Error, "CreateDepthStencilState", hr);
        return false;
    }

    D3D11_SAMPLER_DESC sampDesc{};
    sampDesc.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    sampDesc.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
    sampDesc.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
    sampDesc.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    sampDesc.ComparisonFunc = D3D11_COMPARISON_NEVER;
    sampDesc.MaxLOD = D3D11_FLOAT32_MAX;
    hr = m_device->CreateSamplerState(&sampDesc, m_samplerState.GetAddressOf());
    if (FAILED(hr)) {
        if (m_logger) m_logger->LogHResult(LogLevel::Error, "CreateSamplerState", hr);
        return false;
    }

    return true;
}

bool ResourceManager::CreateBuffers() {
    D3D11_BUFFER_DESC cbDesc{};
    cbDesc.ByteWidth = 16;
    cbDesc.Usage = D3D11_USAGE_DYNAMIC;
    cbDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    cbDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;

    HRESULT hr = m_device->CreateBuffer(&cbDesc, nullptr, m_constantBuffer.GetAddressOf());
    if (FAILED(hr)) {
        if (m_logger) m_logger->LogHResult(LogLevel::Error, "CreateConstantBuffer", hr);
        return false;
    }

    D3D11_BUFFER_DESC vbDesc{};
    vbDesc.ByteWidth = kMaxVertices * sizeof(OverlayVertex);
    vbDesc.Usage = D3D11_USAGE_DYNAMIC;
    vbDesc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    vbDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;

    hr = m_device->CreateBuffer(&vbDesc, nullptr, m_vertexBuffer.GetAddressOf());
    if (FAILED(hr)) {
        if (m_logger) m_logger->LogHResult(LogLevel::Error, "CreateVertexBuffer", hr);
        return false;
    }

    return true;
}

bool ResourceManager::CreateFontAtlas() {
    HDC hdc = CreateCompatibleDC(nullptr);
    if (!hdc) {
        if (m_logger) m_logger->Log(LogLevel::Error, "CreateCompatibleDC failed for font atlas.");
        return false;
    }

    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = kAtlasWidth;
    bmi.bmiHeader.biHeight = -kAtlasHeight; // Top-down DIB
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    void* dibBits = nullptr;
    HBITMAP hbm = CreateDIBSection(hdc, &bmi, DIB_RGB_COLORS, &dibBits, nullptr, 0);
    if (!hbm || !dibBits) {
        if (hbm) DeleteObject(hbm);
        DeleteDC(hdc);
        if (m_logger) m_logger->Log(LogLevel::Error, "CreateDIBSection failed for font atlas.");
        return false;
    }

    HGDIOBJ oldBmp = SelectObject(hdc, hbm);

    HFONT hFont = CreateFontW(
        -15, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
    if (!hFont) {
        hFont = static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT));
    }
    HGDIOBJ oldFont = SelectObject(hdc, hFont);

    std::memset(dibBits, 0, static_cast<size_t>(kAtlasWidth) * kAtlasHeight * 4);
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, RGB(255, 255, 255));

    TEXTMETRICW tm{};
    GetTextMetricsW(hdc, &tm);
    m_lineHeight = static_cast<float>(tm.tmHeight);

    int cursorX = 8;
    int cursorY = 8;
    const int rowHeight = tm.tmHeight + 4;

    for (int ch = 32; ch < 127; ++ch) {
        wchar_t wch = static_cast<wchar_t>(ch);
        SIZE sz{};
        GetTextExtentPoint32W(hdc, &wch, 1, &sz);

        const int gw = std::max(1, static_cast<int>(sz.cx));
        const int gh = std::max(1, static_cast<int>(tm.tmHeight));

        if (cursorX + gw + 4 >= kAtlasWidth) {
            cursorX = 8;
            cursorY += rowHeight;
        }
        if (cursorY + gh + 2 >= kAtlasHeight) {
            break;
        }

        TextOutW(hdc, cursorX, cursorY, &wch, 1);

        GlyphMetrics& gm = m_glyphs[static_cast<size_t>(ch)];
        gm.u0 = static_cast<float>(cursorX) / static_cast<float>(kAtlasWidth);
        gm.v0 = static_cast<float>(cursorY) / static_cast<float>(kAtlasHeight);
        gm.u1 = static_cast<float>(cursorX + gw) / static_cast<float>(kAtlasWidth);
        gm.v1 = static_cast<float>(cursorY + gh) / static_cast<float>(kAtlasHeight);
        gm.width = static_cast<float>(gw);
        gm.height = static_cast<float>(gh);
        gm.advance = static_cast<float>(gw);

        cursorX += gw + 4;
    }

    GdiFlush();

    // Build RGBA8 pixel buffer: white RGB with alpha from luminance, plus solid 4x4 white block at (0..3, 0..3)
    std::vector<uint32_t> rgbaPixels(static_cast<size_t>(kAtlasWidth) * kAtlasHeight, 0);
    const uint8_t* src = static_cast<const uint8_t*>(dibBits);
    for (int y = 0; y < kAtlasHeight; ++y) {
        for (int x = 0; x < kAtlasWidth; ++x) {
            const size_t idx = static_cast<size_t>(y) * kAtlasWidth + x;
            const uint8_t b = src[idx * 4 + 0];
            const uint8_t g = src[idx * 4 + 1];
            const uint8_t r = src[idx * 4 + 2];
            const uint8_t alpha = std::max(r, std::max(g, b));
            rgbaPixels[idx] = (static_cast<uint32_t>(alpha) << 24) | 0x00FFFFFFu;
        }
    }

    for (int y = 0; y < 4; ++y) {
        for (int x = 0; x < 4; ++x) {
            rgbaPixels[static_cast<size_t>(y) * kAtlasWidth + x] = 0xFFFFFFFFu;
        }
    }

    SelectObject(hdc, oldFont);
    if (hFont && hFont != GetStockObject(DEFAULT_GUI_FONT)) {
        DeleteObject(hFont);
    }
    SelectObject(hdc, oldBmp);
    DeleteObject(hbm);
    DeleteDC(hdc);

    D3D11_TEXTURE2D_DESC texDesc{};
    texDesc.Width = kAtlasWidth;
    texDesc.Height = kAtlasHeight;
    texDesc.MipLevels = 1;
    texDesc.ArraySize = 1;
    texDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    texDesc.SampleDesc.Count = 1;
    texDesc.Usage = D3D11_USAGE_IMMUTABLE;
    texDesc.BindFlags = D3D11_BIND_SHADER_RESOURCE;

    D3D11_SUBRESOURCE_DATA initData{};
    initData.pSysMem = rgbaPixels.data();
    initData.SysMemPitch = static_cast<UINT>(kAtlasWidth * 4);

    HRESULT hr = m_device->CreateTexture2D(&texDesc, &initData, m_fontAtlasTex.GetAddressOf());
    if (FAILED(hr)) {
        if (m_logger) m_logger->LogHResult(LogLevel::Error, "CreateTexture2D(FontAtlas)", hr);
        return false;
    }

    hr = m_device->CreateShaderResourceView(m_fontAtlasTex.Get(), nullptr, m_fontAtlasSrv.GetAddressOf());
    if (FAILED(hr)) {
        if (m_logger) m_logger->LogHResult(LogLevel::Error, "CreateShaderResourceView(FontAtlas)", hr);
        return false;
    }

    return true;
}

const GlyphMetrics& ResourceManager::GetGlyph(char ch) const {
    const unsigned char uch = static_cast<unsigned char>(ch);
    if (uch >= 32 && uch < 127) {
        return m_glyphs[uch];
    }
    return m_glyphs[static_cast<size_t>('?')];
}
