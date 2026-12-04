#include "UiMenuModule.h"
#include "AimTrainerModule.h"
#include "BulletSimModule.h"
#include "ConfigManager.h"
#include "Logger.h"
#include "RendererDX11.h"

#include <algorithm>
#include <cstdio>

namespace {
constexpr float kBaseWidth = 680.0f;
constexpr float kBaseHeight = 470.0f;
constexpr float kSidebarWidth = 158.0f;
constexpr float kHeaderHeight = 36.0f;
constexpr float kFooterHeight = 46.0f;

const SimColor kColorPalette[8] = {
    { 0.18f, 0.90f, 0.45f, 1.0f },
    { 0.95f, 0.30f, 0.28f, 1.0f },
    { 0.20f, 0.62f, 0.98f, 1.0f },
    { 0.98f, 0.80f, 0.20f, 1.0f },
    { 0.78f, 0.36f, 0.98f, 1.0f },
    { 0.18f, 0.88f, 0.92f, 1.0f },
    { 0.98f, 0.52f, 0.18f, 1.0f },
    { 0.96f, 0.97f, 0.99f, 1.0f }
};
} // namespace

bool UiMenuModule::Initialize(Logger* logger) {
    m_logger = logger;
    m_activeSliderId = -1;
    m_openDropdownId = -1;
    m_openColorId = -1;
    m_draggingWindow = false;
    m_prevLeftDown = false;
    m_toastTimer = 0.0f;
    m_toastMsg.clear();
    return true;
}

void UiMenuModule::Shutdown() {
    m_aimTrainer = nullptr;
    m_bulletSim = nullptr;
    m_featureMgr = nullptr;
    m_logger = nullptr;
}

void UiMenuModule::SetDependencies(
    AimTrainerModule* aimTrainer,
    BulletSimModule* bulletSim,
    FeatureManager* featureMgr) {
    m_aimTrainer = aimTrainer;
    m_bulletSim = bulletSim;
    m_featureMgr = featureMgr;
}

void UiMenuModule::UpdateFrameMetrics(float fps, float frameTimeMs, int drawCalls) {
    m_fps = fps;
    m_frameTimeMs = frameTimeMs;
    m_drawCalls = drawCalls;
}

void UiMenuModule::SetStatusToast(const char* msg) {
    m_toastMsg = msg ? msg : "";
    m_toastTimer = 2.6f;
}

bool UiMenuModule::PointInRect(float px, float py, float x, float y, float w, float h) const {
    return px >= x && px <= (x + w) && py >= y && py <= (y + h);
}

void UiMenuModule::OnTickAndRender(const ModuleContext& ctx) {
    if (!ctx.renderer || !ctx.input || !ctx.config) {
        return;
    }

    if (ctx.world && m_toastTimer > 0.0f) {
        m_toastTimer = std::max(0.0f, m_toastTimer - ctx.world->deltaTime);
    }

    RenderCrosshair(ctx);
    if (ctx.config->Get().visual.showHudStats) {
        RenderHud(ctx);
    }
    if (m_menuOpen) {
        RenderMenu(ctx);
    }

    m_prevLeftDown = (ctx.input->leftMouseDown != 0);
    if (!m_prevLeftDown) {
        m_activeSliderId = -1;
        m_draggingWindow = false;
    }
}

void UiMenuModule::RenderCrosshair(const ModuleContext& ctx) {
    const VisualConfig& vis = ctx.config->Get().visual;
    if (!vis.showCrosshair || m_menuOpen) {
        return;
    }

    const float cx = static_cast<float>(ctx.renderer->GetWidth()) * 0.5f;
    const float cy = static_cast<float>(ctx.renderer->GetHeight()) * 0.5f;
    const float sz = vis.crosshairSize;
    const float gap = 3.0f;
    const SimColor col{ 0.95f, 0.98f, 1.0f, 0.92f };
    const SimColor bg{ 0.0f, 0.0f, 0.0f, 0.65f };

    ctx.renderer->DrawLine(cx - sz - gap, cy, cx - gap, cy, 3.0f, bg);
    ctx.renderer->DrawLine(cx + gap, cy, cx + sz + gap, cy, 3.0f, bg);
    ctx.renderer->DrawLine(cx, cy - sz - gap, cx, cy - gap, 3.0f, bg);
    ctx.renderer->DrawLine(cx, cy + gap, cx, cy + sz + gap, 3.0f, bg);

    ctx.renderer->DrawLine(cx - sz - gap, cy, cx - gap, cy, 1.5f, col);
    ctx.renderer->DrawLine(cx + gap, cy, cx + sz + gap, cy, 1.5f, col);
    ctx.renderer->DrawLine(cx, cy - sz - gap, cx, cy - gap, 1.5f, col);
    ctx.renderer->DrawLine(cx, cy + gap, cx, cy + sz + gap, 1.5f, col);
    ctx.renderer->DrawFilledCircle(cx, cy, 1.8f, 8, vis.colorAccent);
}

