#include "HostRendererDX11.h"

#include <DirectXMath.h>
#include <d3dcompiler.h>
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <iterator>

using namespace DirectX;

namespace {
const char* kSceneShaderSrc = R"HLSL(
cbuffer SceneCB : register(b0) {
    row_major float4x4 g_viewProj;
};

struct VSIn {
    float3 pos : POSITION;
    float3 nrm : NORMAL;
    float4 col : COLOR0;
};

struct PSIn {
    float4 pos : SV_POSITION;
    float3 nrm : TEXCOORD0;
    float4 col : COLOR0;
};

PSIn VSMain(VSIn input) {
    PSIn o;
    o.pos = mul(float4(input.pos, 1.0f), g_viewProj);
    o.nrm = input.nrm;
    o.col = input.col;
    return o;
}

float4 PSMain(PSIn input) : SV_TARGET {
    float3 lightDir = normalize(float3(0.42f, 0.84f, -0.34f));
    float ndotl = saturate(dot(normalize(input.nrm), lightDir));
    float shade = 0.38f + 0.62f * ndotl;
    return float4(input.col.rgb * shade, input.col.a);
}
)HLSL";
} // namespace

HostRendererDX11::~HostRendererDX11() {
    Shutdown();
}

bool HostRendererDX11::Initialize(HWND hwnd, int width, int height) {
    m_width = std::max(1, width);
    m_height = std::max(1, height);
    m_vertices.reserve(16384);

    DXGI_SWAP_CHAIN_DESC scd{};
    scd.BufferCount = 2;
    scd.BufferDesc.Width = static_cast<UINT>(m_width);
    scd.BufferDesc.Height = static_cast<UINT>(m_height);
    scd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    scd.BufferDesc.RefreshRate.Numerator = 60;
    scd.BufferDesc.RefreshRate.Denominator = 1;
    scd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    scd.OutputWindow = hwnd;
    scd.SampleDesc.Count = 1;
    scd.Windowed = TRUE;
    scd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

    UINT createFlags = 0;
#ifdef _DEBUG
    createFlags |= D3D11_CREATE_DEVICE_DEBUG;
#endif

    const D3D_FEATURE_LEVEL levels[] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1 };
    D3D_FEATURE_LEVEL obtained{};

    HRESULT hr = D3D11CreateDeviceAndSwapChain(
        nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, createFlags,
        levels, static_cast<UINT>(std::size(levels)), D3D11_SDK_VERSION,
        &scd, m_swapChain.GetAddressOf(), m_device.GetAddressOf(), &obtained, m_context.GetAddressOf());

    if (FAILED(hr) && (createFlags & D3D11_CREATE_DEVICE_DEBUG)) {
        hr = D3D11CreateDeviceAndSwapChain(
            nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0,
            levels, static_cast<UINT>(std::size(levels)), D3D11_SDK_VERSION,
            &scd, m_swapChain.GetAddressOf(), m_device.GetAddressOf(), &obtained, m_context.GetAddressOf());
    }

    if (FAILED(hr)) {
        hr = D3D11CreateDeviceAndSwapChain(
            nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0,
            levels, static_cast<UINT>(std::size(levels)), D3D11_SDK_VERSION,
            &scd, m_swapChain.GetAddressOf(), m_device.GetAddressOf(), &obtained, m_context.GetAddressOf());
    }

    if (FAILED(hr)) {
        return false;
    }

    return CreateRenderTargets() && CreatePipeline();
}

void HostRendererDX11::Shutdown() {
    if (m_context) {
        m_context->ClearState();
    }
    m_blendState.Reset();
    m_depthState.Reset();
    m_rastState.Reset();
    m_vb.Reset();
    m_cb.Reset();
    m_inputLayout.Reset();
    m_ps.Reset();
    m_vs.Reset();
    m_dsv.Reset();
    m_depthTex.Reset();
    m_rtv.Reset();
    m_swapChain.Reset();
    m_context.Reset();
    m_device.Reset();
}

