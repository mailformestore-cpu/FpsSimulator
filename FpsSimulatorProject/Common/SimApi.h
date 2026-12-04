#pragma once

#include "SimTypes.h"

#ifdef FPSSIMCORE_EXPORTS
#define FPSSIM_API __declspec(dllexport)
#else
#define FPSSIM_API __declspec(dllimport)
#endif

struct ID3D11Device;
struct ID3D11DeviceContext;
struct ID3D11RenderTargetView;

struct SimHostContext {
    uint32_t apiVersion;
    void* hwnd;
    ID3D11Device* d3dDevice;
    ID3D11DeviceContext* d3dContext;
    int32_t viewportWidth;
    int32_t viewportHeight;
    char configPath[SIM_MAX_PATH_LEN];
    char logPath[SIM_MAX_PATH_LEN];
};

using SimHandle = void*;

extern "C" {

FPSSIM_API SimStatusCode __cdecl SimCreateInstance(const SimHostContext* context, SimHandle* outHandle);
FPSSIM_API void __cdecl SimDestroyInstance(SimHandle handle);

FPSSIM_API SimStatusCode __cdecl SimTickAndRender(
    SimHandle handle,
    const SimWorldState* world,
    const SimInputState* input,
    ID3D11RenderTargetView* backBufferRtv,
    SimFrameOutput* outFrame);

FPSSIM_API SimStatusCode __cdecl SimOnResize(SimHandle handle, int32_t width, int32_t height);
FPSSIM_API SimStatusCode __cdecl SimHandleWindowMessage(
    SimHandle handle,
    uint32_t msg,
    uint64_t wParam,
    int64_t lParam,
    uint8_t* outConsumed);

FPSSIM_API SimStatusCode __cdecl SimSaveConfig(SimHandle handle, const char* pathOverride);
FPSSIM_API SimStatusCode __cdecl SimLoadConfig(SimHandle handle, const char* pathOverride);
FPSSIM_API SimStatusCode __cdecl SimResetConfig(SimHandle handle);

FPSSIM_API SimStatusCode __cdecl SimGetStats(SimHandle handle, SimStatsSnapshot* outStats);
FPSSIM_API const char* __cdecl SimGetLastError(SimHandle handle);

} // extern "C"