void UiMenuModule::RenderHud(const ModuleContext& ctx) {
    const SimConfig& cfg = ctx.config->Get();
    const float x = 14.0f;
    const float y = 14.0f;
    const float w = 328.0f;
    const float h = 92.0f;

    ctx.renderer->DrawFilledRect(x, y, w, h, SimColor{ 0.06f, 0.08f, 0.12f, 0.78f });
    ctx.renderer->DrawRectOutline(x, y, w, h, 1.0f, cfg.visual.colorAccent);

    const AimTrainerStats aimStats = m_aimTrainer ? m_aimTrainer->GetStats() : AimTrainerStats{};
    const float acc = m_aimTrainer ? m_aimTrainer->GetAccuracyPercent() : 0.0f;
    const int activeProj = m_bulletSim ? m_bulletSim->GetActiveProjectileCount() : 0;

    ctx.renderer->DrawText(
        x + 10.0f, y + 7.0f, cfg.visual.colorAccent, 0.90f,
        "FPS SIM CORE DLL | %.0f FPS (%.2f ms) | DC: %d",
        m_fps, m_frameTimeMs, m_drawCalls);

    ctx.renderer->DrawText(
        x + 10.0f, y + 29.0f, SimColor{ 0.92f, 0.94f, 0.98f, 1.0f }, 0.82f,
        "Acc: %.1f%% (%d/%d) | HS: %d | Kills: %d",
        acc, aimStats.shotsHit, aimStats.shotsFired, aimStats.headshots, aimStats.totalKills);

    ctx.renderer->DrawText(
        x + 10.0f, y + 48.0f, SimColor{ 0.80f, 0.88f, 0.95f, 1.0f }, 0.82f,
        "React: %.0f ms (Avg %.0f ms) | Proj: %d",
        aimStats.lastReactionMs, aimStats.avgReactionMs, activeProj);

    const char* menuKeyName = (cfg.general.menuToggleKey == 0) ? "INS" : "F1";
    ctx.renderer->DrawText(
        x + 10.0f, y + 68.0f, SimColor{ 0.62f, 0.70f, 0.80f, 1.0f }, 0.76f,
        "[%s] Menu | [F6] Unload/Reload DLL | [F7] Reload Test",
        menuKeyName);
}