bool HostRendererDX11::CreateRenderTargets() {
    m_rtv.Reset();
    m_dsv.Reset();
    m_depthTex.Reset();

    Microsoft::WRL::ComPtr<ID3D11Texture2D> backBuffer;
    HRESULT hr = m_swapChain->GetBuffer(0, __uuidof(ID3D11Texture2D), reinterpret_cast<void**>(backBuffer.GetAddressOf()));
    if (FAILED(hr)) return false;

    hr = m_device->CreateRenderTargetView(backBuffer.Get(), nullptr, m_rtv.GetAddressOf());
    if (FAILED(hr)) return false;

    D3D11_TEXTURE2D_DESC ddesc{};
    ddesc.Width = static_cast<UINT>(m_width);
    ddesc.Height = static_cast<UINT>(m_height);
    ddesc.MipLevels = 1;
    ddesc.ArraySize = 1;
    ddesc.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
    ddesc.SampleDesc.Count = 1;
    ddesc.Usage = D3D11_USAGE_DEFAULT;
    ddesc.BindFlags = D3D11_BIND_DEPTH_STENCIL;

    hr = m_device->CreateTexture2D(&ddesc, nullptr, m_depthTex.GetAddressOf());
    if (FAILED(hr)) return false;

    hr = m_device->CreateDepthStencilView(m_depthTex.Get(), nullptr, m_dsv.GetAddressOf());
    return SUCCEEDED(hr);
}

bool HostRendererDX11::CreatePipeline() {
    Microsoft::WRL::ComPtr<ID3DBlob> vsBlob, psBlob, errBlob;
    HRESULT hr = D3DCompile(kSceneShaderSrc, std::strlen(kSceneShaderSrc), "HostScene", nullptr, nullptr,
        "VSMain", "vs_4_0", D3DCOMPILE_ENABLE_STRICTNESS, 0, vsBlob.GetAddressOf(), errBlob.GetAddressOf());
    if (FAILED(hr)) return false;

    hr = D3DCompile(kSceneShaderSrc, std::strlen(kSceneShaderSrc), "HostScene", nullptr, nullptr,
        "PSMain", "ps_4_0", D3DCOMPILE_ENABLE_STRICTNESS, 0, psBlob.GetAddressOf(), errBlob.GetAddressOf());
    if (FAILED(hr)) return false;

    if (FAILED(m_device->CreateVertexShader(vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), nullptr, m_vs.GetAddressOf()))) return false;
    if (FAILED(m_device->CreatePixelShader(psBlob->GetBufferPointer(), psBlob->GetBufferSize(), nullptr, m_ps.GetAddressOf()))) return false;

    const D3D11_INPUT_ELEMENT_DESC layout[] = {
        { "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT,    0, offsetof(SceneVertex, x),  D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "NORMAL",   0, DXGI_FORMAT_R32G32B32_FLOAT,    0, offsetof(SceneVertex, nx), D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "COLOR",    0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, offsetof(SceneVertex, r),  D3D11_INPUT_PER_VERTEX_DATA, 0 }
    };
    if (FAILED(m_device->CreateInputLayout(layout, static_cast<UINT>(std::size(layout)), vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), m_inputLayout.GetAddressOf()))) {
        return false;
    }

    D3D11_BUFFER_DESC cbDesc{};
    cbDesc.ByteWidth = 64;
    cbDesc.Usage = D3D11_USAGE_DYNAMIC;
    cbDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    cbDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    if (FAILED(m_device->CreateBuffer(&cbDesc, nullptr, m_cb.GetAddressOf()))) return false;

    D3D11_BUFFER_DESC vbDesc{};
    vbDesc.ByteWidth = kMaxSceneVerts * sizeof(SceneVertex);
    vbDesc.Usage = D3D11_USAGE_DYNAMIC;
    vbDesc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    vbDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    if (FAILED(m_device->CreateBuffer(&vbDesc, nullptr, m_vb.GetAddressOf()))) return false;

    D3D11_RASTERIZER_DESC rdesc{};
    rdesc.FillMode = D3D11_FILL_SOLID;
    rdesc.CullMode = D3D11_CULL_BACK;
    rdesc.DepthClipEnable = TRUE;
    if (FAILED(m_device->CreateRasterizerState(&rdesc, m_rastState.GetAddressOf()))) return false;

    D3D11_DEPTH_STENCIL_DESC dsdesc{};
    dsdesc.DepthEnable = TRUE;
    dsdesc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL;
    dsdesc.DepthFunc = D3D11_COMPARISON_LESS;
    if (FAILED(m_device->CreateDepthStencilState(&dsdesc, m_depthState.GetAddressOf()))) return false;

    D3D11_BLEND_DESC bdesc{};
    bdesc.RenderTarget[0].BlendEnable = FALSE;
    bdesc.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    if (FAILED(m_device->CreateBlendState(&bdesc, m_blendState.GetAddressOf()))) return false;

    return true;
}

