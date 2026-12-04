#include "SimEngine.h"

#include <Windows.h>
#include <algorithm>
#include <cstring>

SimEngine::~SimEngine() {
    Shutdown();
}

void SimEngine::SetError(const char* msg) {
    m_lastError = msg ? msg : "Unknown error";
    m_logger.Log(LogLevel::Error, "%s", m_lastError.c_str());
}

SimStatusCode SimEngine::Initialize(const SimHostContext& ctx) {
    if (ctx.apiVersion != SIM_API_VERSION) {
        m_lastError = "API version mismatch between host and FpsSimCore.dll.";
        return SIM_ERR_VERSION_MISMATCH;
    }
    if (!ctx.d3dDevice || !ctx.d3dContext) {
        m_lastError = "Null D3D11 device or context supplied to SimCreateInstance.";
        return SIM_ERR_INVALID_ARG;
    }

    m_viewportWidth = std::max(1, ctx.viewportWidth);
    m_viewportHeight = std::max(1, ctx.viewportHeight);

    const std::string logPath = ctx.logPath[0] ? std::string(ctx.logPath) : "logs/FpsSimCore.log";
    m_logger.Initialize(logPath, LogLevel::Info);
    m_logger.Log(LogLevel::Info, "=== FpsSimCore.dll Initializing (API v%u, %dx%d) ===",
        ctx.apiVersion, m_viewportWidth, m_viewportHeight);

    const std::string cfgPath = ctx.configPath[0] ? std::string(ctx.configPath) : "config/sim_config.ini";
    m_config.Initialize(cfgPath, &m_logger);
    m_logger.SetMinLevel(static_cast<LogLevel>(std::clamp(m_config.Get().general.logVerbosity, 0, 2)));

    if (!m_resources.Initialize(ctx.d3dDevice, ctx.d3dContext, &m_logger)) {
        SetError("Failed to initialize DirectX 11 overlay resources.");
        Shutdown();
        return SIM_ERR_D3D_INIT_FAILED;
    }

    if (!m_renderer.Initialize(&m_resources)) {
        SetError("Failed to initialize RendererDX11.");
        Shutdown();
        return SIM_ERR_D3D_INIT_FAILED;
    }

    m_bulletModule.SetAimTrainer(&m_aimModule);
    m_uiModule.SetDependencies(&m_aimModule, &m_bulletModule, &m_featureManager);

    m_featureManager.RegisterModule(&m_espModule);
    m_featureManager.RegisterModule(&m_aimModule);
    m_featureManager.RegisterModule(&m_bulletModule);
    m_featureManager.RegisterModule(&m_uiModule);

    if (!m_featureManager.InitializeAll(&m_logger)) {
        SetError("One or more feature modules failed to initialize.");
        Shutdown();
        return SIM_ERR_INTERNAL;
    }

    if (m_config.Get().general.resetStatsOnReload) {
        m_aimModule.ResetStats();
    }

    m_initialized = true;
    m_logger.Log(LogLevel::Info, "FpsSimCore.dll initialization completed successfully.");
    return SIM_OK;
}

void SimEngine::Shutdown() {
    if (m_initialized) {
        m_logger.Log(LogLevel::Info, "=== FpsSimCore.dll Shutting Down ===");
        if (m_config.Get().general.autoSaveOnUnload) {
            m_config.SaveToFile();
        }
    }

    m_featureManager.ShutdownAll();
    m_renderer.Shutdown();
    m_resources.Shutdown();
    m_logger.Shutdown();
    m_initialized = false;
}

SimStatusCode SimEngine::TickAndRender(
    const SimWorldState& world,
    const SimInputState& input,
    ID3D11RenderTargetView* backBufferRtv,
    SimFrameOutput& outFrame) {
    if (!m_initialized) {
        return SIM_ERR_NOT_INITIALIZED;
    }
    if (!backBufferRtv) {
        return SIM_ERR_INVALID_ARG;
    }

    std::memset(&outFrame, 0, sizeof(outFrame));

    if (input.viewportWidth > 0 && input.viewportHeight > 0) {
        m_viewportWidth = input.viewportWidth;
        m_viewportHeight = input.viewportHeight;
    }

    if (input.menuTogglePressed) {
        m_uiModule.SetMenuOpen(!m_uiModule.IsMenuOpen());
    }

    const float dt = std::clamp(world.deltaTime, 0.0001f, 0.25f);
    const float instantFps = 1.0f / dt;
    m_smoothedFps = m_smoothedFps * 0.90f + instantFps * 0.10f;
    m_smoothedFrameMs = m_smoothedFrameMs * 0.90f + (dt * 1000.0f) * 0.10f;
    m_uiModule.UpdateFrameMetrics(m_smoothedFps, m_smoothedFrameMs, m_renderer.GetDrawCallsLastFrame());

    m_renderer.BeginFrame(backBufferRtv, m_viewportWidth, m_viewportHeight);

    ModuleContext ctx{};
    ctx.world = &world;
    ctx.input = &input;
    ctx.config = &m_config;
    ctx.renderer = &m_renderer;
    ctx.logger = &m_logger;
    ctx.frameOut = &outFrame;
    ctx.menuOpen = m_uiModule.IsMenuOpen();

    m_featureManager.RunAll(ctx);

    m_renderer.EndFrame();

    outFrame.menuOpen = m_uiModule.IsMenuOpen() ? 1 : 0;
    outFrame.drawOverlayCrosshair = m_config.Get().visual.showCrosshair ? 1 : 0;
    return SIM_OK;
}

