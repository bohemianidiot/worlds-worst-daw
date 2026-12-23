<#
    Every test, in parts that run at once: about 30 s where `.\build.ps1 -Test` (one after another, as CI runs them) takes 90.
    Each part gets its own temp folder, and is stopped and counted as failed if it isn't done in $Seconds. Build first. Prints each part's PASS/FAIL line and any failed checks; exits 1 if one failed.
        .\tools\test-parts.ps1
#>
param([int] $Parts = 6, [ValidateSet('debug', 'release')] [string] $Config = 'debug', [int] $Seconds = 180)
$build = Join-Path (Split-Path $PSScriptRoot) 'build'
$exe = Get-ChildItem (Join-Path $build $Config) -Recurse -Filter WorldsWorstDAWTests.exe | Select-Object -First 1 -ExpandProperty FullName
if (-not $exe) { throw "No $Config tests built. Run .\build.ps1 first." }
$old = $env:TMP, $env:TEMP
$runs = 1..$Parts | ForEach-Object {
    $dir = New-Item -ItemType Directory -Force (Join-Path $build "test-parts\$_")
    $env:TMP = $env:TEMP = $dir.FullName
    $log = Join-Path $build "test-parts\part$_.txt"
    $p = Start-Process $exe "--part=$_/$Parts" -PassThru -NoNewWindow -RedirectStandardOutput $log
    $null = $p.Handle   # so ExitCode can be read after it ends
    [pscustomobject]@{ process = $p; log = $log }
}
$env:TMP, $env:TEMP = $old
$failed = 0
$deadline = (Get-Date).AddSeconds($Seconds)
foreach ($r in $runs) {
    if (-not $r.process.WaitForExit([int] [Math]::Max(1, ($deadline - (Get-Date)).TotalMilliseconds))) {
        $r.process.Kill(); $r.process.WaitForExit()
        Write-Host "FAIL: stopped after $Seconds s, stuck in: $(Get-Content $r.log -Tail 1)"
    }
    if ($r.process.ExitCode -ne 0) { $failed++ }
    Select-String $r.log -Pattern '^(PASS|FAIL):|^!!!' | ForEach-Object Line
}
if ($failed) { Write-Host "FAIL: $failed of $Parts parts"; exit 1 }
Write-Host "PASS: all $Parts parts"
