#include <Windows.h>
#include <atomic>

namespace {
std::atomic<HMODULE> g_moduleHandle{ nullptr };
}

HMODULE GetDllModuleHandle() {
    return g_moduleHandle.load(std::memory_order_acquire);
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD ulReasonForCall, LPVOID /*lpReserved*/) {
    switch (ulReasonForCall) {
        case DLL_PROCESS_ATTACH:
            g_moduleHandle.store(hModule, std::memory_order_release);
            // Avoid thread attach/detach notifications so we reduce overhead and avoid loader-lock hazards.
            DisableThreadLibraryCalls(hModule);
            break;

        case DLL_PROCESS_DETACH:
            g_moduleHandle.store(nullptr, std::memory_order_release);
            break;

        case DLL_THREAD_ATTACH:
        case DLL_THREAD_DETACH:
            break;
    }
    return TRUE;
}