SimStatusCode SimEngine::OnResize(int32_t width, int32_t height) {
    if (!m_initialized) {
        return SIM_ERR_NOT_INITIALIZED;
    }
    m_viewportWidth = std::max(1, width);
    m_viewportHeight = std::max(1, height);
    m_logger.Log(LogLevel::Info, "Viewport resized to %dx%d.", m_viewportWidth, m_viewportHeight);
    return SIM_OK;
}

SimStatusCode SimEngine::HandleWindowMessage(uint32_t msg, uint64_t wParam, int64_t lParam, uint8_t& outConsumed) {
    outConsumed = 0;
    if (!m_initialized) {
        return SIM_ERR_NOT_INITIALIZED;
    }

    if (msg == WM_KEYDOWN && (lParam & (1LL << 30)) == 0) {
        const int toggleVk = (m_config.Get().general.menuToggleKey == 0) ? VK_INSERT : VK_F1;
        if (static_cast<int>(wParam) == toggleVk) {
            m_uiModule.SetMenuOpen(!m_uiModule.IsMenuOpen());
            outConsumed = 1;
            return SIM_OK;
        }
    }

    if (m_uiModule.IsMenuOpen()) {
        if (msg == WM_LBUTTONDOWN || msg == WM_LBUTTONUP || msg == WM_MOUSEMOVE) {
            outConsumed = 1;
        }
    }
    return SIM_OK;
}

SimStatusCode SimEngine::SaveConfig(const char* pathOverride) {
    if (!m_initialized) return SIM_ERR_NOT_INITIALIZED;
    return m_config.SaveToFile(pathOverride ? pathOverride : "") ? SIM_OK : SIM_ERR_CONFIG_IO;
}

SimStatusCode SimEngine::LoadConfig(const char* pathOverride) {
    if (!m_initialized) return SIM_ERR_NOT_INITIALIZED;
    return m_config.LoadFromFile(pathOverride ? pathOverride : "") ? SIM_OK : SIM_ERR_CONFIG_IO;
}

SimStatusCode SimEngine::ResetConfig() {
    if (!m_initialized) return SIM_ERR_NOT_INITIALIZED;
    m_config.ResetDefaults();
    return SIM_OK;
}

SimStatusCode SimEngine::GetStats(SimStatsSnapshot& outStats) const {
    if (!m_initialized) return SIM_ERR_NOT_INITIALIZED;

    const AimTrainerStats& aim = m_aimModule.GetStats();
    const SimConfig& cfg = m_config.Get();

    outStats.fps = m_smoothedFps;
    outStats.frameTimeMs = m_smoothedFrameMs;
    outStats.drawCalls = m_renderer.GetDrawCallsLastFrame();
    outStats.activeProjectiles = m_bulletModule.GetActiveProjectileCount();
    outStats.shotsFired = aim.shotsFired;
    outStats.shotsHit = aim.shotsHit;
    outStats.headshots = aim.headshots;
    outStats.totalKills = aim.totalKills;
    outStats.accuracyPercent = m_aimModule.GetAccuracyPercent();
    outStats.lastReactionMs = aim.lastReactionMs;
    outStats.avgReactionMs = aim.avgReactionMs;
    outStats.espEnabled = cfg.esp.enabled ? 1 : 0;
    outStats.aimEnabled = cfg.aim.enabled ? 1 : 0;
    outStats.bulletSimEnabled = cfg.bullet.enabled ? 1 : 0;
    outStats.menuOpen = m_uiModule.IsMenuOpen() ? 1 : 0;
    return SIM_OK;
}
