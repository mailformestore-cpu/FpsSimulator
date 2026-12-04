#pragma once

#include "FeatureManager.h"
#include <string>

class AimTrainerModule;
class BulletSimModule;
class FeatureManager;

class UiMenuModule : public IFeatureModule {
public:
    const char* GetName() const override { return "UiMenu"; }
    bool Initialize(Logger* logger) override;
    void Shutdown() override;
    void OnTickAndRender(const ModuleContext& ctx) override;

    void SetDependencies(
        AimTrainerModule* aimTrainer,
        BulletSimModule* bulletSim,
        FeatureManager* featureMgr);

    void UpdateFrameMetrics(float fps, float frameTimeMs, int drawCalls);
    bool IsMenuOpen() const { return m_menuOpen; }
    void SetMenuOpen(bool open) { m_menuOpen = open; }

private:
    enum class Tab : int {
        Esp = 0,
        AimTraining = 1,
        BulletSim = 2,
        Visual = 3,
        Performance = 4,
        General = 5
    };

    struct PendingDropdown {
        int id = -1;
        float x = 0.0f, y = 0.0f, w = 0.0f, h = 0.0f;
        int* target = nullptr;
        const char* const* items = nullptr;
        int count = 0;
    };

    struct PendingColorPicker {
        int id = -1;
        float x = 0.0f, y = 0.0f;
        SimColor* target = nullptr;
        std::string title;
    };

    void RenderHud(const ModuleContext& ctx);
    void RenderCrosshair(const ModuleContext& ctx);
    void RenderMenu(const ModuleContext& ctx);

    void RenderTabEsp(const ModuleContext& ctx, float x, float& y, float w);
    void RenderTabAim(const ModuleContext& ctx, float x, float& y, float w);
    void RenderTabBullet(const ModuleContext& ctx, float x, float& y, float w);
    void RenderTabVisual(const ModuleContext& ctx, float x, float& y, float w);
    void RenderTabPerformance(const ModuleContext& ctx, float x, float& y, float w);
    void RenderTabGeneral(const ModuleContext& ctx, float x, float& y, float w);

    bool DrawButton(const ModuleContext& ctx, int id, float x, float y, float w, float h, const char* label, bool highlighted = false);
    void DrawCheckbox(const ModuleContext& ctx, int id, float x, float& y, float w, const char* label, bool& value);
    void DrawSliderFloat(const ModuleContext& ctx, int id, float x, float& y, float w, const char* label, float& value, float minVal, float maxVal, const char* fmt);
    void DrawSliderInt(const ModuleContext& ctx, int id, float x, float& y, float w, const char* label, int& value, int minVal, int maxVal);
    void DrawDropdown(const ModuleContext& ctx, int id, float x, float& y, float w, const char* label, int& value, const char* const* items, int count);
    void DrawColorSelector(const ModuleContext& ctx, int id, float x, float& y, float w, const char* label, SimColor& color);
    void DrawInfoRow(const ModuleContext& ctx, float x, float& y, float w, const char* label, const char* value);

    void RenderOpenDropdown(const ModuleContext& ctx);
    void RenderOpenColorPicker(const ModuleContext& ctx);
    void SetStatusToast(const char* msg);
    bool PointInRect(float px, float py, float x, float y, float w, float h) const;

    Logger* m_logger = nullptr;
    AimTrainerModule* m_aimTrainer = nullptr;
    BulletSimModule* m_bulletSim = nullptr;
    FeatureManager* m_featureMgr = nullptr;

    bool m_menuOpen = true;
    Tab m_activeTab = Tab::Esp;
    float m_winX = 60.0f;
    float m_winY = 54.0f;
    bool m_draggingWindow = false;
    float m_dragOffsetX = 0.0f;
    float m_dragOffsetY = 0.0f;

    int m_activeSliderId = -1;
    int m_openDropdownId = -1;
    int m_openColorId = -1;
    bool m_prevLeftDown = false;
    bool m_clickConsumedByPopup = false;

    PendingDropdown m_pendingDropdown{};
    PendingColorPicker m_pendingColor{};

    float m_fps = 0.0f;
    float m_frameTimeMs = 0.0f;
    int m_drawCalls = 0;

    std::string m_toastMsg;
    float m_toastTimer = 0.0f;
};
