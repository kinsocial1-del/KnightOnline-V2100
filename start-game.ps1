# Knight Online local stack launcher.
# Order matters: LogInServer -> AIServer -> GameServer -> client (see Agents.md).

$ErrorActionPreference = "Stop"
$root    = $PSScriptRoot
$serverDir = Join-Path $root "Server\bin\Release"
$clientDir = Join-Path $root "bin\Client"

function Start-Svc([string]$exe) {
    $p = Start-Process -FilePath (Join-Path $serverDir $exe) -WorkingDirectory $serverDir -PassThru
    Write-Host ("  {0,-14} started (pid {1})" -f $exe, $p.Id)
    return $p
}

Write-Host "Starting servers from $serverDir"
$login = Start-Svc "LogInServer.exe"
Start-Sleep -Seconds 6

$ai = Start-Svc "AIServer.exe"
Start-Sleep -Seconds 20

$game = Start-Svc "GameServer.exe"
Start-Sleep -Seconds 30

Write-Host "Launching client"
Start-Process -FilePath (Join-Path $clientDir "KnightOnLine.exe") -WorkingDirectory $clientDir

Write-Host ""
Write-Host "Servers: login 15100 | game 15001 | ai 10020"
Write-Host "Stop with: Get-Process LogInServer,AIServer,GameServer,KnightOnLine -ErrorAction SilentlyContinue | Stop-Process -Force"
