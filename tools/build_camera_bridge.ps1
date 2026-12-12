$ErrorActionPreference = 'Stop'
$project = Split-Path -Parent $PSScriptRoot
$artifact = Join-Path $project 'artifacts/release/TOTET_CAMERA_BRIDGE.exe'
$bundle = Join-Path $project '.local/one-click-bundle.zip'
[void](New-Item -ItemType Directory -Force (Split-Path -Parent $bundle), (Split-Path -Parent $artifact))
$files = @(
    (Join-Path $PSScriptRoot 'camera_bridge.py'),
    (Join-Path $PSScriptRoot 'one_click_camera.py'),
    (Join-Path $PSScriptRoot 'one_click_camera.html'),
    (Join-Path $PSScriptRoot 'one_click_camera.js'),
    (Join-Path $PSScriptRoot 'one_click_camera.css'),
    (Join-Path $project 'web/css/dashboard.css'),
    (Join-Path $project 'models/catalog/MODEL_CATALOG.json')
)
Compress-Archive -LiteralPath $files -DestinationPath $bundle -Force
$compiler = Join-Path $env:WINDIR 'Microsoft.NET/Framework64/v4.0.30319/csc.exe'
& $compiler /nologo /target:winexe /optimize+ /reference:System.Windows.Forms.dll /reference:System.IO.Compression.dll /reference:System.IO.Compression.FileSystem.dll "/resource:$bundle,camera_bridge.zip" "/out:$artifact" (Join-Path $PSScriptRoot 'camera_bridge_launcher.cs')
if ($LASTEXITCODE) { throw 'Camera Bridge executable build failed.' }
Get-FileHash -LiteralPath $artifact
