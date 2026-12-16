<#
.SYNOPSIS
    The theme audit (docs/systems/theme-adoption.md): every shipped preset x every screen, at the display's scaling,
    beside the prototype's shot of the same preset.
.DESCRIPTION
    Runs the Debug app with --snapshot on the demo song once per preset, each in its own settings folder on Windows
    audio (never ASIO: a busy interface pops a driver dialog that blocks the run), and shoots the prototype
    (prototypes/theme-engine) with headless Edge at the same scaling. Writes build\audit\<preset>\*.png and
    frames.txt, and build\audit\index.html with every preset x screen beside the prototype.
    Build Debug first (.\build.ps1). Only the app processes this script starts are ever stopped.
.EXAMPLE
    .\tools\audit.ps1
    .\tools\audit.ps1 -Themes Lava, 'Graphite light'
    .\tools\audit.ps1 -Config Release      # frame timings (11.17): needs your Release app closed
    .\tools\audit.ps1 -Screens notes*      # only the screens a change touches (the Notes panel's three), in seconds
#>
param(
    [string[]] $Themes,   # default: every shipped preset and each of its variants ("Graphite light")
    [string[]] $Screens,  # default: every screen; else wildcards of the snapshot's screen groups (Main.cpp `snapshot`)
    [ValidateSet('Debug', 'Release')] [string] $Config = 'Debug',
    [string[]] $Device = @('LG Ultra HD (NVIDIA High Definition Audio)', 'Digital Audio (S/PDIF) (High Definition Audio Device)'),   # the first present one
    [int] $TimeoutSeconds = 180
)

$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot
$exe = Join-Path $root "build\$($Config.ToLower())\src\WorldsWorstDAW_artefacts\$Config\WorldsWorstDAW.exe"
if (-not (Test-Path $exe)) { throw "No $Config build at $exe. Run .\build.ps1$(if ($Config -eq 'Release') { ' -Config Release' })." }
$out = Join-Path $root 'build\audit'
if (-not $Themes) {
    $Themes = foreach ($file in @(Get-Item (Join-Path $root 'resources\themes\graphite.json')) + @(Get-ChildItem (Join-Path $root 'resources\themes\presets\*.json'))) {
        $json = Get-Content -Raw $file | ConvertFrom-Json
        $json.name
        if ($json.variants) { foreach ($v in $json.variants.PSObject.Properties.Name) { "$($json.name) $v" } }
    }
}
New-Item -ItemType Directory -Force $out | Out-Null

# The display's scaling (AppliedDPI 144 = 150%), for the prototype's shots.
$dpi = (Get-ItemProperty 'HKCU:\Control Panel\Desktop\WindowMetrics' -Name AppliedDPI -ErrorAction SilentlyContinue).AppliedDPI
$scale = if ($dpi) { $dpi / 96 } else { 1 }

$edge = @("${env:ProgramFiles(x86)}\Microsoft\Edge\Application\msedge.exe", "$env:ProgramFiles\Microsoft\Edge\Application\msedge.exe") |
    Where-Object { Test-Path $_ } | Select-Object -First 1
$prototype = ([System.Uri] (Join-Path $root 'prototypes\theme-engine\index.html')).AbsoluteUri

function Escape-Xml([string] $s) { [System.Security.SecurityElement]::Escape($s) }

# A Windows audio output that is there now. When the asked-for device is missing the app falls back to the first
# device that works, which is ASIO on the interface: never let a run start that way.
function Find-Output {
    $present = Get-PnpDevice -Class AudioEndpoint -Status OK -ErrorAction SilentlyContinue | ForEach-Object FriendlyName
    $Device | Where-Object { $present -contains $_ } | Select-Object -First 1
}

