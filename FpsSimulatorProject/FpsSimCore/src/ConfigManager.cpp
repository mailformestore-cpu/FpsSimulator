#include "ConfigManager.h"
#include "Logger.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace {
template <typename T>
T ClampVal(T v, T lo, T hi) {
    return (v < lo) ? lo : ((v > hi) ? hi : v);
}
}

void ConfigManager::Initialize(const std::string& configPath, Logger* logger) {
    m_logger = logger;
    if (!configPath.empty()) {
        m_configPath = configPath;
    }
    ResetDefaults();
    if (!LoadFromFile()) {
        if (m_logger) {
            m_logger->Log(LogLevel::Info, "Config not found at '%s'; creating default configuration.", m_configPath.c_str());
        }
        SaveToFile();
    }
}

void ConfigManager::ResetDefaults() {
    m_config = SimConfig{};
    ClampValues();
}

void ConfigManager::ClampValues() {
    auto clampColor = [](SimColor& c) {
        c.r = ClampVal(c.r, 0.0f, 1.0f);
        c.g = ClampVal(c.g, 0.0f, 1.0f);
        c.b = ClampVal(c.b, 0.0f, 1.0f);
        c.a = ClampVal(c.a, 0.05f, 1.0f);
    };

    m_config.esp.boxStyle = ClampVal(m_config.esp.boxStyle, 0, 1);
    m_config.esp.lineThickness = ClampVal(m_config.esp.lineThickness, 1.0f, 5.0f);
    m_config.esp.maxDistance = ClampVal(m_config.esp.maxDistance, 20.0f, 300.0f);
    clampColor(m_config.esp.colorVisible);
    clampColor(m_config.esp.colorOccluded);
    clampColor(m_config.esp.colorSkeleton);
    clampColor(m_config.esp.colorText);

    m_config.aim.activationMode = ClampVal(m_config.aim.activationMode, 0, 2);
    m_config.aim.targetBone = ClampVal(m_config.aim.targetBone, 0, 2);
    m_config.aim.difficulty = ClampVal(m_config.aim.difficulty, 0, 3);
    m_config.aim.fovDegrees = ClampVal(m_config.aim.fovDegrees, 2.0f, 45.0f);
    m_config.aim.sensitivity = ClampVal(m_config.aim.sensitivity, 0.2f, 5.0f);
    m_config.aim.smoothness = ClampVal(m_config.aim.smoothness, 1.0f, 30.0f);

    m_config.bullet.bulletSpeed = ClampVal(m_config.bullet.bulletSpeed, 40.0f, 1200.0f);
    m_config.bullet.gravity = ClampVal(m_config.bullet.gravity, 0.0f, 30.0f);
    m_config.bullet.drag = ClampVal(m_config.bullet.drag, 0.0f, 0.5f);
    m_config.bullet.spreadDegrees = ClampVal(m_config.bullet.spreadDegrees, 0.0f, 5.0f);
    m_config.bullet.baseDamage = ClampVal(m_config.bullet.baseDamage, 5.0f, 150.0f);
    m_config.bullet.headshotMultiplier = ClampVal(m_config.bullet.headshotMultiplier, 1.0f, 4.0f);
    m_config.bullet.tracerLifetime = ClampVal(m_config.bullet.tracerLifetime, 0.2f, 3.0f);

    m_config.visual.uiScale = ClampVal(m_config.visual.uiScale, 0.8f, 1.4f);
    m_config.visual.menuAlpha = ClampVal(m_config.visual.menuAlpha, 0.5f, 1.0f);
    m_config.visual.crosshairSize = ClampVal(m_config.visual.crosshairSize, 4.0f, 24.0f);
    clampColor(m_config.visual.colorAccent);
    clampColor(m_config.visual.colorFovCircle);
    clampColor(m_config.visual.colorTracer);

    m_config.perf.maxFpsIndex = ClampVal(m_config.perf.maxFpsIndex, 0, 3);
    m_config.perf.maxActiveProjectiles = ClampVal(m_config.perf.maxActiveProjectiles, 16, 256);

    m_config.general.menuToggleKey = ClampVal(m_config.general.menuToggleKey, 0, 1);
    m_config.general.logVerbosity = ClampVal(m_config.general.logVerbosity, 0, 2);
}

