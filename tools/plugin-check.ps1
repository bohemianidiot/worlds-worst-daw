<#
    Roadmap 10.4: loads every VST3 in the plugin folder as the app does, a process each and a few at once, plays it, saves
    and reopens its settings, and opens its editor (without showing it). Prints OK or what's wrong. Build Debug first.
        .\tools\plugin-check.ps1
        .\tools\plugin-check.ps1 -Only Vital*
    One that asks for its licence may show its own window; one not done in $Seconds is stopped and listed.
#>
param([string] $Only = '*', [int] $Seconds = 60, [int] $AtOnce = 4)
$build = Join-Path (Split-Path $PSScriptRoot) 'build'
$exe = Get-ChildItem (Join-Path $build 'debug') -Recurse -Filter WorldsWorstDAWTests.exe | Select-Object -First 1 -ExpandProperty FullName
if (-not $exe) { throw 'No debug tests built. Run .\build.ps1 first.' }
$folder = Join-Path $env:CommonProgramFiles 'VST3'
# A plugin is a .vst3 file, or a .vst3 folder (whose own inner file isn't another).
$plugins = Get-ChildItem $folder -Recurse -Filter *.vst3 | Where-Object { $_.FullName.Substring($folder.Length + 1) -notmatch '\.vst3\\' -and $_.Name -like "$Only.vst3" }
$logs = New-Item -ItemType Directory -Force (Join-Path $build 'plugin-check')
$waiting = [Collections.Queue]::new(@($plugins)); $running = @(); $n = 0
while ($waiting.Count -or $running) {
    while ($waiting.Count -and $running.Count -lt $AtOnce) {
        $p = $waiting.Dequeue(); $n++
        $log = Join-Path $logs "$n.txt"
        $process = Start-Process $exe "`"--plugin=$($p.FullName)`"" -PassThru -WindowStyle Hidden -RedirectStandardOutput $log
        $null = $process.Handle
        $running += [pscustomobject]@{ name = $p.Name; process = $process; log = $log; until = (Get-Date).AddSeconds($Seconds) }
    }
    Start-Sleep -Milliseconds 200
    $running = @(foreach ($r in $running) {
        $late = (Get-Date) -gt $r.until
        if (-not $r.process.HasExited -and -not $late) { $r; continue }
        if (-not $r.process.HasExited) { $r.process.Kill(); $r.process.WaitForExit() }
        $lines = @(Select-String $r.log -Pattern '^(OK|BAD):' | ForEach-Object Line)
        $lines | ForEach-Object { Write-Host $_ }
        if ($late) { Write-Host "BAD: $($r.name): not done after $Seconds s" }
        elseif ($r.process.ExitCode -notin 0, 1) { Write-Host ("BAD: {0}: crashed (0x{1:X8}){2}" -f $r.name, $r.process.ExitCode, $(if ($lines) { ' after the check' })) }
    })
}
Write-Host "$n files checked."
