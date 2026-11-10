param(
    [string]$Dependencies = (Join-Path $PSScriptRoot '../VoltageV3-dependencies'),
    [string]$Sdk = (Join-Path $PSScriptRoot '../RocketSpawnerSRC/SDK')
)

$ErrorActionPreference = 'Stop'
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio/Installer/vswhere.exe'
$msbuild = & $vswhere -latest -products '*' -requires Microsoft.Component.MSBuild -find 'MSBuild/Current/Bin/MSBuild.exe' | Select-Object -First 1
if (-not $msbuild) { throw 'Visual Studio Build Tools with MSBuild is required.' }

$dependenciesPath = (Resolve-Path -LiteralPath $Dependencies).Path
$installed = Join-Path $dependenciesPath 'installed/x64-windows-static'
if (@('lib/libcurl.lib', 'lib/libcurlpp.lib', 'lib/zs.lib') | Where-Object { -not (Test-Path -LiteralPath (Join-Path $installed $_)) }) {
    & (Join-Path $dependenciesPath 'vcpkg.exe') install curl curlpp zlib --triplet x64-windows-static
    if ($LASTEXITCODE -ne 0) { throw 'Voltage dependencies did not install.' }
}

$sdkDestination = Join-Path $PSScriptRoot 'RLSDK'
if (-not (Test-Path -LiteralPath (Join-Path $sdkDestination 'SdkHeaders.hpp'))) {
    foreach ($name in @('GameDefines.cpp', 'GameDefines.hpp', 'SdkHeaders.hpp', 'SDK_HEADERS')) {
        Copy-Item -LiteralPath (Join-Path $Sdk $name) -Destination $sdkDestination -Recurse
    }
}

& $msbuild (Join-Path $PSScriptRoot 'Voltage.sln') /m /p:Configuration=Release /p:Platform=x64 "/p:VoltageDeps=$installed"
if ($LASTEXITCODE -ne 0) { throw 'Voltage V3 Release x64 failed to build.' }
