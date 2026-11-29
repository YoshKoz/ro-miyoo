#!/usr/bin/env pwsh
<#
.SYNOPSIS
    Run this checkout's GitHub Actions pull_request jobs on Windows, without WSL.

.DESCRIPTION
    Wraps tools/local_ci.py with the toolchain the Ubuntu workflows assume: the MSYS2 UCRT64
    compiler (gcc, clang, pkg-config, SDL2), shellcheck and the Windows Python (it has PyYAML).
    Git Bash has no C compiler, so the runner is pointed at the MSYS2 bash explicitly.

    The workflow steps that only run `sudo apt-get` are reported as skipped: the packages must
    already be installed in MSYS2 (pacman) and in Windows.

.PARAMETER Job
    Run only jobs whose workflow name or job id starts with this, e.g. lint or host-tests.

.PARAMETER Out
    Log directory. Default: build/local-ci inside the checkout.

.PARAMETER Json
    Print the JSON summary on stdout.

.PARAMETER MsysRoot
    MSYS2 installation. Default: $env:RO_MSYS2, else C:\msys64.

.PARAMETER ShellCheckDir
    Directory holding shellcheck.exe. Default: $env:RO_SHELLCHECK, else the one on PATH.

.EXAMPLE
    pwsh tools/local_ci.ps1 --job lint

.EXAMPLE
    pwsh tools/local_ci.ps1 -Out C:\temp\local-ci -Json
#>
[CmdletBinding()]
param(
    [string] $Job = '',
    [string] $Out = '',
    [switch] $Json,
    [string] $MsysRoot = $(if ($env:RO_MSYS2) { $env:RO_MSYS2 } else { 'C:\msys64' }),
    [string] $ShellCheckDir = $env:RO_SHELLCHECK
)

$ErrorActionPreference = 'Stop'

$repo = $PSScriptRoot | Split-Path -Parent
$bash = Join-Path $MsysRoot 'usr\bin\bash.exe'
foreach ($required in @($bash, (Join-Path $MsysRoot 'ucrt64\bin\gcc.exe'), (Join-Path $MsysRoot 'ucrt64\bin\pkg-config.exe'))) {
    if (-not (Test-Path -LiteralPath $required)) {
        throw "missing $required; install MSYS2 and its UCRT64 gcc/pkg-config (see BUILD.md) or set -MsysRoot"
    }
}

$python = (Get-Command python -ErrorAction SilentlyContinue).Source
if (-not $python) { throw 'python is not on PATH' }

# Git for Windows goes first: the MSYS2 git reads this repository's index as dirty after another
# git has touched it, and it prints /c/... paths. Both make the runner refuse to start.
$git = (Get-Command git -ErrorAction SilentlyContinue).Source
if (-not $git) { throw 'git is not on PATH' }
$searchPath = @((Split-Path -Parent $git), (Split-Path -Parent $python),
    (Join-Path $MsysRoot 'ucrt64\bin'), (Join-Path $MsysRoot 'usr\bin'))
if (-not $ShellCheckDir) {
    $found = (Get-Command shellcheck -ErrorAction SilentlyContinue).Source
    if ($found) { $ShellCheckDir = Split-Path -Parent $found }
}
if ($ShellCheckDir) { $searchPath += $ShellCheckDir } else { Write-Warning 'shellcheck not found; the lint and standalone-host jobs will fail' }
$env:PATH = ($searchPath -join ';') + ';' + $env:PATH

$arguments = @((Join-Path $repo 'tools\local_ci.py'), '--bash', $bash)
if ($Job) { $arguments += @('--job', $Job) }
if ($Out) { $arguments += @('--out', $Out) }
if ($Json) { $arguments += '--json' }

Push-Location $repo
try {
    & $python @arguments
    exit $LASTEXITCODE
}
finally {
    Pop-Location
}
