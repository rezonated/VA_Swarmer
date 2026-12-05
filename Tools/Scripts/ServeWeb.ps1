# Copyright (c) 2026 Vanan Andreas.

# Serves the packaged Wasm game and starts the WebSocket relay that carries a browser's game traffic to the host over UDP.
#   .\ServeWeb.ps1            HTTPS and WSS on this PC's LAN address with the certificate from MakeLanCert.ps1
#   .\ServeWeb.ps1 -Local     HTTP and WS on 127.0.0.1 for Chrome on this PC (localhost counts as a secure page)
# Open the printed address in Chrome. The relay listens on port 8889 of the same address, where the game looks for it.
param(
    [string]$Address = "",
    [int]$Port = 8443,
    [switch]$Local
)

. $PSScriptRoot/SetupEnv.ps1

$python = Join-Path $enginePath "Engine\Binaries\ThirdParty\Python3\Win64\python.exe"
$web = Join-Path $enginePath "Engine\Platforms\Wasm\Build\Tools\web"
$root = Join-Path $projectRoot "Packaged\Wasm"
if (-not (Test-Path (Join-Path $root "index.html"))) { throw "No packaged Wasm game in $root. Run PackageGame.ps1 -Platform Wasm first." }

if ($Local) {
    $Address = "127.0.0.1"
    $tls = @()
    $allow = @("--allow", "127.0.0.0/8")
    $scheme = "http"
} else {
    $ip = if ($Address) { Get-NetIPAddress -AddressFamily IPv4 -IPAddress $Address } else {
        Get-NetIPAddress -AddressFamily IPv4 -InterfaceIndex (Get-NetIPConfiguration | Where-Object { $_.IPv4DefaultGateway -and $_.NetAdapter.Status -eq "Up" } |
            Select-Object -First 1).InterfaceIndex | Select-Object -First 1
    }
    if (-not $ip) { throw "No LAN address found. Pass -Address." }
    $Address = $ip.IPAddress
    $certDir = Join-Path $projectRoot "Saved\Certs"
    $cert = Join-Path $certDir "server.pem"
    $key = Join-Path $certDir "server.key.pem"
    if (-not (Test-Path $cert)) { throw "No certificate in $certDir. Run MakeLanCert.ps1 first." }
    $tls = @("--tls-cert", $cert, "--tls-key", $key)
    # The relay forwards only to the host's own subnet
    $bytes = ([System.Net.IPAddress]::Parse($Address)).GetAddressBytes()
    $mask = [uint32]([uint64]0xFFFFFFFF -shl (32 - $ip.PrefixLength) -band 0xFFFFFFFF)
    $value = ([uint32]$bytes[0] -shl 24) -bor ([uint32]$bytes[1] -shl 16) -bor ([uint32]$bytes[2] -shl 8) -bor [uint32]$bytes[3]
    $net = $value -band $mask
    $subnet = "{0}.{1}.{2}.{3}/{4}" -f (($net -shr 24) -band 255), (($net -shr 16) -band 255), (($net -shr 8) -band 255), ($net -band 255), $ip.PrefixLength
    $allow = @("--allow", $subnet)
    $scheme = "https"
}

# The wrapper runs the relay on the selector event loop, so a browser client can follow a host restart (see the wrapper)
$relayArgs = @("-I", (Join-Path $PSScriptRoot "ws_relay_selector.py"), (Join-Path $web "ws_relay.py"), "--bind", $Address, "--port", "8889") + $allow + $tls
# Start-Process joins the arguments with spaces without quoting them, and the engine path has spaces
$relay = Start-Process -FilePath $python -ArgumentList ($relayArgs | ForEach-Object { '"{0}"' -f $_ }) -PassThru -NoNewWindow
try {
    Write-Host "Game page: $($scheme)://$($Address):$Port/index.html"
    & $python -I (Join-Path $web "serve.py") --root $root --port $Port --bind $Address @tls
} finally {
    Stop-Process -Id $relay.Id -ErrorAction SilentlyContinue
}
