param(
    [string]$Configuration = "Release",
    [string]$Platform = "Win32"
)

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot

$msbuild = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" `
    -latest -requires Microsoft.Component.MSBuild -find "MSBuild\**\Bin\MSBuild.exe" |
    Select-Object -First 1
if (-not $msbuild) { throw "MSBuild.exe not found." }

$env:DXSDK_DIR = (Join-Path $root "external\DXSDK") + "\"

& $msbuild (Join-Path $root "Client\WarFare\WarFare.vcxproj") `
    "/p:Configuration=$Configuration" `
    "/p:Platform=$Platform" `
    "/p:PlatformToolset=v143" `
    "/p:GenerateMapFile=true" `
    /m /nologo /v:m

exit $LASTEXITCODE
