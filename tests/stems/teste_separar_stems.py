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
    finally:
        shutil.rmtree(tmp, ignore_errors=True)

    if falhas:
        print("%d falha(s)" % len(falhas))
        return 1
    print("separar_stems: todos os testes passaram")
    return 0


if __name__ == "__main__":
    sys.exit(main())
