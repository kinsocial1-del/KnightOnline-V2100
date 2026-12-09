param(
    [string]$Name     = "KN_online",
    [string]$Server   = "localhost\SQLEXPRESS",
    [string]$Database = "KN_online"
)

$ErrorActionPreference = "Stop"

$driver = Join-Path $env:WINDIR "SysWOW64\sqlsrv32.dll"
if (-not (Test-Path $driver)) { throw "32-bit SQL Server ODBC driver missing: $driver" }

# 32-bit system DSN lives under the WOW6432Node view of the ODBC registry.
$iniRoot = "HKLM:\SOFTWARE\WOW6432Node\ODBC\ODBC.INI"
$dsnKey  = Join-Path $iniRoot $Name
$srcKey  = Join-Path $iniRoot "ODBC Data Sources"

New-Item -Path $dsnKey -Force | Out-Null
New-ItemProperty -Path $dsnKey -Name "Database"    -Value $Database -PropertyType String -Force | Out-Null
New-ItemProperty -Path $dsnKey -Name "Driver"      -Value $driver   -PropertyType String -Force | Out-Null
New-ItemProperty -Path $dsnKey -Name "Server"      -Value $Server   -PropertyType String -Force | Out-Null
New-ItemProperty -Path $dsnKey -Name "Description" -Value "Knight Online" -PropertyType String -Force | Out-Null
New-ItemProperty -Path $dsnKey -Name "Trusted_Connection" -Value "No" -PropertyType String -Force | Out-Null

New-Item -Path $srcKey -Force | Out-Null
New-ItemProperty -Path $srcKey -Name $Name -Value "SQL Server" -PropertyType String -Force | Out-Null

Write-Host "DSN '$Name' registered (32-bit)."
Get-ItemProperty -Path $dsnKey | Format-List Database, Driver, Server | Out-String | Write-Host
