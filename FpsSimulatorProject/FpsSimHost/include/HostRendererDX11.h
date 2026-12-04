#pragma once

#include "SimTypes.h"
#include <d3d11.h>
#include <wrl/client.h>
#include <vector>

struct SceneVertex {
    float x, y, z;
    float nx, ny, nz;
    float r, g, b, a;
};

class HostRendererDX11 {
public:
    HostRendererDX11() = default;
    ~HostRendererDX11();

    bool Initialize(HWND hwnd, int width, int height);
    void Shutdown();
    bool Resize(int width, int height);

    void BeginScene();
    void RenderWorld(const SimWorldState& world);
    void EndScene(bool vsync);

    ID3D11Device* GetDevice() const { return m_device.Get(); }
    ID3D11DeviceContext* GetContext() const { return m_context.Get(); }
    ID3D11RenderTargetView* GetBackBufferRTV() const { return m_rtv.Get(); }
    int GetWidth() const { return m_width; }
    int GetHeight() const { return m_height; }

private:
    bool CreateRenderTargets();
    bool CreatePipeline();
    void PushBox(const SimVec3& center, const SimVec3& halfExt, const SimColor& color);
    void PushFloorGrid();

    int m_width = 1280;
    int m_height = 720;

    Microsoft::WRL::ComPtr<ID3D11Device> m_device;
    Microsoft::WRL::ComPtr<ID3D11DeviceContext> m_context;
    Microsoft::WRL::ComPtr<IDXGISwapChain> m_swapChain;
    Microsoft::WRL::ComPtr<ID3D11RenderTargetView> m_rtv;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> m_depthTex;
    Microsoft::WRL::ComPtr<ID3D11DepthStencilView> m_dsv;

    Microsoft::WRL::ComPtr<ID3D11VertexShader> m_vs;
    Microsoft::WRL::ComPtr<ID3D11PixelShader> m_ps;
    Microsoft::WRL::ComPtr<ID3D11InputLayout> m_inputLayout;
    Microsoft::WRL::ComPtr<ID3D11Buffer> m_cb;
    Microsoft::WRL::ComPtr<ID3D11Buffer> m_vb;
    Microsoft::WRL::ComPtr<ID3D11RasterizerState> m_rastState;
    Microsoft::WRL::ComPtr<ID3D11DepthStencilState> m_depthState;
    Microsoft::WRL::ComPtr<ID3D11BlendState> m_blendState;

    std::vector<SceneVertex> m_vertices;
    static constexpr UINT kMaxSceneVerts = 65536;
};
