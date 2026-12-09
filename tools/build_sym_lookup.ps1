$ErrorActionPreference = "Stop"
$msvc = "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Tools\MSVC\14.44.35207"
$sdk  = "C:\Program Files (x86)\Windows Kits\10"
$sdkVer = "10.0.26100.0"
$here = Join-Path (Split-Path -Parent $PSScriptRoot) "tools"
if (-not (Test-Path (Join-Path $here "sym_lookup.cpp"))) { $here = $PSScriptRoot }

Push-Location $here
try {
    & "$msvc\bin\Hostx86\x86\cl.exe" /nologo /EHsc /MD /O2 `
        /I"$msvc\include" /I"$sdk\Include\$sdkVer\ucrt" /I"$sdk\Include\$sdkVer\um" /I"$sdk\Include\$sdkVer\shared" `
        sym_lookup.cpp /link `
        /LIBPATH:"$msvc\lib\x86" /LIBPATH:"$sdk\Lib\$sdkVer\ucrt\x86" /LIBPATH:"$sdk\Lib\$sdkVer\um\x86" `
        dbghelp.lib user32.lib kernel32.lib /out:sym_lookup.exe
    Write-Host "cl exit: $LASTEXITCODE"
    exit $LASTEXITCODE
}
finally {
    Pop-Location
}
