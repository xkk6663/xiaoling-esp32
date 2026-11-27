param(
    [int]$Jobs = 6
)
$ErrorActionPreference = 'Stop'
$profilePath = 'C:\Espressif\tools\Microsoft.v6.1.PowerShell_profile.ps1'
. $profilePath | Out-Null
Set-Location (Split-Path -Parent $PSScriptRoot)
& ninja -C build -j $Jobs
exit $LASTEXITCODE
