#include "FeatureManager.h"
#include "Logger.h"

#include <Windows.h>

FeatureManager::~FeatureManager() {
    ShutdownAll();
}

void FeatureManager::RegisterModule(IFeatureModule* mod) {
    if (!mod) return;
    m_modules.push_back(mod);
    m_timings.push_back(ModuleTimingEntry{ mod->GetName(), 0.0f });
}

bool FeatureManager::InitializeAll(Logger* logger) {
    m_logger = logger;
    for (IFeatureModule* mod : m_modules) {
        if (!mod->Initialize(logger)) {
            if (m_logger) {
                m_logger->Log(LogLevel::Error, "Feature module '%s' failed to initialize.", mod->GetName());
            }
            return false;
        }
        if (m_logger) {
            m_logger->Log(LogLevel::Info, "Feature module '%s' initialized.", mod->GetName());
        }
    }
    return true;
}

void FeatureManager::ShutdownAll() {
    for (auto it = m_modules.rbegin(); it != m_modules.rend(); ++it) {
        if (*it) {
            (*it)->Shutdown();
        }
    }
    m_modules.clear();
    m_timings.clear();
}

void FeatureManager::RunAll(const ModuleContext& ctx) {
    LARGE_INTEGER freq{};
    QueryPerformanceFrequency(&freq);

    for (size_t i = 0; i < m_modules.size(); ++i) {
        LARGE_INTEGER t0{}, t1{};
        QueryPerformanceCounter(&t0);
        m_modules[i]->OnTickAndRender(ctx);
        QueryPerformanceCounter(&t1);

        if (freq.QuadPart > 0) {
            m_timings[i].lastMs = static_cast<float>(t1.QuadPart - t0.QuadPart) * 1000.0f / static_cast<float>(freq.QuadPart);
        }
    }
}
