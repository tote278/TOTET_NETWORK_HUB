function Find-PlatformIO {
    $command = Get-Command pio -CommandType Application -ErrorAction SilentlyContinue
    if ($command) { return $command.Source }
    $coreDir = if ($env:PLATFORMIO_CORE_DIR) { $env:PLATFORMIO_CORE_DIR } else { Join-Path $env:USERPROFILE '.platformio' }
    $embedded = Join-Path $coreDir 'penv/Scripts/pio.exe'
    if (Test-Path -LiteralPath $embedded -PathType Leaf) { return $embedded }
    throw 'PlatformIO Core was not found. Open the PlatformIO terminal in VS Code.'
}

function Get-PlatformIOInventory([string] $Pio) {
    $previous = $env:PYTHONIOENCODING
    $env:PYTHONIOENCODING = 'utf-8'
    try {
        $data = & $Pio system info --json-output | ConvertFrom-Json
        if ($LASTEXITCODE) { throw 'PlatformIO inventory failed.' }
        $core = $data.core_dir.value
        if (-not $core) {
            $core = if ($env:PLATFORMIO_CORE_DIR) { $env:PLATFORMIO_CORE_DIR } else { Join-Path $env:USERPROFILE '.platformio' }
        }
        $packages = (Get-ChildItem -LiteralPath (Join-Path $core 'packages') -Directory -ErrorAction SilentlyContinue).Name
        $platforms = (Get-ChildItem -LiteralPath (Join-Path $core 'platforms') -Directory -ErrorAction SilentlyContinue).Name
        [pscustomobject]@{ CoreDir = $core; Packages = $packages; Platforms = $platforms }
    } finally {
        $env:PYTHONIOENCODING = $previous
    }
}

