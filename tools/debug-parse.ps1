param([string]$File = "$PSScriptRoot\..\Server\shared\database\ItemExchangeSet.h")

$table = $null; $cols = @(); $inCols = $false
foreach ($line in Get-Content -Path $File) {
    $m = [regex]::Match($line, 'GetTableName\(\)[^_]*_T\("([^"]+)"\)')
    if ($m.Success) { $table = $m.Groups[1].Value.Trim().ToUpper(); Write-Host "table line -> $table"; continue }
    if ($line -match 'GetColumns\s*\(\s*\)') { $inCols = $true; Write-Host "inCols ON"; continue }
    if (-not $inCols) { continue }
    $code = ($line -split '//')[0]
    $found = [regex]::Matches($code, '_T\("([^"]*)"\)')
    Write-Host ("line: " + $code.Trim() + "  [lits=" + $found.Count + "]")
    foreach ($lit in $found) {
        foreach ($c in ($lit.Groups[1].Value -split ',')) {
            $c = $c.Trim().Trim('[', ']')
            if ($c) { $cols += $c.ToUpper() }
        }
    }
    if ($code -match ';\s*$') { $inCols = $false; Write-Host "inCols OFF" }
}
Write-Host "TOTAL COLS: $($cols.Count)"
Write-Host ($cols -join ", ")
