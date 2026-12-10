[CmdletBinding()]
param([ValidateSet('base', 'n16r8', 'n16r8-perf-min', 'n16r8-perf-none')] [string] $Profile = 'base')
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'scripts/Find-PlatformIO.ps1')
$pio = Find-PlatformIO
$installed = Get-PlatformIOInventory $pio
$envName = "totet-s3-$Profile"
$requiredPackages = @(
    'framework-espidf','toolchain-xtensa-esp-elf','toolchain-riscv32-esp','tool-cmake','tool-ninja',
    'toolchain-esp32ulp','tool-esp-rom-elfs','tool-mconf','tool-idf','tool-esptoolpy',
    'tool-xtensa-esp-elf-gdb','tool-riscv32-esp-elf-gdb'
)
$missing = @($requiredPackages | Where-Object { $_ -notin $installed.Packages })
if ('espressif32' -notin $installed.Platforms -or $missing.Count) {
    throw "PlatformIO cannot build using installed packages only. Missing: $($missing -join ', '). See docs/BUILD_GUIDE.md."
}
Push-Location $PSScriptRoot
try {
    & $pio run -e $envName
    if ($LASTEXITCODE) { throw "PlatformIO build failed ($LASTEXITCODE)." }
} finally {
    Pop-Location
}

