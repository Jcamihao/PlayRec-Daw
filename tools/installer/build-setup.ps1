# Compila o app (se preciso), monta a pasta do instalador, assina (com certificado) e gera o Setup.exe.
param([switch]$SemBuild)
$ErrorActionPreference = 'Stop'
$raiz = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
$saida = Join-Path $raiz 'build\installer'
$stage = Join-Path $saida 'stage'
$cache = Join-Path $saida 'cache'
$release = Join-Path $raiz 'build\PlayRecDAW_artefacts\Release'
$exe = Join-Path $release 'PlayRecDAW.exe'

if (-not ((Get-Content (Join-Path $raiz 'CMakeLists.txt') -Raw) -match 'project\(daw VERSION ([0-9.]+)')) { throw 'versão não achada no CMakeLists.txt' }
$versao = $Matches[1]

$iscc = @($env:ISCC,
    "$env:LOCALAPPDATA\Programs\Inno Setup 6\ISCC.exe",
    "${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe",
    "$env:ProgramFiles\Inno Setup 6\ISCC.exe") | Where-Object { $_ -and (Test-Path $_) } | Select-Object -First 1
if (-not $iscc) { throw 'Inno Setup não encontrado. Instale: winget install -e --id JRSoftware.InnoSetup' }

if (-not $SemBuild) {
    # Exe em uso não pode ser regravado, mas pode ser renomeado. Nenhum processo é fechado.
    if (Test-Path $exe) {
        try { [IO.File]::Open($exe, 'Open', 'ReadWrite', 'None').Close() }
        catch {
            $n = 1
            while (Test-Path (Join-Path $release "PlayRecDAW-anterior$n.exe")) { $n++ }
            Rename-Item $exe "PlayRecDAW-anterior$n.exe"
        }
    }
    $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    $vs = & $vswhere -latest -products * -property installationPath
    if (-not $vs) { throw 'Visual Studio Build Tools não encontrado' }
    $asio = ''
    if ($env:DAW_ASIO_SDK_DIR) { $asio = "-DDAW_ASIO=ON -DDAW_ASIO_SDK_DIR=`"$($env:DAW_ASIO_SDK_DIR -replace '\\', '/')`"" }
    $lote = Join-Path $env:TEMP "playrec-build-$PID.bat"
    Set-Content $lote -Encoding oem -Value @(
        '@echo off',
        "call `"$vs\Common7\Tools\VsDevCmd.bat`" -arch=amd64",
        "cd /d `"$raiz`"",
        "cmake -S . -B build $asio || exit /b 1",
        'cmake --build build --config Release --target PlayRecDAW -- /m || exit /b 1')
    & cmd.exe /c $lote
    $codigo = $LASTEXITCODE
    Remove-Item $lote
    if ($codigo -ne 0) { throw 'o build falhou' }
}
if (-not (Test-Path $exe)) { throw "não achei $exe" }

if (Test-Path $stage) { Remove-Item $stage -Recurse -Force }
foreach ($pasta in 'tools\stems\vendor\models\bs_roformer', 'tools\stems\vendor\models\mdx23c', 'instalador', 'licencas') {
    New-Item -ItemType Directory -Force -Path (Join-Path $stage $pasta) | Out-Null
}
New-Item -ItemType Directory -Force -Path $cache | Out-Null
function Copiar($origem, $destino) { Copy-Item -LiteralPath (Join-Path $raiz $origem) -Destination (Join-Path $stage $destino) }

Copy-Item $exe (Join-Path $stage 'PlayRecDAW.exe')
foreach ($f in 'separar_stems.py', 'separate.py', 'roformer.py', 'fission.py', 'detalhar.py', 'wav_io.py', 'baixar_modelos.py', 'LICENSE-stem-machine.txt', 'LICENSE-stem-fission.txt', 'LICENSE-PupuM2D.txt') {
    Copiar "tools\stems\$f" 'tools\stems'
}
foreach ($f in 'README.md', 'mel_bank_44100_2048_60.npy', 'LICENSE-BS-RoFormer.txt', 'LICENSE-Music-Source-Separation-Training.txt', 'LICENSE-mdxnet-infer.txt') {
    Copiar "tools\stems\vendor\$f" 'tools\stems\vendor'
}
foreach ($f in '__init__.py', 'attend.py', 'mel_band_roformer.py', 'bs_roformer.py') {
    Copiar "tools\stems\vendor\models\bs_roformer\$f" 'tools\stems\vendor\models\bs_roformer'
}
foreach ($f in '__init__.py', 'model.py') { Copiar "tools\stems\vendor\models\mdx23c\$f" 'tools\stems\vendor\models\mdx23c' }
foreach ($f in 'instalar-stems.ps1', 'requisitos-cpu.txt', 'requisitos-cuda.txt') { Copiar "tools\installer\$f" 'instalador' }

$licencas = @{
    'tools\installer\AVISOS-DE-TERCEIROS.txt'                          = 'AVISOS-DE-TERCEIROS.txt'
    'third_party\JUCE\LICENSE.md'                                       = 'JUCE.md'
    'third_party\tracktion_engine\LICENSE.md'                           = 'tracktion_engine.md'
    'third_party\NeuralAmpModelerCore\LICENSE'                          = 'NeuralAmpModelerCore.txt'
    'third_party\NeuralAmpModelerCore\Dependencies\eigen\COPYING.MPL2'  = 'Eigen-MPL2.txt'
    'tools\stems\LICENSE-stem-machine.txt'                              = 'Stem-Machine.txt'
    'tools\stems\LICENSE-stem-fission.txt'                              = 'Stem-Fission.txt'
    'tools\stems\LICENSE-PupuM2D.txt'                                   = 'PupuM2D.txt'
    'tools\stems\vendor\LICENSE-BS-RoFormer.txt'                        = 'BS-RoFormer.txt'
    'tools\stems\vendor\LICENSE-mdxnet-infer.txt'                       = 'mdxnet-infer.txt'
    'tools\stems\vendor\LICENSE-Music-Source-Separation-Training.txt'   = 'Music-Source-Separation-Training.txt'
    'assets\fonts\OFL-Archivo.txt'                                       = 'OFL-Archivo.txt'
    'assets\fonts\OFL-Doto.txt'                                          = 'OFL-Doto.txt'
    'assets\fonts\OFL-IBMPlex.txt'                                       = 'OFL-IBMPlex.txt'
}
foreach ($item in $licencas.GetEnumerator()) { Copiar $item.Key "licencas\$($item.Value)" }

# Redistribuível oficial do Visual C++: conferido pela assinatura da Microsoft (o link sempre aponta para o atual).
$vcredist = Join-Path $cache 'vc_redist.x64.exe'
if (-not (Test-Path $vcredist)) {
    & "$env:SystemRoot\System32\curl.exe" -fsSL --proto '=https' --proto-redir '=https' -o $vcredist 'https://aka.ms/vs/17/release/vc_redist.x64.exe'
    if ($LASTEXITCODE -ne 0) { throw 'falha ao baixar o vc_redist' }
}
$assinatura = Get-AuthenticodeSignature $vcredist
if ($assinatura.Status -ne 'Valid' -or $assinatura.SignerCertificate.Subject -notmatch 'O=Microsoft Corporation') {
    Remove-Item $vcredist
    throw 'vc_redist sem assinatura válida da Microsoft'
}

$comCertificado = [bool]($env:PLAYREC_CERT_THUMBPRINT -or $env:PLAYREC_CERT_PFX)
$assinar = Join-Path $PSScriptRoot 'assinar.ps1'
$argumentos = @('/Qp', "/DVersao=$versao")
if ($comCertificado) {
    & $assinar -Arquivo (Join-Path $stage 'PlayRecDAW.exe')
    # $q e $f são do Inno: aspas e o arquivo a assinar (Setup e desinstalador).
    $argumentos += '/DAssinar'
    $argumentos += ('/Sassinar=powershell.exe -NoProfile -ExecutionPolicy Bypass -File $q' + $assinar + '$q -Arquivo $f')
}
# Primeiro o assistente de reparo dos stems, que o instalador principal leva dentro.
& $iscc @argumentos "/DSaida=$(Join-Path $stage 'instalador')" (Join-Path $PSScriptRoot 'reparar-stems.iss')
if ($LASTEXITCODE -ne 0) { throw 'o Inno Setup falhou (reparo dos stems)' }
& $iscc @argumentos "/DStage=$stage" "/DSaida=$saida" "/DVcRedist=$vcredist" (Join-Path $PSScriptRoot 'playrec.iss')
if ($LASTEXITCODE -ne 0) { throw 'o Inno Setup falhou' }

$setup = Join-Path $saida "PlayRecDAW-Setup-$versao.exe"
Write-Host ''
Write-Host "Gerado: $setup"
Write-Host ("Tamanho: {0:N1} MB" -f ((Get-Item $setup).Length / 1MB))
Write-Host "SHA-256: $((Get-FileHash $setup).Hash)"

# Manifesto assinado que o app procura na release: anexar playrec-update.txt, .sig e o Setup.
$chave = $env:PLAYREC_UPDATE_KEY
if (-not $chave) { $chave = Join-Path $env:USERPROFILE '.playrec\release\update-key.bin' }
if (Test-Path -LiteralPath $chave) {
    & (Join-Path $PSScriptRoot 'assinar-release.ps1') -Setup $setup -Versao $versao -Notas (Join-Path $PSScriptRoot 'NOTAS.txt')
} else {
    Write-Warning "sem a chave de atualização ($chave): manifesto não gerado, apps instalados não aceitam este Setup"
}
if (-not $comCertificado) { Write-Warning 'sem certificado: exe e Setup NÃO assinados (o Windows SmartScreen vai avisar)' }
