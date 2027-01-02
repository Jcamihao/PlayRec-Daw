#!/usr/bin/env python3
"""Separa stems de um áudio para o PlayRec DAW (processo separado do app).

Modelos:
  stem_fission: 4 stems pelo Stem Fission v1-Small (fission.py); o padrão da janela de 4 instrumentos.
  roformer_hybrid (padrão do console): voz pelo Mel-Band RoFormer (roformer.py); bateria, baixo e outros pelo htdemucs.
  htdemucs: 4 stems (bateria, baixo, voz, outros) só pelo htdemucs.
  htdemucs_6s: 6 stems pelo htdemucs_6s (inclui guitarra e piano).
  drumsep, vocals_split, guitar_split (Detalhar): partes finas de uma faixa já separada (detalhar.py);
    bateria -> kick, snare, toms, hihat, ride, crash; voz -> lead, back; guitarra -> solo, base.

Protocolo: uma linha JSON por evento na saída padrão:
  {"type":"progress","pct":0-100,"message":"..."}
  {"type":"stem","name":"vocals","path":"..."}
  {"type":"error","message":"..."}
  {"type":"cancelled"}
  {"type":"done","stems":[...],"out_dir":"..."}
Códigos de saída: 0 ok; 1 erro; 2 dependência ausente; 3 cancelado.
Cancelar: criar o arquivo "cancelar" dentro da pasta de saída; o script mata os processos filhos.

Não instala nada. O Stem Fission nunca baixa pesos. Baixa sozinho só o checkpoint do RoFormer (~913 MB), na primeira vez que o modo
roformer_hybrid roda com voz, e avisa antes pelo protocolo (progress com message).

Código de terceiros copiado do Stem-Machine (MIT, ver LICENSE-stem-machine.txt): separate.py, roformer.py.
vendor/ traz código MIT (Music-Source-Separation-Training, BS-RoFormer) e a tabela de mel (ver vendor/README.md).
Licença dos PESOS do htdemucs e do htdemucs_6s: não clara / provavelmente não comercial (ver docs/HANDOFF.md).
"""
import argparse
import importlib.util
import json
import os
import shutil
import subprocess
import sys
import threading
import time

HERE = os.path.dirname(os.path.abspath(__file__))
STEMS_POR_MODELO = {
    "stem_fission": ["vocals", "drums", "bass", "other"],
    "roformer_hybrid": ["vocals", "drums", "bass", "other"],
    "htdemucs": ["vocals", "drums", "bass", "other"],
    "htdemucs_6s": ["vocals", "drums", "bass", "other", "guitar", "piano"],
    "drumsep": ["kick", "snare", "toms", "hihat", "ride", "crash"],
    "vocals_split": ["lead", "back"],
    "guitar_split": ["solo", "base"],
}
# Detalhar: partes finas de uma faixa já separada (detalhar.py, pesos em stems/modelos/detalhe).
DETALHE_MODELOS = ("drumsep", "vocals_split", "guitar_split")
CKPT_NOME = "MelBandRoformer.ckpt"
CKPT_TAMANHO_MB = 913
# Modelos baixados pelo instalador, ao lado do app.
MODELOS_INSTALADOS = os.path.normpath(os.path.join(HERE, "..", "..", "stems", "modelos"))


class Falha(Exception):
    pass


class Cancelado(Exception):
    pass


def emit(**campos):
    print(json.dumps(campos, ensure_ascii=True), flush=True)


def pasta_modelos_padrao():
    if os.path.isfile(os.path.join(MODELOS_INSTALADOS, CKPT_NOME)):
        return MODELOS_INSTALADOS
    return os.path.join(os.path.expanduser("~"), ".playrec", "modelos")


def faltando(modulos):
    return [m for m in modulos if importlib.util.find_spec(m) is None]


