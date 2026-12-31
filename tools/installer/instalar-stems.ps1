# Instala ou repara a separação de stems em <app>\stems: Python próprio, bibliotecas e modelos.
# Uso: instalar-stems.ps1 [-App <pasta do app>] [-Variante auto|cpu|cuda] [-SemModelos] [-Silencioso]
# Tudo que é baixado tem o SHA-256 conferido. Falha aqui não afeta o resto do app.
param(
    [string]$App = (Split-Path -Parent $PSScriptRoot),
    [ValidateSet('auto', 'cpu', 'cuda')][string]$Variante = 'auto',
    [switch]$SemModelos,
    [switch]$Silencioso
)
$ErrorActionPreference = 'Stop'
$PythonUrl = 'https://www.python.org/ftp/python/3.12.10/python-3.12.10-embed-amd64.zip'
$PythonSha = '4acbed6dd1c744b0376e3b1cf57ce906f9dc9e95e68824584c8099a63025a3c3'
$PipUrl = 'https://files.pythonhosted.org/packages/py3/p/pip/pip-26.3.1-py3-none-any.whl'
$PipSha = '5a08f47025d7d2502ca1434017098ba9ad26ab253cbfde8065aa4accc0d22afb'

function Sair([int]$codigo) {
    if ($codigo -ne 0 -and -not $Silencioso) { Read-Host 'Pressione Enter para fechar' | Out-Null }
    exit $codigo
}

function Baixar($url, $destino, $sha) {
    & "$env:SystemRoot\System32\curl.exe" -fL --proto '=https' --proto-redir '=https' --retry 3 -o $destino $url
    if ($LASTEXITCODE -ne 0) { throw "falha no download de $url" }
    if ((Get-FileHash -Algorithm SHA256 -LiteralPath $destino).Hash -ne $sha) {
        Remove-Item -LiteralPath $destino -Force
        throw "o arquivo baixado de $url não confere com o hash esperado"
    }
}

# Program Files exige administrador: pede elevação só quando não dá para escrever.
try {
    New-Item -ItemType Directory -Force -Path (Join-Path $App 'stems') | Out-Null
    $prova = Join-Path $App 'stems\.escrita'
    Set-Content -LiteralPath $prova -Value ''
    Remove-Item -LiteralPath $prova
} catch {
    $admin = ([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole('Administrators')
    if ($admin) { Write-Host "ERRO: não dá para escrever em $App"; Sair 1 }
    $argumentos = "-NoProfile -ExecutionPolicy Bypass -File `"$PSCommandPath`" -App `"$App`" -Variante $Variante"
    if ($SemModelos) { $argumentos += ' -SemModelos' }
    try {
        $filho = Start-Process -FilePath (Get-Process -Id $PID).Path -ArgumentList $argumentos -Verb RunAs -Wait -PassThru
    } catch {
        Write-Host 'ERRO: sem permissão de administrador, nada foi instalado.'
        Sair 1
    }
    exit $filho.ExitCode
}

try {
    if ($Variante -eq 'auto') {
        $Variante = 'cpu'
        if (Test-Path "$env:SystemRoot\System32\nvcuda.dll") { $Variante = 'cuda' }
        if (-not $Silencioso) {
            $resposta = Read-Host "Versão detectada: $Variante. Enter para aceitar, ou digite cpu ou cuda"
            if ($resposta -eq 'cpu' -or $resposta -eq 'cuda') { $Variante = $resposta.ToLower() }
        }
    }
    $stems = Join-Path $App 'stems'
    $python = Join-Path $stems 'python'
    $temp = Join-Path $stems '_baixando'
    $marca = Join-Path $stems 'instalado.txt'

    $precisa = 4GB
    if ($Variante -eq 'cuda') { $precisa = 14GB }
    $disco = New-Object System.IO.DriveInfo ([IO.Path]::GetPathRoot([IO.Path]::GetFullPath($App)))
    if ($disco.AvailableFreeSpace -lt $precisa) { throw "espaço insuficiente: são necessários $($precisa / 1GB) GB livres em $($disco.Name)" }

    # Temporários dentro da pasta do app: rodando como administrador, o TEMP do usuário não é confiável.
    Remove-Item -LiteralPath $marca -Force -ErrorAction SilentlyContinue
    Remove-Item -LiteralPath $temp -Recurse -Force -ErrorAction SilentlyContinue
    New-Item -ItemType Directory -Force -Path $temp | Out-Null
    $env:TEMP = $temp
    $env:TMP = $temp
    Get-ChildItem Env: | Where-Object { $_.Name -like 'PIP_*' -or $_.Name -like 'PYTHON*' } | ForEach-Object { Remove-Item "Env:$($_.Name)" }
    $env:PIP_CONFIG_FILE = 'NUL'
    $env:PIP_DISABLE_PIP_VERSION_CHECK = '1'

    Write-Host "== Python próprio do PlayRec DAW ($Variante) =="
    $zip = Join-Path $temp 'python.zip'
    Baixar $PythonUrl $zip $PythonSha
    if (Test-Path -LiteralPath $python) { Remove-Item -LiteralPath $python -Recurse -Force }
    Expand-Archive -LiteralPath $zip -DestinationPath $python
    Set-Content -LiteralPath (Join-Path $python 'python312._pth') -Encoding ascii -Value 'python312.zip', '.', 'Lib\site-packages', 'import site'

    # O pip é um wheel (zip) só de Python: extraído direto no site-packages, depois de conferido.
    $roda = Join-Path $temp 'pip.zip'
    Baixar $PipUrl $roda $PipSha
    Expand-Archive -LiteralPath $roda -DestinationPath (Join-Path $python 'Lib\site-packages')

    Write-Host '== Bibliotecas (pode demorar) =='
    $exe = Join-Path $python 'python.exe'
    & $exe -m pip install --no-cache-dir --require-hashes --only-binary=:all: --no-warn-script-location -r (Join-Path $PSScriptRoot "requisitos-$Variante.txt")
    if ($LASTEXITCODE -ne 0) { throw 'o pip não conseguiu instalar as bibliotecas' }

    if (-not $SemModelos) {
        Write-Host '== Modelos de IA =='
        & $exe -B (Join-Path $App 'tools\stems\baixar_modelos.py') --destino (Join-Path $stems 'modelos')
        if ($LASTEXITCODE -ne 0) { throw 'falha ao baixar os modelos' }
    }
    Set-Content -LiteralPath $marca -Encoding ascii -Value $Variante
    Remove-Item -LiteralPath $temp -Recurse -Force -ErrorAction SilentlyContinue
    Write-Host 'Separação de stems instalada.'
    if (-not $Silencioso) { Start-Sleep -Seconds 3 }
    exit 0
} catch {
    Write-Host "ERRO: $($_.Exception.Message)"
    Write-Host 'O PlayRec DAW funciona sem os stems. Depois: Menu Iniciar, "Instalar ou reparar separação de stems".'
    Sair 1
}
