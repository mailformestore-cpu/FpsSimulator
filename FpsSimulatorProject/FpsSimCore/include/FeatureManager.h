#pragma once

#include "SimTypes.h"
#include <string>
#include <vector>

class ConfigManager;
class Logger;
class RendererDX11;

struct ModuleContext {
    const SimWorldState* world = nullptr;
    const SimInputState* input = nullptr;
    ConfigManager* config = nullptr;
    RendererDX11* renderer = nullptr;
    Logger* logger = nullptr;
    SimFrameOutput* frameOut = nullptr;
    bool menuOpen = false;
};

class IFeatureModule {
public:
    virtual ~IFeatureModule() = default;
    virtual const char* GetName() const = 0;
    virtual bool Initialize(Logger* logger) = 0;
    virtual void Shutdown() = 0;
    virtual void OnTickAndRender(const ModuleContext& ctx) = 0;
};

struct ModuleTimingEntry {
    std::string name;
    float lastMs = 0.0f;
};

class FeatureManager {
public:
    FeatureManager() = default;
    ~FeatureManager();

    void RegisterModule(IFeatureModule* mod);
    bool InitializeAll(Logger* logger);
    void ShutdownAll();
    void RunAll(const ModuleContext& ctx);

    const std::vector<ModuleTimingEntry>& GetTimings() const { return m_timings; }

private:
    std::vector<IFeatureModule*> m_modules;
    std::vector<ModuleTimingEntry> m_timings;
    Logger* m_logger = nullptr;
};