void UiMenuModule::RenderMenu(const ModuleContext& ctx) {
    SimConfig& cfg = ctx.config->Get();
    const float scale = cfg.visual.uiScale;
    const float alpha = cfg.visual.menuAlpha;
    const SimColor accent = cfg.visual.colorAccent;

    const float winW = kBaseWidth * scale;
    const float winH = kBaseHeight * scale;
    const float maxX = std::max(0.0f, static_cast<float>(ctx.renderer->GetWidth()) - winW);
    const float maxY = std::max(0.0f, static_cast<float>(ctx.renderer->GetHeight()) - winH);
    m_winX = std::clamp(m_winX, 0.0f, maxX);
    m_winY = std::clamp(m_winY, 0.0f, maxY);

    const float mx = ctx.input->mouseX;
    const float my = ctx.input->mouseY;
    const bool leftDown = (ctx.input->leftMouseDown != 0);
    const bool leftPressed = (ctx.input->leftMousePressed != 0);

    // Handle active popup input first so popup clicks don't fall through to underlying widgets
    m_clickConsumedByPopup = false;
    m_pendingDropdown.id = -1;
    m_pendingColor.id = -1;

    // Window background & border
    ctx.renderer->DrawFilledRect(m_winX, m_winY, winW, winH, SimColor{ 0.08f, 0.10f, 0.14f, alpha });
    ctx.renderer->DrawRectOutline(m_winX, m_winY, winW, winH, 1.4f, accent);

    // Header / Title Bar
    const float headerH = kHeaderHeight * scale;
    ctx.renderer->DrawFilledRect(m_winX, m_winY, winW, headerH, SimColor{ 0.11f, 0.14f, 0.20f, alpha });
    ctx.renderer->DrawFilledRect(m_winX, m_winY + headerH - 2.0f, winW, 2.0f, accent);
    ctx.renderer->DrawText(
        m_winX + 14.0f * scale, m_winY + 9.0f * scale, SimColor{ 0.96f, 0.98f, 1.0f, 1.0f }, 0.95f * scale,
        "FPS Simulator - Modular Settings & Diagnostics");

    if (leftPressed && PointInRect(mx, my, m_winX, m_winY, winW - 36.0f * scale, headerH)) {
        m_draggingWindow = true;
        m_dragOffsetX = mx - m_winX;
        m_dragOffsetY = my - m_winY;
    }
    if (m_draggingWindow && leftDown) {
        m_winX = std::clamp(mx - m_dragOffsetX, 0.0f, maxX);
        m_winY = std::clamp(my - m_dragOffsetY, 0.0f, maxY);
    }

    // Close [X] button
    if (DrawButton(ctx, 9001, m_winX + winW - 30.0f * scale, m_winY + 6.0f * scale, 24.0f * scale, 24.0f * scale, "X", false)) {
        m_menuOpen = false;
        m_openDropdownId = -1;
        m_openColorId = -1;
    }

    // Sidebar
    const float sideW = kSidebarWidth * scale;
    const float bodyY = m_winY + headerH;
    const float footerH = kFooterHeight * scale;
    const float bodyH = winH - headerH - footerH;
    ctx.renderer->DrawFilledRect(m_winX, bodyY, sideW, bodyH, SimColor{ 0.065f, 0.082f, 0.115f, alpha });
    ctx.renderer->DrawFilledRect(m_winX + sideW - 1.0f, bodyY, 1.0f, bodyH, SimColor{ 0.22f, 0.26f, 0.34f, 0.9f });

    const char* tabLabels[6] = {
        "ESP Settings",
        "Aim Training",
        "Bullet Simulation",
        "Visual Settings",
        "Performance",
        "General Settings"
    };
    for (int i = 0; i < 6; ++i) {
        const float ty = bodyY + 12.0f * scale + static_cast<float>(i) * 40.0f * scale;
        const bool selected = (static_cast<int>(m_activeTab) == i);
        if (DrawButton(ctx, 100 + i, m_winX + 10.0f * scale, ty, sideW - 20.0f * scale, 32.0f * scale, tabLabels[i], selected)) {
            m_activeTab = static_cast<Tab>(i);
            m_openDropdownId = -1;
            m_openColorId = -1;
        }
    }

    // Content area
    const float contentX = m_winX + sideW + 18.0f * scale;
    float contentY = bodyY + 14.0f * scale;
    const float contentW = winW - sideW - 36.0f * scale;

    switch (m_activeTab) {
        case Tab::Esp:         RenderTabEsp(ctx, contentX, contentY, contentW); break;
        case Tab::AimTraining: RenderTabAim(ctx, contentX, contentY, contentW); break;
        case Tab::BulletSim:   RenderTabBullet(ctx, contentX, contentY, contentW); break;
        case Tab::Visual:      RenderTabVisual(ctx, contentX, contentY, contentW); break;
        case Tab::Performance: RenderTabPerformance(ctx, contentX, contentY, contentW); break;
        case Tab::General:     RenderTabGeneral(ctx, contentX, contentY, contentW); break;
    }

    // Footer action bar
    const float footerY = m_winY + winH - footerH;
    ctx.renderer->DrawFilledRect(m_winX, footerY, winW, footerH, SimColor{ 0.07f, 0.09f, 0.13f, alpha });
    ctx.renderer->DrawFilledRect(m_winX, footerY, winW, 1.0f, SimColor{ 0.22f, 0.26f, 0.34f, 0.9f });

    const float btnY = footerY + 9.0f * scale;
    const float btnH = 28.0f * scale;
    if (DrawButton(ctx, 201, m_winX + 14.0f * scale, btnY, 118.0f * scale, btnH, "Save Config", false)) {
        if (ctx.config->SaveToFile()) SetStatusToast("Configuration saved!");
        else SetStatusToast("Failed to save config!");
    }
    if (DrawButton(ctx, 202, m_winX + 140.0f * scale, btnY, 118.0f * scale, btnH, "Load Config", false)) {
        if (ctx.config->LoadFromFile()) SetStatusToast("Configuration loaded!");
        else SetStatusToast("Config file not found!");
    }
    if (DrawButton(ctx, 203, m_winX + 266.0f * scale, btnY, 128.0f * scale, btnH, "Reset Default", false)) {
        ctx.config->ResetDefaults();
        SetStatusToast("Reset to default settings.");
    }
    if (DrawButton(ctx, 204, m_winX + 402.0f * scale, btnY, 118.0f * scale, btnH, "Reset Stats", false)) {
        if (m_aimTrainer) m_aimTrainer->ResetStats();
        SetStatusToast("Aim statistics cleared.");
    }

    if (m_toastTimer > 0.0f && !m_toastMsg.empty()) {
        ctx.renderer->DrawTextRaw(
            m_winX + 528.0f * scale, btnY + 6.0f * scale,
            SimColor{ 0.35f, 0.95f, 0.55f, std::min(1.0f, m_toastTimer) },
            0.80f * scale, m_toastMsg.c_str());
    }

    // Render topmost popups last
    RenderOpenDropdown(ctx);
    RenderOpenColorPicker(ctx);
}

void UiMenuModule::RenderTabEsp(const ModuleContext& ctx, float x, float& y, float w) {
    EspConfig& esp = ctx.config->Get().esp;
    const char* boxStyles[2] = { "Full 2D Box", "Corner Box" };

    DrawCheckbox(ctx, 1001, x, y, w, "Enable ESP Overlay", esp.enabled);
    DrawCheckbox(ctx, 1002, x, y, w, "Show Bounding Boxes", esp.showBoxes);
    DrawDropdown(ctx, 1003, x, y, w, "Box Style", esp.boxStyle, boxStyles, 2);
    DrawCheckbox(ctx, 1004, x, y, w, "Show Player Names", esp.showNames);
    DrawCheckbox(ctx, 1005, x, y, w, "Show Health Bars", esp.showHealthBar);
    DrawCheckbox(ctx, 1006, x, y, w, "Show Distance Indicators", esp.showDistance);
    DrawCheckbox(ctx, 1007, x, y, w, "Show Skeleton Visualization", esp.showSkeleton);
    DrawCheckbox(ctx, 1008, x, y, w, "Show Visibility Tag (VIS/HID)", esp.showVisibilityTag);
    DrawSliderFloat(ctx, 1009, x, y, w, "Line Thickness", esp.lineThickness, 1.0f, 5.0f, "%.1f px");
    DrawSliderFloat(ctx, 1010, x, y, w, "Max ESP Distance", esp.maxDistance, 20.0f, 300.0f, "%.0f m");
    DrawColorSelector(ctx, 1011, x, y, w, "Visible Target Color", esp.colorVisible);
    DrawColorSelector(ctx, 1012, x, y, w, "Occluded Target Color", esp.colorOccluded);
    DrawColorSelector(ctx, 1013, x, y, w, "Skeleton Color", esp.colorSkeleton);
}

