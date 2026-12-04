# Copyright (c) 2026 Vanan Andreas.
#Requires -Version 7

# Makes a local root certificate and a server certificate for this PC's LAN address, so Chrome on another LAN machine opens
# the game page over HTTPS and the relay over WSS without a warning. The files go to Saved\Certs, which git ignores:
#   VA_Swarmer_LAN_Root.cer   import once on each client machine into "Trusted Root Certification Authorities"
#   server.pem, server.key.pem   the certificate chain and private key for serve.py and ws_relay.py (ServeWeb.ps1)
# -TrustOnThisPC also adds the root to this user's trusted roots, for Chrome on the host PC. Windows asks to confirm.
param(
    [string]$Address = "",
    [switch]$TrustOnThisPC
)

$projectRoot = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$certDir = Join-Path $projectRoot "Saved\Certs"
New-Item -ItemType Directory -Force $certDir | Out-Null

if (-not $Address) {
    $Address = (Get-NetIPConfiguration | Where-Object { $_.IPv4DefaultGateway -and $_.NetAdapter.Status -eq "Up" } |
        Select-Object -First 1).IPv4Address.IPAddress
}
if (-not $Address) { throw "No LAN address found. Pass -Address." }
$hostName = [System.Net.Dns]::GetHostName()

$root = New-SelfSignedCertificate -Type Custom -Subject "CN=VA_Swarmer LAN Root ($hostName)" -KeyUsage CertSign, CRLSign, DigitalSignature `
    -KeyAlgorithm RSA -KeyLength 2048 -HashAlgorithm SHA256 -NotAfter (Get-Date).AddYears(2) -CertStoreLocation Cert:\CurrentUser\My `
    -TextExtension @("2.5.29.19={critical}{text}ca=true&pathlength=0")
$server = New-SelfSignedCertificate -Type Custom -Subject "CN=$hostName" -Signer $root -KeyExportPolicy Exportable `
    -KeyAlgorithm RSA -KeyLength 2048 -HashAlgorithm SHA256 -NotAfter (Get-Date).AddDays(397) -CertStoreLocation Cert:\CurrentUser\My `
    -TextExtension @("2.5.29.17={text}IPAddress=$Address&DNS=$hostName&DNS=localhost", "2.5.29.37={text}1.3.6.1.5.5.7.3.1")

# A key marked exportable exports only encrypted, so it goes through an encrypted PKCS#8 copy to reach plain PEM
$password = [Guid]::NewGuid().ToString()
$pbe = [System.Security.Cryptography.PbeParameters]::new([System.Security.Cryptography.PbeEncryptionAlgorithm]::Aes256Cbc,
    [System.Security.Cryptography.HashAlgorithmName]::SHA256, 100000)
$encrypted = [System.Security.Cryptography.X509Certificates.RSACertificateExtensions]::GetRSAPrivateKey($server).ExportEncryptedPkcs8PrivateKey($password, $pbe)
$key = [System.Security.Cryptography.RSA]::Create()
$read = 0
$key.ImportEncryptedPkcs8PrivateKey($password, $encrypted, [ref]$read)

Set-Content -Path (Join-Path $certDir "server.pem") -Value ($server.ExportCertificatePem() + "`n" + $root.ExportCertificatePem()) -NoNewline
Set-Content -Path (Join-Path $certDir "server.key.pem") -Value $key.ExportPkcs8PrivateKeyPem() -NoNewline
$rootFile = Join-Path $certDir "VA_Swarmer_LAN_Root.cer"
[IO.File]::WriteAllBytes($rootFile, $root.Export([System.Security.Cryptography.X509Certificates.X509ContentType]::Cert))

# The store copies were only needed to sign and export
Remove-Item -Path "Cert:\CurrentUser\My\$($server.Thumbprint)"
Remove-Item -Path "Cert:\CurrentUser\My\$($root.Thumbprint)" -DeleteKey

if ($TrustOnThisPC) { Import-Certificate -FilePath $rootFile -CertStoreLocation Cert:\CurrentUser\Root | Out-Null }

Write-Host "Server certificate for $Address and $hostName in $certDir"
Write-Host "Import $rootFile on each client machine into Trusted Root Certification Authorities."
