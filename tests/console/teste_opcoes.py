"""Mapa de teclas e MIDI com entrada simulada, cenas da Session e áudio seguindo o andamento, sem dispositivo.

Uso: python3 tests/console/teste_opcoes.py <daw_console> <pasta de trabalho no formato do console> [pasta local]
"""
import math
import os
import struct
import sys
import time
import wave

from console import Console

exe, folder = sys.argv[1], sys.argv[2]
local = sys.argv[3] if len(sys.argv) > 3 else folder
base = f"opc-{int(time.time())}"
os.makedirs(f"{local}/{base}")
work, here = f"{folder}/{base}", f"{local}/{base}"

with wave.open(f"{here}/tom.wav", "wb") as w:  # 2 s de 440 Hz
    w.setnchannels(1)
    w.setsampwidth(2)
    w.setframerate(44100)
    w.writeframes(b"".join(struct.pack("<h", int(8000 * math.sin(2 * math.pi * 440 * i / 44100)))
                           for i in range(88200)))

console = Console(exe, args=("--sem-audio",))
run = console.run
failures = []


def check(label, ok):
    print(("ok    " if ok else "FALHA ") + label)
    if not ok:
        failures.append(label)


def text(command):
    return "\n".join(run(command))


def export(name):
    """O Tracktion prepara o áudio esticado em segundo plano: espera ficar pronto."""
    for _ in range(100):
        _, status = run(f'export "{work}/{name}"', must=False, status=True)
        if status == "ok" or "preparado" not in status:
            break
        time.sleep(0.2)
    check(f"exporta {name}", status == "ok")


def sound(name):
    """Duração audível (s) e frequência (Hz) do WAV exportado, pelos cruzamentos de zero."""
    with wave.open(f"{here}/{name}", "rb") as w:
        rate, channels, width = w.getframerate(), w.getnchannels(), w.getsampwidth()
        raw = w.readframes(w.getnframes())
    step = channels * width
    data = [int.from_bytes(raw[i:i + width], "little", signed=True) for i in range(0, len(raw), step)]
    threshold = max(map(abs, data)) * 0.1
    loud = [i for i, v in enumerate(data) if abs(v) > threshold]
    seconds = (loud[-1] - loud[0]) / rate
    middle = data[loud[0] + rate // 4: loud[-1] - rate // 4]
    crossings = sum(1 for a, b in zip(middle, middle[1:]) if a < 0 <= b)
    return seconds, crossings / (len(middle) / rate)


run(f'new! "{work}/p.tracktionedit"')
run("tempo 120")
track = run("track add audio Voz")[-1].split()[-1]

# Seguir o andamento: metade do andamento dobra a duração e a afinação fica.
run("clip follow import on")
clip = run(f'clip import {track} "{work}/tom.wav" 0')[-1].split()[-1]
check("importado já segue o andamento", text(f"clip info {clip}").endswith("segue 1"))
export("a120.wav")
run("tempo 60")
export("a60.wav")
(s1, f1), (s2, f2) = sound("a120.wav"), sound("a60.wav")
print(f"      120 BPM: {s1:.2f} s {f1:.0f} Hz; 60 BPM: {s2:.2f} s {f2:.0f} Hz")
check("a 60 BPM dura o dobro", abs(s2 - 2 * s1) < 0.3)
check("a afinação não muda", abs(f1 - 440) < 10 and abs(f2 - 440) < 10)
run(f"clip follow {clip} off")
check("desligar no clipe", text(f"clip info {clip}").endswith("segue 0"))
run("undo")
check("desfazer volta a seguir", text(f"clip info {clip}").endswith("segue 1"))

# Mapa: volume (1ª faixa) com espera e sem.
def gain():
    return text("track ls")


run("map add cc:1:7 volume:1")
run("map add cc:1:8 mute:1")
before = gain()
run("midi cc 1 7 0")
check("esperar passar: controle longe não mexe", gain() == before)
run("midi cc 1 7 127")
check("passou pelo valor: pega", gain() != before)
run("map pickup off")
before = gain()
run("midi cc 1 7 20")
check("pular para o valor", gain() != before)
before = gain()
run("midi cc 1 8 127")
check("botão muta a faixa", gain() != before)
run("map learn loop")
run("key l")
check("ensinar por tecla", "key:l loop" in text("map ls"))
run(f'map save "{work}/mapas.txt"')
saved = text("map ls")
run("map rm key:l")
run(f'map load "{work}/mapas.txt"')
check("mapa volta do arquivo", text("map ls") == saved)

# Session: grade de 2 e 4 compassos e a próxima cena.
run("scene count 3")
for value in ("2bar", "4bar", "none"):
    run(f"quantize {value}")
run("scene next on")
run("launch scene 0")  # cena vazia: não toca, mas a escolhida avança
check("avança para a próxima cena", text("launch next").endswith("cena escolhida 2"))
check("para na última", text("launch next").endswith("cena escolhida 2"))
run("scene next off")
run("launch scene 0")
check("sem avanço fica na disparada", text("launch next").endswith("cena escolhida 0"))
run("recq 16")
run("recq off")

console.close()
print("falhas:", len(failures))
sys.exit(1 if failures else 0)