void UiMenuModule::RenderTabAim(const ModuleContext& ctx, float x, float& y, float w) {
    AimConfig& aim = ctx.config->Get().aim;
    const char* actModes[3] = { "Hold Right Mouse", "Always Assist", "Auto Practice" };
    const char* boneModes[3] = { "Head", "Body (Chest)", "Dynamic (HP Based)" };
    const char* diffModes[4] = { "Easy", "Medium", "Hard", "Custom" };

    DrawCheckbox(ctx, 2001, x, y, w, "Enable Aim Training Assist", aim.enabled);
    DrawDropdown(ctx, 2002, x, y, w, "Activation Mode", aim.activationMode, actModes, 3);
    DrawDropdown(ctx, 2003, x, y, w, "Target Selection", aim.targetBone, boneModes, 3);
    DrawDropdown(ctx, 2004, x, y, w, "Training Difficulty", aim.difficulty, diffModes, 4);
    DrawSliderFloat(ctx, 2005, x, y, w, "Detection FOV", aim.fovDegrees, 2.0f, 45.0f, "%.1f deg");
    DrawSliderFloat(ctx, 2006, x, y, w, "Aim Sensitivity", aim.sensitivity, 0.2f, 5.0f, "%.2fx");
    DrawSliderFloat(ctx, 2007, x, y, w, "Smoothing Factor", aim.smoothness, 1.0f, 30.0f, "%.1f");
    DrawCheckbox(ctx, 2008, x, y, w, "Show FOV Circle", aim.showFovCircle);
    DrawCheckbox(ctx, 2009, x, y, w, "Require Line-of-Sight", aim.requireVisibility);
    DrawCheckbox(ctx, 2010, x, y, w, "Track Reaction Time", aim.trackReactionTime);

    if (m_aimTrainer) {
        const AimTrainerStats& st = m_aimTrainer->GetStats();
        char buf[128]{};
        snprintf(buf, sizeof(buf), "%.1f%% (%d / %d)  |  Headshots: %d  |  Kills: %d",
            m_aimTrainer->GetAccuracyPercent(), st.shotsHit, st.shotsFired, st.headshots, st.totalKills);
        DrawInfoRow(ctx, x, y, w, "Accuracy Stats", buf);

        snprintf(buf, sizeof(buf), "Last: %.0f ms  |  Average: %.0f ms (%d samples)",
            st.lastReactionMs, st.avgReactionMs, st.reactionSamples);
        DrawInfoRow(ctx, x, y, w, "Reaction Time", buf);
    }
}

void UiMenuModule::RenderTabBullet(const ModuleContext& ctx, float x, float& y, float w) {
    BulletSimConfig& b = ctx.config->Get().bullet;
    DrawCheckbox(ctx, 3001, x, y, w, "Enable Projectile Physics", b.enabled);
    DrawSliderFloat(ctx, 3002, x, y, w, "Bullet Speed", b.bulletSpeed, 40.0f, 1200.0f, "%.0f m/s");
    DrawSliderFloat(ctx, 3003, x, y, w, "Gravity Drop", b.gravity, 0.0f, 30.0f, "%.2f m/s2");
    DrawSliderFloat(ctx, 3004, x, y, w, "Air Drag Coefficient", b.drag, 0.0f, 0.5f, "%.3f");
    DrawSliderFloat(ctx, 3005, x, y, w, "Bullet Spread Cone", b.spreadDegrees, 0.0f, 5.0f, "%.2f deg");
    DrawSliderFloat(ctx, 3006, x, y, w, "Base Damage", b.baseDamage, 5.0f, 150.0f, "%.0f HP");
    DrawSliderFloat(ctx, 3007, x, y, w, "Headshot Multiplier", b.headshotMultiplier, 1.0f, 4.0f, "%.2fx");
    DrawCheckbox(ctx, 3008, x, y, w, "Visualize Bullet Tracers", b.showTracers);
    DrawSliderFloat(ctx, 3009, x, y, w, "Tracer Lifetime", b.tracerLifetime, 0.2f, 3.0f, "%.2f s");
    DrawCheckbox(ctx, 3010, x, y, w, "Show Impact Markers", b.showImpactMarkers);
}