bool HostRendererDX11::Resize(int width, int height) {
    if (!m_swapChain || width <= 0 || height <= 0) return false;
    m_width = width;
    m_height = height;
    m_context->OMSetRenderTargets(0, nullptr, nullptr);
    m_rtv.Reset();
    m_dsv.Reset();
    m_depthTex.Reset();

    if (FAILED(m_swapChain->ResizeBuffers(0, static_cast<UINT>(m_width), static_cast<UINT>(m_height), DXGI_FORMAT_UNKNOWN, 0))) {
        return false;
    }
    return CreateRenderTargets();
}

void HostRendererDX11::BeginScene() {
    const float clearColor[4] = { 0.08f, 0.11f, 0.16f, 1.0f };
    m_context->ClearRenderTargetView(m_rtv.Get(), clearColor);
    m_context->ClearDepthStencilView(m_dsv.Get(), D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1.0f, 0);
}

void HostRendererDX11::PushBox(const SimVec3& c, const SimVec3& h, const SimColor& col) {
    const float x0 = c.x - h.x, x1 = c.x + h.x;
    const float y0 = c.y - h.y, y1 = c.y + h.y;
    const float z0 = c.z - h.z, z1 = c.z + h.z;

    auto addQuad = [&](
        float ax, float ay, float az,
        float bx, float by, float bz,
        float cx, float cy, float cz,
        float dx, float dy, float dz,
        float nx, float ny, float nz) {
        if (m_vertices.size() + 6 > kMaxSceneVerts) return;
        SceneVertex vA{ ax, ay, az, nx, ny, nz, col.r, col.g, col.b, col.a };
        SceneVertex vB{ bx, by, bz, nx, ny, nz, col.r, col.g, col.b, col.a };
        SceneVertex vC{ cx, cy, cz, nx, ny, nz, col.r, col.g, col.b, col.a };
        SceneVertex vD{ dx, dy, dz, nx, ny, nz, col.r, col.g, col.b, col.a };
        m_vertices.push_back(vA); m_vertices.push_back(vB); m_vertices.push_back(vC);
        m_vertices.push_back(vA); m_vertices.push_back(vC); m_vertices.push_back(vD);
    };

    // LH winding (clockwise outward)
    addQuad(x0, y0, z0, x0, y1, z0, x1, y1, z0, x1, y0, z0,  0,  0, -1); // Front
    addQuad(x1, y0, z1, x1, y1, z1, x0, y1, z1, x0, y0, z1,  0,  0,  1); // Back
    addQuad(x0, y0, z1, x0, y1, z1, x0, y1, z0, x0, y0, z0, -1,  0,  0); // Left
    addQuad(x1, y0, z0, x1, y1, z0, x1, y1, z1, x1, y0, z1,  1,  0,  0); // Right
    addQuad(x0, y1, z0, x0, y1, z1, x1, y1, z1, x1, y1, z0,  0,  1,  0); // Top
    addQuad(x0, y0, z1, x0, y0, z0, x1, y0, z0, x1, y0, z1,  0, -1,  0); // Bottom
}

void HostRendererDX11::PushFloorGrid() {
    const int halfTiles = 16;
    const float tileSz = 3.0f;
    for (int gz = -halfTiles; gz < halfTiles; ++gz) {
        for (int gx = -halfTiles; gx < halfTiles; ++gx) {
            if (m_vertices.size() + 6 > kMaxSceneVerts) return;
            const float x0 = static_cast<float>(gx) * tileSz;
            const float x1 = x0 + tileSz;
            const float z0 = static_cast<float>(gz) * tileSz;
            const float z1 = z0 + tileSz;
            const bool alt = ((gx + gz) & 1) != 0;
            const float c = alt ? 0.16f : 0.19f;
            SceneVertex a{ x0, 0.0f, z0, 0, 1, 0, c, c + 0.01f, c + 0.03f, 1.0f };
            SceneVertex b{ x0, 0.0f, z1, 0, 1, 0, c, c + 0.01f, c + 0.03f, 1.0f };
            SceneVertex cV{ x1, 0.0f, z1, 0, 1, 0, c, c + 0.01f, c + 0.03f, 1.0f };
            SceneVertex d{ x1, 0.0f, z0, 0, 1, 0, c, c + 0.01f, c + 0.03f, 1.0f };
            m_vertices.push_back(a); m_vertices.push_back(b); m_vertices.push_back(cV);
            m_vertices.push_back(a); m_vertices.push_back(cV); m_vertices.push_back(d);
        }
    }
}

