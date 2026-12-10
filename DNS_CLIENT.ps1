[CmdletBinding(SupportsShouldProcess = $true, ConfirmImpact = 'High')]
param(
    [ValidateSet('Status','Apply','Router','Reset')][string] $Action = 'Status',
    [uint32] $InterfaceIndex,
    [switch] $RestoreIpv6Dns,
    [ipaddress] $HubAddress,
    [string] $ReportPath
)
$ErrorActionPreference = 'Stop'

function Find-TotetHub {
    $raw = (& curl.exe --noproxy '*' --max-time 5 --silent --fail --write-out "`n%{remote_ip}" `
        'http://totet-hub.local/api/v1/auth/session') -join "`n"
    if ($LASTEXITCODE) { throw 'Unable to reach totet-hub.local.' }
    $split = $raw.LastIndexOf("`n")
    if ($split -lt 1) { throw 'Missing firmware response.' }
    $session = $raw.Substring(0,$split) | ConvertFrom-Json
    $hubAddress = [System.Net.IPAddress]::None
    $address = $raw.Substring($split+1).Trim()
    if ($session.mode -ne 'firmware' -or $session.setup_required -or
        -not [System.Net.IPAddress]::TryParse($address,[ref] $hubAddress) -or
        $hubAddress.AddressFamily -ne [System.Net.Sockets.AddressFamily]::InterNetwork -or $hubAddress.ToString() -ne $address) {
        throw 'Expected a provisioned TOTET IPv4 address.'
    }
    $address
}

if ($RestoreIpv6Dns -and $Action -ne 'Reset') { throw '-RestoreIpv6Dns requires Reset.' }
if ($HubAddress -and ($Action -ne 'Status' -or $HubAddress.AddressFamily -ne [System.Net.Sockets.AddressFamily]::InterNetwork)) {
    throw '-HubAddress accepts an IPv4 address in Status mode only.'
}
$hub = if ($Action -eq 'Apply') { Find-TotetHub }
elseif ($Action -eq 'Status') {
    if ($HubAddress) { $HubAddress.ToString() }
    else { try { Find-TotetHub } catch { $null } }
}
if (-not $InterfaceIndex) {
    if ($hub) {
        $route = Find-NetRoute -RemoteIPAddress $hub | Where-Object { $_.PSObject.Properties['NextHop'] } | Select-Object -First 1
        if (-not $route -or $route.NextHop -ne '0.0.0.0') { throw 'Hub needs to be on the directly connected network.' }
        $InterfaceIndex = $route.InterfaceIndex
    } elseif ($Action -eq 'Status') {
        $adapterCandidate = Get-NetIPConfiguration | Where-Object { $_.IPv4DefaultGateway } | Select-Object -First 1
        if (-not $adapterCandidate) { throw 'No interface has an IPv4 default gateway. Specify -InterfaceIndex.' }
        $InterfaceIndex = $adapterCandidate.InterfaceIndex
    } else { throw 'Specify -InterfaceIndex for the selected adapter.' }
}
$adapter = Get-NetIPConfiguration -InterfaceIndex $InterfaceIndex
$ipv4Settings = Get-DnsClientServerAddress -InterfaceIndex $InterfaceIndex -AddressFamily IPv4
if ($Action -eq 'Apply') {
    $route = Find-NetRoute -RemoteIPAddress $hub | Where-Object { $_.PSObject.Properties['NextHop'] } | Select-Object -First 1
    if (-not $route -or $route.InterfaceIndex -ne $InterfaceIndex -or $route.NextHop -ne '0.0.0.0') { throw 'Selected adapter cannot reach the Hub directly.' }
    $answer = Resolve-DnsName example.com -Server $hub -Type A -DnsOnly -QuickTimeout
    if (-not ($answer | Where-Object { $_.IPAddress })) { throw 'Hub did not return a positive DNS answer.' }
    if ($PSCmdlet.ShouldProcess($adapter.InterfaceAlias,"Use $hub for DNS")) {
        Set-DnsClientServerAddress -InputObject $ipv4Settings -ServerAddresses $hub
    }
} elseif ($Action -eq 'Router') {
    $router = $adapter.IPv4DefaultGateway.NextHop | Select-Object -First 1
    if (-not $router) { throw 'Selected adapter has no IPv4 gateway.' }
    if (-not (Resolve-DnsName example.com -Server $router -Type A -DnsOnly -QuickTimeout | Where-Object { $_.IPAddress })) {
        throw 'The router did not answer the DNS test.'
    }
    if ($PSCmdlet.ShouldProcess($adapter.InterfaceAlias,"Temporarily use the router ($router) for IPv4 DNS")) {
        Set-DnsClientServerAddress -InputObject $ipv4Settings -ServerAddresses $router
        Clear-DnsClientCache
    }
} elseif ($Action -eq 'Reset') {
    if ($PSCmdlet.ShouldProcess($adapter.InterfaceAlias,'Restore DNS addresses supplied by DHCP')) {
        Set-DnsClientServerAddress -InputObject $ipv4Settings -ResetServerAddresses
        if ($RestoreIpv6Dns) {
            Set-NetIPInterface -InterfaceIndex $InterfaceIndex -AddressFamily IPv6 -Dhcp Enabled
            & netsh.exe interface ipv6 set interface "interface=$InterfaceIndex" rabaseddnsconfig=enabled | Out-Null
            if ($LASTEXITCODE) { throw 'Could not restore router-advertised IPv6 DNS.' }
            $ipv6Settings = Get-DnsClientServerAddress -InterfaceIndex $InterfaceIndex -AddressFamily IPv6
            Set-DnsClientServerAddress -InputObject $ipv6Settings -ResetServerAddresses
        }
        Clear-DnsClientCache
    }
}

$servers = @(Get-DnsClientServerAddress -InterfaceIndex $InterfaceIndex | ForEach-Object { $_.ServerAddresses })
$defaultResolver = $null
if ($hub -or $Action -eq 'Status') {
    $line = & cmd.exe /d /c 'nslookup.exe -timeout=2 -retry=1 example.com 2>NUL' |
        Select-String '^Address:\s*([0-9a-f:.%]+)\s*$' | Select-Object -First 1
    if ($line) { $defaultResolver = $line.Matches[0].Groups[1].Value }
}
$health = if ($Action -eq 'Status') {
    $gateway = $adapter.IPv4DefaultGateway.NextHop | Select-Object -First 1
    function Test-Resolver([string] $server) {
        if (-not $server) { return $null }
        try {
            return [bool](Resolve-DnsName www.google.com -Server $server -Type A -DnsOnly -NoHostsFile -QuickTimeout `
                -ErrorAction Stop | Where-Object IPAddress)
        } catch { return $false }
    }
    [ordered]@{ gateway = $gateway; gatewayAnswers = (Test-Resolver $gateway); hubAnswers = (Test-Resolver $hub) }
}
$diagnosis = [ordered]@{
    schema = 'totet-windows-dns-v1'
    capturedAt = [DateTimeOffset]::Now.ToString('o')
    hub = $hub
    interfaceIndex = $InterfaceIndex
    configured = $servers
    defaultResolver = $defaultResolver
    health = $health
}
$output = $diagnosis | ConvertTo-Json -Depth 3
if ($ReportPath) { [IO.File]::WriteAllText($ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($ReportPath), $output + "`n", [Text.UTF8Encoding]::new($false)) }
$output
