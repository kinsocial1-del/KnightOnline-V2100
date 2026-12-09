param(
    [string]$DumpFolder = "C:\KOCrashDumps",
    [int]$DumpType = 2,
    [int]$DumpCount = 10,
    [switch]$Remove
)

# Configures Windows Error Reporting LocalDumps for the game binaries.
# Run from an elevated PowerShell:
#   powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools\enable-wer-dumps.ps1
#
# DumpType 2 = full dump. These dumps are written by Windows even when the
# process cannot run its own crash handler.
$ErrorActionPreference = "Stop"

$names = @("KnightOnLine.exe", "GameServer.exe", "AIServer.exe", "LogInServer.exe")
$base = "HKLM:\SOFTWARE\Microsoft\Windows\Windows Error Reporting\LocalDumps"

if ($Remove) {
    foreach ($name in $names) {
        $key = Join-Path $base $name
        if (Test-Path $key) { Remove-Item -Path $key -Recurse -Force }
    }
    Write-Host "WER LocalDumps removed for: $($names -join ', ')"
    exit 0
}

New-Item -Path $DumpFolder -ItemType Directory -Force | Out-Null

# WER writes the dump as the user that owns the crashed process, not as the
# administrator who runs this script. Without this, a game started without
# elevation cannot write to a folder created under C:\ by an administrator.
& icacls.exe $DumpFolder /grant "*S-1-5-32-545:(OI)(CI)M" | Out-Null
if ($LASTEXITCODE -ne 0) {
    Write-Warning "Could not grant Users write access to $DumpFolder. WER dumps may fail."
}

New-Item -Path $base -Force | Out-Null

foreach ($name in $names) {
    $key = Join-Path $base $name
    New-Item -Path $key -Force | Out-Null
    New-ItemProperty -Path $key -Name "DumpFolder" -PropertyType ExpandString -Value $DumpFolder -Force | Out-Null
    New-ItemProperty -Path $key -Name "DumpType" -PropertyType DWord -Value $DumpType -Force | Out-Null
    New-ItemProperty -Path $key -Name "DumpCount" -PropertyType DWord -Value $DumpCount -Force | Out-Null
    Write-Host "Enabled: $name -> $DumpFolder (type $DumpType, keep $DumpCount)"
}

Write-Host ""
Write-Host "WER LocalDumps is enabled. A crash now writes a .dmp to $DumpFolder."
Write-Host "Open the dump in Visual Studio or run: windbg -z dump.dmp -c '!analyze -v; kb'"
