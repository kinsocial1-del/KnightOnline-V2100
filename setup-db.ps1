param(
    [string]$BackupPath = "C:\ko\XGamev2134FarmDB",
    [string]$Instance   = "SQLEXPRESS",
    [string]$Database   = "KN_online",
    [string]$DbUser     = "ko_user",
    [string]$DbPass     = "Knight1!"
)

$ErrorActionPreference = "Stop"
$svc    = "MSSQL`$$Instance"
$sqlcmd = "C:\Program Files\Microsoft SQL Server\Client SDK\ODBC\170\Tools\Binn\sqlcmd.exe"
$sql    = ".\$Instance"

function Invoke-Sql([string]$query) {
    $out = & $sqlcmd -S $sql -E -b -h -1 -W -Q "SET NOCOUNT ON; $query" 2>&1
    if ($LASTEXITCODE -ne 0) { throw "SQL failed: $out" }
    return $out
}

Write-Host "[1/5] Enabling mixed-mode authentication"
$regKey = "HKLM:\SOFTWARE\Microsoft\Microsoft SQL Server\MSSQL16.$Instance\MSSQLServer"
if (Test-Path $regKey) {
    Set-ItemProperty -Path $regKey -Name LoginMode -Value 2 -Type DWord
} else {
    Write-Warning "LoginMode key not found at $regKey - skipping"
}

Write-Host "[2/5] Starting $svc"
if ((Get-Service $svc).Status -ne "Running") { Start-Service -Name $svc; (Get-Service $svc).WaitForStatus("Running", "00:01:30") }

Write-Host "[3/5] Restoring $Database from backup"
$dataPath = (Invoke-Sql "SELECT SERVERPROPERTY('InstanceDefaultDataPath')").Trim()
$logPath  = (Invoke-Sql "SELECT SERVERPROPERTY('InstanceDefaultLogPath')").Trim()

$fileList = & $sqlcmd -S $sql -E -b -h -1 -W -s "|" -Q "SET NOCOUNT ON; RESTORE FILELISTONLY FROM DISK = '$BackupPath'"
if ($LASTEXITCODE -ne 0) { throw "RESTORE FILELISTONLY failed: $fileList" }

$moves = @()
foreach ($line in $fileList) {
    $cols = $line -split "\|"
    if ($cols.Count -lt 2 -or [string]::IsNullOrWhiteSpace($cols[1])) { continue }
    $logical = $cols[0].Trim()
    $type    = $cols[2].Trim()   # D = data, L = log
    $ext     = if ($type -eq "L") { "ldf" } else { "mdf" }
    $target  = if ($type -eq "L") { Join-Path $logPath "$Database`_log.$ext" } else { Join-Path $dataPath "$Database.$ext" }
    $moves  += "MOVE N'$logical' TO N'$target'"
}
if ($moves.Count -eq 0) { throw "Could not parse the backup's logical file names." }

$moveClause = ($moves -join ", ")
Invoke-Sql "IF DB_ID('$Database') IS NOT NULL BEGIN ALTER DATABASE [$Database] SET SINGLE_USER WITH ROLLBACK IMMEDIATE; END; RESTORE DATABASE [$Database] FROM DISK = N'$BackupPath' WITH $moveClause, REPLACE, RECOVERY" | Out-Null
Write-Host "      restored $Database"

Write-Host "[4/5] Creating SQL login $DbUser"
Invoke-Sql "IF NOT EXISTS (SELECT 1 FROM sys.server_principals WHERE name = '$DbUser') CREATE LOGIN [$DbUser] WITH PASSWORD = '$DbPass', CHECK_POLICY = OFF, CHECK_EXPIRATION = OFF; ELSE ALTER LOGIN [$DbUser] WITH PASSWORD = '$DbPass'; ALTER SERVER ROLE sysadmin ADD MEMBER [$DbUser];" | Out-Null
Invoke-Sql "USE [$Database]; IF NOT EXISTS (SELECT 1 FROM sys.database_principals WHERE name = '$DbUser') CREATE USER [$DbUser] FOR LOGIN [$DbUser]; ALTER ROLE db_owner ADD MEMBER [$DbUser];" | Out-Null

Write-Host "[5/5] Creating 32-bit system DSN '$Database'"
& "$env:WINDIR\SysWOW64\odbcconf.exe" /A "{CONFIGSYSDSN `"SQL Server`" `"DSN=$Database|Description=Knight Online|Server=localhost\$Instance|Database=$Database`"}"
if ($LASTEXITCODE -ne 0) { throw "odbcconf failed with $LASTEXITCODE" }

Write-Host "[5b/5] Applying Moradon scarecrow look fix"
Invoke-Sql "USE [$Database]; UPDATE K_NPC SET sPid = 2020 WHERE sSid IN (19067,19068,19069,19070,19071,19072);" | Out-Null

# NPC picture ids the v2100 client has no look for fall back to the first
# NPC_Looks row (a monster), so remap every spawned NPC to a real NPC model.
Write-Host "[5c/5] Remapping NPC looks missing from the client table"
Invoke-Sql @"
USE [$Database];
UPDATE K_NPC SET sPid = 31300 WHERE sPid = 25240;
UPDATE K_NPC SET sPid = 31400 WHERE sPid = 32037;
UPDATE K_NPC SET sPid = 30400 WHERE sPid IN (20571, 5840);
UPDATE K_NPC SET sPid = 30500 WHERE sPid IN (5853, 19005, 32038, 31122, 21003, 11003);
UPDATE K_NPC SET sPid = 30600 WHERE sPid IN (28000, 5901);
UPDATE K_NPC SET sPid = 30300 WHERE sPid IN (5854, 5855);
UPDATE K_NPC SET sPid = 24000 WHERE sPid = 30301;
UPDATE K_NPC SET sPid = 30800 WHERE sPid = 32036;
UPDATE K_NPC SET sPid = 30050 WHERE sPid IN (11710, 21710);
UPDATE K_NPC SET sPid = 30040 WHERE sPid IN (11810, 21810);
"@ | Out-Null

# Zone 91's start position was outside its (516 unit) client map, so entering
# it left the character with no ground under it.
Invoke-Sql "USE [$Database]; UPDATE START_POSITION SET sKarusX = 100, sKarusZ = 100, sElmoradX = 100, sElmoradZ = 100 WHERE ZoneID = 91;" | Out-Null

Write-Host ""
Write-Host "DONE. Database '$Database' restored; DSN '$Database' created; login '$DbUser' ready."
