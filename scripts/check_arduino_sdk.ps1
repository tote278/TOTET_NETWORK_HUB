[CmdletBinding()]
param(
    [string] $ArduinoPackages = (Join-Path $env:LOCALAPPDATA 'Arduino15/packages/esp32'),
    [string] $SdkVersion = '3.3.12',
    [string] $CompilerVersion = '2601'
)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$sdk = Join-Path $ArduinoPackages "tools/esp32s3-libs/$SdkVersion"
$compiler = Join-Path $ArduinoPackages "tools/esp-x32/$CompilerVersion/bin/xtensa-esp32s3-elf-gcc.exe"
if (-not (Test-Path -LiteralPath $compiler -PathType Leaf)) { throw 'Arduino ESP32-S3 compiler is missing.' }
$out = Join-Path $root '.local/arduino-sdk-check'
New-Item -ItemType Directory -Path $out -Force | Out-Null
$generated = Join-Path $out 'totet_web_assets.c'
& python (Join-Path $PSScriptRoot 'embed_web.py') (Join-Path $root 'web') $generated
if ($LASTEXITCODE) { throw 'Asset generation failed.' }
$includes = @((Get-ChildItem -LiteralPath (Join-Path $root 'components') -Directory | ForEach-Object { Join-Path $_.FullName 'include' }) | Where-Object { Test-Path $_ })
$flags = @('-fsyntax-only', '-std=gnu17', '-Wall', '-Werror', '-Wno-unused-parameter', '-DESP_PLATFORM',
    '-I', (Join-Path $sdk 'dio_opi/include'), '-iprefix', ((Join-Path $sdk 'include').Replace('\','/') + '/'))
$flags += ((Get-Content -Raw -LiteralPath (Join-Path $sdk 'flags/includes')).Trim() -split '\s+')
foreach ($include in $includes) { $flags += @('-I', $include) }
$files = @((Get-ChildItem -LiteralPath (Join-Path $root 'components'),(Join-Path $root 'main') -Recurse -Filter '*.c').FullName) + $generated
foreach ($source in $files) {
    & $compiler @flags $source
    if ($LASTEXITCODE) { throw "Arduino ESP32-S3 SDK syntax check failed for $source" }
    Write-Host "PASS syntax $([IO.Path]::GetFileName($source))"
}

