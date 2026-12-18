# Builds dist\HanamiVoice\: the engine (build.ps1) with its model and licences, VB-CABLE's driver pack
# as VB-Audio ships it (vbcable\), and the notices. This folder is what a release zips and what
# Hanami installs into %LOCALAPPDATA%\Programs\HanamiVoice.
#
#   powershell -ExecutionPolicy Bypass -File build\build_app.ps1
#
# Needs bootstrap.ps1 (the pinned VB-CABLE pack in %LOCALAPPDATA%\HanamiVoiceBuild\downloads) and
# MSYS2 UCRT64 GCC (build.ps1). The pack is never run here: the user installs VB-CABLE from Hanami's
# Settings > Noise suppression.

$ErrorActionPreference = 'Continue'
$ProgressPreference = 'SilentlyContinue'
try { (Get-Process -Id $PID).PriorityClass = 'BelowNormal' } catch { }

$Root  = Split-Path -Parent $PSScriptRoot
$Cache = Join-Path $env:LOCALAPPDATA 'HanamiVoiceBuild'
$Dist  = Join-Path $Root 'dist\HanamiVoice'
$Exe   = Join-Path $Dist 'HanamiVoice.exe'

function Fail($msg) { Write-Host "ERROR: $msg" -ForegroundColor Red; exit 1 }

# VBCABLE_Driver_Pack46.zip (https://download.vb-audio.com/Download_CABLE/VBCABLE_Driver_Pack46.zip).
# Each file in it is pinned in engine\cable_files.h too, which the helper checks before running its setup.
$CableZip = Join-Path $Cache 'downloads\VBCABLE_Driver_Pack46.zip'
$CableSha = 'bc44e8974191a5a2427d6c979e2dab08dbb09925f3f435dfa2f0ba3e45b6eb90'

# A copy running from dist\ holds its files: replacing them would leave it half gone. Hanami starts
# a copy found here (its catalog's dev_build).
$Running = Get-Process -Name HanamiVoice -ErrorAction SilentlyContinue |
    Where-Object { $_.Path -and $_.Path -like (Join-Path $Dist '*') }
if ($Running) { Fail "HanamiVoice is running from $Dist - turn noise suppression off in Hanami first" }

if (-not (Test-Path $CableZip)) { Fail "$CableZip is missing - run build\bootstrap.ps1 first" }
if ((Get-FileHash -Algorithm SHA256 -LiteralPath $CableZip).Hash.ToLower() -ne $CableSha) {
    Fail "$CableZip is not the pinned VB-CABLE pack (SHA-256 differs)"
}

if (Test-Path $Dist) { Remove-Item -Recurse -Force $Dist }
New-Item -ItemType Directory -Force $Dist | Out-Null

Write-Host '>> engine'
& powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $Root 'build.ps1') -Out $Dist
if ($LASTEXITCODE -ne 0) { Fail 'HanamiVoice.exe did not build' }

Write-Host '>> VB-CABLE'
$Cable = Join-Path $Dist 'vbcable'
Expand-Archive -LiteralPath $CableZip -DestinationPath $Cable
# Every file as the helper pins it, or it would refuse to run the setup.
$p = Start-Process -FilePath $Exe -ArgumentList '--verify-cable' -PassThru -WindowStyle Hidden
if (-not $p.WaitForExit(60000)) { $p.Kill(); Fail 'HanamiVoice.exe hung (--verify-cable)' }
if ($p.ExitCode -ne 0) { Fail "the VB-CABLE files in $Cable do not match engine\cable_files.h (code $($p.ExitCode))" }

Copy-Item (Join-Path $Root 'LICENSE') $Dist -Force
Copy-Item (Join-Path $Root 'THIRD-PARTY-NOTICES.md') $Dist -Force

# Does it start? --self-test loads the model, runs a frame and answers with the version.
$Answer = Join-Path $env:TEMP "hanamivoice-build-self-test-$PID.txt"
Remove-Item $Answer -ErrorAction SilentlyContinue
$p = Start-Process -FilePath $Exe -ArgumentList '--self-test', "`"$Answer`"" -PassThru -WindowStyle Hidden
if (-not $p.WaitForExit(60000)) { $p.Kill(); Fail 'HanamiVoice.exe hung (--self-test)' }
$Said = if (Test-Path $Answer) { (Get-Content -Raw $Answer).Trim() } else { '' }
Remove-Item $Answer -ErrorAction SilentlyContinue
if (-not $Said -or $Said.StartsWith('FAILED')) { Fail "HanamiVoice.exe failed its self-test: $Said" }
Write-Host ">> it starts: HanamiVoice $Said"

$size = (Get-ChildItem $Dist -Recurse -File | Measure-Object Length -Sum).Sum
Write-Host ('>> done: {0}  ({1:N1} MB)' -f $Exe, ($size / 1MB))
