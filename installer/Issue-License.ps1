# PowerShell 7. Run on the issuer's computer only. Never distribute the PFX.
param(
    [Parameter(Mandatory)][string]$Pfx,
    [string]$Hardware,
    [datetime]$Expiry,
    [string]$Cafe,
    [switch]$CreateIssuer
)
$ErrorActionPreference = 'Stop'
$password = Read-Host 'Issuer PFX password' -AsSecureString
if (!$password.Length) { throw "Password required" }
if ($CreateIssuer) {
    $signer = [Security.Cryptography.ECDsa]::Create([Security.Cryptography.ECCurve+NamedCurves]::nistP256)
    $req = [Security.Cryptography.X509Certificates.CertificateRequest]::new(
        'CN=Javan License Issuer', $signer, [Security.Cryptography.HashAlgorithmName]::SHA256)
    $cert = $req.CreateSelfSigned([DateTimeOffset]::UtcNow.AddMinutes(-1), [DateTimeOffset]::UtcNow.AddYears(10))
    $stream = [IO.File]::Open($Pfx, [IO.FileMode]::CreateNew)
    try {
        $raw = $cert.Export([Security.Cryptography.X509Certificates.X509ContentType]::Pfx, $password)
        $stream.Write($raw, 0, $raw.Length)
    } finally { $stream.Dispose() }
    $q = $signer.ExportParameters($false).Q
    [Convert]::ToHexString([byte[]]($q.X + $q.Y))
    return
}
if ($Hardware -cnotmatch '^[0-9a-f]{64}$' -or !$Expiry -or !$Cafe.Trim() -or $Cafe.Length -gt 120) {
    throw "Specify Hardware, Expiry and Cafe"
}
$cert = [Security.Cryptography.X509Certificates.X509Certificate2]::new(
    $Pfx, $password, [Security.Cryptography.X509Certificates.X509KeyStorageFlags]::EphemeralKeySet)
$signer = [Security.Cryptography.X509Certificates.ECDsaCertificateExtensions]::GetECDsaPrivateKey($cert)
$date = $Expiry.ToString("yyyy-MM-dd", [Globalization.CultureInfo]::InvariantCulture)
$body = [Text.Encoding]::UTF8.GetBytes("JAVAN2|$Hardware|$date|$Cafe")
$sig = $signer.SignData($body, [Security.Cryptography.HashAlgorithmName]::SHA256,
    [Security.Cryptography.DSASignatureFormat]::IeeeP1363FixedFieldConcatenation)
[Convert]::ToBase64String($body) + "." + [Convert]::ToBase64String($sig)
