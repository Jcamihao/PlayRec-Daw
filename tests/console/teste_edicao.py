#!/usr/bin/env python3
"""Testes de console da área de transferência (copy, cut, paste) e da consolidação (clip join).

Gera áudio de teste (senoides), roda daw_console.exe pelo cmd.exe e confere a saída, os
clipes listados, o arquivo consolidado e se os WAVs de origem continuam iguais.

Uso (no WSL, com o build de teste sem dispositivo de áudio, ver docs/HANDOFF.md):
  python3 tests/console/teste_edicao.py \
      --wsl-dir /mnt/c/Users/johnm/dev/daw-test/ui \
      --win-dir 'C:\\Users\\johnm\\dev\\daw-test\\ui' \
      --console 'C:\\Users\\johnm\\dev\\myDAW-ui\\build-ui\\Release\\daw_console.exe'

Os ids não são fixos: uma primeira sessão só com a montagem lê os ids das faixas e dos clipes (eles
mudam quando o motor passa a criar mais itens por faixa, como o plugin de monitor) e a sessão de teste,
que repete a mesma montagem, usa os valores lidos.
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

    def montagem(arquivo, faixas, clipes_id):
        return [
            f"new! {arquivo}",
            f"paste clip {faixas[0]} 0",
            "paste track",
            "track add audio A",
            "track add audio B",
            "track add midi M",
            f"clip import {faixas[0]} {t440} 0",
            f"clip import {faixas[0]} {t880} 8",
            f"clip import {faixas[0]} {t660} 16",
            f"clip import {faixas[1]} {t440} 0",
            f"clip midi {faixas[2]} 0 4",
        ]

    def ids(saida, prefixo, total):
        achados = [int(m.group(1)) for m in (re.match(prefixo + r" (\d+)$", l) for l in saida) if m]
        if len(achados) != total:
            sys.exit(f"montagem: esperava {total} linhas '{prefixo} <id>', vieram {len(achados)}: {saida}")
        return achados

    sonda = os.path.join(a.win_dir, f"s-{tag}.tracktionedit")
    # os ids das faixas saem primeiro; com eles, a mesma montagem cria os clipes
    faixas = ids(console.rodar("sonda", montagem(sonda, [0, 0, 0], [])[:6] + ["quit!"]), "faixa", 3)
    sonda2 = os.path.join(a.win_dir, f"s2-{tag}.tracktionedit")
    clipes_id = ids(console.rodar("sonda", montagem(sonda2, faixas, []) + ["quit!"]), "clipe", 5)
    fa, fb, fm = faixas
    c440, c880, c660, cb, cm = clipes_id
    setup = montagem(projeto, faixas, clipes_id)
    cenario = [
        # ids da sessão nova
        "clip ls",
        # área de transferência vazia
        f"copy clip {c660}", f"paste clip {fb} 20", f"cut clip {c660}",
        "clip ls", "undo", "clip ls", "redo", "clip ls",
        f"paste clip {fb} 30",
        f"copy track {fa}", f"paste clip {fb} 40", "paste track", "track ls",
        # consolidação: erros primeiro
        f"clip join {c440} {cb}", f"clip join {c440} {c440}", f"clip join {c440} 999999", f"clip join {c440}",
        f"cut clip {cm}", f"copy clip {cm}", "copy track 999999", f"paste clip {fm} 0",
        # consolidação com clipe MIDI no projeto, leitura entre o join e o desfazer
        f"clip join {c440} {c880}", "clip ls", "undo", "clip ls", "redo", "clip ls",
        "save", "close", f"open {projeto}", "clip ls", "track ls", "quit",
    ]
    saida = console.rodar("teste-edicao", setup + cenario)

    def linhas_com(prefixo):
        return [l for l in saida if l.startswith(prefixo)]

    checa("ids da montagem iguais aos da sondagem",
          all(f"faixa {i}" in saida for i in faixas) and all(f"clipe {i}" in saida for i in clipes_id))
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
        checa("cut tira o clipe de 660 da timeline", c660 not in blocos[1] and c660 in blocos[2])
        checa("undo do cut devolve o clipe de 660", c660 in blocos[2])
        checa("redo do cut tira o clipe de 660 de novo", c660 not in blocos[3])
        colado = [c for c in apos_paste.values() if c[0] == fb and c[1] == "tom660" and abs(c[2] - 20.0) < 1e-6]
        checa("paste clip cola cópia em faixa B, início 20", len(colado) == 1)
    else:
        checa("blocos de clip ls suficientes", False, f"achei {len(blocos)}")

    # track ls: a cópia da faixa A entra no fim da lista, com nome novo
    tl = [l for l in saida if re.match(r"^\d+: id \d+ (audio|midi)", l)][:5]  # primeira listagem (a última vem depois do reopen)
    nomes = [re.search(r'"(.*)"', l).group(1) for l in tl]
    checa("paste track põe a cópia no fim", nomes[:5] == ["Track 1", "A", "B", "M", "A 2"], str(nomes))
    checa("paste clip com faixa copiada recusa e não cria faixa",
          any("use paste track" in l for l in saida) and len(tl) == 5, str(len(tl)))

    # erros de join e de clipe midi
    checa("join de clipes de faixas diferentes recusa", "erro: os clipes precisam estar na mesma faixa" in saida)
    checa("join de um clipe só recusa", "erro: uso: clip join <clipe> <clipe> [...]" in saida)
    checa("cut de clipe MIDI recusa", "erro: só clipe de áudio pode ser recortado" in saida)
    checa("copy track inexistente recusa", "erro: faixa não encontrada" in saida)

    # join com clipe MIDI no projeto e leitura (clip ls) antes do undo
    if len(blocos) >= 8:
        checa("join cria clipe consolidado de 12 tempos (0 a 12) na faixa A",
              any(c[1].startswith("Consolidado") and c[0] == fa and abs(c[2]) < 1e-6 and abs(c[3] - 12.0) < 1e-6
                  for c in blocos[4].values()))
        checa("undo do join devolve os dois originais e tira o consolidado (com clip ls antes)",
              c440 in blocos[5] and c880 in blocos[5] and not any(c[1].startswith("Consolidado") for c in blocos[5].values()))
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

    # vários clipes, MIDI, duplicar e apagar (segunda sessão, mesmos ids da montagem)
    extra = [
        f"note add {cm} 60 0 1", f"note add {cm} 64 2 1",
        f"clip midi {fm} 8 4",
        # dois de A: mantêm a distância (8 tempos) e cobrem o que estava embaixo
        f"copy clip {c440} {c880}", f"paste clip {fa} 16", "clip ls",
        "undo", "clip ls",
        f"copy clip {c440}", f"paste clip {fm} 0",
        f"copy clip {cm}", f"paste clip {fm} 24", "clip ls",
        f"duplicate clip {cm}", "clip ls",
        f"duplicate track {fa}", "track ls",
        f"track rm {fa} {fb}", "track ls",
        "undo", "track ls",
        "quit!",
    ]
    midi = console.rodar("teste-edicao-extra", montagem(os.path.join(a.win_dir, f"x-{tag}.tracktionedit"), faixas, clipes_id) + extra)
    listas, atual = [], {}
    for l in midi:
        m = re.match(r'^id (\d+) faixa (\d+) "(.*)" início (\S+) duração (\S+)$', l)
        if m:
            atual[int(m.group(1))] = (int(m.group(2)), m.group(3), float(m.group(4)), float(m.group(5)))
        elif l == "ok" and atual:
            listas.append(atual)
            atual = {}
    def inicios(lista, faixa):
        return sorted(c[2] for c in lista.values() if c[0] == faixa)
    checa("colar vários mantém a distância e cobre", len(listas) >= 4 and inicios(listas[0], fa) == [0.0, 8.0, 16.0, 24.0]
          and c660 not in listas[0], str(listas[:1]))
    checa("um desfazer tira os dois colados", len(listas) >= 4 and inicios(listas[1], fa) == [0.0, 8.0, 16.0] and c660 in listas[1])
    checa("áudio em faixa MIDI recusa", "erro: este clipe não entra nesta faixa" in midi)
    checa("copia e cola clipe MIDI", len(listas) >= 4 and 24.0 in inicios(listas[2], fm), str(inicios(listas[2], fm) if len(listas) > 2 else ""))
    checa("duplicar põe logo depois", len(listas) >= 4 and 4.0 in inicios(listas[3], fm), str(inicios(listas[3], fm) if len(listas) > 3 else ""))
    checa("duplicar faixa entra abaixo", any(re.match(r'^2: id \d+ audio "A 2"', l) for l in midi), str([l for l in midi if re.match(r"^\d+: id", l)]))

    nomes_finais = [m.group(1) for m in (re.match(r'^\d+: id \d+ \w+ +"(.*)" ', l) for l in midi) if m]
    # três listagens: 5 faixas (depois do duplicar), 3 (depois do rm) e 5 de novo (um só undo)
    cheia = ["Track 1", "A", "A 2", "B", "M"]
    checa("remover várias faixas num só desfazer", nomes_finais == cheia + ["Track 1", "A 2", "M"] + cheia, str(nomes_finais))

    # consolidar MIDI: do primeiro ao último marcado, com as notas
    junta = montagem(os.path.join(a.win_dir, f"j-{tag}.tracktionedit"), faixas, clipes_id)
    base = junta + [f"note add {cm} 60 0 1", f"clip midi {fm} 8 4"]
    achados = ids(console.rodar("teste-edicao-junta", base + ["quit!"]), "clipe", 6)
    cm2 = achados[-1]
    base2 = montagem(os.path.join(a.win_dir, f"j2-{tag}.tracktionedit"), faixas, clipes_id) + [
        f"note add {cm} 60 0 1", f"clip midi {fm} 8 4", f"note add {cm2} 67 1 2", f"clip join {cm} {cm2}", "clip ls", "quit!"]
    junto = console.rodar("teste-edicao-junta2", base2)
    novo = [int(m.group(1)) for m in (re.match(r"^clipe (\d+)$", l) for l in junto) if m][-1]
    checa("join de MIDI cria um clipe de 0 a 12", any(c[0] == fm and abs(c[2]) < 1e-6 and abs(c[3] - 12.0) < 1e-6 for c in clipes(junto).values()), str(clipes(junto)))
    notas = console.rodar("teste-edicao-notas", [l.replace(f"j2-{tag}", f"j3-{tag}") for l in base2[:-2]] + [f"note ls {novo}", "quit!"])
    checa("join de MIDI leva as notas", any(" 60 " in l or "60" in l.split() for l in notas) and any("67" in l.split() for l in notas),
          str(notas[-8:]))

    hashes_depois = {n: sha(os.path.join(a.wsl_dir, n)) for n in hashes_antes}
    checa("WAVs de origem não mudaram", hashes_antes == hashes_depois)

    print()
    print("falhas:", len(falhas))
    return 1 if falhas else 0


if __name__ == "__main__":
    sys.exit(main())
