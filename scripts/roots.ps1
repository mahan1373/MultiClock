# Build the ESP32 Arduino 2.x CA bundle from PlatformIO's Mozilla/certifi roots.
param([string]$Pem = "$HOME\.platformio\penv\Lib\site-packages\certifi\cacert.pem")
$ErrorActionPreference = 'Stop'
$roots = [System.Security.Cryptography.X509Certificates.X509Certificate2Collection]::new()
$roots.ImportFromPemFile($Pem)
if ($roots.Count -lt 50) {throw "Incomplete CA file"}
$out = [IO.MemoryStream]::new()
function Write-BigEndian16([int]$value) {
  $out.WriteByte($value -shr 8)
  $out.WriteByte($value -band 255)
}
Write-BigEndian16 $roots.Count
foreach ($cert in ($roots | Sort-Object { [Convert]::ToHexString($_.SubjectName.RawData) })) {
  $name = $cert.SubjectName.RawData
  $key = $cert.PublicKey.ExportSubjectPublicKeyInfo()
  Write-BigEndian16 $name.Length
  Write-BigEndian16 $key.Length
  $out.Write($name)
  $out.Write($key)
}
[IO.File]::WriteAllBytes((Join-Path $PSScriptRoot '../roots.bin'),$out.ToArray())
$out.Dispose()
