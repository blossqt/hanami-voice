# HanamiVoice build bootstrap - fetches what build_app.ps1 and release.ps1 need.
#
#   powershell -ExecutionPolicy Bypass -File build\bootstrap.ps1
#
# Everything lives in %LOCALAPPDATA%\HanamiVoiceBuild so the project folder stays small:
#   venv\        a plain Python 3.12 venv for build\release.py (the standard library is enough)
#   downloads\   VBCABLE_Driver_Pack46.zip, checked against its pinned SHA-256
# The compiler is MSYS2 UCRT64 GCC (build.ps1 -Gcc). The script is idempotent.

$ErrorActionPreference = 'Continue'
$ProgressPreference = 'SilentlyContinue'

$Cache = Join-Path $env:LOCALAPPDATA 'HanamiVoiceBuild'
$Venv  = Join-Path $Cache 'venv'
$Downloads = Join-Path $Cache 'downloads'
New-Item -ItemType Directory -Force $Downloads | Out-Null

function Fail($msg) { Write-Host "ERROR: $msg" -ForegroundColor Red; exit 1 }

$py = Join-Path $Venv 'Scripts\python.exe'
if (-not (Test-Path $py)) {
    Write-Host "venv    $Venv"
    & py -3.12 -m venv $Venv
    if ($LASTEXITCODE -ne 0) { Fail 'venv creation failed (needs Python 3.12 via the py launcher)' }
}
Write-Host 'Python venv ready'

$CableZip = Join-Path $Downloads 'VBCABLE_Driver_Pack46.zip'
$CableSha = 'bc44e8974191a5a2427d6c979e2dab08dbb09925f3f435dfa2f0ba3e45b6eb90'
if (-not (Test-Path $CableZip)) {
    Write-Host 'VB-CABLE pack'
    Invoke-WebRequest -Uri 'https://download.vb-audio.com/Download_CABLE/VBCABLE_Driver_Pack46.zip' -OutFile $CableZip -UseBasicParsing
}
if ((Get-FileHash -Algorithm SHA256 -LiteralPath $CableZip).Hash.ToLower() -ne $CableSha) {
    Remove-Item $CableZip -ErrorAction SilentlyContinue
    Fail 'the VB-CABLE pack downloaded is not the pinned one (SHA-256 differs)'
}
Write-Host 'VB-CABLE pack ready'