void UiMenuModule::RenderTabVisual(const ModuleContext& ctx, float x, float& y, float w) {
    VisualConfig& vis = ctx.config->Get().visual;
    DrawSliderFloat(ctx, 4001, x, y, w, "UI Scale", vis.uiScale, 0.8f, 1.3f, "%.2fx");
    DrawSliderFloat(ctx, 4002, x, y, w, "Menu Opacity", vis.menuAlpha, 0.5f, 1.0f, "%.2f");
    DrawCheckbox(ctx, 4003, x, y, w, "Show Top-Left Stats HUD", vis.showHudStats);
    DrawCheckbox(ctx, 4004, x, y, w, "Show Overlay Crosshair", vis.showCrosshair);
    DrawSliderFloat(ctx, 4005, x, y, w, "Crosshair Size", vis.crosshairSize, 4.0f, 24.0f, "%.0f px");
    DrawColorSelector(ctx, 4006, x, y, w, "UI Accent Color", vis.colorAccent);
    DrawColorSelector(ctx, 4007, x, y, w, "FOV Circle Color", vis.colorFovCircle);
    DrawColorSelector(ctx, 4008, x, y, w, "Bullet Tracer Color", vis.colorTracer);
}

void UiMenuModule::RenderTabPerformance(const ModuleContext& ctx, float x, float& y, float w) {
    PerformanceConfig& perf = ctx.config->Get().perf;
    const char* fpsCaps[4] = { "Unlimited", "60 FPS", "144 FPS", "240 FPS" };

    DrawCheckbox(ctx, 5001, x, y, w, "Enable V-Sync (Host SwapChain)", perf.vsyncEnabled);
    DrawDropdown(ctx, 5002, x, y, w, "Frame Rate Cap", perf.maxFpsIndex, fpsCaps, 4);
    DrawCheckbox(ctx, 5003, x, y, w, "Reduce Background CPU Usage", perf.reduceBackgroundCpu);
    DrawSliderInt(ctx, 5004, x, y, w, "Max Active Projectiles", perf.maxActiveProjectiles, 16, 256);
    DrawCheckbox(ctx, 5005, x, y, w, "Show Module Timings Below", perf.showPerfGraph);

    if (perf.showPerfGraph && m_featureMgr) {
        char buf[128]{};
        snprintf(buf, sizeof(buf), "%.1f FPS  |  Frame: %.2f ms  |  Draw Calls: %d", m_fps, m_frameTimeMs, m_drawCalls);
        DrawInfoRow(ctx, x, y, w, "Renderer Metrics", buf);

        for (const ModuleTimingEntry& entry : m_featureMgr->GetTimings()) {
            snprintf(buf, sizeof(buf), "%.3f ms", entry.lastMs);
            DrawInfoRow(ctx, x, y, w, entry.name.c_str(), buf);
        }
    }
}

void UiMenuModule::RenderTabGeneral(const ModuleContext& ctx, float x, float& y, float w) {
    GeneralConfig& gen = ctx.config->Get().general;
    const char* keyModes[2] = { "Insert Key", "F1 Key" };
    const char* logLevels[3] = { "Debug (Verbose)", "Info (Standard)", "Warning / Error Only" };

    DrawCheckbox(ctx, 6001, x, y, w, "Auto-Save Config on DLL Unload", gen.autoSaveOnUnload);
    DrawDropdown(ctx, 6002, x, y, w, "Menu Toggle Key", gen.menuToggleKey, keyModes, 2);
    DrawDropdown(ctx, 6003, x, y, w, "Log Verbosity", gen.logVerbosity, logLevels, 3);
    DrawCheckbox(ctx, 6004, x, y, w, "Reset Stats on DLL Reload", gen.resetStatsOnReload);

    if (m_logger) {
        m_logger->SetMinLevel(static_cast<LogLevel>(std::clamp(gen.logVerbosity, 0, 2)));
    }

    DrawInfoRow(ctx, x, y, w, "Config File", ctx.config->GetConfigPath().c_str());
    DrawInfoRow(ctx, x, y, w, "DLL Lifecycle", "Press F6 in Host to Unload / Reload live");
    DrawInfoRow(ctx, x, y, w, "Automated Test", "Press F7 in Host for 10x Reload Stress Test");
}

bool UiMenuModule::DrawButton(
    const ModuleContext& ctx, int /*id*/, float x, float y, float w, float h, const char* label, bool highlighted) {
    const float scale = ctx.config->Get().visual.uiScale;
    const SimColor accent = ctx.config->Get().visual.colorAccent;
    const bool hovered = PointInRect(ctx.input->mouseX, ctx.input->mouseY, x, y, w, h);
    const bool clicked = hovered && (ctx.input->leftMousePressed != 0) && !m_clickConsumedByPopup;

    SimColor bg = highlighted
        ? SimColor{ accent.r * 0.65f, accent.g * 0.65f, accent.b * 0.65f, 0.95f }
        : (hovered ? SimColor{ 0.18f, 0.22f, 0.30f, 0.95f } : SimColor{ 0.12f, 0.15f, 0.21f, 0.90f });
    SimColor border = highlighted ? accent : (hovered ? accent : SimColor{ 0.25f, 0.30f, 0.38f, 0.9f });

    ctx.renderer->DrawFilledRect(x, y, w, h, bg);
    ctx.renderer->DrawRectOutline(x, y, w, h, 1.0f, border);

    const SimVec2 ts = ctx.renderer->MeasureText(label, 0.84f * scale);
    ctx.renderer->DrawTextRaw(
        x + (w - ts.x) * 0.5f,
        y + (h - ts.y) * 0.5f,
        SimColor{ 0.95f, 0.97f, 1.0f, 1.0f },
        0.84f * scale,
        label);

    return clicked;
}

