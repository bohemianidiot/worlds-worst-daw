<#
.SYNOPSIS
    Builds The World's Worst DAW. See docs/systems/build.md.
.EXAMPLE
    .\build.ps1                  # configure (first run) and build Debug
    .\build.ps1 -Config Release
    .\build.ps1 -Clean           # delete this config's build folder first
    .\build.ps1 -Run             # build, then open the app and wait for it to close
    .\build.ps1 -Test            # build, then run the automated tests
#>
param(
    [ValidateSet('Debug', 'Release')] [string] $Config = 'Debug',
    [switch] $Clean,
    [switch] $Run,
    [switch] $Test
)

$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot
$preset = $Config.ToLower()
$buildDir = Join-Path $root "build\$preset"

function Stop-Build([string] $message) {
    Write-Host "build.ps1: $message" -ForegroundColor Red
    exit 1
}

function Invoke-Tool([string] $exe, [string[]] $arguments) {
    & $exe @arguments
    if ($LASTEXITCODE -ne 0) { Stop-Build "'$exe $arguments' failed (exit code $LASTEXITCODE)." }
}

# --- Submodules -------------------------------------------------------------
foreach ($marker in 'external\JUCE\CMakeLists.txt', 'external\tracktion_engine\modules\CMakeLists.txt') {
    if (-not (Test-Path (Join-Path $root $marker))) {
        Stop-Build "$(Split-Path (Split-Path $marker) -Leaf) is missing. Run: git submodule update --init   (not --recursive)"
    }
}

# --- Visual Studio ----------------------------------------------------------
# Prefer an IDE edition so builds match what the debugger uses; Build Tools is enough for the command line.
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
if (-not (Test-Path $vswhere)) { Stop-Build 'Visual Studio 2022 is not installed. Install Community with the "Desktop development with C++" workload.' }

$vsPath = $null
foreach ($product in 'Community', 'Professional', 'Enterprise', 'BuildTools') {
    $vsPath = & $vswhere -products "Microsoft.VisualStudio.Product.$product" -version '[17.0,18.0)' `
        -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 Microsoft.VisualStudio.Component.VC.CMake.Project `
        -property installationPath | Select-Object -First 1
    if ($vsPath) { break }
}
if (-not $vsPath) { Stop-Build 'No Visual Studio 2022 with the C++ workload (MSVC + "C++ CMake tools") found. Add it in the Visual Studio Installer.' }

# Load the x64 C++ environment. The script runs in the caller's shell, so its PATH changes persist:
# skip this if an earlier run already did it, or PATH grows with every build.
if (-not $env:VSINSTALLDIR -or ($env:VSINSTALLDIR.TrimEnd('\') -ne $vsPath)) {
    $env:PATH = "$(Split-Path $vswhere);$env:PATH"   # VsDevCmd calls vswhere and errors if it isn't on PATH
    Import-Module (Join-Path $vsPath 'Common7\Tools\Microsoft.VisualStudio.DevShell.dll')
    Enter-VsDevShell -VsInstallPath $vsPath -SkipAutomaticLocation -DevCmdArguments '-arch=x64 -host_arch=x64 -no_logo' | Out-Null

    # Use Visual Studio's own CMake and Ninja, so the command line and the IDE never fight over the build folder.
    $vsCMake = Join-Path $vsPath 'Common7\IDE\CommonExtensions\Microsoft\CMake'
    $env:PATH = "$vsCMake\CMake\bin;$vsCMake\Ninja;$env:PATH"
}
Write-Host "Using $vsPath"

# --- Configure and build ----------------------------------------------------
if ($Clean -and (Test-Path $buildDir)) {
    Write-Host "Deleting $buildDir"
    Remove-Item -Recurse -Force $buildDir
}

Push-Location $root
try {
    if (-not (Test-Path (Join-Path $buildDir 'CMakeCache.txt'))) {
        Invoke-Tool cmake '--preset', $preset
    }
    Invoke-Tool cmake '--build', '--preset', $preset
    Write-Host "Build succeeded ($Config)." -ForegroundColor Green

    if ($Test) {
        # The test app's parts run at once, each printing its own result; the last line here adds them up.
        $log = Join-Path $buildDir 'tests.log'
        & ctest --preset $preset --output-log $log
        $failedRun = $LASTEXITCODE -ne 0
        $tests = 0; $checks = 0; $failures = 0
        foreach ($m in Select-String $log -Pattern '(?:PASS|FAIL): (\d+) tests, (\d+) checks passed, (\d+) failed') {
            $tests += [int] $m.Matches[0].Groups[1].Value
            $checks += [int] $m.Matches[0].Groups[2].Value
            $failures += [int] $m.Matches[0].Groups[3].Value
        }
        $app = if (Select-String $log -Pattern 'The app opened, showed every panel and closed' -Quiet) { 'the app opens and closes' } else { 'THE APP DID NOT OPEN AND CLOSE' }
        $summary = "$tests tests, $checks checks passed, $failures failed; $app"
        if ($failedRun) {
            Write-Host "FAIL: $summary (a part that crashed or hung isn't counted; see $log)" -ForegroundColor Red
            exit 1
        }
        Write-Host "PASS: $summary" -ForegroundColor Green
    }
}
finally {
    Pop-Location
}

if ($Run) {
    $exe = Join-Path $buildDir "src\WorldsWorstDAW_artefacts\$Config\WorldsWorstDAW.exe"
    Write-Host "Running $exe"
    $app = Start-Process $exe -PassThru -Wait
    if ($app.ExitCode -ne 0) { Stop-Build "The app exited with code $($app.ExitCode)." }
    Write-Host 'The app exited cleanly (code 0).' -ForegroundColor Green
}
