param(
    [string[]]$ProcessNames = @("KnightOnLine", "GameServer", "AIServer", "LogInServer"),
    [int]$IntervalSec = 5,
    [int]$DurationMin = 0,
    [int]$PrivateMBWarn = 1200,
    [int]$HandleWarn = 15000,
    [int]$GrowthWarnMB = 256,
    [int]$GrowthWindow = 60,
    [string]$CsvPath = "",
    [switch]$Once
)

# Watches the memory, handle and thread counts of the game processes.
# It never stops or changes a process. It writes a CSV row per sample and a
# warning to the console and to monitor_alerts.log when a threshold is crossed.
#
# Examples:
#   powershell -NoProfile -ExecutionPolicy Bypass -File tools\monitor-ko.ps1
#   powershell -NoProfile -ExecutionPolicy Bypass -File tools\monitor-ko.ps1 -DurationMin 60
#   powershell -NoProfile -ExecutionPolicy Bypass -File tools\monitor-ko.ps1 -Once
#
# Exit code 1 means at least one warning was printed in this run.
# The game is a Win32 process, so a 2 GB private-memory threshold is too late:
# the default warning level is 1200 MB.

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
if ([string]::IsNullOrWhiteSpace($CsvPath)) {
    $CsvPath = Join-Path $root "CrashDumps\monitor.csv"
}
$csvDir = Split-Path -Parent $CsvPath
if ($csvDir -and -not (Test-Path $csvDir)) {
    New-Item -Path $csvDir -ItemType Directory -Force | Out-Null
}

# Keep the monitor's own CSV bounded: 20 MB is several days at 5 s.
if ((Test-Path $CsvPath) -and ((Get-Item $CsvPath).Length -gt 20MB)) {
    $oldCsv = "$CsvPath.old"
    Remove-Item $oldCsv -Force -ErrorAction SilentlyContinue
    Move-Item $CsvPath $oldCsv -Force
}

if (-not (Test-Path $CsvPath)) {
    "time,process,pid,private_mb,working_set_mb,handles,threads,cpu_seconds" |
        Out-File -FilePath $CsvPath -Encoding ASCII
}

$AlertPath = Join-Path $csvDir "monitor_alerts.log"
$warned = $false
$samples = 0
$start = Get-Date
$history = @{}
$lastGrowthWarn = @{}

function Write-Alert {
    param([string]$Message)
    $line = "{0} {1}" -f (Get-Date -Format "yyyy-MM-dd HH:mm:ss"), $Message
    Write-Warning $Message
    Add-Content -Path $AlertPath -Value $line
    $script:warned = $true
}

function Write-Sample {
    param([string]$Name)
    $procs = @(Get-Process -Name $Name -ErrorAction SilentlyContinue)
    if ($procs.Count -eq 0) {
        return $false
    }

    foreach ($p in $procs) {
        $privateMB = [math]::Round($p.PrivateMemorySize64 / 1MB, 1)
        $workMB = [math]::Round($p.WorkingSet64 / 1MB, 1)
        $cpu = [math]::Round($p.TotalProcessorTime.TotalSeconds, 1)
        $line = "{0},{1},{2},{3},{4},{5},{6},{7}" -f `
            (Get-Date -Format "yyyy-MM-dd HH:mm:ss"), $Name, $p.Id, $privateMB, $workMB,
            $p.HandleCount, $p.Threads.Count, $cpu
        Add-Content -Path $CsvPath -Value $line

        if ($privateMB -ge $PrivateMBWarn) {
            Write-Alert ("{0} (pid {1}) private memory is {2} MB (threshold {3} MB)" -f $Name, $p.Id, $privateMB, $PrivateMBWarn)
        }
        if ($p.HandleCount -ge $HandleWarn) {
            Write-Alert ("{0} (pid {1}) has {2} handles (threshold {3})" -f $Name, $p.Id, $p.HandleCount, $HandleWarn)
        }

        # Growth check over the last GrowthWindow samples (5 min at 5 s).
        $key = "$Name/$($p.Id)"
        if (-not $history.ContainsKey($key)) {
            $history[$key] = New-Object 'System.Collections.Generic.Queue[double]'
        }
        $q = $history[$key]
        $q.Enqueue([double]$privateMB)
        while ($q.Count -gt ($GrowthWindow + 1)) { [void]$q.Dequeue() }

        if ($q.Count -eq ($GrowthWindow + 1)) {
            $growth = $privateMB - $q.Peek()
            if ($growth -ge $GrowthWarnMB) {
                $last = [datetime]"2000-01-01"
                if ($lastGrowthWarn.ContainsKey($key)) { $last = $lastGrowthWarn[$key] }
                if (((Get-Date) - $last).TotalMinutes -ge 10) {
                    Write-Alert ("{0} (pid {1}) private memory grew {2} MB in the last {3} samples" -f $Name, $p.Id, [math]::Round($growth, 1), $GrowthWindow)
                    $lastGrowthWarn[$key] = Get-Date
                }
            }
        }
    }
    return $true
}

do {
    $samples++
    $found = 0
    foreach ($name in $ProcessNames) {
        if (Write-Sample -Name $name) { $found++ }
    }
    if ($found -eq 0) {
        Write-Host ("{0}: no game process is running" -f (Get-Date -Format "HH:mm:ss"))
    }
    elseif ($samples % 12 -eq 0) {
        Write-Host ("{0}: sampled {1} process group(s), CSV: {2}" -f (Get-Date -Format "HH:mm:ss"), $found, $CsvPath)
    }

    if ($Once) { break }
    Start-Sleep -Seconds $IntervalSec
} while (($DurationMin -le 0) -or (((Get-Date) - $start).TotalMinutes -lt $DurationMin))

if ($warned) { exit 1 }
exit 0