void UiMenuModule::DrawCheckbox(
    const ModuleContext& ctx, int /*id*/, float x, float& y, float w, const char* label, bool& value) {
    const float scale = ctx.config->Get().visual.uiScale;
    const SimColor accent = ctx.config->Get().visual.colorAccent;
    const float rowH = 24.0f * scale;
    const float boxSz = 16.0f * scale;
    const float boxY = y + (rowH - boxSz) * 0.5f;

    const bool hovered = PointInRect(ctx.input->mouseX, ctx.input->mouseY, x, y, w, rowH);
    if (hovered && ctx.input->leftMousePressed && m_openDropdownId < 0 && m_openColorId < 0) {
        value = !value;
    }

    ctx.renderer->DrawFilledRect(x, boxY, boxSz, boxSz, SimColor{ 0.12f, 0.15f, 0.22f, 1.0f });
    ctx.renderer->DrawRectOutline(x, boxY, boxSz, boxSz, 1.0f, hovered ? accent : SimColor{ 0.34f, 0.40f, 0.50f, 1.0f });
    if (value) {
        ctx.renderer->DrawFilledRect(x + 3.0f * scale, boxY + 3.0f * scale, boxSz - 6.0f * scale, boxSz - 6.0f * scale, accent);
    }

    ctx.renderer->DrawTextRaw(
        x + boxSz + 10.0f * scale,
        y + 4.0f * scale,
        SimColor{ 0.92f, 0.94f, 0.98f, 1.0f },
        0.84f * scale,
        label);

    y += rowH + 2.0f * scale;
}

void UiMenuModule::DrawSliderFloat(
    const ModuleContext& ctx, int id, float x, float& y, float w, const char* label,
    float& value, float minVal, float maxVal, const char* fmt) {
    const float scale = ctx.config->Get().visual.uiScale;
    const SimColor accent = ctx.config->Get().visual.colorAccent;
    const float rowH = 28.0f * scale;
    const float labelW = w * 0.46f;
    const float trackX = x + labelW;
    const float trackW = w - labelW - 74.0f * scale;
    const float trackH = 6.0f * scale;
    const float trackY = y + (rowH - trackH) * 0.5f;

    const bool hitTrack = PointInRect(ctx.input->mouseX, ctx.input->mouseY, trackX - 4.0f, y, trackW + 8.0f, rowH);
    if (hitTrack && ctx.input->leftMousePressed && m_openDropdownId < 0 && m_openColorId < 0) {
        m_activeSliderId = id;
    }
    if (m_activeSliderId == id && ctx.input->leftMouseDown) {
        const float t = std::clamp((ctx.input->mouseX - trackX) / std::max(1.0f, trackW), 0.0f, 1.0f);
        value = minVal + t * (maxVal - minVal);
    }

    ctx.renderer->DrawTextRaw(x, y + 6.0f * scale, SimColor{ 0.88f, 0.91f, 0.96f, 1.0f }, 0.82f * scale, label);

    ctx.renderer->DrawFilledRect(trackX, trackY, trackW, trackH, SimColor{ 0.16f, 0.20f, 0.27f, 1.0f });
    const float frac = std::clamp((value - minVal) / std::max(1e-5f, maxVal - minVal), 0.0f, 1.0f);
    ctx.renderer->DrawFilledRect(trackX, trackY, trackW * frac, trackH, accent);
    const float knobX = trackX + trackW * frac - 4.0f * scale;
    ctx.renderer->DrawFilledRect(knobX, trackY - 3.0f * scale, 8.0f * scale, trackH + 6.0f * scale, SimColor{ 0.96f, 0.98f, 1.0f, 1.0f });

    char valBuf[48]{};
    snprintf(valBuf, sizeof(valBuf), fmt, value);
    ctx.renderer->DrawTextRaw(trackX + trackW + 10.0f * scale, y + 6.0f * scale, SimColor{ 0.78f, 0.86f, 0.96f, 1.0f }, 0.80f * scale, valBuf);

    y += rowH + 2.0f * scale;
}

void UiMenuModule::DrawSliderInt(
    const ModuleContext& ctx, int id, float x, float& y, float w, const char* label,
    int& value, int minVal, int maxVal) {
    float fVal = static_cast<float>(value);
    DrawSliderFloat(ctx, id, x, y, w, label, fVal, static_cast<float>(minVal), static_cast<float>(maxVal), "%.0f");
    value = static_cast<int>(fVal + 0.5f);
}

