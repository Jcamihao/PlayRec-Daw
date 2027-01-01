# Gera o manifesto assinado que o app procura na release (playrec-update.txt e .sig).
# A chave privada fica FORA do repositório: %USERPROFILE%\.playrec\release\update-key.bin (ou PLAYREC_UPDATE_KEY).
# Faça uma cópia dela num lugar seguro: sem ela, os apps já instalados não aceitam mais atualização.
#   assinar-release.ps1 -GerarChave                         cria a chave (uma vez) e grava core\UpdateKey.h
#   assinar-release.ps1 -Setup <exe> -Versao <x.y.z> [-Notas <txt>]
param(
    [switch]$GerarChave,
    [string]$Setup,
    [string]$Versao,
    [string]$Notas,
    [string]$Chave = $env:PLAYREC_UPDATE_KEY,
    [string]$Cabecalho = (Join-Path $PSScriptRoot '..\..\core\UpdateKey.h')
)
$ErrorActionPreference = 'Stop'
if (-not $Chave) { $Chave = Join-Path $env:USERPROFILE '.playrec\release\update-key.bin' }

function Publica([byte[]]$blob) { -join ($blob[8..71] | ForEach-Object { $_.ToString('x2') }) }

if ($GerarChave) {
    if (Test-Path -LiteralPath $Chave) {
        $blob = [IO.File]::ReadAllBytes($Chave)  # nunca sobrescreve
    } else {
        $p = New-Object Security.Cryptography.CngKeyCreationParameters
        $p.ExportPolicy = [Security.Cryptography.CngExportPolicies]::AllowPlaintextExport
        $nova = [Security.Cryptography.CngKey]::Create([Security.Cryptography.CngAlgorithm]::ECDsaP256, [NullString]::Value, $p)  # sem nome: não fica no Windows
        $blob = $nova.Export([Security.Cryptography.CngKeyBlobFormat]::EccPrivateBlob)
        New-Item -ItemType Directory -Force -Path (Split-Path -Parent $Chave) | Out-Null
        [IO.File]::WriteAllBytes($Chave, $blob)
    }
    $linhas = '#pragma once', '', '// Chave pública das atualizações (ECDSA P-256). Gerada por tools/installer/assinar-release.ps1.',
        'namespace daw::update {', "inline constexpr const char* publicKeyHex = `"$(Publica $blob)`";", '}  // namespace daw::update'
    [IO.File]::WriteAllText($Cabecalho, ($linhas -join "`n") + "`n")
    Write-Host "Chave privada: $Chave"
    return
}

if (-not $Setup -or -not $Versao) { throw 'informe -Setup e -Versao' }
$blob = [IO.File]::ReadAllBytes($Chave)
if ((Get-Content -LiteralPath $Cabecalho -Raw) -notmatch (Publica $blob)) {
    throw 'a chave privada não corresponde à chave pública do app (core\UpdateKey.h)'
}
$arquivo = Get-Item -LiteralPath $Setup
$linhas = @('playrec-update 1', "version=$Versao", "file=$($arquivo.Name)", "size=$($arquivo.Length)",
    "sha256=$((Get-FileHash -LiteralPath $Setup -Algorithm SHA256).Hash.ToLower())")
if ($Notas -and (Test-Path -LiteralPath $Notas)) {
    $linhas += Get-Content -LiteralPath $Notas -Encoding UTF8 | ForEach-Object { "notes=$_" }
}
$bytes = (New-Object Text.UTF8Encoding $false).GetBytes(($linhas -join "`n") + "`n")
$manifesto = Join-Path $arquivo.DirectoryName 'playrec-update.txt'
[IO.File]::WriteAllBytes($manifesto, $bytes)
$chaveCng = [Security.Cryptography.CngKey]::Import($blob, [Security.Cryptography.CngKeyBlobFormat]::EccPrivateBlob)
$ecdsa = New-Object Security.Cryptography.ECDsaCng $chaveCng
$ecdsa.HashAlgorithm = [Security.Cryptography.CngAlgorithm]::Sha256
[IO.File]::WriteAllText("$manifesto.sig", [Convert]::ToBase64String($ecdsa.SignData($bytes)))
Write-Host "Manifesto assinado: $manifesto (e .sig)"
