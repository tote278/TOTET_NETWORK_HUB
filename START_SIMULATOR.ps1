[CmdletBinding()]
param([ValidateRange(1024,65535)] [int] $Port = 8765, [string] $State)
$ErrorActionPreference = 'Stop'
Push-Location $PSScriptRoot
try {
    & python -c 'import flask'
    if ($LASTEXITCODE) { throw 'Flask is missing. See README.md.' }
    $simulatorArgs = @('-m', 'simulator.app', '--port', $Port)
    if ($State) { $simulatorArgs += @('--state', $State) }
    Write-Host "TOTET Network Hub - http://127.0.0.1:$Port/"
    & python @simulatorArgs
    if ($LASTEXITCODE) { throw "Simulator exited ($LASTEXITCODE)." }
} finally { Pop-Location }

