#include "RendererDX11.h"

#include <DirectXMath.h>
#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>

using namespace DirectX;

bool RendererDX11::Initialize(ResourceManager* resources) {
    m_resources = resources;
    m_vertices.reserve(16384);
    m_drawCallsLastFrame = 0;
    m_drawCallsThisFrame = 0;
    return m_resources && m_resources->IsInitialized();
}

void RendererDX11::Shutdown() {
    m_vertices.clear();
    m_vertices.shrink_to_fit();
    m_currentRtv = nullptr;
    m_resources = nullptr;
}

void RendererDX11::BeginFrame(ID3D11RenderTargetView* backBufferRtv, int width, int height) {
    m_currentRtv = backBufferRtv;
    m_width = std::max(1, width);
    m_height = std::max(1, height);
    m_vertices.clear();
    m_drawCallsThisFrame = 0;
}

void RendererDX11::EndFrame() {
    FlushBatch();
    m_drawCallsLastFrame = m_drawCallsThisFrame;
    m_currentRtv = nullptr;
}

void RendererDX11::FlushBatch() {
    if (!m_resources || !m_resources->IsInitialized() || !m_currentRtv || m_vertices.empty()) {
        m_vertices.clear();
        return;
    }

    ID3D11DeviceContext* ctx = m_resources->GetContext();

    // Update screen constant buffer
    D3D11_MAPPED_SUBRESOURCE mappedCb{};
    if (SUCCEEDED(ctx->Map(m_resources->GetConstantBuffer(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mappedCb))) {
        float* params = static_cast<float*>(mappedCb.pData);
        params[0] = 2.0f / static_cast<float>(m_width);
        params[1] = -2.0f / static_cast<float>(m_height);
        params[2] = -1.0f;
        params[3] = 1.0f;
        ctx->Unmap(m_resources->GetConstantBuffer(), 0);
    }

    // Bind pipeline state
    D3D11_VIEWPORT vp{};
    vp.Width = static_cast<float>(m_width);
    vp.Height = static_cast<float>(m_height);
    vp.MinDepth = 0.0f;
    vp.MaxDepth = 1.0f;
    ctx->RSSetViewports(1, &vp);

    ID3D11RenderTargetView* rtvs[] = { m_currentRtv };
    ctx->OMSetRenderTargets(1, rtvs, nullptr);

    const float blendFactor[4] = { 0.f, 0.f, 0.f, 0.f };
    ctx->OMSetBlendState(m_resources->GetBlendState(), blendFactor, 0xFFFFFFFFu);
    ctx->OMSetDepthStencilState(m_resources->GetDepthStencilState(), 0);
    ctx->RSSetState(m_resources->GetRasterizerState());

    ctx->IASetInputLayout(m_resources->GetInputLayout());
    ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

    ID3D11Buffer* cb = m_resources->GetConstantBuffer();
    ctx->VSSetShader(m_resources->GetVertexShader(), nullptr, 0);
    ctx->VSSetConstantBuffers(0, 1, &cb);
    ctx->PSSetShader(m_resources->GetPixelShader(), nullptr, 0);

    ID3D11ShaderResourceView* srv = m_resources->GetFontAtlasSRV();
    ID3D11SamplerState* samp = m_resources->GetSamplerState();
    ctx->PSSetShaderResources(0, 1, &srv);
    ctx->PSSetSamplers(0, 1, &samp);

    const uint32_t maxBatchVerts = (ResourceManager::kMaxVertices / 3) * 3;
    size_t offset = 0;
    while (offset < m_vertices.size()) {
        const size_t remaining = m_vertices.size() - offset;
        const size_t count = std::min(remaining, static_cast<size_t>(maxBatchVerts));

        D3D11_MAPPED_SUBRESOURCE mappedVb{};
        if (SUCCEEDED(ctx->Map(m_resources->GetVertexBuffer(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mappedVb))) {
            std::memcpy(mappedVb.pData, m_vertices.data() + offset, count * sizeof(OverlayVertex));
            ctx->Unmap(m_resources->GetVertexBuffer(), 0);

            ID3D11Buffer* vb = m_resources->GetVertexBuffer();
            const UINT stride = sizeof(OverlayVertex);
            const UINT vbOffset = 0;
            ctx->IASetVertexBuffers(0, 1, &vb, &stride, &vbOffset);
            ctx->Draw(static_cast<UINT>(count), 0);
            ++m_drawCallsThisFrame;
        }
        offset += count;
    }

    m_vertices.clear();
}

void RendererDX11::PushTriangle(const OverlayVertex& a, const OverlayVertex& b, const OverlayVertex& c) {
    m_vertices.push_back(a);
    m_vertices.push_back(b);
    m_vertices.push_back(c);
}

void RendererDX11::PushQuad(
    float x0, float y0, float u0, float v0,
    float x1, float y1, float u1, float v1,
    const SimColor& color) {
    OverlayVertex tl{ x0, y0, u0, v0, color.r, color.g, color.b, color.a };
    OverlayVertex tr{ x1, y0, u1, v0, color.r, color.g, color.b, color.a };
    OverlayVertex br{ x1, y1, u1, v1, color.r, color.g, color.b, color.a };
    OverlayVertex bl{ x0, y1, u0, v1, color.r, color.g, color.b, color.a };
    PushTriangle(tl, tr, br);
    PushTriangle(tl, br, bl);
}

void RendererDX11::DrawFilledRect(float x, float y, float w, float h, const SimColor& color) {
    if (!m_resources || w <= 0.0f || h <= 0.0f) return;
    const float u = m_resources->GetWhiteU();
    const float v = m_resources->GetWhiteV();
    PushQuad(x, y, u, v, x + w, y + h, u, v, color);
}

void RendererDX11::DrawRectOutline(float x, float y, float w, float h, float thickness, const SimColor& color) {
    if (w <= 0.0f || h <= 0.0f) return;
    const float t = std::max(1.0f, thickness);
    DrawFilledRect(x, y, w, t, color);
    DrawFilledRect(x, y + h - t, w, t, color);
    DrawFilledRect(x, y + t, t, std::max(0.0f, h - 2.0f * t), color);
    DrawFilledRect(x + w - t, y + t, t, std::max(0.0f, h - 2.0f * t), color);
}

void RendererDX11::DrawCornerBox(float x, float y, float w, float h, float thickness, const SimColor& color) {
    if (w <= 0.0f || h <= 0.0f) return;
    const float t = std::max(1.0f, thickness);
    const float cw = w * 0.25f;
    const float ch = h * 0.22f;

    // Top-left
    DrawFilledRect(x, y, cw, t, color);
    DrawFilledRect(x, y, t, ch, color);
    // Top-right
    DrawFilledRect(x + w - cw, y, cw, t, color);
    DrawFilledRect(x + w - t, y, t, ch, color);
    // Bottom-left
    DrawFilledRect(x, y + h - t, cw, t, color);
    DrawFilledRect(x, y + h - ch, t, ch, color);
    // Bottom-right
    DrawFilledRect(x + w - cw, y + h - t, cw, t, color);
    DrawFilledRect(x + w - t, y + h - ch, t, ch, color);
}

void RendererDX11::DrawLine(float x1, float y1, float x2, float y2, float thickness, const SimColor& color) {
    if (!m_resources) return;
    const float dx = x2 - x1;
    const float dy = y2 - y1;
    const float len = std::sqrt(dx * dx + dy * dy);
    if (len < 0.001f) return;

    const float halfT = std::max(0.5f, thickness * 0.5f);
    const float nx = (-dy / len) * halfT;
    const float ny = (dx / len) * halfT;
    const float u = m_resources->GetWhiteU();
    const float v = m_resources->GetWhiteV();

    OverlayVertex a{ x1 + nx, y1 + ny, u, v, color.r, color.g, color.b, color.a };
    OverlayVertex b{ x2 + nx, y2 + ny, u, v, color.r, color.g, color.b, color.a };
    OverlayVertex c{ x2 - nx, y2 - ny, u, v, color.r, color.g, color.b, color.a };
    OverlayVertex d{ x1 - nx, y1 - ny, u, v, color.r, color.g, color.b, color.a };
    PushTriangle(a, b, c);
    PushTriangle(a, c, d);
}

void RendererDX11::DrawCircle(float cx, float cy, float radius, int segments, float thickness, const SimColor& color) {
    if (radius <= 0.5f || segments < 6) return;
    const float step = 6.28318530718f / static_cast<float>(segments);
    for (int i = 0; i < segments; ++i) {
        const float a0 = step * static_cast<float>(i);
        const float a1 = step * static_cast<float>(i + 1);
        DrawLine(
            cx + std::cos(a0) * radius, cy + std::sin(a0) * radius,
            cx + std::cos(a1) * radius, cy + std::sin(a1) * radius,
            thickness, color);
    }
}

void RendererDX11::DrawFilledCircle(float cx, float cy, float radius, int segments, const SimColor& color) {
    if (!m_resources || radius <= 0.5f || segments < 6) return;
    const float u = m_resources->GetWhiteU();
    const float v = m_resources->GetWhiteV();
    const float step = 6.28318530718f / static_cast<float>(segments);
    OverlayVertex center{ cx, cy, u, v, color.r, color.g, color.b, color.a };
    for (int i = 0; i < segments; ++i) {
        const float a0 = step * static_cast<float>(i);
        const float a1 = step * static_cast<float>(i + 1);
        OverlayVertex p0{ cx + std::cos(a0) * radius, cy + std::sin(a0) * radius, u, v, color.r, color.g, color.b, color.a };
        OverlayVertex p1{ cx + std::cos(a1) * radius, cy + std::sin(a1) * radius, u, v, color.r, color.g, color.b, color.a };
        PushTriangle(center, p0, p1);
    }
}

void RendererDX11::DrawText(float x, float y, const SimColor& color, float scale, const char* fmt, ...) {
    if (!fmt) return;
    char buf[1024]{};
    va_list args;
    va_start(args, fmt);
    vsnprintf_s(buf, sizeof(buf), _TRUNCATE, fmt, args);
    va_end(args);
    DrawTextRaw(x, y, color, scale, buf);
}

void RendererDX11::DrawTextRaw(float x, float y, const SimColor& color, float scale, const char* text) {
    if (!m_resources || !text || !*text) return;
    float curX = x;
    float curY = y;
    const float lineAdvance = m_resources->GetLineHeight() * scale;

    for (const char* p = text; *p; ++p) {
        if (*p == '\n') {
            curX = x;
            curY += lineAdvance;
            continue;
        }
        const GlyphMetrics& g = m_resources->GetGlyph(*p);
        if (*p != ' ') {
            PushQuad(
                curX, curY, g.u0, g.v0,
                curX + g.width * scale, curY + g.height * scale, g.u1, g.v1,
                color);
        }
        curX += g.advance * scale;
    }
}

SimVec2 RendererDX11::MeasureText(const char* text, float scale) const {
    if (!m_resources || !text || !*text) return SimVec2{ 0.0f, 0.0f };
    float maxWidth = 0.0f;
    float curWidth = 0.0f;
    int lines = 1;
    for (const char* p = text; *p; ++p) {
        if (*p == '\n') {
            maxWidth = std::max(maxWidth, curWidth);
            curWidth = 0.0f;
            ++lines;
            continue;
        }
        curWidth += m_resources->GetGlyph(*p).advance * scale;
    }
    maxWidth = std::max(maxWidth, curWidth);
    return SimVec2{ maxWidth, static_cast<float>(lines) * m_resources->GetLineHeight() * scale };
}

bool RendererDX11::WorldToScreen(const SimWorldState& world, const SimVec3& worldPos, SimVec2& outScreen) const {
    XMFLOAT4X4 viewMat;
    XMFLOAT4X4 projMat;
    std::memcpy(&viewMat, world.camera.viewMatrix, sizeof(float) * 16);
    std::memcpy(&projMat, world.camera.projMatrix, sizeof(float) * 16);

    const XMMATRIX V = XMLoadFloat4x4(&viewMat);
    const XMMATRIX P = XMLoadFloat4x4(&projMat);
    const XMVECTOR pos = XMVectorSet(worldPos.x, worldPos.y, worldPos.z, 1.0f);
    const XMVECTOR clip = XMVector4Transform(pos, XMMatrixMultiply(V, P));

    XMFLOAT4 c{};
    XMStoreFloat4(&c, clip);
    if (c.w <= 0.001f) {
        return false;
    }

    const float ndcX = c.x / c.w;
    const float ndcY = c.y / c.w;
    const float ndcZ = c.z / c.w;
    if (ndcZ < 0.0f || ndcZ > 1.0f) {
        return false;
    }

    outScreen.x = (ndcX * 0.5f + 0.5f) * static_cast<float>(m_width);
    outScreen.y = (0.5f - ndcY * 0.5f) * static_cast<float>(m_height);
    return true;
}
