#pragma once

#include <d3d11.h>
#include <wrl/client.h>
#include <array>
#include <cstdint>

class Logger;

struct GlyphMetrics {
    float u0 = 0.0f;
    float v0 = 0.0f;
    float u1 = 0.0f;
    float v1 = 0.0f;
    float width = 0.0f;
    float height = 0.0f;
    float advance = 0.0f;
};

struct OverlayVertex {
    float x, y;
    float u, v;
    float r, g, b, a;
};

class ResourceManager {
public:
    static constexpr uint32_t kMaxVertices = 65536;
    static constexpr int kAtlasWidth = 512;
    static constexpr int kAtlasHeight = 256;

    ResourceManager() = default;
    ~ResourceManager();

    ResourceManager(const ResourceManager&) = delete;
    ResourceManager& operator=(const ResourceManager&) = delete;

    bool Initialize(ID3D11Device* device, ID3D11DeviceContext* context, Logger* logger);
    void Shutdown();

    bool IsInitialized() const { return m_initialized; }

    ID3D11Device* GetDevice() const { return m_device.Get(); }
    ID3D11DeviceContext* GetContext() const { return m_context.Get(); }
    ID3D11VertexShader* GetVertexShader() const { return m_vertexShader.Get(); }
    ID3D11PixelShader* GetPixelShader() const { return m_pixelShader.Get(); }
    ID3D11InputLayout* GetInputLayout() const { return m_inputLayout.Get(); }
    ID3D11Buffer* GetConstantBuffer() const { return m_constantBuffer.Get(); }
    ID3D11Buffer* GetVertexBuffer() const { return m_vertexBuffer.Get(); }
    ID3D11BlendState* GetBlendState() const { return m_blendState.Get(); }
    ID3D11RasterizerState* GetRasterizerState() const { return m_rasterizerState.Get(); }
    ID3D11DepthStencilState* GetDepthStencilState() const { return m_depthStencilState.Get(); }
    ID3D11SamplerState* GetSamplerState() const { return m_samplerState.Get(); }
    ID3D11ShaderResourceView* GetFontAtlasSRV() const { return m_fontAtlasSrv.Get(); }

    const GlyphMetrics& GetGlyph(char ch) const;
    float GetLineHeight() const { return m_lineHeight; }
    float GetWhiteU() const { return 1.5f / static_cast<float>(kAtlasWidth); }
    float GetWhiteV() const { return 1.5f / static_cast<float>(kAtlasHeight); }

private:
    bool CreateShadersAndInputLayout();
    bool CreatePipelineStates();
    bool CreateBuffers();
    bool CreateFontAtlas();

    Logger* m_logger = nullptr;
    bool m_initialized = false;

    Microsoft::WRL::ComPtr<ID3D11Device> m_device;
    Microsoft::WRL::ComPtr<ID3D11DeviceContext> m_context;
    Microsoft::WRL::ComPtr<ID3D11VertexShader> m_vertexShader;
    Microsoft::WRL::ComPtr<ID3D11PixelShader> m_pixelShader;
    Microsoft::WRL::ComPtr<ID3D11InputLayout> m_inputLayout;
    Microsoft::WRL::ComPtr<ID3D11Buffer> m_constantBuffer;
    Microsoft::WRL::ComPtr<ID3D11Buffer> m_vertexBuffer;
    Microsoft::WRL::ComPtr<ID3D11BlendState> m_blendState;
    Microsoft::WRL::ComPtr<ID3D11RasterizerState> m_rasterizerState;
    Microsoft::WRL::ComPtr<ID3D11DepthStencilState> m_depthStencilState;
    Microsoft::WRL::ComPtr<ID3D11SamplerState> m_samplerState;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> m_fontAtlasTex;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_fontAtlasSrv;

    std::array<GlyphMetrics, 128> m_glyphs{};
    float m_lineHeight = 16.0f;
};