foreach ($name in $Themes) {
    # "Graphite light" is Graphite's light variant: a user theme in the run's own settings folder picks it.
    $parts = $name -split ' (?=light$|dark$)'
    $preset = $parts[0]
    $variant = if ($parts.Count -gt 1) { $parts[1] } else { '' }
    $slug = ($name.ToLower() -replace '[^a-z0-9]+', '-')
    $dir = Join-Path $out $slug
    $settings = Join-Path $out "settings\$slug"
    foreach ($d in $dir, $settings) {
        if (Test-Path $d) { Remove-Item -Recurse -Force $d }
        New-Item -ItemType Directory -Force $d | Out-Null
    }

    $theme = $preset
    if ($variant) {
        $theme = "Audit $name"
        New-Item -ItemType Directory -Force (Join-Path $settings 'themes') | Out-Null
        @{ name = $theme; format = 2; extends = $preset; variant = $variant } | ConvertTo-Json |
            Set-Content -Encoding utf8 (Join-Path $settings "themes\audit.json")
    }
    $output = Find-Output
    if (-not $output) { throw "None of these Windows audio outputs is present: $($Device -join '; '). Not running (the app would fall back to ASIO)." }
    @"
<?xml version="1.0" encoding="UTF-8"?>
<PROPERTIES>
  <VALUE name="theme" val="$(Escape-Xml $theme)"/>
  <VALUE name="wantedDeviceType" val="Windows Audio"/>
  <VALUE name="wantedDeviceName" val="$(Escape-Xml $output)"/>
</PROPERTIES>
"@ | Set-Content -Encoding utf8 (Join-Path $settings 'Settings.xml')

    Write-Host "$name ..." -NoNewline
    $appArgs = @("--settings=`"$settings`"", "--snapshot=`"$dir`"")
    if ($Screens) { $appArgs += "--screens=$($Screens -join ',')" }
    $app = Start-Process $exe -ArgumentList $appArgs -PassThru
    if (-not $app.WaitForExit($TimeoutSeconds * 1000)) {
        Stop-Process -Id $app.Id -Force   # ours only
        Write-Host " timed out" -ForegroundColor Red
        continue
    }
    Write-Host " app done" -NoNewline
    # What the app actually opened: a run that ended up anywhere but Windows audio is stopped here.
    $opened = ([xml] (Get-Content -Raw (Join-Path $settings 'Settings.xml'))).PROPERTIES.VALUE |
        Where-Object name -eq 'audio_device_setup' | ForEach-Object { $_.DEVICESETUP.deviceType }
    if ($opened -and $opened -ne 'Windows Audio') { throw "$name opened $opened, not Windows audio. Stopping the audit." }

    if ($edge) {
        $hash = [System.Uri]::EscapeDataString($preset) + $(if ($variant) { "/$variant" } else { '' })
        $edgeProfile = Join-Path $out 'edge-profile'
        $shot = Join-Path $dir 'prototype.png'
        $edgeArgs = '--headless=new', '--disable-gpu', '--hide-scrollbars', "--user-data-dir=`"$edgeProfile`"",
                    "--force-device-scale-factor=$scale", '--window-size=1600,1000', '--virtual-time-budget=4000',
                    "--screenshot=`"$shot`"", "$prototype#$hash"
        $browser = Start-Process $edge -ArgumentList $edgeArgs -PassThru -WindowStyle Hidden
        if ($browser.WaitForExit(60000)) { Write-Host ", prototype done" }
        else { Stop-Process -Id $browser.Id -Force; Write-Host ", prototype timed out" -ForegroundColor Red }   # ours only
    } else {
        Write-Host ", no Edge for the prototype"
    }
}

# The side-by-side page: one row per preset, the prototype first, then every screen the app wrote.
$rows = foreach ($name in $Themes) {
    $slug = ($name.ToLower() -replace '[^a-z0-9]+', '-')
    $frames = Join-Path $out "$slug\frames.txt"
    $times = if (Test-Path $frames) { (Get-Content $frames) -join '<br>' } else { 'no frames.txt' }
    $shots = Get-ChildItem (Join-Path $out "$slug\*.png") -ErrorAction SilentlyContinue | Sort-Object { $_.BaseName -ne 'prototype' }, LastWriteTime
    $cells = foreach ($s in $shots.BaseName) { "<figure><a href='$slug/$s.png'><img src='$slug/$s.png'></a><figcaption>$s</figcaption></figure>" }
    "<section><h2>$name</h2><p class='frames'>$times</p><div class='row'>$($cells -join '')</div></section>"
}
@"
<!DOCTYPE html>
<html><head><meta charset="utf-8"><title>Theme audit</title>
<style>
body { font: 13px system-ui; background: #222; color: #ddd; margin: 16px; }
h2 { margin: 24px 0 4px; } .frames { color: #999; font: 12px monospace; }
.row { display: flex; gap: 12px; overflow-x: auto; }
figure { margin: 0; } img { height: 420px; display: block; border: 1px solid #444; }
figcaption { color: #999; padding: 4px 0; }
</style></head>
<body><h1>Theme audit at $([int] ($scale * 100))%</h1>
$($rows -join "`n")
</body></html>
"@ | Set-Content -Encoding utf8 (Join-Path $out 'index.html')
Write-Host "Wrote $(Join-Path $out 'index.html')"