void UiMenuModule::DrawDropdown(
    const ModuleContext& ctx, int id, float x, float& y, float w, const char* label,
    int& value, const char* const* items, int count) {
    const float scale = ctx.config->Get().visual.uiScale;
    const SimColor accent = ctx.config->Get().visual.colorAccent;
    const float rowH = 26.0f * scale;
    const float boxX = x + w * 0.46f;
    const float boxW = w * 0.54f;

    ctx.renderer->DrawTextRaw(x, y + 5.0f * scale, SimColor{ 0.88f, 0.91f, 0.96f, 1.0f }, 0.82f * scale, label);

    const bool hovered = PointInRect(ctx.input->mouseX, ctx.input->mouseY, boxX, y, boxW, rowH);
    if (hovered && ctx.input->leftMousePressed && m_openColorId < 0) {
        m_openDropdownId = (m_openDropdownId == id) ? -1 : id;
        m_openColorId = -1;
    }

    ctx.renderer->DrawFilledRect(boxX, y, boxW, rowH, SimColor{ 0.12f, 0.15f, 0.22f, 1.0f });
    ctx.renderer->DrawRectOutline(boxX, y, boxW, rowH, 1.0f, (hovered || m_openDropdownId == id) ? accent : SimColor{ 0.28f, 0.34f, 0.44f, 1.0f });

    const int safeIdx = std::clamp(value, 0, std::max(0, count - 1));
    const char* currentText = (count > 0 && items) ? items[safeIdx] : "";
    ctx.renderer->DrawTextRaw(boxX + 8.0f * scale, y + 5.0f * scale, SimColor{ 0.94f, 0.96f, 1.0f, 1.0f }, 0.80f * scale, currentText);
    ctx.renderer->DrawTextRaw(boxX + boxW - 18.0f * scale, y + 5.0f * scale, accent, 0.80f * scale, "v");

    if (m_openDropdownId == id && count > 0) {
        m_pendingDropdown.id = id;
        m_pendingDropdown.x = boxX;
        m_pendingDropdown.y = y + rowH;
        m_pendingDropdown.w = boxW;
        m_pendingDropdown.h = rowH;
        m_pendingDropdown.target = &value;
        m_pendingDropdown.items = items;
        m_pendingDropdown.count = count;
    }

    y += rowH + 4.0f * scale;
}

void UiMenuModule::DrawColorSelector(
    const ModuleContext& ctx, int id, float x, float& y, float w, const char* label, SimColor& color) {
    const float scale = ctx.config->Get().visual.uiScale;
    const SimColor accent = ctx.config->Get().visual.colorAccent;
    const float rowH = 24.0f * scale;
    const float swatchW = 54.0f * scale;
    const float swatchH = 18.0f * scale;
    const float swatchX = x + w - swatchW;
    const float swatchY = y + (rowH - swatchH) * 0.5f;

    ctx.renderer->DrawTextRaw(x, y + 4.0f * scale, SimColor{ 0.88f, 0.91f, 0.96f, 1.0f }, 0.82f * scale, label);

    const bool hovered = PointInRect(ctx.input->mouseX, ctx.input->mouseY, swatchX, swatchY, swatchW, swatchH);
    if (hovered && ctx.input->leftMousePressed) {
        m_openColorId = (m_openColorId == id) ? -1 : id;
        m_openDropdownId = -1;
    }

    ctx.renderer->DrawFilledRect(swatchX, swatchY, swatchW, swatchH, color);
    ctx.renderer->DrawRectOutline(swatchX, swatchY, swatchW, swatchH, 1.2f, (hovered || m_openColorId == id) ? accent : SimColor{ 0.85f, 0.88f, 0.95f, 0.9f });

    if (m_openColorId == id) {
        m_pendingColor.id = id;
        m_pendingColor.x = m_winX + kBaseWidth * scale + 10.0f * scale;
        if (m_pendingColor.x + 210.0f * scale > static_cast<float>(ctx.renderer->GetWidth())) {
            m_pendingColor.x = std::max(8.0f, swatchX - 220.0f * scale);
        }
        m_pendingColor.y = std::min(swatchY, static_cast<float>(ctx.renderer->GetHeight()) - 210.0f * scale);
        m_pendingColor.target = &color;
        m_pendingColor.title = label;
    }

    y += rowH + 3.0f * scale;
}

void UiMenuModule::DrawInfoRow(const ModuleContext& ctx, float x, float& y, float w, const char* label, const char* value) {
    const float scale = ctx.config->Get().visual.uiScale;
    const float rowH = 22.0f * scale;
    ctx.renderer->DrawFilledRect(x, y, w, rowH, SimColor{ 0.10f, 0.13f, 0.18f, 0.72f });
    ctx.renderer->DrawTextRaw(x + 8.0f * scale, y + 4.0f * scale, SimColor{ 0.68f, 0.76f, 0.86f, 1.0f }, 0.78f * scale, label);
    ctx.renderer->DrawTextRaw(x + 130.0f * scale, y + 4.0f * scale, SimColor{ 0.92f, 0.96f, 1.0f, 1.0f }, 0.78f * scale, value);
    y += rowH + 3.0f * scale;
}

