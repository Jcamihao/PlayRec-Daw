# Instala ou repara a separação de stems em <app>\stems: Python próprio, bibliotecas e modelos.
# Chamado escondido pelo assistente (stems.iss), já como administrador. Tudo que é baixado tem o SHA-256 conferido.
# Protocolo na saída, uma linha por evento (o resto é log):
#   @@ETAPA <n> <de> <nome>   @@PROG <bytes> <total>   (total 0: sem medida)   @@ERRO <motivo>   @@.  (sinal de vida)
# Cancelar: criar o arquivo <app>\stems\cancelar. Saída: 0 ok, 1 erro, 2 cancelado.
param(
    [Parameter(Mandatory = $true)][string]$App,
    [Parameter(Mandatory = $true)][ValidateSet('cpu', 'cuda')][string]$Variante,
    [switch]$SemModelos
)
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
$PythonUrl = 'https://www.python.org/ftp/python/3.12.10/python-3.12.10-embed-amd64.zip'
$PythonSha = '4acbed6dd1c744b0376e3b1cf57ce906f9dc9e95e68824584c8099a63025a3c3'
$PipUrl = 'https://files.pythonhosted.org/packages/py3/p/pip/pip-26.3.1-py3-none-any.whl'
$PipSha = '5a08f47025d7d2502ca1434017098ba9ad26ab253cbfde8065aa4accc0d22afb'
# Soma dos pacotes fixados em requisitos-*.txt (só para a barra de progresso).
$TotalBibliotecas = @{ cpu = 278234275; cuda = 2795847012 }
# Stem Fission (MIT), só na variante NVIDIA: no processador ele leva umas 7 vezes a duração da música. São só
# arquivos .py, postos direto no site-packages, num commit fixado. Os pesos vêm com os outros modelos.
$FissionUrl = 'https://raw.githubusercontent.com/facebookresearch/stem-fission/5f4ab8b5a12427bba01634497e80f1692f2d6693/stem_fission'
$FissionArquivos = @{
    '__init__.py' = 'cd416cd3dd4f046e6616263407039b139479e17e9f7bb6af80351a0e5676a4f0'
    'audio.py' = 'aba30f36379e131be09ada2b5dae9d85885c19df6e0f0b300d49a348a5391570'
    'cli.py' = 'ff8531485f7befb8231ca5067c7cacd5e9eb626a244ac0392054a1d60a02fe33'
    'encoder.py' = '9dbe421fa4adadbb5c1b7cd230f6c32e6c2af261f9680dc56a96a5ad257e76d7'
    'models.py' = 'a24b31002c5857f79eb8e47c5994fdd7cebeadf1903cf8ac1769062755edae1f'
    'pipeline.py' = '2eedfe38cd29da87448e970d40180fa9e5ef46a22374b098722d244ef87353b7'
    'rotary.py' = '62655ae8da4182f32fe0d2afa0948fa0a39cc2b1758cd8713e8d4d1b0672c629'
    'separator.py' = '4f894dd25bfeb61a6c8ce7125ae02e6bc62507a344d07dead671b611737158c9'
}

$stems = Join-Path $App 'stems'
$python = Join-Path $stems 'python'
$temp = Join-Path $stems '_baixando'
$marca = Join-Path $stems 'instalado.txt'
$cancelar = Join-Path $stems 'cancelar'
$registro = Join-Path $stems 'instalacao.log'
$utf8 = New-Object Text.UTF8Encoding $false
try { [Console]::OutputEncoding = $utf8 } catch { }

function Emitir($linha) { [Console]::Out.WriteLine($linha); [Console]::Out.Flush() }
function Anotar($linha) {
    try { [IO.File]::AppendAllText($registro, "$linha`r`n", $utf8) } catch { }
    Emitir $linha
}
function Etapa($n, $nome) {
    Anotar "== $nome =="
    Emitir "@@ETAPA $n 4 $nome"
}
function ConferirCancelamento { if (Test-Path -LiteralPath $cancelar) { throw 'CANCELADO' } }

