[CmdletBinding()]
param([ValidateSet('base','n16r8','n16r8-perf-min','n16r8-perf-none')] [string] $Profile = 'base')
$ErrorActionPreference = 'Stop'
$version = (Get-Content -Raw -LiteralPath (Join-Path $PSScriptRoot 'VERSION')).Trim()
$isPerf = $Profile -match '^n16r8(-perf-(min|none))$'
$imageVersion = if ($isPerf) { "$version$($Matches[1])" } else { $version }
$build = Join-Path $PSScriptRoot ".pio/build/totet-s3-$Profile"
$names = 'bootloader.bin','partitions.bin','firmware.bin'
foreach ($name in $names) {
    if (-not (Test-Path -LiteralPath (Join-Path $build $name) -PathType Leaf)) { throw "Build artifact missing: $name" }
}
$destination = Join-Path $PSScriptRoot "artifacts/firmware/$version/$Profile"
& python (Join-Path $PSScriptRoot 'scripts/verify_firmware.py') $Profile --output (Join-Path $destination 'verification.json')
if ($LASTEXITCODE) { throw 'Firmware verification failed. Rebuild the matching profile before packaging.' }
$hashes = [ordered]@{}
$lines = foreach ($name in $names) {
    $target = Join-Path $destination $name
    Copy-Item -LiteralPath (Join-Path $build $name) -Destination $target -Force
    $sha = (Get-FileHash -LiteralPath $target -Algorithm SHA256).Hash.ToLowerInvariant()
    $hashes[$name] = [ordered]@{ sha256 = $sha; bytes = (Get-Item -LiteralPath $target).Length }
    "$sha  $name"
}
[IO.File]::WriteAllLines((Join-Path $destination 'SHA256SUMS.txt'), [string[]]$lines, [Text.Encoding]::ASCII)
$manifest = [ordered]@{
    version = $imageVersion
    profile = $Profile
    target = 'esp32s3'
    platform = 'espressif32@6.12.0'
    framework = 'ESP-IDF 5.5.0'
    files = $hashes
    flash_offsets = [ordered]@{'bootloader.bin'='0x0000'; 'partitions.bin'='0x8000'; 'firmware.bin'='0x10000'}
}
[IO.File]::WriteAllText((Join-Path $destination 'manifest.json'), ($manifest | ConvertTo-Json -Depth 5) + "`n", [Text.UTF8Encoding]::new($false))
$release = Join-Path $PSScriptRoot 'artifacts/release'
New-Item -ItemType Directory -Path $release -Force | Out-Null
Compress-Archive -Path "$destination/*" -DestinationPath (Join-Path $release "totet-$version-$Profile.zip") -Force

