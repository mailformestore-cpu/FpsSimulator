#pragma once

#include "ResourceManager.h"
#include "SimTypes.h"
#include <vector>

class RendererDX11 {
public:
    RendererDX11() = default;
    ~RendererDX11() = default;

    bool Initialize(ResourceManager* resources);
    void Shutdown();

    void BeginFrame(ID3D11RenderTargetView* backBufferRtv, int width, int height);
    void EndFrame();

    int GetWidth() const { return m_width; }
    int GetHeight() const { return m_height; }
    int GetDrawCallsLastFrame() const { return m_drawCallsLastFrame; }

    void DrawFilledRect(float x, float y, float w, float h, const SimColor& color);
    void DrawRectOutline(float x, float y, float w, float h, float thickness, const SimColor& color);
    void DrawCornerBox(float x, float y, float w, float h, float thickness, const SimColor& color);
    void DrawLine(float x1, float y1, float x2, float y2, float thickness, const SimColor& color);
    void DrawCircle(float cx, float cy, float radius, int segments, float thickness, const SimColor& color);
    void DrawFilledCircle(float cx, float cy, float radius, int segments, const SimColor& color);

    void DrawText(float x, float y, const SimColor& color, float scale, const char* fmt, ...);
    void DrawTextRaw(float x, float y, const SimColor& color, float scale, const char* text);
    SimVec2 MeasureText(const char* text, float scale) const;

    bool WorldToScreen(const SimWorldState& world, const SimVec3& worldPos, SimVec2& outScreen) const;

private:
    void FlushBatch();
    void PushQuad(
        float x0, float y0, float u0, float v0,
        float x1, float y1, float u1, float v1,
        const SimColor& color);
    void PushTriangle(const OverlayVertex& a, const OverlayVertex& b, const OverlayVertex& c);

    ResourceManager* m_resources = nullptr;
    ID3D11RenderTargetView* m_currentRtv = nullptr;
    std::vector<OverlayVertex> m_vertices;
    int m_width = 1280;
    int m_height = 720;
    int m_drawCallsThisFrame = 0;
    int m_drawCallsLastFrame = 0;
};
