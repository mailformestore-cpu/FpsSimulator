# FpsSimulatorProject (Educational Windows x64 C++ / DirectX 11 DLL + Host)

A modular Windows x64 C++ / DirectX 11 educational FPS simulator demonstrating:
- Clean C-ABI DLL architecture (`FpsSimCore.dll`) supporting safe runtime unloading and reloading without restarting the host process (`FpsSimHost.exe`).
- Standalone 3D FPS Simulator Arena with animated target bots, 16-bone skeletons, cover obstacles, and line-of-sight visibility checks.
- ESP-style 2D overlay (full/corner boxes, names, health bars, distance, skeletons, visibility status, customizable colors/thickness).
- Aim Training module (FOV target detection, head/body/dynamic selection, smooth camera tracking, reaction time & accuracy statistics, difficulty presets).
- Ballistic Bullet Simulation (muzzle velocity, gravity drop, air drag, spread cone, swept raycast hit detection, headshot multiplier, 3D-projected bullet tracers & impact markers).
- Interactive Graphical Settings Menu with 6 sections, checkboxes, sliders, dropdowns, color pickers, and INI configuration persistence.

## Project Structure

- `Common/SimTypes.h`, `Common/SimApi.h`: Pure C-ABI POD types and DLL exported function signatures.
- `FpsSimCore/`: The modular DirectX 11 overlay & simulation DLL (`DllMain`, `SimEngine`, `Logger`, `ConfigManager`, `ResourceManager`, `RendererDX11`, `FeatureManager`, `EspModule`, `AimTrainerModule`, `BulletSimModule`, `UiMenuModule`).
- `FpsSimHost/`: The standalone DirectX 11 3D FPS simulator host (`Main`, `HostWindow`, `HostRendererDX11`, `WorldSimulator`, `DllLoader`).
- `config/default_config.ini`: Default configuration template.
- `build_and_test.ps1`: PowerShell build and automated DLL reload test script.

## How to Build (Visual Studio 2022)

1. Install **Visual Studio 2022 Community** (free) with the **"Desktop development with C++"** workload (includes MSVC v143 x64 tools and Windows 10/11 SDK).
2. Either:
   - Open `FpsSimulator.sln` in Visual Studio, select `Debug` or `Release` and `x64`, and press **Build -> Build Solution** (`Ctrl+Shift+B`), **or**
   - Run `.\build_and_test.ps1` from PowerShell inside `FpsSimulatorProject`.
3. Compiled binaries are output to `bin\x64\Debug\` and `bin\x64\Release\`.

## Controls & Testing

- `Insert` (or `F1` if configured): Open / close the Graphical Settings Menu.
- `W A S D`: Move around the FPS range (when menu is closed).
- `Mouse`: Aim camera (when menu is closed).
- `Left Mouse Button`: Fire simulated ballistic projectile.
- `Right Mouse Button` (hold): Activate smooth Aim Training assist (when set to Hold RMB).
- `F6`: Unload `FpsSimCore.dll` live while `FpsSimHost.exe` keeps running; press `F6` again to reload it.
- `F7`: Run a 10-cycle automated DLL load/config/unload stress test and display the result in the window title.
- Automated CLI test: `FpsSimHost.exe --automated-test` (writes `logs/host_test_report.txt` and exits `0` on pass).