bool ConfigManager::LoadFromFile(const std::string& pathOverride) {
    const std::string targetPath = pathOverride.empty() ? m_configPath : pathOverride;
    std::ifstream in(targetPath);
    if (!in.is_open()) {
        return false;
    }

    std::string currentSection;
    std::string line;
    while (std::getline(in, line)) {
        std::string trimmed = Trim(line);
        if (trimmed.empty() || trimmed[0] == '#' || trimmed[0] == ';') {
            continue;
        }
        if (trimmed.front() == '[' && trimmed.back() == ']') {
            currentSection = Trim(trimmed.substr(1, trimmed.size() - 2));
            continue;
        }
        const size_t eq = trimmed.find('=');
        if (eq == std::string::npos) {
            continue;
        }
        const std::string key = Trim(trimmed.substr(0, eq));
        const std::string val = Trim(trimmed.substr(eq + 1));
        ApplyKeyValue(currentSection, key, val);
    }

    ClampValues();
    if (m_logger) {
        m_logger->Log(LogLevel::Info, "Loaded configuration from '%s'.", targetPath.c_str());
    }
    return true;
}

bool ConfigManager::SaveToFile(const std::string& pathOverride) {
    ClampValues();
    const std::string targetPath = pathOverride.empty() ? m_configPath : pathOverride;

    std::error_code ec;
    std::filesystem::path p(targetPath);
    if (p.has_parent_path()) {
        std::filesystem::create_directories(p.parent_path(), ec);
    }

    std::ofstream out(targetPath, std::ios::out | std::ios::trunc);
    if (!out.is_open()) {
        if (m_logger) {
            m_logger->Log(LogLevel::Error, "Failed to open config file '%s' for writing.", targetPath.c_str());
        }
        return false;
    }

    out << "# FpsSimulator Configuration File\n\n";

    out << "[ESP]\n";
    out << "enabled=" << (m_config.esp.enabled ? 1 : 0) << "\n";
    out << "showBoxes=" << (m_config.esp.showBoxes ? 1 : 0) << "\n";
    out << "boxStyle=" << m_config.esp.boxStyle << "\n";
    out << "showNames=" << (m_config.esp.showNames ? 1 : 0) << "\n";
    out << "showHealthBar=" << (m_config.esp.showHealthBar ? 1 : 0) << "\n";
    out << "showDistance=" << (m_config.esp.showDistance ? 1 : 0) << "\n";
    out << "showSkeleton=" << (m_config.esp.showSkeleton ? 1 : 0) << "\n";
    out << "showVisibilityTag=" << (m_config.esp.showVisibilityTag ? 1 : 0) << "\n";
    out << "lineThickness=" << m_config.esp.lineThickness << "\n";
    out << "maxDistance=" << m_config.esp.maxDistance << "\n";
    out << "colorVisible=" << FormatColor(m_config.esp.colorVisible) << "\n";
    out << "colorOccluded=" << FormatColor(m_config.esp.colorOccluded) << "\n";
    out << "colorSkeleton=" << FormatColor(m_config.esp.colorSkeleton) << "\n";
    out << "colorText=" << FormatColor(m_config.esp.colorText) << "\n\n";

    out << "[AimTraining]\n";
    out << "enabled=" << (m_config.aim.enabled ? 1 : 0) << "\n";
    out << "activationMode=" << m_config.aim.activationMode << "\n";
    out << "targetBone=" << m_config.aim.targetBone << "\n";
    out << "difficulty=" << m_config.aim.difficulty << "\n";
    out << "fovDegrees=" << m_config.aim.fovDegrees << "\n";
    out << "sensitivity=" << m_config.aim.sensitivity << "\n";
    out << "smoothness=" << m_config.aim.smoothness << "\n";
    out << "showFovCircle=" << (m_config.aim.showFovCircle ? 1 : 0) << "\n";
    out << "trackReactionTime=" << (m_config.aim.trackReactionTime ? 1 : 0) << "\n";
    out << "requireVisibility=" << (m_config.aim.requireVisibility ? 1 : 0) << "\n\n";

    out << "[BulletSimulation]\n";
    out << "enabled=" << (m_config.bullet.enabled ? 1 : 0) << "\n";
    out << "bulletSpeed=" << m_config.bullet.bulletSpeed << "\n";
    out << "gravity=" << m_config.bullet.gravity << "\n";
    out << "drag=" << m_config.bullet.drag << "\n";
    out << "spreadDegrees=" << m_config.bullet.spreadDegrees << "\n";
    out << "baseDamage=" << m_config.bullet.baseDamage << "\n";
    out << "headshotMultiplier=" << m_config.bullet.headshotMultiplier << "\n";
    out << "showTracers=" << (m_config.bullet.showTracers ? 1 : 0) << "\n";
    out << "tracerLifetime=" << m_config.bullet.tracerLifetime << "\n";
    out << "showImpactMarkers=" << (m_config.bullet.showImpactMarkers ? 1 : 0) << "\n\n";

    out << "[Visual]\n";
    out << "uiScale=" << m_config.visual.uiScale << "\n";
    out << "menuAlpha=" << m_config.visual.menuAlpha << "\n";
    out << "showHudStats=" << (m_config.visual.showHudStats ? 1 : 0) << "\n";
    out << "showCrosshair=" << (m_config.visual.showCrosshair ? 1 : 0) << "\n";
    out << "crosshairSize=" << m_config.visual.crosshairSize << "\n";
    out << "colorAccent=" << FormatColor(m_config.visual.colorAccent) << "\n";
    out << "colorFovCircle=" << FormatColor(m_config.visual.colorFovCircle) << "\n";
    out << "colorTracer=" << FormatColor(m_config.visual.colorTracer) << "\n\n";

    out << "[Performance]\n";
    out << "vsyncEnabled=" << (m_config.perf.vsyncEnabled ? 1 : 0) << "\n";
    out << "maxFpsIndex=" << m_config.perf.maxFpsIndex << "\n";
    out << "reduceBackgroundCpu=" << (m_config.perf.reduceBackgroundCpu ? 1 : 0) << "\n";
    out << "maxActiveProjectiles=" << m_config.perf.maxActiveProjectiles << "\n";
    out << "showPerfGraph=" << (m_config.perf.showPerfGraph ? 1 : 0) << "\n\n";

    out << "[General]\n";
    out << "autoSaveOnUnload=" << (m_config.general.autoSaveOnUnload ? 1 : 0) << "\n";
    out << "menuToggleKey=" << m_config.general.menuToggleKey << "\n";
    out << "logVerbosity=" << m_config.general.logVerbosity << "\n";
    out << "resetStatsOnReload=" << (m_config.general.resetStatsOnReload ? 1 : 0) << "\n";

    out.flush();
    if (m_logger) {
        m_logger->Log(LogLevel::Info, "Saved configuration to '%s'.", targetPath.c_str());
    }
    return true;
}

