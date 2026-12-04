#pragma once

#include "SimApi.h"
#include <Windows.h>
#include <string>

class DllLoader {
public:
    DllLoader() = default;
    ~DllLoader();

    DllLoader(const DllLoader&) = delete;
    DllLoader& operator=(const DllLoader&) = delete;

    bool Load(const std::wstring& dllPath, const SimHostContext& hostCtx);
    void Unload();

    bool IsLoaded() const { return m_module != nullptr && m_handle != nullptr; }
    int GetLoadCount() const { return m_loadCount; }
    int GetUnloadCount() const { return m_unloadCount; }
    const std::string& GetStatusMessage() const { return m_statusMessage; }

    SimStatusCode TickAndRender(
        const SimWorldState& world,
        const SimInputState& input,
        ID3D11RenderTargetView* backBufferRtv,
        SimFrameOutput& outFrame);

    SimStatusCode OnResize(int32_t width, int32_t height);
    SimStatusCode HandleWindowMessage(uint32_t msg, uint64_t wParam, int64_t lParam, uint8_t& outConsumed);
    SimStatusCode SaveConfig(const char* pathOverride = nullptr);
    SimStatusCode LoadConfig(const char* pathOverride = nullptr);
    SimStatusCode GetStats(SimStatsSnapshot& outStats);

    bool RunReloadStressTest(
        const std::wstring& dllPath,
        const SimHostContext& hostCtx,
        int cycles,
        std::string& outReport);

private:
    using FnCreateInstance = SimStatusCode(__cdecl*)(const SimHostContext*, SimHandle*);
    using FnDestroyInstance = void(__cdecl*)(SimHandle);
    using FnTickAndRender = SimStatusCode(__cdecl*)(SimHandle, const SimWorldState*, const SimInputState*, ID3D11RenderTargetView*, SimFrameOutput*);
    using FnOnResize = SimStatusCode(__cdecl*)(SimHandle, int32_t, int32_t);
    using FnHandleWindowMessage = SimStatusCode(__cdecl*)(SimHandle, uint32_t, uint64_t, int64_t, uint8_t*);
    using FnSaveConfig = SimStatusCode(__cdecl*)(SimHandle, const char*);
    using FnLoadConfig = SimStatusCode(__cdecl*)(SimHandle, const char*);
    using FnResetConfig = SimStatusCode(__cdecl*)(SimHandle);
    using FnGetStats = SimStatusCode(__cdecl*)(SimHandle, SimStatsSnapshot*);
    using FnGetLastError = const char* (__cdecl*)(SimHandle);

    HMODULE m_module = nullptr;
    SimHandle m_handle = nullptr;

    FnCreateInstance m_fnCreate = nullptr;
    FnDestroyInstance m_fnDestroy = nullptr;
    FnTickAndRender m_fnTick = nullptr;
    FnOnResize m_fnResize = nullptr;
    FnHandleWindowMessage m_fnWndMsg = nullptr;
    FnSaveConfig m_fnSaveCfg = nullptr;
    FnLoadConfig m_fnLoadCfg = nullptr;
    FnResetConfig m_fnResetCfg = nullptr;
    FnGetStats m_fnGetStats = nullptr;
    FnGetLastError m_fnGetErr = nullptr;

    int m_loadCount = 0;
    int m_unloadCount = 0;
    std::string m_statusMessage = "Not loaded";
};
