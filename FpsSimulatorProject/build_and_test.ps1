param(
    [ValidateSet("Debug", "Release", "Both")]
    [string]$Configuration = "Both"
)

$ErrorActionPreference = "Stop"

$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
if (-not (Test-Path $vswhere)) {
    Write-Error "Visual Studio Installer (vswhere.exe) not found. Please install Visual Studio 2022 with 'Desktop development with C++'."
}

$vsPath = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $vsPath) {
    Write-Error "Visual Studio C++ x64 build tools were not found. Please install the 'Desktop development with C++' workload."
}

$msbuild = Join-Path $vsPath "MSBuild\Current\Bin\amd64\MSBuild.exe"
if (-not (Test-Path $msbuild)) {
    $msbuild = Join-Path $vsPath "MSBuild\Current\Bin\MSBuild.exe"
}
if (-not (Test-Path $msbuild)) {
    Write-Error "MSBuild.exe not found under '$vsPath'."
}

$sln = Join-Path $PSScriptRoot "FpsSimulator.sln"
$configs = if ($Configuration -eq "Both") { @("Debug", "Release") } else { @($Configuration) }

foreach ($cfg in $configs) {
    Write-Host "`n=== Building $cfg|x64 ===" -ForegroundColor Cyan
    & $msbuild $sln /m /p:Configuration=$cfg /p:Platform=x64 /v:minimal
    if ($LASTEXITCODE -ne 0) {
        Write-Error "Build failed for $cfg|x64."
    }

    $exe = Join-Path $PSScriptRoot "bin\x64\$cfg\FpsSimHost.exe"
    $dll = Join-Path $PSScriptRoot "bin\x64\$cfg\FpsSimCore.dll"
    if (-not (Test-Path $exe) -or -not (Test-Path $dll)) {
        Write-Error "Expected output binaries missing for $cfg|x64."
    }

    Write-Host "Running automated DLL reload & feature self-test ($cfg|x64)..." -ForegroundColor Yellow
    $proc = Start-Process -FilePath $exe -ArgumentList "--automated-test" -Wait -PassThru
    if ($proc.ExitCode -ne 0) {
        Write-Error "Automated self-test failed with exit code $($proc.ExitCode)."
    }

    $report = Join-Path $PSScriptRoot "bin\x64\$cfg\logs\host_test_report.txt"
    if (Test-Path $report) {
        Get-Content $report
    }
}

Write-Host "`nAll builds and automated tests passed!" -ForegroundColor Green
