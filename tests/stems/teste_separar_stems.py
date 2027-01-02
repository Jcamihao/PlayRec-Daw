"""Testes do orquestrador tools/stems/separar_stems.py com separadores falsos (sem torch, sem pesos).
Rodar: python3 tests/stems/teste_separar_stems.py   (cada processo tem timeout; os filhos são encerrados).
"""
import importlib.util, json, os, shutil, subprocess, sys, tempfile, time

RAIZ = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
ORQUESTRADOR = os.path.join(RAIZ, "tools", "stems", "separar_stems.py")
FALSO = os.path.join(RAIZ, "tests", "stems", "fixtures", "falso_separador.py")
TIMEOUT = 60
falhas = []


def check(ok, nome):
    if not ok:
        falhas.append(nome)
        print("FALHOU:", nome)


def executar(args, env_extra=None, tmp=None):
    env = dict(os.environ, **(env_extra or {}))
    p = subprocess.run([sys.executable, ORQUESTRADOR] + args, capture_output=True, text=True,
                       timeout=TIMEOUT, env=env)
    eventos = []
    for linha in p.stdout.splitlines():
        try:
            eventos.append(json.loads(linha))
        except ValueError:
            pass
    return p.returncode, eventos


def esperar(condicao, segundos=10):
    fim = time.time() + segundos
    while time.time() < fim:
        if condicao():
            return True
        time.sleep(0.2)
    return False


def vivo(pid):
    saida = subprocess.run(["tasklist", "/FI", "PID eq %s" % int(pid), "/NH"], capture_output=True,
                           timeout=TIMEOUT).stdout
    return str(int(pid)).encode() in saida.split()


def base_args(saida, entrada, extra):
    return ["--input", entrada, "--out", saida, "--sem-verificacao",
            "--separador-demucs", FALSO, "--separador-voz", FALSO, "--pasta-modelos", saida] + extra


