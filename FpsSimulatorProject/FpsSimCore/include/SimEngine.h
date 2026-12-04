#pragma once

#include "SimApi.h"
#include "Logger.h"
#include "ConfigManager.h"
#include "ResourceManager.h"
#include "RendererDX11.h"
#include "FeatureManager.h"
#include "EspModule.h"
#include "AimTrainerModule.h"
#include "BulletSimModule.h"
#include "UiMenuModule.h"

#include <string>

class SimEngine {
public:
    SimEngine() = default;
    ~SimEngine();

    SimEngine(const SimEngine&) = delete;
    SimEngine& operator=(const SimEngine&) = delete;

    SimStatusCode Initialize(const SimHostContext& ctx);
    void Shutdown();

    SimStatusCode TickAndRender(
        const SimWorldState& world,
        const SimInputState& input,
        ID3D11RenderTargetView* backBufferRtv,
        SimFrameOutput& outFrame);

    SimStatusCode OnResize(int32_t width, int32_t height);
    SimStatusCode HandleWindowMessage(uint32_t msg, uint64_t wParam, int64_t lParam, uint8_t& outConsumed);
    SimStatusCode SaveConfig(const char* pathOverride);
    SimStatusCode LoadConfig(const char* pathOverride);
    SimStatusCode ResetConfig();
    SimStatusCode GetStats(SimStatsSnapshot& outStats) const;

    const char* GetLastError() const { return m_lastError.c_str(); }

private:
    void SetError(const char* msg);

    bool m_initialized = false;
    int32_t m_viewportWidth = 1280;
    int32_t m_viewportHeight = 720;
    float m_smoothedFps = 60.0f;
    float m_smoothedFrameMs = 16.6f;
    std::string m_lastError;

    Logger m_logger;
    ConfigManager m_config;
    ResourceManager m_resources;
    RendererDX11 m_renderer;
    FeatureManager m_featureManager;

    EspModule m_espModule;
    AimTrainerModule m_aimModule;
    BulletSimModule m_bulletModule;
    UiMenuModule m_uiModule;
};