void ConfigManager::ApplyKeyValue(const std::string& section, const std::string& key, const std::string& value) {
    if (section == "ESP") {
        if (key == "enabled") m_config.esp.enabled = ParseBool(value, m_config.esp.enabled);
        else if (key == "showBoxes") m_config.esp.showBoxes = ParseBool(value, m_config.esp.showBoxes);
        else if (key == "boxStyle") m_config.esp.boxStyle = ParseInt(value, m_config.esp.boxStyle);
        else if (key == "showNames") m_config.esp.showNames = ParseBool(value, m_config.esp.showNames);
        else if (key == "showHealthBar") m_config.esp.showHealthBar = ParseBool(value, m_config.esp.showHealthBar);
        else if (key == "showDistance") m_config.esp.showDistance = ParseBool(value, m_config.esp.showDistance);
        else if (key == "showSkeleton") m_config.esp.showSkeleton = ParseBool(value, m_config.esp.showSkeleton);
        else if (key == "showVisibilityTag") m_config.esp.showVisibilityTag = ParseBool(value, m_config.esp.showVisibilityTag);
        else if (key == "lineThickness") m_config.esp.lineThickness = ParseFloat(value, m_config.esp.lineThickness);
        else if (key == "maxDistance") m_config.esp.maxDistance = ParseFloat(value, m_config.esp.maxDistance);
        else if (key == "colorVisible") m_config.esp.colorVisible = ParseColor(value, m_config.esp.colorVisible);
        else if (key == "colorOccluded") m_config.esp.colorOccluded = ParseColor(value, m_config.esp.colorOccluded);
        else if (key == "colorSkeleton") m_config.esp.colorSkeleton = ParseColor(value, m_config.esp.colorSkeleton);
        else if (key == "colorText") m_config.esp.colorText = ParseColor(value, m_config.esp.colorText);
    } else if (section == "AimTraining") {
        if (key == "enabled") m_config.aim.enabled = ParseBool(value, m_config.aim.enabled);
        else if (key == "activationMode") m_config.aim.activationMode = ParseInt(value, m_config.aim.activationMode);
        else if (key == "targetBone") m_config.aim.targetBone = ParseInt(value, m_config.aim.targetBone);
        else if (key == "difficulty") m_config.aim.difficulty = ParseInt(value, m_config.aim.difficulty);
        else if (key == "fovDegrees") m_config.aim.fovDegrees = ParseFloat(value, m_config.aim.fovDegrees);
        else if (key == "sensitivity") m_config.aim.sensitivity = ParseFloat(value, m_config.aim.sensitivity);
        else if (key == "smoothness") m_config.aim.smoothness = ParseFloat(value, m_config.aim.smoothness);
        else if (key == "showFovCircle") m_config.aim.showFovCircle = ParseBool(value, m_config.aim.showFovCircle);
        else if (key == "trackReactionTime") m_config.aim.trackReactionTime = ParseBool(value, m_config.aim.trackReactionTime);
        else if (key == "requireVisibility") m_config.aim.requireVisibility = ParseBool(value, m_config.aim.requireVisibility);
    } else if (section == "BulletSimulation") {
        if (key == "enabled") m_config.bullet.enabled = ParseBool(value, m_config.bullet.enabled);
        else if (key == "bulletSpeed") m_config.bullet.bulletSpeed = ParseFloat(value, m_config.bullet.bulletSpeed);
        else if (key == "gravity") m_config.bullet.gravity = ParseFloat(value, m_config.bullet.gravity);
        else if (key == "drag") m_config.bullet.drag = ParseFloat(value, m_config.bullet.drag);
        else if (key == "spreadDegrees") m_config.bullet.spreadDegrees = ParseFloat(value, m_config.bullet.spreadDegrees);
        else if (key == "baseDamage") m_config.bullet.baseDamage = ParseFloat(value, m_config.bullet.baseDamage);
        else if (key == "headshotMultiplier") m_config.bullet.headshotMultiplier = ParseFloat(value, m_config.bullet.headshotMultiplier);
        else if (key == "showTracers") m_config.bullet.showTracers = ParseBool(value, m_config.bullet.showTracers);
        else if (key == "tracerLifetime") m_config.bullet.tracerLifetime = ParseFloat(value, m_config.bullet.tracerLifetime);
        else if (key == "showImpactMarkers") m_config.bullet.showImpactMarkers = ParseBool(value, m_config.bullet.showImpactMarkers);
    } else if (section == "Visual") {
        if (key == "uiScale") m_config.visual.uiScale = ParseFloat(value, m_config.visual.uiScale);
        else if (key == "menuAlpha") m_config.visual.menuAlpha = ParseFloat(value, m_config.visual.menuAlpha);
        else if (key == "showHudStats") m_config.visual.showHudStats = ParseBool(value, m_config.visual.showHudStats);
        else if (key == "showCrosshair") m_config.visual.showCrosshair = ParseBool(value, m_config.visual.showCrosshair);
        else if (key == "crosshairSize") m_config.visual.crosshairSize = ParseFloat(value, m_config.visual.crosshairSize);
        else if (key == "colorAccent") m_config.visual.colorAccent = ParseColor(value, m_config.visual.colorAccent);
        else if (key == "colorFovCircle") m_config.visual.colorFovCircle = ParseColor(value, m_config.visual.colorFovCircle);
        else if (key == "colorTracer") m_config.visual.colorTracer = ParseColor(value, m_config.visual.colorTracer);
    } else if (section == "Performance") {
        if (key == "vsyncEnabled") m_config.perf.vsyncEnabled = ParseBool(value, m_config.perf.vsyncEnabled);
        else if (key == "maxFpsIndex") m_config.perf.maxFpsIndex = ParseInt(value, m_config.perf.maxFpsIndex);
        else if (key == "reduceBackgroundCpu") m_config.perf.reduceBackgroundCpu = ParseBool(value, m_config.perf.reduceBackgroundCpu);
        else if (key == "maxActiveProjectiles") m_config.perf.maxActiveProjectiles = ParseInt(value, m_config.perf.maxActiveProjectiles);
        else if (key == "showPerfGraph") m_config.perf.showPerfGraph = ParseBool(value, m_config.perf.showPerfGraph);
    } else if (section == "General") {
        if (key == "autoSaveOnUnload") m_config.general.autoSaveOnUnload = ParseBool(value, m_config.general.autoSaveOnUnload);
        else if (key == "menuToggleKey") m_config.general.menuToggleKey = ParseInt(value, m_config.general.menuToggleKey);
        else if (key == "logVerbosity") m_config.general.logVerbosity = ParseInt(value, m_config.general.logVerbosity);
        else if (key == "resetStatsOnReload") m_config.general.resetStatsOnReload = ParseBool(value, m_config.general.resetStatsOnReload);
    }
}

