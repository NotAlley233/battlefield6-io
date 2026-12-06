param(
    [string]$Configuration = "Release",
    [string]$Generator = "Visual Studio 18 2026"
)

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$build = Join-Path $root "build"

cmake -S $root -B $build -G $Generator -A x64
if ($LASTEXITCODE -ne 0) { throw "cmake configure failed" }

cmake --build $build --config $Configuration
if ($LASTEXITCODE -ne 0) { throw "cmake build failed" }

Write-Host ""
Write-Host "Built:"
Write-Host "  $build\app\$Configuration\bf6io_rebuild.exe"
Write-Host "  $build\core\$Configuration\bf6io_tests.exe"
Write-Host "  $build\inject\$Configuration\bf6io_payload_tests.exe"
