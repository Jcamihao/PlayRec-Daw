#!/usr/bin/env python3
"""Testes de console da área de transferência (copy, cut, paste) e da consolidação (clip join).

Gera áudio de teste (senoides), roda daw_console.exe pelo cmd.exe e confere a saída, os
clipes listados, o arquivo consolidado e se os WAVs de origem continuam iguais.

Uso (no WSL, com o build de teste sem dispositivo de áudio, ver docs/HANDOFF.md):
  python3 tests/console/teste_edicao.py \
      --wsl-dir /mnt/c/Users/johnm/dev/daw-test/ui \
      --win-dir 'C:\\Users\\johnm\\dev\\daw-test\\ui' \
      --console 'C:\\Users\\johnm\\dev\\myDAW-ui\\build-ui\\Release\\daw_console.exe'

Os ids são os da sessão nova (faixas 1010, 1013, 1016; clipes 1020 a 1027). Se o console mudar a
sequência de ids, o teste para na primeira checagem de id e avisa.
"""
import argparse
import glob
import hashlib
import math
import os
import re
import struct
import subprocess
import sys
import time
import wave


def gerar_tom(caminho, freq, segundos, amp=0.4, taxa=44100):
    n = int(taxa * segundos)
    with wave.open(caminho, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(taxa)
        quadros = b"".join(
            struct.pack("<h", int(amp * 32767 * math.sin(2 * math.pi * freq * i / taxa))) for i in range(n)
        )
        w.writeframes(quadros)


def sha(caminho):
    with open(caminho, "rb") as f:
        return hashlib.sha256(f.read()).hexdigest()


class Console:
    """Roda o console com os comandos enviados pela entrada padrão, uma linha por vez.

    A pausa entre as linhas (--pausa) deixa o trabalho assíncrono do Tracktion terminar antes do próximo
    comando. Com pausa 0 (comandos em rajada) o desfazer do clip join pode não desfazer: corrida conhecida
    (ver docs/HANDOFF.md, "Desafios e riscos").
    """

    def __init__(self, wsl_dir, win_dir, console_exe, pausa):
        self.wsl_dir, self.win_dir, self.console_exe, self.pausa = wsl_dir, win_dir, console_exe, pausa

    def rodar(self, nome, linhas):
        with open(os.path.join(self.wsl_dir, nome + ".bat"), "w", encoding="utf-8", newline="") as f:
            f.write(f"@echo off\r\ncd /d {self.win_dir}\r\n\"{self.console_exe}\"\r\n")
        p = subprocess.Popen(["cmd.exe", "/c", f"{self.win_dir}\\{nome}.bat"],
                             stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        for linha in linhas:
            p.stdin.write((linha + "\r\n").encode("utf-8"))
            p.stdin.flush()
            time.sleep(self.pausa)
        p.stdin.close()
        saida = p.stdout.read()
        p.wait(timeout=900)
        return [l.rstrip("\r") for l in saida.decode("utf-8", errors="replace").split("\n")]


def clipes(saida):
    """Último 'clip ls' da saída: id -> (faixa, nome, início, duração)."""
    ultimo = {}
    bloco = {}
    for l in saida:
        m = re.match(r'^id (\d+) faixa (\d+) "(.*)" início (\S+) duração (\S+)$', l)
        if m:
            bloco[int(m.group(1))] = (int(m.group(2)), m.group(3), float(m.group(4)), float(m.group(5)))
        elif l == "ok" and bloco:
            ultimo, bloco = bloco, {}
    return ultimo


def ultimo_ok_ou_erro(saida):
    return [l for l in saida if l == "ok" or l.startswith("erro")]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--wsl-dir", required=True)
    ap.add_argument("--win-dir", required=True)
    ap.add_argument("--console", required=True)
    ap.add_argument("--pausa", type=float, default=0.3, help="segundos entre os comandos (padrão 0,3)")
    a = ap.parse_args()
    console = Console(a.wsl_dir, a.win_dir, a.console, a.pausa)
    falhas = []

    def checa(nome, ok, detalhe=""):
        print(("PASSOU  " if ok else "FALHOU  ") + nome + (("  " + detalhe) if detalhe and not ok else ""))
        if not ok:
            falhas.append(nome)

    t440 = os.path.join(a.win_dir, "tom440.wav")
    t880 = os.path.join(a.win_dir, "tom880.wav")
    t660 = os.path.join(a.win_dir, "tom660.wav")
    gerar_tom(os.path.join(a.wsl_dir, "tom440.wav"), 440, 2.0)
    gerar_tom(os.path.join(a.wsl_dir, "tom880.wav"), 880, 2.0)
    gerar_tom(os.path.join(a.wsl_dir, "tom660.wav"), 660, 2.0)
    hashes_antes = {n: sha(os.path.join(a.wsl_dir, n)) for n in ["tom440.wav", "tom880.wav", "tom660.wav"]}

    tag = "t" + str(int(time.time()))
    projeto = os.path.join(a.win_dir, f"t-{tag}.tracktionedit")
    setup = [
        f"new! {projeto}",
        "paste clip 1010 0",
        "paste track 1010",
        "track add audio A",
        "track add audio B",
        "track add midi M",
        f"clip import 1010 {t440} 0",
        f"clip import 1010 {t880} 8",
        f"clip import 1010 {t660} 16",
        f"clip import 1013 {t440} 0",
        "clip midi 1016 0 4",
    ]
    cenario = [
        # ids da sessão nova
        "clip ls",
        # área de transferência vazia
        "copy clip 1024", "paste clip 1013 20", "cut clip 1024",
        "clip ls", "undo", "clip ls", "redo", "clip ls",
        "paste clip 1013 30",
        "copy track 1010", "paste clip 1013 40", "paste track 1013", "track ls",
        # consolidação: erros primeiro
        "clip join 1020 1026", "clip join 1020 1020", "clip join 1020 9999", "clip join 1020",
        "cut clip 1027", "copy clip 1027", "copy track 9999", "paste clip 1016 0",
        # consolidação com clipe MIDI no projeto, leitura entre o join e o desfazer
        "clip join 1020 1022", "clip ls", "undo", "clip ls", "redo", "clip ls",
        "save", "close", f"open {projeto}", "clip ls", "track ls", "quit",
    ]
    saida = console.rodar("teste-edicao", setup + cenario)

    def linhas_com(prefixo):
        return [l for l in saida if l.startswith(prefixo)]

    checa("ids de faixa e clipe da sessão", linhas_com("faixa 1010") and linhas_com("faixa 1013")
          and linhas_com("faixa 1016") and "clipe 1020" in saida and "clipe 1027" in saida,
          "console mudou a sequência de ids; ajuste o teste")
    erros = [l for l in saida if l.startswith("erro")]
    checa("paste clip com área vazia recusa", "erro: área de transferência vazia" in saida)
    checa("paste track com área vazia recusa", saida.count("erro: área de transferência vazia") >= 2)
    # estados do clip ls, na ordem em que aparecem
    blocos = []
    atual = {}
    for l in saida:
        m = re.match(r'^id (\d+) faixa (\d+) "(.*)" início (\S+) duração (\S+)$', l)
        if m:
            atual[int(m.group(1))] = (int(m.group(2)), m.group(3), float(m.group(4)), float(m.group(5)))
        elif l == "ok" and atual:
            blocos.append(atual)
            atual = {}
    # blocos: 0 inicial, 1 após cut, 2 após undo do cut, 3 após redo, 4 após join, 5 após undo do join,
    # 6 após redo do join, 7 após save/close/open
    if len(blocos) >= 8:
        apos_paste = blocos[1]
        checa("cut tira o clipe 1024 da timeline", 1024 not in blocos[1] and 1024 in blocos[2])
        checa("undo do cut devolve o clipe 1024", 1024 in blocos[2])
        checa("redo do cut tira o clipe 1024 de novo", 1024 not in blocos[3])
        colado = [c for c in apos_paste.values() if c[0] == 1013 and c[1] == "tom660" and abs(c[2] - 20.0) < 1e-6]
        checa("paste clip cola cópia em faixa B, início 20", len(colado) == 1)
    else:
        checa("blocos de clip ls suficientes", False, f"achei {len(blocos)}")

    # track ls: cópia da faixa A entra logo abaixo de A
    tl = [l for l in saida if re.match(r"^\d+: id \d+ (audio|midi)", l)][:5]  # primeira listagem (a última vem depois do reopen)
    nomes = [re.search(r'"(.*)"', l).group(1) for l in tl]
    checa("paste track põe a cópia logo abaixo de A", nomes[:4] == ["Track 1", "A", "A (cópia)", "B"], str(nomes))
    checa("paste clip com faixa copiada recusa e não cria faixa",
          any("use paste track" in l for l in saida) and len(tl) == 5, str(len(tl)))

    # erros de join e de clipe midi
    checa("join de clipes de faixas diferentes recusa", "erro: os clipes precisam estar na mesma faixa" in saida)
    checa("join de um clipe só recusa", "erro: uso: clip join <clipe> <clipe> [...]" in saida)
    checa("cut de clipe MIDI recusa", "erro: só clipe de áudio entra na área de transferência" in saida)
    checa("copy track inexistente recusa", "erro: faixa não encontrada" in saida)

    # join com clipe MIDI no projeto e leitura (clip ls) antes do undo
    if len(blocos) >= 8:
        checa("join cria clipe consolidado de 12 tempos (0 a 12) na faixa A",
              any(c[1].startswith("Consolidado") and c[0] == 1010 and abs(c[2]) < 1e-6 and abs(c[3] - 12.0) < 1e-6
                  for c in blocos[4].values()))
        checa("undo do join devolve 1020 e 1022 e tira o consolidado (com clip ls antes)",
              1020 in blocos[5] and 1022 in blocos[5] and not any(c[1].startswith("Consolidado") for c in blocos[5].values()))
        checa("redo do join refaz o consolidado", any(c[1].startswith("Consolidado") for c in blocos[6].values()))
    ultimo = blocos[-1] if blocos else {}
    checa("save, close e open mantêm o consolidado", any(c[1].startswith("Consolidado") for c in ultimo.values()))

    # arquivo consolidado: 6 s (12 tempos a 120 BPM), tom de 440 no primeiro trecho, silêncio no vão, 880 depois
    nomes_cons = [c[1] for c in ultimo.values() if c[1].startswith("Consolidado")]
    if nomes_cons:
        wav = os.path.join(a.wsl_dir, nomes_cons[0] + ".wav")
        checa("arquivo consolidado existe", os.path.exists(wav), wav)
        if os.path.exists(wav):
            with open(wav, "rb") as f:
                arq = f.read()
            # 24 bits estéreo: pula o cabeçalho até o chunk data; pega o canal esquerdo
            pos = arq.find(b"data")
            tam = struct.unpack("<I", arq[pos + 4:pos + 8])[0]
            dados = arq[pos + 8:pos + 8 + tam]
            quadro = 6
            n = len(dados) // quadro
            taxa = 44100
            def amostras(ini_s, fim_s):
                a0, a1 = int(ini_s * taxa), min(int(fim_s * taxa), n)
                vals = []
                for i in range(a0, a1):
                    b = dados[i * quadro:i * quadro + 3]
                    v = int.from_bytes(b, "little", signed=True)
                    vals.append(v / 8388608.0)
                return vals
            def rms(v):
                return math.sqrt(sum(x * x for x in v) / len(v)) if v else 0.0
            def cruzamentos(v):
                return sum(1 for i in range(1, len(v)) if (v[i - 1] < 0) != (v[i] < 0))
            seg1 = amostras(0.1, 1.9)
            vao = amostras(2.1, 3.9)
            seg3 = amostras(4.1, 5.9)
            checa("duração do consolidado perto de 6 s", abs(n / taxa - 6.0) < 0.05, f"{n / taxa:.3f} s")
            checa("primeiro trecho tem o tom de 440 Hz", rms(seg1) > 0.05 and abs(cruzamentos(seg1) / 1.8 - 880) < 40,
                  f"rms={rms(seg1):.3f} cruz/s={cruzamentos(seg1) / 1.8:.0f}")
            checa("vão vira silêncio", rms(vao) < 1e-4, f"rms={rms(vao):.6f}")
            checa("trecho final tem o tom de 880 Hz", rms(seg3) > 0.05 and abs(cruzamentos(seg3) / 1.8 - 1760) < 60,
                  f"rms={rms(seg3):.3f} cruz/s={cruzamentos(seg3) / 1.8:.0f}")

    hashes_depois = {n: sha(os.path.join(a.wsl_dir, n)) for n in hashes_antes}
    checa("WAVs de origem não mudaram", hashes_antes == hashes_depois)

    print()
    print("falhas:", len(falhas))
    return 1 if falhas else 0


if __name__ == "__main__":
    sys.exit(main())