void UiMenuModule::RenderOpenDropdown(const ModuleContext& ctx) {
    if (m_pendingDropdown.id < 0 || !m_pendingDropdown.target || !m_pendingDropdown.items) {
        return;
    }

    const float scale = ctx.config->Get().visual.uiScale;
    const SimColor accent = ctx.config->Get().visual.colorAccent;
    const float x = m_pendingDropdown.x;
    const float y = m_pendingDropdown.y;
    const float w = m_pendingDropdown.w;
    const float itemH = m_pendingDropdown.h;
    const float totalH = itemH * static_cast<float>(m_pendingDropdown.count);

    ctx.renderer->DrawFilledRect(x, y, w, totalH, SimColor{ 0.09f, 0.12f, 0.17f, 0.98f });
    ctx.renderer->DrawRectOutline(x, y, w, totalH, 1.0f, accent);

    for (int i = 0; i < m_pendingDropdown.count; ++i) {
        const float iy = y + static_cast<float>(i) * itemH;
        const bool hovered = PointInRect(ctx.input->mouseX, ctx.input->mouseY, x, iy, w, itemH);
        if (hovered) {
            ctx.renderer->DrawFilledRect(x + 1.0f, iy + 1.0f, w - 2.0f, itemH - 2.0f, SimColor{ accent.r * 0.45f, accent.g * 0.45f, accent.b * 0.45f, 0.9f });
            if (ctx.input->leftMousePressed) {
                *m_pendingDropdown.target = i;
                m_openDropdownId = -1;
                m_clickConsumedByPopup = true;
            }
        }
        ctx.renderer->DrawTextRaw(x + 8.0f * scale, iy + 5.0f * scale, SimColor{ 0.95f, 0.97f, 1.0f, 1.0f }, 0.80f * scale, m_pendingDropdown.items[i]);
    }
}

void UiMenuModule::RenderOpenColorPicker(const ModuleContext& ctx) {
    if (m_pendingColor.id < 0 || !m_pendingColor.target) {
        return;
    }

    const float scale = ctx.config->Get().visual.uiScale;
    const SimColor accent = ctx.config->Get().visual.colorAccent;
    const float px = m_pendingColor.x;
    const float py = m_pendingColor.y;
    const float pw = 216.0f * scale;
    const float ph = 200.0f * scale;

    ctx.renderer->DrawFilledRect(px, py, pw, ph, SimColor{ 0.08f, 0.10f, 0.14f, 0.98f });
    ctx.renderer->DrawRectOutline(px, py, pw, ph, 1.2f, accent);
    ctx.renderer->DrawTextRaw(px + 10.0f * scale, py + 8.0f * scale, accent, 0.82f * scale, m_pendingColor.title.c_str());

    // Preset swatches
    const float swSz = 20.0f * scale;
    for (int i = 0; i < 8; ++i) {
        const float sx = px + 10.0f * scale + static_cast<float>(i) * (swSz + 4.0f * scale);
        const float sy = py + 32.0f * scale;
        ctx.renderer->DrawFilledRect(sx, sy, swSz, swSz, kColorPalette[i]);
        const bool hov = PointInRect(ctx.input->mouseX, ctx.input->mouseY, sx, sy, swSz, swSz);
        ctx.renderer->DrawRectOutline(sx, sy, swSz, swSz, 1.0f, hov ? SimColor{ 1, 1, 1, 1 } : SimColor{ 0.3f, 0.35f, 0.4f, 1 });
        if (hov && ctx.input->leftMousePressed) {
            *m_pendingColor.target = kColorPalette[i];
        }
    }

    // R/G/B/A mini sliders
    auto drawChannel = [&](int cid, const char* chName, float& chVal, float ry) {
        const float tx = px + 36.0f * scale;
        const float tw = pw - 84.0f * scale;
        const float th = 6.0f * scale;
        const float ty = ry + 7.0f * scale;
        ctx.renderer->DrawTextRaw(px + 10.0f * scale, ry + 2.0f * scale, SimColor{ 0.9f, 0.92f, 0.96f, 1.0f }, 0.78f * scale, chName);
        ctx.renderer->DrawFilledRect(tx, ty, tw, th, SimColor{ 0.18f, 0.22f, 0.28f, 1.0f });
        ctx.renderer->DrawFilledRect(tx, ty, tw * std::clamp(chVal, 0.0f, 1.0f), th, accent);

        if (PointInRect(ctx.input->mouseX, ctx.input->mouseY, tx - 4.0f, ry, tw + 8.0f, 20.0f * scale) && ctx.input->leftMousePressed) {
            m_activeSliderId = cid;
        }
        if (m_activeSliderId == cid && ctx.input->leftMouseDown) {
            chVal = std::clamp((ctx.input->mouseX - tx) / std::max(1.0f, tw), 0.0f, 1.0f);
        }
        char vbuf[16]{};
        snprintf(vbuf, sizeof(vbuf), "%d", static_cast<int>(chVal * 255.0f + 0.5f));
        ctx.renderer->DrawTextRaw(tx + tw + 8.0f * scale, ry + 2.0f * scale, SimColor{ 0.8f, 0.85f, 0.92f, 1.0f }, 0.76f * scale, vbuf);
    };

    drawChannel(8001, "R", m_pendingColor.target->r, py + 64.0f * scale);
    drawChannel(8002, "G", m_pendingColor.target->g, py + 90.0f * scale);
    drawChannel(8003, "B", m_pendingColor.target->b, py + 116.0f * scale);
    drawChannel(8004, "A", m_pendingColor.target->a, py + 142.0f * scale);

    if (DrawButton(ctx, 8010, px + pw - 74.0f * scale, py + ph - 32.0f * scale, 64.0f * scale, 24.0f * scale, "Close", false)) {
        m_openColorId = -1;
    }
}