function Baixar($url, $destino, $sha) {
    Anotar "Baixando $url"
    [Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
    $pedido = [Net.HttpWebRequest]::Create($url)
    $pedido.UserAgent = 'playrec-daw'
    $pedido.Timeout = 60000
    $resposta = $pedido.GetResponse()
    try {
        if ($resposta.ResponseUri.Scheme -ne 'https') { throw "download recusado: redirecionado para endereço sem HTTPS" }
        $total = $resposta.ContentLength
        $entrada = $resposta.GetResponseStream()
        $entrada.ReadTimeout = 60000
        $arquivo = [IO.File]::Create($destino)
        try {
            $bloco = New-Object byte[] 65536
            $lido = 0
            $relogio = [Diagnostics.Stopwatch]::StartNew()
            while (($n = $entrada.Read($bloco, 0, $bloco.Length)) -gt 0) {
                $arquivo.Write($bloco, 0, $n)
                $lido += $n
                if ($relogio.ElapsedMilliseconds -ge 300) {
                    ConferirCancelamento
                    Emitir "@@PROG $lido $total"
                    $relogio.Restart()
                }
            }
        } finally { $arquivo.Dispose() }
    } finally { $resposta.Dispose() }
    if ((Get-FileHash -Algorithm SHA256 -LiteralPath $destino).Hash -ne $sha) {
        Remove-Item -LiteralPath $destino -Force
        throw "o arquivo baixado de $url não confere com o hash esperado"
    }
}

# Lê o que apareceu no arquivo desde a última vez e devolve as linhas completas.
function LerNovo($estado) {
    if (-not (Test-Path -LiteralPath $estado.caminho)) { return }
    $f = New-Object IO.FileStream($estado.caminho, 'Open', 'Read', 'ReadWrite')
    try {
        [void]$f.Seek($estado.posicao, 'Begin')
        $leitor = New-Object IO.StreamReader($f, $utf8)
        $texto = $estado.resto + $leitor.ReadToEnd()
        $estado.posicao = $f.Length
    } finally { $f.Dispose() }
    $partes = $texto -split "`r`n|`n|`r"
    $estado.resto = $partes[-1]
    if ($partes.Count -gt 1) { $partes[0..($partes.Count - 2)] }
}

# Roda um programa escondido, repassa a saída linha a linha e obedece ao cancelamento.
# $tratar recebe cada linha e devolve $true se ela não deve ir para o log.
function Rodar($exe, $argumentos, $tratar) {
    $saida = @{ caminho = (Join-Path $temp 'saida.txt'); posicao = 0; resto = '' }
    $erros = @{ caminho = (Join-Path $temp 'erros.txt'); posicao = 0; resto = '' }
    Remove-Item -LiteralPath $saida.caminho, $erros.caminho -Force -ErrorAction SilentlyContinue
    $p = Start-Process -FilePath $exe -ArgumentList $argumentos -NoNewWindow -PassThru `
        -RedirectStandardOutput $saida.caminho -RedirectStandardError $erros.caminho
    $null = $p.Handle  # sem isto o ExitCode vem vazio
    $ultimoErro = ''
    do {
        $acabou = $p.WaitForExit(300)
        foreach ($linha in @(LerNovo $saida)) {
            if ($linha -and -not (& $tratar $linha)) { Anotar $linha }
        }
        foreach ($linha in @(LerNovo $erros)) {
            if ($linha) {
                Anotar $linha
                if ($linha -match 'ERROR|Error') { $ultimoErro = $linha }
            }
        }
        if (-not $acabou) {
            if (Test-Path -LiteralPath $cancelar) {
                & "$env:SystemRoot\System32\taskkill.exe" /T /F /PID $p.Id | Out-Null
                $p.WaitForExit(10000) | Out-Null
                throw 'CANCELADO'
            }
            Emitir '@@.'
        }
    } until ($acabou)
    if ($p.ExitCode -ne 0) {
        if (-not $ultimoErro) { $ultimoErro = "código $($p.ExitCode)" }
        throw $ultimoErro
    }
}

function Limpar($pasta) { Remove-Item -LiteralPath $pasta -Recurse -Force -ErrorAction SilentlyContinue }

try {
    New-Item -ItemType Directory -Force -Path $stems | Out-Null
    Remove-Item -LiteralPath $cancelar, $registro, $marca -Force -ErrorAction SilentlyContinue
    Anotar "PlayRec DAW, separação de stems ($Variante), $(Get-Date -Format 'yyyy-MM-dd HH:mm:ss')"

    $precisa = 5GB
    if ($Variante -eq 'cuda') { $precisa = 16GB }
    $disco = New-Object System.IO.DriveInfo ([IO.Path]::GetPathRoot([IO.Path]::GetFullPath($App)))
    if ($disco.AvailableFreeSpace -lt $precisa) { throw "espaço insuficiente: são necessários $($precisa / 1GB) GB livres em $($disco.Name)" }

    # Temporários dentro da pasta do app: rodando como administrador, o TEMP do usuário não é confiável.
    Limpar $temp
    New-Item -ItemType Directory -Force -Path $temp | Out-Null
    $env:TEMP = $temp
    $env:TMP = $temp
    Get-ChildItem Env: | Where-Object { $_.Name -like 'PIP_*' -or $_.Name -like 'PYTHON*' } | ForEach-Object { Remove-Item "Env:$($_.Name)" }
    $env:PIP_CONFIG_FILE = 'NUL'
    $env:PIP_DISABLE_PIP_VERSION_CHECK = '1'

    Etapa 1 'Instalando Python'
    $zip = Join-Path $temp 'python.zip'
    Baixar $PythonUrl $zip $PythonSha
    # Apagar uma instalação antiga demora: por fora, para a janela continuar recebendo sinal de vida.
    if (Test-Path -LiteralPath $python) {
        Anotar 'Removendo o Python anterior...'
        Rodar "$env:SystemRoot\System32\cmd.exe" "/d /c rmdir /s /q `"$python`"" { $false }
        if (Test-Path -LiteralPath $python) { throw 'não foi possível apagar o Python anterior (feche o PlayRec DAW e tente de novo)' }
    }
    Expand-Archive -LiteralPath $zip -DestinationPath $python
    Set-Content -LiteralPath (Join-Path $python 'python312._pth') -Encoding ascii -Value 'python312.zip', '.', 'Lib\site-packages', 'import site'
    # O pip é um wheel (zip) só de Python: extraído direto no site-packages, depois de conferido.
    $roda = Join-Path $temp 'pip.zip'
    Baixar $PipUrl $roda $PipSha
    $exe = Join-Path $python 'python.exe'
    $pacotes = Join-Path $python 'Lib\site-packages'
    New-Item -ItemType Directory -Force -Path $pacotes | Out-Null
    Rodar $exe "-m zipfile -e `"$roda`" `"$pacotes`"" { $false }
    ConferirCancelamento

    Etapa 2 'Baixando bibliotecas'
    $total = $TotalBibliotecas[$Variante]
    $pip = @{ feitos = [long]0; atual = [long]0; total = [long]0 }
    $pedidos = Join-Path $PSScriptRoot "requisitos-$Variante.txt"
    Rodar $exe "-X utf8 -u -m pip install --no-cache-dir --progress-bar raw --require-hashes --only-binary=:all: --no-warn-script-location -r `"$pedidos`"" {
        param($linha)
        if ($linha -match '^Progress (\d+) of (\d+)') {
            $atual = [long]$Matches[1]
            if ($atual -lt $pip.atual -or [long]$Matches[2] -ne $pip.total) { $pip.feitos += $pip.atual }
            $pip.atual = $atual
            $pip.total = [long]$Matches[2]
            Emitir "@@PROG $([Math]::Min($pip.feitos + $atual, $total)) $total"
            return $true
        }
        if ($linha -match '^Installing collected packages') {
            Anotar $linha
            Etapa 3 'Instalando bibliotecas (pode levar alguns minutos)'
            Emitir '@@PROG 0 0'
            return $true
        }
        return $false
    }

    if ($Variante -eq 'cuda') {
        $fission = Join-Path $pacotes 'stem_fission'
        New-Item -ItemType Directory -Force -Path $fission | Out-Null
        foreach ($nome in $FissionArquivos.Keys) { Baixar "$FissionUrl/$nome" (Join-Path $fission $nome) $FissionArquivos[$nome] }
        ConferirCancelamento
    }

    if (-not $SemModelos) {
        Etapa 4 'Baixando modelos de IA'
        $script = Join-Path $App 'tools\stems\baixar_modelos.py'
        $destino = Join-Path $stems 'modelos'
        $extra = if ($Variante -eq 'cuda') { ' --fission --detalhe' } else { ' --detalhe' }
        Rodar $exe "-X utf8 -u -B `"$script`" --destino `"$destino`"$extra" {
            param($linha)
            if ($linha.StartsWith('@@')) { Emitir $linha; return $true }
            return $false
        }
    }
    Set-Content -LiteralPath $marca -Encoding ascii -Value $Variante
    Limpar $temp
    Anotar 'Separação de stems instalada.'
    exit 0
} catch {
    $motivo = $_.Exception.Message
    Limpar $temp
    if ($motivo -eq 'CANCELADO') {
        Limpar $python
        Remove-Item -LiteralPath $cancelar -Force -ErrorAction SilentlyContinue
        Anotar 'Cancelado pelo usuário.'
        exit 2
    }
    Anotar "ERRO: $motivo"
    Emitir "@@ERRO $motivo"
    exit 1
}
