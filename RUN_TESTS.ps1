[CmdletBinding()]
param([switch] $Native, [switch] $Browser, [string] $WslDistribution = 'Ubuntu-24.04')
$ErrorActionPreference = 'Stop'
Push-Location $PSScriptRoot
try {
    & python -W error::ResourceWarning -m unittest discover -s tests -p 'test_*.py' -v
    if ($LASTEXITCODE) { throw 'Python tests failed.' }
    if ($Native) {
        & wsl -d $WslDistribution -- bash scripts/test_dns_native.sh
        if ($LASTEXITCODE) { throw 'DNS native suite failed.' }
    }
    if ($Browser) {
        & node tests/browser_smoke.mjs
        if ($LASTEXITCODE) { throw 'Browser test failed.' }
    }
} finally { Pop-Location }

