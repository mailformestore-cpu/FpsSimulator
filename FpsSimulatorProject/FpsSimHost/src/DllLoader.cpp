#include "DllLoader.h"

#include <cstdio>
#include <sstream>

DllLoader::~DllLoader() {
    Unload();
}

bool DllLoader::Load(const std::wstring& dllPath, const SimHostContext& hostCtx) {
    Unload();

    m_module = LoadLibraryW(dllPath.c_str());
    if (!m_module) {
        const DWORD err = GetLastError();
        char buf[128]{};
        snprintf(buf, sizeof(buf), "LoadLibraryW failed (Win32 error %lu)", static_cast<unsigned long>(err));
        m_statusMessage = buf;
        return false;
    }

    m_fnCreate = reinterpret_cast<FnCreateInstance>(GetProcAddress(m_module, "SimCreateInstance"));
    m_fnDestroy = reinterpret_cast<FnDestroyInstance>(GetProcAddress(m_module, "SimDestroyInstance"));
    m_fnTick = reinterpret_cast<FnTickAndRender>(GetProcAddress(m_module, "SimTickAndRender"));
    m_fnResize = reinterpret_cast<FnOnResize>(GetProcAddress(m_module, "SimOnResize"));
    m_fnWndMsg = reinterpret_cast<FnHandleWindowMessage>(GetProcAddress(m_module, "SimHandleWindowMessage"));
    m_fnSaveCfg = reinterpret_cast<FnSaveConfig>(GetProcAddress(m_module, "SimSaveConfig"));
    m_fnLoadCfg = reinterpret_cast<FnLoadConfig>(GetProcAddress(m_module, "SimLoadConfig"));
    m_fnResetCfg = reinterpret_cast<FnResetConfig>(GetProcAddress(m_module, "SimResetConfig"));
    m_fnGetStats = reinterpret_cast<FnGetStats>(GetProcAddress(m_module, "SimGetStats"));
    m_fnGetErr = reinterpret_cast<FnGetLastError>(GetProcAddress(m_module, "SimGetLastError"));

    if (!m_fnCreate || !m_fnDestroy || !m_fnTick || !m_fnResize || !m_fnWndMsg ||
        !m_fnSaveCfg || !m_fnLoadCfg || !m_fnResetCfg || !m_fnGetStats || !m_fnGetErr) {
        m_statusMessage = "Missing required DLL exports in FpsSimCore.dll";
        FreeLibrary(m_module);
        m_module = nullptr;
        return false;
    }

    const SimStatusCode st = m_fnCreate(&hostCtx, &m_handle);
    if (st != SIM_OK || !m_handle) {
        char buf[128]{};
        snprintf(buf, sizeof(buf), "SimCreateInstance failed (code %d)", static_cast<int>(st));
        m_statusMessage = buf;
        FreeLibrary(m_module);
        m_module = nullptr;
        m_handle = nullptr;
        return false;
    }

    ++m_loadCount;
    char okBuf[128]{};
    snprintf(okBuf, sizeof(okBuf), "Loaded (count=%d)", m_loadCount);
    m_statusMessage = okBuf;
    return true;
}

void DllLoader::Unload() {
    if (m_handle && m_fnDestroy) {
        m_fnDestroy(m_handle);
        m_handle = nullptr;
    }
    if (m_module) {
        FreeLibrary(m_module);
        m_module = nullptr;
        ++m_unloadCount;
        m_statusMessage = "Unloaded cleanly";
    }
    m_fnCreate = nullptr;
    m_fnDestroy = nullptr;
    m_fnTick = nullptr;
    m_fnResize = nullptr;
    m_fnWndMsg = nullptr;
    m_fnSaveCfg = nullptr;
    m_fnLoadCfg = nullptr;
    m_fnResetCfg = nullptr;
    m_fnGetStats = nullptr;
    m_fnGetErr = nullptr;
}

SimStatusCode DllLoader::TickAndRender(
    const SimWorldState& world,
    const SimInputState& input,
    ID3D11RenderTargetView* backBufferRtv,
    SimFrameOutput& outFrame) {
    if (!IsLoaded()) return SIM_ERR_NOT_INITIALIZED;
    return m_fnTick(m_handle, &world, &input, backBufferRtv, &outFrame);
}

SimStatusCode DllLoader::OnResize(int32_t width, int32_t height) {
    if (!IsLoaded()) return SIM_ERR_NOT_INITIALIZED;
    return m_fnResize(m_handle, width, height);
}

SimStatusCode DllLoader::HandleWindowMessage(uint32_t msg, uint64_t wParam, int64_t lParam, uint8_t& outConsumed) {
    outConsumed = 0;
    if (!IsLoaded()) return SIM_ERR_NOT_INITIALIZED;
    return m_fnWndMsg(m_handle, msg, wParam, lParam, &outConsumed);
}

SimStatusCode DllLoader::SaveConfig(const char* pathOverride) {
    if (!IsLoaded()) return SIM_ERR_NOT_INITIALIZED;
    return m_fnSaveCfg(m_handle, pathOverride);
}

SimStatusCode DllLoader::LoadConfig(const char* pathOverride) {
    if (!IsLoaded()) return SIM_ERR_NOT_INITIALIZED;
    return m_fnLoadCfg(m_handle, pathOverride);
}

SimStatusCode DllLoader::GetStats(SimStatsSnapshot& outStats) {
    if (!IsLoaded()) return SIM_ERR_NOT_INITIALIZED;
    return m_fnGetStats(m_handle, &outStats);
}

bool DllLoader::RunReloadStressTest(
    const std::wstring& dllPath,
    const SimHostContext& hostCtx,
    int cycles,
    std::string& outReport) {
    std::ostringstream report;
    const bool wasLoaded = IsLoaded();
    Unload();

    bool allPassed = true;
    for (int i = 1; i <= cycles; ++i) {
        if (!Load(dllPath, hostCtx)) {
            report << "Cycle " << i << ": FAILED Load (" << m_statusMessage << ")\n";
            allPassed = false;
            break;
        }

        SimStatsSnapshot stats{};
        if (GetStats(stats) != SIM_OK) {
            report << "Cycle " << i << ": FAILED SimGetStats\n";
            allPassed = false;
            Unload();
            break;
        }

        if (SaveConfig() != SIM_OK || LoadConfig() != SIM_OK) {
            report << "Cycle " << i << ": FAILED Config Save/Load persistence\n";
            allPassed = false;
            Unload();
            break;
        }

        Unload();
        if (GetModuleHandleW(L"FpsSimCore.dll") != nullptr) {
            report << "Cycle " << i << ": FAILED FreeLibrary (DLL still mapped in process!)\n";
            allPassed = false;
            break;
        }
    }

    if (allPassed) {
        report << "PASS: " << cycles << " DLL load/config/unload cycles completed with zero dangling module references.";
    }

    if (wasLoaded) {
        Load(dllPath, hostCtx);
    }

    outReport = report.str();
    return allPassed;
}