std::string ConfigManager::Trim(const std::string& s) {
    size_t start = 0;
    while (start < s.size() && std::isspace(static_cast<unsigned char>(s[start]))) {
        ++start;
    }
    size_t end = s.size();
    while (end > start && std::isspace(static_cast<unsigned char>(s[end - 1]))) {
        --end;
    }
    return s.substr(start, end - start);
}

bool ConfigManager::ParseBool(const std::string& s, bool fallback) {
    if (s == "1" || s == "true" || s == "TRUE" || s == "yes") return true;
    if (s == "0" || s == "false" || s == "FALSE" || s == "no") return false;
    return fallback;
}

int ConfigManager::ParseInt(const std::string& s, int fallback) {
    try {
        return std::stoi(s);
    } catch (...) {
        return fallback;
    }
}

float ConfigManager::ParseFloat(const std::string& s, float fallback) {
    try {
        return std::stof(s);
    } catch (...) {
        return fallback;
    }
}

SimColor ConfigManager::ParseColor(const std::string& s, const SimColor& fallback) {
    SimColor c = fallback;
    if (sscanf_s(s.c_str(), "%f,%f,%f,%f", &c.r, &c.g, &c.b, &c.a) == 4) {
        return c;
    }
    return fallback;
}

std::string ConfigManager::FormatColor(const SimColor& c) {
    char buf[96]{};
    snprintf(buf, sizeof(buf), "%.3f,%.3f,%.3f,%.3f", c.r, c.g, c.b, c.a);
    return std::string(buf);
}
