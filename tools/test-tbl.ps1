param([string]$Path)

$bytes = [System.IO.File]::ReadAllBytes($Path)
$len = [Math]::Min(64, $bytes.Length)

# Mirrors CN3TableBase<Type>::LoadFromFile: key_r=0x0418, c1=0x8041, c2=0x1804
$key_r = [uint16]0x0418
$c1 = [uint32]0x8041
$c2 = [uint32]0x1804

$out = New-Object byte[] $len
for ($i = 0; $i -lt $len; $i++) {
    $b = $bytes[$i]
    $out[$i] = [byte]($b -bxor ($key_r -shr 8))
    $key_r = [uint16]((([uint32]$b + [uint32]$key_r) * $c1 + $c2) -band 0xFFFF)
}

$count = [BitConverter]::ToInt32($out, 0)
Write-Host ("file    : " + (Split-Path $Path -Leaf))
Write-Host ("bytes   : " + $out.Length)
Write-Host ("first int (iDataTypeCount): " + $count)
Write-Host ("hex     : " + (($out | ForEach-Object { $_.ToString('X2') }) -join ' '))
