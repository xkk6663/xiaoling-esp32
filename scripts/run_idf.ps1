# Thin wrapper: loads the IDF v6.1 PowerShell profile, then forwards args to idf.py.
# Usage: pwsh -NoProfile -File scripts/run_idf.ps1 build
#        $env:XIAOLING_PORT='COM9'; pwsh -NoProfile -File scripts/run_idf.ps1 flash
# (set $env:XIAOLING_PORT to inject "-p <port>" automatically)
$ErrorActionPreference = 'Stop'
$profilePath = 'C:\Espressif\tools\Microsoft.v6.1.PowerShell_profile.ps1'
. $profilePath | Out-Null
Set-Location (Split-Path -Parent $PSScriptRoot)
$cmdArgs = @('--preview') + $args
if ($env:XIAOLING_PORT) {
    $cmdArgs = @('--preview', '-p', $env:XIAOLING_PORT) + $args
}
& idf.py @cmdArgs
exit $LASTEXITCODE
