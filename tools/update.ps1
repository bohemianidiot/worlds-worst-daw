<#
    Brings this folder up to date from GitHub before Launch.cmd builds (docs/systems/build.md "Launching"). It only ever
    moves forward: nothing you changed or committed here is touched, and whatever stops it is said in one line and the
    launch goes on with what's here. Launch.command does the same through tools/update.sh.
#>
param([string] $Folder = (Split-Path $PSScriptRoot))
$ErrorActionPreference = 'Continue'
$env:GIT_TERMINAL_PROMPT = '0'   # never wait for a password,
$env:GCM_INTERACTIVE = 'never'   # nor open a sign-in window
function Say([string] $text) { Write-Host "Update: $text" }
function Git { $out = & git.exe -C $Folder @args 2>$null; $script:ok = $LASTEXITCODE -eq 0; $out }

if (-not (Get-Command git.exe -ErrorAction SilentlyContinue)) { Say "Git isn't installed, so this can't update itself. Opening what's here."; exit 0 }
$upstream = Git rev-parse --abbrev-ref --symbolic-full-name '@{u}'
if (-not $ok) { Say "this folder isn't on a branch that's on GitHub. Opening what's here."; exit 0 }
$remote = ($upstream -split '/')[0]
$null = Git -c http.connectTimeout=5 -c http.lowSpeedLimit=1 -c http.lowSpeedTime=10 fetch --quiet $remote
if (-not $ok) { Say "couldn't reach GitHub. Opening what's here."; exit 0 }

$ahead, $behind = (Git rev-list --left-right --count 'HEAD...@{u}') -split '\s+' | ForEach-Object { [int] $_ }
if ($behind -eq 0) { Say 'already the latest.'; exit 0 }
if ($ahead -gt 0) { Say "GitHub has newer changes ($behind), but this folder has $ahead of its own that aren't there. Nothing was changed: they need merging first. Opening what's here."; exit 0 }

$before = Git rev-parse HEAD
$null = Git merge --ff-only --quiet '@{u}'
if (-not $ok) { Say "GitHub has newer changes ($behind), but they touch files you've changed here and not committed. Nothing was changed. Opening what's here."; exit 0 }
if (Git diff --name-only $before HEAD -- external) {
    Say 'getting the engine versions it needs...'
    $null = Git submodule update --init   # not --recursive (CLAUDE.md)
    if (-not $ok) { Say "couldn't get them all. If the build fails, run: git submodule update --init" }
}
$null = Git lfs pull
Say "got what was new ($behind)."
exit 0
