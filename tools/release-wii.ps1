[CmdletBinding()]
param([switch]$PackageOnly)

$ErrorActionPreference = 'Stop'
$project = Split-Path -Parent $PSScriptRoot
$app = Join-Path $project 'apps/wrs-mini-simulator'
[xml]$metadata = Get-Content -LiteralPath (Join-Path $app 'meta.xml') -Raw
$version = $metadata.SelectSingleNode('/app/version').InnerText
$output = Join-Path $project 'build'
$archive = Join-Path $output "WiiRS-MiNI-$version-Wii.zip"

if (!$PackageOnly) {
    wsl.exe --cd $project --exec bash ./tools/build-wsl.sh
    if ($LASTEXITCODE -ne 0) { throw 'Wii build failed.' }
}

$null = New-Item -ItemType Directory -Force -Path $output
$packager = Join-Path $PSScriptRoot 'package_wii.py'
if (Get-Command py.exe -ErrorAction SilentlyContinue) {
    py.exe -3 $packager $app $archive --overwrite
} elseif (Get-Command python.exe -ErrorAction SilentlyContinue) {
    python.exe $packager $app $archive --overwrite
} elseif (Test-Path -LiteralPath 'C:\Python314\python.exe') {
    & 'C:\Python314\python.exe' $packager $app $archive --overwrite
} else {
    throw 'Python 3 is required to package the Wii release.'
}
if ($LASTEXITCODE -ne 0) { throw 'Wii packaging failed.' }
