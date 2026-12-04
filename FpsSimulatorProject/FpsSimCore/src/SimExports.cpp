#include "SimApi.h"
#include "SimEngine.h"

#include <new>

extern "C" {

FPSSIM_API SimStatusCode __cdecl SimCreateInstance(const SimHostContext* context, SimHandle* outHandle) {
    if (!context || !outHandle) {
        return SIM_ERR_INVALID_ARG;
    }
    *outHandle = nullptr;

    SimEngine* engine = new (std::nothrow) SimEngine();
    if (!engine) {
        return SIM_ERR_INTERNAL;
    }

    const SimStatusCode status = engine->Initialize(*context);
    if (status != SIM_OK) {
        delete engine;
        return status;
    }

    *outHandle = static_cast<SimHandle>(engine);
    return SIM_OK;
}

FPSSIM_API void __cdecl SimDestroyInstance(SimHandle handle) {
    if (!handle) {
        return;
    }
    SimEngine* engine = static_cast<SimEngine*>(handle);
    engine->Shutdown();
    delete engine;
}

FPSSIM_API SimStatusCode __cdecl SimTickAndRender(
    SimHandle handle,
    const SimWorldState* world,
    const SimInputState* input,
    ID3D11RenderTargetView* backBufferRtv,
    SimFrameOutput* outFrame) {
    if (!handle || !world || !input || !backBufferRtv || !outFrame) {
        return SIM_ERR_INVALID_ARG;
    }
    return static_cast<SimEngine*>(handle)->TickAndRender(*world, *input, backBufferRtv, *outFrame);
}

FPSSIM_API SimStatusCode __cdecl SimOnResize(SimHandle handle, int32_t width, int32_t height) {
    if (!handle) return SIM_ERR_INVALID_ARG;
    return static_cast<SimEngine*>(handle)->OnResize(width, height);
}

FPSSIM_API SimStatusCode __cdecl SimHandleWindowMessage(
    SimHandle handle,
    uint32_t msg,
    uint64_t wParam,
    int64_t lParam,
    uint8_t* outConsumed) {
    if (!handle || !outConsumed) return SIM_ERR_INVALID_ARG;
    return static_cast<SimEngine*>(handle)->HandleWindowMessage(msg, wParam, lParam, *outConsumed);
}

FPSSIM_API SimStatusCode __cdecl SimSaveConfig(SimHandle handle, const char* pathOverride) {
    if (!handle) return SIM_ERR_INVALID_ARG;
    return static_cast<SimEngine*>(handle)->SaveConfig(pathOverride);
}

FPSSIM_API SimStatusCode __cdecl SimLoadConfig(SimHandle handle, const char* pathOverride) {
    if (!handle) return SIM_ERR_INVALID_ARG;
    return static_cast<SimEngine*>(handle)->LoadConfig(pathOverride);
}

FPSSIM_API SimStatusCode __cdecl SimResetConfig(SimHandle handle) {
    if (!handle) return SIM_ERR_INVALID_ARG;
    return static_cast<SimEngine*>(handle)->ResetConfig();
}

FPSSIM_API SimStatusCode __cdecl SimGetStats(SimHandle handle, SimStatsSnapshot* outStats) {
    if (!handle || !outStats) return SIM_ERR_INVALID_ARG;
    return static_cast<SimEngine*>(handle)->GetStats(*outStats);
}

FPSSIM_API const char* __cdecl SimGetLastError(SimHandle handle) {
    if (!handle) return "Null SimHandle";
    return static_cast<SimEngine*>(handle)->GetLastError();
}

} // extern "C"