def main():
    tmp = tempfile.mkdtemp(prefix="stems-teste-")
    try:
        entrada = os.path.join(tmp, "mix.wav")
        with open(entrada, "wb") as f:
            f.write(b"RIFF")
        # 1. padrão: roformer_hybrid com todos os stems
        saida = os.path.join(tmp, "s1")
        code, ev = executar(base_args(saida, entrada, ["--model", "roformer_hybrid"]))
        check(code == 0, "roformer_hybrid termina com 0")
        check(sorted(os.listdir(saida)) == sorted(["vocals.wav", "drums.wav", "bass.wav", "other.wav"]),
              "roformer_hybrid entrega 4 arquivos e limpa _temp")
        check(any(e.get("type") == "done" and len(e.get("stems", [])) == 4 for e in ev), "evento done com 4 stems")
        check(sum(1 for e in ev if e.get("type") == "stem") == 4, "um evento stem por arquivo")

        # 2. htdemucs_6s, só guitarra e piano: só os escolhidos ficam na pasta
        saida = os.path.join(tmp, "s2")
        code, ev = executar(base_args(saida, entrada, ["--model", "htdemucs_6s", "--stems", "guitar,piano"]))
        check(code == 0 and sorted(os.listdir(saida)) == ["guitar.wav", "piano.wav"],
              "6s com dois stems deixa só os dois")

        # 2b. htdemucs (modo 4 instrumentos)
        saida = os.path.join(tmp, "s2b")
        code, ev = executar(base_args(saida, entrada, ["--model", "htdemucs"]))
        check(code == 0 and sorted(os.listdir(saida)) == ["bass.wav", "drums.wav", "other.wav", "vocals.wav"],
              "htdemucs entrega 4 arquivos")

        # 2bb. stem_fission (padrão do modo de 4 instrumentos)
        saida = os.path.join(tmp, "s2bb")
        code, ev = executar(base_args(saida, entrada, ["--model", "stem_fission", "--separador-fission", FALSO]))
        check(code == 0 and sorted(os.listdir(saida)) == ["bass.wav", "drums.wav", "other.wav", "vocals.wav"],
              "stem_fission entrega 4 arquivos")

        # 2bc. Detalhar: cada parte fina entrega os próprios stems (separador falso)
        esperados = {"drumsep": ["crash.wav", "hihat.wav", "kick.wav", "ride.wav", "snare.wav", "toms.wav"],
                     "vocals_split": ["back.wav", "lead.wav"], "guitar_split": ["base.wav", "solo.wav"]}
        for modelo, esperado in esperados.items():
            saida = os.path.join(tmp, "det-" + modelo)
            code, ev = executar(["--input", entrada, "--out", saida, "--sem-verificacao",
                                 "--separador-detalhe", FALSO, "--pasta-detalhe", saida, "--model", modelo])
            nomes = sorted(os.listdir(saida)) if os.path.isdir(saida) else []
            check(code == 0 and nomes == esperado, modelo + " entrega os stems da parte")
            check(any(e.get("type") == "done" for e in ev), modelo + " termina com done")
        # 2bd. Detalhar recusa stem de outra parte
        code, ev = executar(["--input", entrada, "--out", os.path.join(tmp, "det-x"), "--sem-verificacao",
                             "--separador-detalhe", FALSO, "--pasta-detalhe", tmp, "--model", "guitar_split",
                             "--stems", "kick"])
        check(code == 1 and any(e.get("type") == "error" for e in ev), "guitar_split recusa kick")

        # 2c. arquivo "pausa" (gravando) segura o separador; tirar o arquivo retoma
        saida = os.path.join(tmp, "s2c")
        os.makedirs(saida)
        open(os.path.join(saida, "pausa"), "w").close()
        p = subprocess.Popen([sys.executable, ORQUESTRADOR] + base_args(saida, entrada, ["--model", "htdemucs"]),
                             stdout=subprocess.PIPE, text=True, env=dict(os.environ, FALSO_SILENCIO="1.5"))
        try:
            time.sleep(4)
            check(p.poll() is None, "em pausa não termina")
            os.remove(os.path.join(saida, "pausa"))
            p.communicate(timeout=TIMEOUT)
            check(p.returncode == 0, "retoma depois da pausa")
        finally:
            if p.poll() is None:
                p.kill()
                p.wait()

        # 3. stem desconhecido para o modelo: recusa antes de separar
        code, ev = executar(base_args(os.path.join(tmp, "s3"), entrada, ["--model", "roformer_hybrid", "--stems", "guitar"]))
        check(code == 1 and any(e.get("type") == "error" for e in ev), "guitarra no roformer_hybrid recusada")

        # 4. não sobrescreve arquivo existente
        saida = os.path.join(tmp, "s4")
        os.makedirs(saida)
        open(os.path.join(saida, "vocals.wav"), "wb").close()
        code, ev = executar(base_args(saida, entrada, ["--model", "roformer_hybrid", "--stems", "vocals"]))
        check(code == 1 and os.path.getsize(os.path.join(saida, "vocals.wav")) == 0, "não sobrescreve vocals.wav")

        # 5. separador falha: erro claro, código 1, pasta temporária apagada
        saida = os.path.join(tmp, "s5")
        code, ev = executar(base_args(saida, entrada, ["--model", "htdemucs_6s"]), {"FALSO_MODO": "erro"})
        check(code == 1 and any(e.get("type") == "error" and "falha simulada" in e.get("message", "") for e in ev),
              "erro do separador vira evento error")
        check(not os.path.exists(os.path.join(saida, "_temp")), "_temp apagada após erro")

        # 6. entrada inexistente
        code, ev = executar(base_args(os.path.join(tmp, "s6"), os.path.join(tmp, "nao-existe.wav"), ["--model", "htdemucs_6s"]))
        check(code == 1, "entrada inexistente recusada")

        # 7. falta de dependência sem a flag de teste: código 2 e mensagem com os nomes
        if importlib.util.find_spec("demucs") is None:
            code, ev = executar(["--input", entrada, "--out", os.path.join(tmp, "s7"), "--model", "htdemucs_6s"])
            check(code == 2 and any("demucs" in e.get("message", "") for e in ev), "sem demucs: código 2 com mensagem")
        else:
            print("aviso: demucs instalado aqui; teste de dependência ausente pulado")

        # 8. cancelamento: arquivo cancelar na pasta de saída encerra com código 3
        saida = os.path.join(tmp, "s8")
        p = subprocess.Popen([sys.executable, ORQUESTRADOR] + base_args(saida, entrada, ["--model", "htdemucs_6s"]),
                             stdout=subprocess.PIPE, text=True, env=dict(os.environ, FALSO_PASSOS="50", FALSO_ESPERA="0.2"))
        try:
            primeira = p.stdout.readline()
            check('"progress"' in primeira, "progresso chega antes do cancelamento")
            os.makedirs(saida, exist_ok=True)
            open(os.path.join(saida, "cancelar"), "w").close()
            p.wait(timeout=TIMEOUT)
            check(p.returncode == 3, "cancelar gera código 3")
        finally:
            if p.poll() is None:
                p.kill()
                p.wait()

        # 9. cancelar com o separador calado (carregando modelo) não espera a próxima linha
        saida = os.path.join(tmp, "s9")
        pid_arquivo = os.path.join(tmp, "pid9")
        ambiente = dict(os.environ, FALSO_SILENCIO="30", FALSO_PID=pid_arquivo)
        p = subprocess.Popen([sys.executable, ORQUESTRADOR] + base_args(saida, entrada, ["--model", "htdemucs_6s"]),
                             stdout=subprocess.PIPE, text=True, env=ambiente)
        try:
            check(esperar(lambda: os.path.exists(pid_arquivo)), "separador calado começou")
            open(os.path.join(saida, "cancelar"), "w").close()
            p.wait(timeout=10)
            check(p.returncode == 3, "cancelar com separador calado gera código 3")
        finally:
            if p.poll() is None:
                p.kill()
                p.wait()

        # 10. Windows: encerrar o orquestrador à força leva o separador junto
        if os.name == "nt":
            saida = os.path.join(tmp, "s10")
            pid_arquivo = os.path.join(tmp, "pid10")
            ambiente = dict(os.environ, FALSO_SILENCIO="30", FALSO_PID=pid_arquivo)
            p = subprocess.Popen([sys.executable, ORQUESTRADOR] + base_args(saida, entrada, ["--model", "htdemucs_6s"]),
                                 stdout=subprocess.PIPE, text=True, env=ambiente)
            try:
                check(esperar(lambda: os.path.exists(pid_arquivo) and os.path.getsize(pid_arquivo)), "filho começou")
                with open(pid_arquivo) as f:
                    filho = f.read()
            finally:
                p.kill()
                p.wait()
            check(esperar(lambda: not vivo(filho)), "filho morre junto com o orquestrador")
    finally:
        shutil.rmtree(tmp, ignore_errors=True)

    if falhas:
        print("%d falha(s)" % len(falhas))
        return 1
    print("separar_stems: todos os testes passaram")
    return 0


if __name__ == "__main__":
    sys.exit(main())
