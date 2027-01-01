# Assina um arquivo com o certificado do dono. Nenhum segredo fica no repositório:
#   PLAYREC_CERT_THUMBPRINT  impressão digital de um certificado no repositório do Windows (ou token), ou
#   PLAYREC_CERT_PFX e PLAYREC_CERT_PASSWORD  arquivo .pfx e a senha
#   PLAYREC_TIMESTAMP_URL (opcional) e SIGNTOOL (opcional, caminho do signtool.exe)
# Sem certificado: avisa e sai sem assinar.
param([Parameter(Mandatory = $true)][string]$Arquivo)
$ErrorActionPreference = 'Stop'

if (-not $env:PLAYREC_CERT_THUMBPRINT -and -not $env:PLAYREC_CERT_PFX) {
    Write-Warning "sem certificado: $Arquivo NÃO foi assinado"
    exit 0
}
$signtool = $env:SIGNTOOL
if (-not $signtool) {
    $signtool = Get-ChildItem "${env:ProgramFiles(x86)}\Windows Kits\10\bin\*\x64\signtool.exe" -ErrorAction SilentlyContinue |
        Sort-Object FullName | Select-Object -Last 1 -ExpandProperty FullName
}
if (-not $signtool) { throw 'signtool.exe não encontrado (instale o Windows SDK ou defina SIGNTOOL)' }
$url = $env:PLAYREC_TIMESTAMP_URL
if (-not $url) { $url = 'http://timestamp.digicert.com' }

$argumentos = @('sign', '/fd', 'SHA256', '/tr', $url, '/td', 'SHA256', '/d', 'PlayRec DAW')
if ($env:PLAYREC_CERT_THUMBPRINT) {
    $argumentos += @('/sha1', $env:PLAYREC_CERT_THUMBPRINT)
} else {
    $argumentos += @('/f', $env:PLAYREC_CERT_PFX)
    if ($env:PLAYREC_CERT_PASSWORD) { $argumentos += @('/p', $env:PLAYREC_CERT_PASSWORD) }
}
& $signtool @argumentos $Arquivo
if ($LASTEXITCODE -ne 0) { throw "falha ao assinar $Arquivo" }
