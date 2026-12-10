[CmdletBinding()]
param(
    [Parameter(Mandatory)] [ValidatePattern('^COM[1-9][0-9]*$')] [string] $Port,
    [Parameter(Mandatory)] [ValidateSet('base','n16r8')] [string] $Profile
)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'scripts/Find-PlatformIO.ps1')
$pio = Find-PlatformIO
$inventory = Get-PlatformIOInventory $pio
$portList = & $pio device list --json-output | ConvertFrom-Json
if ($LASTEXITCODE -or $Port -notin $portList.port) { throw 'The selected serial port was not found by PlatformIO.' }
$envName = "totet-s3-$Profile"
$build = Join-Path $PSScriptRoot ".pio/build/$envName"
foreach ($name in 'firmware.bin','bootloader.bin','partitions.bin') {
    if (-not (Test-Path -LiteralPath (Join-Path $build $name) -PathType Leaf)) { throw "Build artifact missing: $name" }
}
$espTool = Join-Path $inventory.CoreDir 'packages/tool-esptoolpy/esptool.py'
if (-not (Test-Path -LiteralPath $espTool -PathType Leaf)) { throw 'The existing PlatformIO esptool package was not found.' }
$pioPython = Join-Path (Split-Path $pio -Parent) 'python.exe'
Write-Host 'The next step connects to the board bootloader and reads its chip and Flash ID.'
if ((Read-Host "Type CHECK $Port to identify the board") -cne "CHECK $Port") { return }
$details = & $pioPython $espTool --chip esp32s3 --port $Port flash_id
if ($LASTEXITCODE) { throw 'Chip identification failed.' }
$details | Write-Host
$info = $details -join [Environment]::NewLine
$flashMatch = [regex]::Match($info, 'Detected flash size:\s*(\d+)MB')
$required = if ($Profile -eq 'n16r8') { 16 } else { 4 }
if ($info -notmatch 'Chip is ESP32-S3' -or -not $flashMatch.Success -or [int]$flashMatch.Groups[1].Value -lt $required) {
    throw "Could not confirm ESP32-S3 with Flash of at least ${required}MB."
}
if ($Profile -eq 'n16r8' -and (Read-Host 'Type N16R8 after checking the board/module label for octal PSRAM') -cne 'N16R8') { return }
Write-Host "Upload will write bootloader, partition table and application on $Port."
if ((Read-Host "Type FLASH $Port $Profile to authorize the write") -cne "FLASH $Port $Profile") { return }
Push-Location $PSScriptRoot
try {
    & $pio run -e $envName -t upload --upload-port $Port
    if ($LASTEXITCODE) { throw 'PlatformIO upload failed.' }
} finally { Pop-Location }

