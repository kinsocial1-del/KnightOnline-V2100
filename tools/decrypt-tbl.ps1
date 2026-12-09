param(
    [Parameter(Mandatory = $true)][string]$Path,
    [Parameter(Mandatory = $true)][string]$Out
)

$bytes = [System.IO.File]::ReadAllBytes($Path)
$key_r = [uint16]0x0418
$c1 = [uint32]0x8041
$c2 = [uint32]0x1804

for ($i = 0; $i -lt $bytes.Length; $i++) {
    $b = $bytes[$i]
    $bytes[$i] = [byte]($b -bxor ($key_r -shr 8))
    $key_r = [uint16]((([uint32]$b + [uint32]$key_r) * $c1 + $c2) -band 0xFFFF)
}

[System.IO.File]::WriteAllBytes($Out, $bytes)
Write-Host "decrypted $($bytes.Length) bytes -> $Out"
