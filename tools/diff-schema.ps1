param(
    [string]$SourceDir = "$PSScriptRoot\..\Server\shared\database",
    [string]$Instance  = "SQLEXPRESS",
    [string]$Database  = "KN_online"
)

$sqlcmd = "C:\Program Files\Microsoft SQL Server\Client SDK\ODBC\170\Tools\Binn\sqlcmd.exe"

# Live schema: table -> set of columns.
$rows = & $sqlcmd -S ".\$Instance" -E -d $Database -h -1 -W -s "|" -Q "SET NOCOUNT ON; SELECT TABLE_NAME, COLUMN_NAME FROM INFORMATION_SCHEMA.COLUMNS" 2>&1
$schema = @{}
foreach ($row in $rows) {
    $parts = $row -split "\|"
    if ($parts.Count -lt 2) { continue }
    $t = $parts[0].Trim().ToUpper()
    if (-not $schema.ContainsKey($t)) { $schema[$t] = New-Object System.Collections.Generic.HashSet[string] }
    [void] $schema[$t].Add($parts[1].Trim().ToUpper())
}

$report  = @()
$checked = 0

foreach ($file in Get-ChildItem -Path $SourceDir -Filter "*.h") {
    $table  = $null
    $cols   = @()
    $inCols = $false

    foreach ($line in Get-Content -Path $file.FullName) {
        $m = [regex]::Match($line, 'GetTableName\(\)[^_]*_T\("([^"]+)"\)')
        if ($m.Success) { $table = $m.Groups[1].Value.Trim().ToUpper(); continue }

        if ($line -match 'GetColumns\s*\(\s*\)') { $inCols = $true; continue }
        if (-not $inCols) { continue }

        $code = ($line -split '//')[0]
        # Column names live in adjacent string literals: _T("a, b, " "c").
        foreach ($lit in [regex]::Matches($code, '"([^"]*)"')) {
            foreach ($c in ($lit.Groups[1].Value -split ',')) {
                $c = $c.Trim().Trim('[', ']')
                if ($c) { $cols += $c.ToUpper() }
            }
        }
        if ($code -match ';\s*$') { $inCols = $false }
    }

    if (-not $table) { continue }
    $checked++

    if (-not $schema.ContainsKey($table)) {
        $report += [pscustomobject]@{ Table = $table; Issue = "TABLE MISSING"; Detail = "" }
        continue
    }

    $missing = $cols | Where-Object { -not $schema[$table].Contains($_) } | Select-Object -Unique
    if ($missing) {
        $report += [pscustomobject]@{ Table = $table; Issue = "MISSING COLUMNS"; Detail = ($missing -join ", ") }
    }
}

$report | Format-Table -AutoSize -Wrap | Out-String -Width 160 | Write-Host
Write-Host "Tables checked: $checked; problems: $($report.Count)"