void HostRendererDX11::RenderWorld(const SimWorldState& world) {
    m_vertices.clear();
    PushFloorGrid();

    // Render cover obstacles
    for (int i = 0; i < world.obstacleCount; ++i) {
        PushBox(world.obstacles[i].center, world.obstacles[i].halfExtents, SimColor{ 0.34f, 0.38f, 0.45f, 1.0f });
    }

    // Render target bots as articulated 3D figures
    for (int i = 0; i < world.targetCount; ++i) {
        const SimTargetEntity& t = world.targets[i];
        if (!t.active || !t.alive) continue;

        const SimColor bodyCol{ 0.72f, 0.28f, 0.24f, 1.0f };
        const SimColor headCol{ 0.90f, 0.72f, 0.56f, 1.0f };
        const SimColor limbCol{ 0.32f, 0.36f, 0.42f, 1.0f };

        // Head
        PushBox(t.bones[SIM_BONE_HEAD], { 0.16f, 0.16f, 0.16f }, headCol);
        // Torso
        PushBox(t.bones[SIM_BONE_CHEST], { 0.22f, 0.28f, 0.14f }, bodyCol);
        // Arms
        PushBox(t.bones[SIM_BONE_L_ELBOW], { 0.07f, 0.26f, 0.07f }, limbCol);
        PushBox(t.bones[SIM_BONE_R_ELBOW], { 0.07f, 0.26f, 0.07f }, limbCol);
        // Legs
        PushBox(t.bones[SIM_BONE_L_KNEE], { 0.09f, 0.42f, 0.09f }, limbCol);
        PushBox(t.bones[SIM_BONE_R_KNEE], { 0.09f, 0.42f, 0.09f }, limbCol);
    }

    if (m_vertices.empty()) return;

    XMFLOAT4X4 viewMat, projMat;
    std::memcpy(&viewMat, world.camera.viewMatrix, sizeof(float) * 16);
    std::memcpy(&projMat, world.camera.projMatrix, sizeof(float) * 16);
    const XMMATRIX vp = XMMatrixMultiply(XMLoadFloat4x4(&viewMat), XMLoadFloat4x4(&projMat));

    D3D11_MAPPED_SUBRESOURCE mappedCb{};
    if (SUCCEEDED(m_context->Map(m_cb.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mappedCb))) {
        XMStoreFloat4x4(static_cast<XMFLOAT4X4*>(mappedCb.pData), vp);
        m_context->Unmap(m_cb.Get(), 0);
    }

    D3D11_MAPPED_SUBRESOURCE mappedVb{};
    if (SUCCEEDED(m_context->Map(m_vb.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mappedVb))) {
        std::memcpy(mappedVb.pData, m_vertices.data(), m_vertices.size() * sizeof(SceneVertex));
        m_context->Unmap(m_vb.Get(), 0);
    }

    D3D11_VIEWPORT vpDesc{};
    vpDesc.Width = static_cast<float>(m_width);
    vpDesc.Height = static_cast<float>(m_height);
    vpDesc.MinDepth = 0.0f;
    vpDesc.MaxDepth = 1.0f;
    m_context->RSSetViewports(1, &vpDesc);

    ID3D11RenderTargetView* rtvs[] = { m_rtv.Get() };
    m_context->OMSetRenderTargets(1, rtvs, m_dsv.Get());

    const float blendF[4] = { 0, 0, 0, 0 };
    m_context->OMSetBlendState(m_blendState.Get(), blendF, 0xFFFFFFFFu);
    m_context->OMSetDepthStencilState(m_depthState.Get(), 0);
    m_context->RSSetState(m_rastState.Get());

    m_context->IASetInputLayout(m_inputLayout.Get());
    m_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

    ID3D11Buffer* vb = m_vb.Get();
    const UINT stride = sizeof(SceneVertex);
    const UINT offset = 0;
    m_context->IASetVertexBuffers(0, 1, &vb, &stride, &offset);

    ID3D11Buffer* cb = m_cb.Get();
    m_context->VSSetShader(m_vs.Get(), nullptr, 0);
    m_context->VSSetConstantBuffers(0, 1, &cb);
    m_context->PSSetShader(m_ps.Get(), nullptr, 0);

    m_context->Draw(static_cast<UINT>(m_vertices.size()), 0);
}

void HostRendererDX11::EndScene(bool vsync) {
    if (m_swapChain) {
        m_swapChain->Present(vsync ? 1 : 0, 0);
    }
}
