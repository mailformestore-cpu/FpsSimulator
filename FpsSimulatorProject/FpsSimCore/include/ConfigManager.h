#pragma once

#include "SimTypes.h"
#include <string>

struct EspConfig {
    bool enabled = true;
    bool showBoxes = true;
    int boxStyle = 1; // 0 = Full Box, 1 = Corner Box
    bool showNames = true;
    bool showHealthBar = true;
    bool showDistance = true;
    bool showSkeleton = true;
    bool showVisibilityTag = true;
    float lineThickness = 1.8f;
    float maxDistance = 150.0f;
    SimColor colorVisible{ 0.18f, 0.90f, 0.45f, 1.0f };
    SimColor colorOccluded{ 0.95f, 0.30f, 0.28f, 1.0f };
    SimColor colorSkeleton{ 0.95f, 0.85f, 0.25f, 0.92f };
    SimColor colorText{ 0.96f, 0.97f, 0.99f, 1.0f };
};

struct AimConfig {
    bool enabled = true;
    int activationMode = 0; // 0 = Hold RMB, 1 = Always On, 2 = Auto Practice
    int targetBone = 0;     // 0 = Head, 1 = Body (Chest), 2 = Dynamic
    int difficulty = 1;     // 0 = Easy, 1 = Medium, 2 = Hard, 3 = Custom
    float fovDegrees = 16.0f;
    float sensitivity = 1.0f;
    float smoothness = 7.5f;
    bool showFovCircle = true;
    bool trackReactionTime = true;
    bool requireVisibility = true;
};

struct BulletSimConfig {
    bool enabled = true;
    float bulletSpeed = 320.0f;
    float gravity = 9.81f;
    float drag = 0.04f;
    float spreadDegrees = 0.35f;
    float baseDamage = 34.0f;
    float headshotMultiplier = 2.5f;
    bool showTracers = true;
    float tracerLifetime = 1.1f;
    bool showImpactMarkers = true;
};

struct VisualConfig {
    float uiScale = 1.0f;
    float menuAlpha = 0.93f;
    bool showHudStats = true;
    bool showCrosshair = true;
    float crosshairSize = 10.0f;
    SimColor colorAccent{ 0.20f, 0.62f, 0.98f, 1.0f };
    SimColor colorFovCircle{ 0.25f, 0.78f, 1.0f, 0.55f };
    SimColor colorTracer{ 1.0f, 0.78f, 0.22f, 0.95f };
};

struct PerformanceConfig {
    bool vsyncEnabled = true;
    int maxFpsIndex = 2; // 0 = Unlimited, 1 = 60, 2 = 144, 3 = 240
    bool reduceBackgroundCpu = true;
    int maxActiveProjectiles = 96;
    bool showPerfGraph = true;
};

struct GeneralConfig {
    bool autoSaveOnUnload = true;
    int menuToggleKey = 0; // 0 = Insert, 1 = F1
    int logVerbosity = 1;  // 0 = Debug, 1 = Info, 2 = Warning+
    bool resetStatsOnReload = false;
};

struct SimConfig {
    EspConfig esp;
    AimConfig aim;
    BulletSimConfig bullet;
    VisualConfig visual;
    PerformanceConfig perf;
    GeneralConfig general;
};

class Logger;

class ConfigManager {
public:
    ConfigManager() = default;

    void Initialize(const std::string& configPath, Logger* logger);
    void ResetDefaults();
    void ClampValues();

    bool LoadFromFile(const std::string& pathOverride = "");
    bool SaveToFile(const std::string& pathOverride = "");

    SimConfig& Get() { return m_config; }
    const SimConfig& Get() const { return m_config; }
    const std::string& GetConfigPath() const { return m_configPath; }

private:
    void ApplyKeyValue(const std::string& section, const std::string& key, const std::string& value);
    static std::string Trim(const std::string& s);
    static bool ParseBool(const std::string& s, bool fallback);
    static int ParseInt(const std::string& s, int fallback);
    static float ParseFloat(const std::string& s, float fallback);
    static SimColor ParseColor(const std::string& s, const SimColor& fallback);
    static std::string FormatColor(const SimColor& c);

    SimConfig m_config{};
    std::string m_configPath = "config/sim_config.ini";
    Logger* m_logger = nullptr;
};
