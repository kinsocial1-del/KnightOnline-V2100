param(
    [string]$Configuration = "Release",
    [string]$Platform = "Win32"
)

$ErrorActionPreference = "Stop"
$root = $PSScriptRoot
$msbuild = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" `
    -latest -requires Microsoft.Component.MSBuild -find "MSBuild\**\Bin\MSBuild.exe" |
    Select-Object -First 1

if (-not $msbuild) { throw "MSBuild.exe not found. Install the Visual Studio C++ workload." }

# DirectX SDK (June 2010) ships d3dx9.h / dxerr.h which the client needs.
# It is extracted into external\DXSDK (Include + Lib) so no system install is required.
$dxsdk = Join-Path $root "external\DXSDK"
if (-not (Test-Path (Join-Path $dxsdk "Include\d3dx9.h"))) {
    throw "DirectX SDK headers missing at $dxsdk. Extract DXSDK_Jun10.exe's Include and Lib folders there."
}

# Set as an environment variable: the projects use $(DXSDK_DIR)include, so the value
# must keep its trailing backslash (a /p: argument loses it).
$env:DXSDK_DIR = "$dxsdk\"

& $msbuild (Join-Path $root "KnightOnline.sln") `
    "/p:Configuration=$Configuration" `
    "/p:Platform=$Platform" `
    "/p:PlatformToolset=v143" `
    /m /nologo /v:m

# Quest scripts are tracked outside bin/ so a clean build keeps them.
$questSrc = Join-Path $root "Server\Quests"
$questDst = Join-Path $root "Server\bin\$Configuration\Quests"
if (Test-Path $questSrc) {
    New-Item -ItemType Directory -Force -Path $questDst | Out-Null
    Copy-Item (Join-Path $questSrc "*.lua") $questDst -Force
}

exit $LASTEXITCODE