def checar_dependencias(modelo):
    if modelo in DETALHE_MODELOS:
        precisa = ["numpy", "torch", "torchaudio"]
        if modelo != "drumsep":
            precisa += ["einops", "beartype", "rotary_embedding_torch", "packaging"]
    else:
        precisa = ["numpy", "torch", "torchaudio", "stem_fission" if modelo == "stem_fission" else "demucs"]
        if modelo == "roformer_hybrid":
            precisa += ["einops", "beartype", "rotary_embedding_torch", "packaging"]
    falta = faltando(precisa)
    if falta:
        emit(type="error", message="dependências ausentes: " + ", ".join(falta)
             + '. No app instalado, use "Instalar ou reparar separação de stems" no Menu Iniciar; '
             + "em desenvolvimento, ver docs/HANDOFF.md, seção Stems.")
        sys.exit(2)


def cancelado(pasta_saida):
    return os.path.exists(os.path.join(pasta_saida, "cancelar"))


def escala(pct, inicio, fim):
    return int(inicio + (fim - inicio) * max(0, min(100, int(pct))) / 100)


def matar_filhos_junto():
    """Windows: põe este processo num Job Object que morre com ele, levando os filhos junto
    (o app encerra este processo com TerminateProcess, que sozinho deixaria os separadores rodando)."""
    if os.name != "nt":
        return None
    import ctypes
    from ctypes import wintypes

    class Basico(ctypes.Structure):
        _fields_ = [("PerProcessUserTimeLimit", ctypes.c_int64), ("PerJobUserTimeLimit", ctypes.c_int64),
                    ("LimitFlags", wintypes.DWORD), ("MinimumWorkingSetSize", ctypes.c_size_t),
                    ("MaximumWorkingSetSize", ctypes.c_size_t), ("ActiveProcessLimit", wintypes.DWORD),
                    ("Affinity", ctypes.c_size_t), ("PriorityClass", wintypes.DWORD),
                    ("SchedulingClass", wintypes.DWORD)]

    class Estendido(ctypes.Structure):
        _fields_ = [("BasicLimitInformation", Basico), ("IoInfo", ctypes.c_uint64 * 6),
                    ("ProcessMemoryLimit", ctypes.c_size_t), ("JobMemoryLimit", ctypes.c_size_t),
                    ("PeakProcessMemoryUsed", ctypes.c_size_t), ("PeakJobMemoryUsed", ctypes.c_size_t)]

    kernel = ctypes.WinDLL("kernel32", use_last_error=True)
    kernel.CreateJobObjectW.restype = wintypes.HANDLE
    kernel.CreateJobObjectW.argtypes = [ctypes.c_void_p, wintypes.LPCWSTR]
    kernel.SetInformationJobObject.argtypes = [wintypes.HANDLE, ctypes.c_int, ctypes.c_void_p, wintypes.DWORD]
    kernel.AssignProcessToJobObject.argtypes = [wintypes.HANDLE, wintypes.HANDLE]
    kernel.GetCurrentProcess.restype = wintypes.HANDLE
    job = kernel.CreateJobObjectW(None, None)
    limites = Estendido()
    limites.BasicLimitInformation.LimitFlags = 0x2000  # KILL_ON_JOB_CLOSE
    if job and kernel.SetInformationJobObject(job, 9, ctypes.byref(limites), ctypes.sizeof(limites)):
        kernel.AssignProcessToJobObject(job, kernel.GetCurrentProcess())
    return job  # o handle fica aberto até o processo morrer


def suspender(processo, parar):
    """Congela ou retoma o processo filho sem perder o que ele já fez."""
    if os.name == "nt":
        import ctypes
        from ctypes import wintypes

        ntdll = ctypes.WinDLL("ntdll")
        funcao = ntdll.NtSuspendProcess if parar else ntdll.NtResumeProcess
        funcao.argtypes = [wintypes.HANDLE]
        funcao(int(processo._handle))
    else:
        import signal

        processo.send_signal(signal.SIGSTOP if parar else signal.SIGCONT)


