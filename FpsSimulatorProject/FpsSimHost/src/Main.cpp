#include "HostWindow.h"
#include "HostRendererDX11.h"
#include "WorldSimulator.h"
#include "DllLoader.h"

#include <Windows.h>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>

namespace {
std::wstring GetExeDirectoryW() {
    wchar_t buf[MAX_PATH]{};
    GetModuleFileNameW(nullptr, buf, MAX_PATH);
    std::filesystem::path p(buf);
    return p.parent_path().wstring();
}

std::string WideToUtf8(const std::wstring& w) {
    if (w.empty()) return "";
    int needed = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, nullptr, 0, nullptr, nullptr);
    std::string out(static_cast<size_t>(std::max(0, needed - 1)), '\0');
    if (needed > 1) {
        WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, out.data(), needed, nullptr, nullptr);
    }
    return out;
}

bool RunAutomatedSelfTest(
    const std::wstring& dllPath,
    const SimHostContext& hostCtx,
    HostRendererDX11& renderer,
    WorldSimulator& world,
    DllLoader& loader) {
    std::string stressReport;
    const bool reloadOk = loader.RunReloadStressTest(dllPath, hostCtx, 10, stressReport);

    bool featureOk = false;
    if (loader.Load(dllPath, hostCtx)) {
        SimInputState simInput{};
        simInput.viewportWidth = renderer.GetWidth();
        simInput.viewportHeight = renderer.GetHeight();

        // Tick 1: Close the default-open settings menu so gameplay input (firing) is active
        simInput.menuTogglePressed = 1;
        world.Update(0.016f, renderer.GetWidth(), renderer.GetHeight(), simInput, false, 0.0f, 0.0f);
        renderer.BeginScene();
        renderer.RenderWorld(world.GetWorldState());
        SimFrameOutput frameOut{};
        const SimStatusCode stMenu = loader.TickAndRender(world.GetWorldState(), simInput, renderer.GetBackBufferRTV(), frameOut);
        renderer.EndScene(false);

        // Tick 2: Fire a simulated projectile and verify BulletSim + AimTrainer stats
        simInput.menuTogglePressed = 0;
        simInput.firePressed = 1;
        world.Update(0.016f, renderer.GetWidth(), renderer.GetHeight(), simInput, false, 0.0f, 0.0f);
        renderer.BeginScene();
        renderer.RenderWorld(world.GetWorldState());
        const SimStatusCode stFire = loader.TickAndRender(world.GetWorldState(), simInput, renderer.GetBackBufferRTV(), frameOut);
        renderer.EndScene(false);

        SimStatsSnapshot stats{};
        if (stMenu == SIM_OK && stFire == SIM_OK && frameOut.menuOpen == 0 &&
            loader.GetStats(stats) == SIM_OK && stats.shotsFired >= 1) {
            featureOk = true;
        }
        loader.Unload();
    }

    const std::string reportPath = WideToUtf8(GetExeDirectoryW()) + "\\logs\\host_test_report.txt";
    std::filesystem::create_directories(std::filesystem::path(reportPath).parent_path());
    std::ofstream out(reportPath, std::ios::out | std::ios::trunc);
    if (out.is_open()) {
        out << "=== FPS Simulator Automated Self-Test Report ===\n";
        out << "Reload Stress Test: " << (reloadOk ? "PASS" : "FAIL") << "\n";
        out << stressReport << "\n";
        out << "Feature Tick/Bullet/Stats Test: " << (featureOk ? "PASS" : "FAIL") << "\n";
    }
    return reloadOk && featureOk;
}
} // namespace

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR lpCmdLine, int) {
    const bool automatedTestMode = (lpCmdLine && wcsstr(lpCmdLine, L"--automated-test") != nullptr);

    HostWindow window;
    if (!window.Create(L"FPS Simulator Host [Initializing...]", 1280, 720, !automatedTestMode)) {
        MessageBoxW(nullptr, L"Failed to create Host Window.", L"FpsSimHost Error", MB_ICONERROR);
        return 1;
    }

    HostRendererDX11 renderer;
    if (!renderer.Initialize(window.GetHwnd(), window.GetWidth(), window.GetHeight())) {
        MessageBoxW(nullptr, L"Failed to initialize DirectX 11.", L"FpsSimHost Error", MB_ICONERROR);
        return 1;
    }

    WorldSimulator world;
    world.Initialize();

    const std::wstring exeDir = GetExeDirectoryW();
    const std::wstring dllPath = exeDir + L"\\FpsSimCore.dll";
    const std::string configPath = WideToUtf8(exeDir) + "\\config\\sim_config.ini";
    const std::string logPath = WideToUtf8(exeDir) + "\\logs\\FpsSimCore.log";

    SimHostContext hostCtx{};
    hostCtx.apiVersion = SIM_API_VERSION;
    hostCtx.hwnd = window.GetHwnd();
    hostCtx.d3dDevice = renderer.GetDevice();
    hostCtx.d3dContext = renderer.GetContext();
    hostCtx.viewportWidth = renderer.GetWidth();
    hostCtx.viewportHeight = renderer.GetHeight();
    snprintf(hostCtx.configPath, SIM_MAX_PATH_LEN, "%s", configPath.c_str());
    snprintf(hostCtx.logPath, SIM_MAX_PATH_LEN, "%s", logPath.c_str());

    DllLoader loader;

    if (automatedTestMode) {
        const bool passed = RunAutomatedSelfTest(dllPath, hostCtx, renderer, world, loader);
        renderer.Shutdown();
        window.Destroy();
        return passed ? 0 : 2;
    }

    loader.Load(dllPath, hostCtx);

    window.SetResizeCallback([&](int w, int h) {
        renderer.Resize(w, h);
        hostCtx.viewportWidth = w;
        hostCtx.viewportHeight = h;
        if (loader.IsLoaded()) {
            loader.OnResize(w, h);
        }
    });

    window.SetMessageCallback([&](UINT msg, WPARAM wParam, LPARAM lParam) -> bool {
        if (!loader.IsLoaded()) return false;
        uint8_t consumed = 0;
        loader.HandleWindowMessage(msg, static_cast<uint64_t>(wParam), static_cast<int64_t>(lParam), consumed);
        return consumed != 0;
    });

    LARGE_INTEGER freq{}, prevCounter{};
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&prevCounter);

    bool menuOpen = true;
    float lastAimYaw = 0.0f;
    float lastAimPitch = 0.0f;
    float titleUpdateTimer = 0.0f;
    std::string bannerNote;

    bool quitRequested = false;
    while (window.PumpMessages(quitRequested) && !quitRequested) {
        LARGE_INTEGER nowCounter{};
        QueryPerformanceCounter(&nowCounter);
        const float dt = static_cast<float>(nowCounter.QuadPart - prevCounter.QuadPart) / static_cast<float>(freq.QuadPart);
        prevCounter = nowCounter;

        // F6: Toggle live DLL Unload / Reload
        if (window.ConsumeKeyPress(VK_F6)) {
            if (loader.IsLoaded()) {
                loader.Unload();
                menuOpen = false;
                bannerNote = "DLL Unloaded cleanly (F6 to reload)";
            } else {
                if (loader.Load(dllPath, hostCtx)) {
                    bannerNote = "DLL Reloaded cleanly!";
                } else {
                    bannerNote = loader.GetStatusMessage();
                }
            }
        }

        // F7: Run 10x Reload + Config Persistence Stress Test
        if (window.ConsumeKeyPress(VK_F7)) {
            std::string report;
            loader.RunReloadStressTest(dllPath, hostCtx, 10, report);
            bannerNote = report;
        }

        // Escape closes app when DLL is unloaded, or opens menu when playing
        if (window.ConsumeKeyPress(VK_ESCAPE)) {
            if (!loader.IsLoaded()) {
                break;
            }
        }

        SimInputState input{};
        const bool fpsCapture = loader.IsLoaded() && !menuOpen;
        window.BeginFrameInput(input, fpsCapture);

        world.Update(dt, renderer.GetWidth(), renderer.GetHeight(), input, !fpsCapture, lastAimYaw, lastAimPitch);
        lastAimYaw = 0.0f;
        lastAimPitch = 0.0f;

        renderer.BeginScene();
        renderer.RenderWorld(world.GetWorldState());

        if (loader.IsLoaded()) {
            SimFrameOutput frameOut{};
            if (loader.TickAndRender(world.GetWorldState(), input, renderer.GetBackBufferRTV(), frameOut) == SIM_OK) {
                menuOpen = (frameOut.menuOpen != 0);
                lastAimYaw = frameOut.aimDeltaYawDegrees;
                lastAimPitch = frameOut.aimDeltaPitchDegrees;
                world.ApplyDamageEvents(frameOut);
            }
        } else {
            menuOpen = false;
        }

        renderer.EndScene(true);

        titleUpdateTimer += dt;
        if (titleUpdateTimer >= 0.35f) {
            titleUpdateTimer = 0.0f;
            char title[256]{};
            snprintf(
                title, sizeof(title),
                "FPS Simulator Host | DLL: %s (Loads:%d Unloads:%d) %s",
                loader.IsLoaded() ? "LOADED" : "UNLOADED",
                loader.GetLoadCount(),
                loader.GetUnloadCount(),
                bannerNote.empty() ? "" : ("| " + bannerNote).c_str());
            window.SetTitle(title);
        }

        if (!window.IsFocused()) {
            Sleep(16);
        }
    }

    // Safe shutdown: destroy/unload DLL before shutting down Host D3D11 device
    loader.Unload();
    renderer.Shutdown();
    window.Destroy();
    return 0;
}