def rodar(args, pasta_saida, mapear):
    """Roda um separador como processo filho, repassa o progresso e devolve os erros reportados."""
    processo = subprocess.Popen([sys.executable] + args, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                                text=True, encoding="utf-8", errors="replace", bufsize=1)
    ultimas_linhas = []

    def drenar_erro():
        for linha in processo.stderr:
            ultimas_linhas.append(linha.strip())
            del ultimas_linhas[:-20]

    leitor = threading.Thread(target=drenar_erro, daemon=True)
    leitor.start()
    erros = []

    # O filho pode ficar minutos sem escrever (carregando o modelo): o cancelamento é vigiado à parte.
    def vigiar():
        pausado = False
        while processo.poll() is None:
            if cancelado(pasta_saida):
                processo.kill()
                return
            # O app cria o arquivo "pausa" enquanto grava: o separador espera.
            if os.path.exists(os.path.join(pasta_saida, "pausa")) != pausado:
                pausado = not pausado
                suspender(processo, pausado)
            time.sleep(0.2)

    threading.Thread(target=vigiar, daemon=True).start()
    try:
        for linha in processo.stdout:
            try:
                evento = json.loads(linha)
            except ValueError:
                continue
            tipo = evento.get("type")
            if tipo == "progress":
                emit(type="progress", pct=mapear(evento.get("pct", 0)), message=evento.get("message", ""))
            elif tipo == "error":
                erros.append(str(evento.get("message", "")))
    finally:
        if processo.poll() is None:
            processo.kill()
        processo.wait()
    leitor.join(2)
    if cancelado(pasta_saida):
        raise Cancelado()
    if processo.returncode != 0 or erros:
        motivo = erros[-1] if erros else (ultimas_linhas[-1] if ultimas_linhas else "código %d" % processo.returncode)
        raise Falha(motivo)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--input", required=True, help="arquivo de áudio (WAV) a separar")
    ap.add_argument("--out", required=True, help="pasta de destino (uma por separação)")
    ap.add_argument("--model", default="roformer_hybrid", choices=sorted(STEMS_POR_MODELO))
    ap.add_argument("--stems", default="", help="stems a manter, separados por vírgula (vazio = todos)")
    ap.add_argument("--device", default="auto", choices=["auto", "cpu", "cuda", "mps"])
    ap.add_argument("--pasta-modelos", default=pasta_modelos_padrao())
    # Testes: trocam os separadores por falsos. Não usar no dia a dia.
    ap.add_argument("--separador-demucs", default=os.path.join(HERE, "separate.py"), help=argparse.SUPPRESS)
    ap.add_argument("--pasta-fission", default=os.path.join(MODELOS_INSTALADOS, "fission"))
    ap.add_argument("--separador-fission", default=os.path.join(HERE, "fission.py"), help=argparse.SUPPRESS)
    ap.add_argument("--separador-voz", default=os.path.join(HERE, "roformer.py"), help=argparse.SUPPRESS)
    ap.add_argument("--separador-detalhe", default=os.path.join(HERE, "detalhar.py"), help=argparse.SUPPRESS)
    ap.add_argument("--pasta-detalhe", default=os.path.join(MODELOS_INSTALADOS, "detalhe"))
    ap.add_argument("--sem-verificacao", action="store_true", help=argparse.SUPPRESS)
    args = ap.parse_args()
    job = matar_filhos_junto()  # noqa: F841 (manter a referência)

    if not os.path.isfile(args.input):
        emit(type="error", message="arquivo de entrada não encontrado")
        return 1
    if not args.sem_verificacao:
        checar_dependencias(args.model)

    validos = STEMS_POR_MODELO[args.model]
    escolhidos = [s.strip() for s in args.stems.split(",") if s.strip()] or list(validos)
    desconhecidos = [s for s in escolhidos if s not in validos]
    if desconhecidos:
        emit(type="error", message="stems desconhecidos para %s: %s" % (args.model, ", ".join(desconhecidos)))
        return 1

    os.makedirs(args.out, exist_ok=True)
    for nome in escolhidos:
        if os.path.exists(os.path.join(args.out, nome + ".wav")):
            emit(type="error", message="já existe %s.wav na pasta de saída (não sobrescrevo)" % nome)
            return 1

    temp = os.path.join(args.out, "_temp")
    try:
        os.makedirs(temp, exist_ok=True)
        origem = {}
        if args.model == "roformer_hybrid":
            com_voz = "vocals" in escolhidos
            resto = [s for s in escolhidos if s != "vocals"]
            if com_voz:
                ckpt = os.path.join(args.pasta_modelos, CKPT_NOME)
                if not os.path.isfile(ckpt):
                    emit(type="progress", pct=0, message="Vai baixar o motor de voz (~%d MB, pesos de terceiros)"
                         % CKPT_TAMANHO_MB)
                pasta_voz = os.path.join(temp, "voz")
                rodar([args.separador_voz, "--input", args.input, "--out", pasta_voz,
                       "--ckpt-dir", args.pasta_modelos, "--device", args.device],
                      args.out, lambda p: escala(p, 0, 35 if resto else 100))
                origem["vocals"] = os.path.join(pasta_voz, "vocals.wav")
            if resto:
                pasta_dem = os.path.join(temp, "demucs")
                rodar([args.separador_demucs, "--input", args.input, "--out", pasta_dem, "--model", "htdemucs",
                       "--device", args.device, "--only", ",".join(resto)],
                      args.out, lambda p: escala(p, 35 if com_voz else 0, 100))
                for nome in resto:
                    origem[nome] = os.path.join(pasta_dem, nome + ".wav")
        elif args.model == "stem_fission":
            pasta_fis = os.path.join(temp, args.model)
            rodar([args.separador_fission, "--input", args.input, "--out", pasta_fis,
                   "--weights-dir", args.pasta_fission, "--device", args.device, "--only", ",".join(escolhidos)],
                  args.out, lambda p: escala(p, 0, 100))
            for nome in escolhidos:
                origem[nome] = os.path.join(pasta_fis, nome + ".wav")
        elif args.model in DETALHE_MODELOS:
            pasta_det = os.path.join(temp, args.model)
            rodar([args.separador_detalhe, "--input", args.input, "--out", pasta_det, "--model", args.model,
                   "--weights-dir", args.pasta_detalhe, "--device", args.device, "--only", ",".join(escolhidos)],
                  args.out, lambda p: escala(p, 0, 100))
            for nome in escolhidos:
                origem[nome] = os.path.join(pasta_det, nome + ".wav")
        else:
            pasta_6 = os.path.join(temp, args.model)
            rodar([args.separador_demucs, "--input", args.input, "--out", pasta_6, "--model", args.model,
                   "--device", args.device, "--only", ",".join(escolhidos)],
                  args.out, lambda p: escala(p, 0, 100))
            for nome in escolhidos:
                origem[nome] = os.path.join(pasta_6, nome + ".wav")

        entregues = []
        for nome in escolhidos:
            if not os.path.isfile(origem.get(nome, "")):
                raise Falha("o separador não gerou %s" % nome)
            destino = os.path.join(args.out, nome + ".wav")
            shutil.move(origem[nome], destino)
            entregues.append(nome)
            emit(type="stem", name=nome, path=destino)
    except Cancelado:
        shutil.rmtree(temp, ignore_errors=True)
        emit(type="cancelled")
        return 3
    except Falha as erro:
        shutil.rmtree(temp, ignore_errors=True)
        emit(type="error", message=str(erro))
        return 1
    shutil.rmtree(temp, ignore_errors=True)
    emit(type="done", stems=entregues, out_dir=args.out)
    return 0


if __name__ == "__main__":
    sys.exit(main())
