"""Exportar áudio de ponta a ponta: formatos, uma por faixa, trecho, cauda, cancelar e substituir. Sem
dispositivo de áudio, com áudio gerado numa pasta temporária.

Uso: python3 tests/console/teste_exportar.py <daw_console> <pasta de trabalho no formato do console> [pasta local]
"""
import hashlib
import math
import os
import struct
import sys
import time
import wave

from console import Console

exe, folder = sys.argv[1], sys.argv[2]
local = sys.argv[3] if len(sys.argv) > 3 else folder
base = f"exp-{int(time.time())}"
os.makedirs(f"{local}/{base}/saida")
work = f"{folder}/{base}/saida"
here = f"{local}/{base}/saida"


def sine(name, freq, amplitude):
    with wave.open(f"{local}/{base}/{name}", "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(44100)
        w.writeframes(b"".join(struct.pack("<h", int(32767 * amplitude * math.sin(2 * math.pi * freq * i / 44100)))
                               for i in range(44100)))


def digest(name):
    with open(f"{here}/{name}", "rb") as f:
        return hashlib.sha256(f.read()).hexdigest()


def wav(name):
    """(formato, canais, taxa, bits, quadros, pico 0..1+)"""
    with open(f"{here}/{name}", "rb") as f:
        data = f.read()
    at, fmt = 12, None
    while at + 8 <= len(data):
        kind, size = data[at:at + 4], struct.unpack("<I", data[at + 4:at + 8])[0]
        body = data[at + 8:at + 8 + size]
        if kind == b"fmt ":
            tag, channels, rate, _, _, bits = struct.unpack("<HHIIHH", body[:16])
            if tag == 0xFFFE:
                tag = struct.unpack("<H", body[24:26])[0]
            fmt = (tag, channels, rate, bits)
        elif kind == b"data":
            tag, channels, rate, bits = fmt
            step = bits // 8
            values = range(0, len(body) - step + 1, step)
            if tag == 3:
                peak = max((abs(struct.unpack_from("<f", body, i)[0]) for i in values), default=0)
            else:
                full = 1 << (bits - 1)
                peak = max((abs(int.from_bytes(body[i:i + step], "little", signed=True)) for i in values),
                           default=0) / full
            return tag, channels, rate, bits, len(body) // (step * channels), peak
        at += 8 + size + size % 2
    raise ValueError(name)


def flac(name):
    """(canais, taxa, bits, quadros)"""
    with open(f"{here}/{name}", "rb") as f:
        data = f.read(42)
    assert data[:4] == b"fLaC"
    packed = int.from_bytes(data[18:26], "big")
    return ((packed >> 41) & 7) + 1, packed >> 44, ((packed >> 36) & 31) + 1, packed & ((1 << 36) - 1)


def mp3(name):
    """(canais, taxa, kbps) do primeiro quadro"""
    with open(f"{here}/{name}", "rb") as f:
        data = f.read()
    at = 0
    if data[:3] == b"ID3":
        at = 10 + (data[6] << 21 | data[7] << 14 | data[8] << 7 | data[9])
    while not (data[at] == 0xFF and data[at + 1] & 0xFE == 0xFA):  # MPEG-1 camada III
        at += 1
    kbps = [0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320][data[at + 2] >> 4]
    rate = [44100, 48000, 32000][(data[at + 2] >> 2) & 3]
    return 1 if data[at + 3] >> 6 == 3 else 2, rate, kbps


failures = []


def check(label, ok):
    print(("ok    " if ok else "FALHA ") + label)
    if not ok:
        failures.append(label)


def files():
    return sorted(os.listdir(here))


sine("a.wav", 440, 0.5)
sine("b.wav", 880, 0.25)

console = Console(exe, args=["--sem-audio"])
run = console.run


def last(command):
    return run(command)[-1].split()[-1]


def export(name, options="", must=True):
    return run(f'export "{work}/{name}" {options}', must=must, status=True, timeout=180)


def refused(name, options=""):
    return export(name, options, must=False)[1].startswith("erro:")


run("untitled!")
check("projeto vazio não exporta", refused("vazio.wav", "--bits 24"))
run("tempo 120")  # o projeto novo já vem com uma faixa vazia, a 1
first = last("track add audio Violão")
second = last("track add audio Baixo")
run(f'clip import {first} "{folder}/{base}/a.wav" 0')  # 0 a 1 s (tempos 0 a 2)
run(f'clip import {second} "{folder}/{base}/b.wav" 4')  # 2 a 3 s (tempos 4 a 6)

# uso antigo
export("antigo.wav")
tag, channels, rate, bits, frames, peak = wav("antigo.wav")
check("uso antigo: WAV 24 bits até o fim do último clipe", bits == 24 and abs(frames / rate - 3.0) < 0.01)
before = digest("antigo.wav")
check("uso antigo não sobrescreve", refused("antigo.wav") and digest("antigo.wav") == before)

# formatos
export("w16.wav", "--bits 16 --taxa 44100")
info = wav("w16.wav")
check("WAV 16 bits 44,1 kHz estéreo", info[1:4] == (2, 44100, 16) and abs(info[4] - 3 * 44100) <= 1)
export("w24.wav", "--bits 24 --taxa 96000 --mono")
info = wav("w24.wav")
check("WAV 24 bits 96 kHz mono", info[1:4] == (1, 96000, 24) and abs(info[4] - 3 * 96000) <= 1)
export("w32.wav", "--bits 32 --taxa 48000")
info = wav("w32.wav")
check("WAV 32 bits flutuante", info[0] == 3 and info[3] == 32 and 0.2 < info[5] <= 1.0)
export("f.flac", "--bits 16 --taxa 48000")
check("FLAC 16 bits", flac("f.flac") == (2, 48000, 16, 3 * 48000))
export("f24.flac", "--bits 32 --taxa 88200")
check("FLAC não passa de 24 bits", flac("f24.flac") == (2, 88200, 24, 3 * 88200))
for kbps, rate, options in ((320, 48000, ""), (192, 44100, ""), (256, 48000, "")):
    name = f"m{kbps}.mp3"
    export(name, f"--kbps {kbps} --taxa {rate} {options}")
    channels = 1 if options else 2
    size = os.path.getsize(f"{here}/{name}")
    check(f"MP3 {kbps} kbps {rate} Hz {channels} canal(is)",
          mp3(name) == (channels, rate, kbps) and abs(size - 3 * kbps * 125) < 0.1 * 3 * kbps * 125)
export("mono.mp3", "--kbps 320 --mono")
check("MP3 mono fica em 128 kbps (limite do Windows)", mp3("mono.mp3") == (1, 48000, 128))
export("m96.mp3", "--taxa 96000")
check("MP3 não passa de 48 kHz", mp3("m96.mp3")[1] == 48000)

# normalizar
export("norm.wav", "--bits 24 --normalizar")
check("normalizar deixa o pico em -1 dB", abs(wav("norm.wav")[5] - 10 ** (-1 / 20)) < 0.002)

# trecho
export("trecho.wav", "--bits 24 --trecho 1.1.1 1.3.1")
info = wav("trecho.wav")
check("trecho de 2 tempos dura 1 s", abs(info[4] / info[2] - 1.0) < 0.01)
export("vazio2.wav", "--bits 24 --trecho 1.3.1 2.1.1 --cauda")
info = wav("vazio2.wav")
check("trecho com cauda não toca o clipe que começa depois", info[5] < 0.001 and abs(info[4] / info[2] - 1.0) < 0.01)
check("fim antes do início é recusado", refused("x.wav", "--trecho 2.1.1 1.1.1"))

# cauda dos efeitos
export("seco.wav", "--bits 24 --cauda")
info = wav("seco.wav")
check("cauda sem efeitos não alonga", abs(info[4] / info[2] - 3.0) < 0.05)
delay = last(f"fx add {second} delay")
export("cauda.wav", "--bits 24 --cauda")
export("sem-cauda.wav", "--bits 24")
tail, dry = wav("cauda.wav"), wav("sem-cauda.wav")
check("cauda continua até o delay sumir (máx. 30 s)", 3.05 < tail[4] / tail[2] <= 33.01)
check("sem cauda termina no fim", abs(dry[4] / dry[2] - 3.0) < 0.01)
run(f"fx rm {delay}")

# uma por faixa: mute e solo não contam e voltam depois
run(f"mute {first} on")
export("um.wav", "--bits 24 --origem todas")
check("uma por faixa: nomes", "um, 2 Violão.wav" in files() and "um, 3 Baixo.wav" in files() and "um.wav" not in files())
one, two = wav("um, 2 Violão.wav"), wav("um, 3 Baixo.wav")
check("uma por faixa: faixa muda sai com som e mesmo tamanho", one[5] > 0.2 and two[5] > 0.1 and one[4] == two[4])
check("uma por faixa: cada arquivo só com a sua faixa", one[5] > 1.6 * two[5])
check("o mute volta depois", any(f"id {first} " in line and line.endswith(" mute") for line in run("track ls"))
      or print(run("track ls")))
export("mix.wav", "--bits 24")
check("no Master vale o que se ouve", wav("mix.wav")[5] < 0.7 * one[5])
run(f"mute {first} off")
export("so.wav", f"--bits 24 --origem {second}")
check("uma faixa só", [f for f in files() if f.startswith("so")] == ["so, 3 Baixo.wav"])

# substituir e cancelar (trecho longo: a exportação leva vários passos e o cancelar chega no meio)
long = "--trecho 1.1.1 201.1.1"
before = digest("w16.wav")
check("sem --substituir não sobrescreve", refused("w16.wav", "--bits 24") and digest("w16.wav") == before)
output, status = export("w16.wav", f"--bits 24 --substituir {long} --cancelar-em 0.3")
check("cancelar não toca no arquivo que já existia", "cancelado" in output and digest("w16.wav") == before)
output, _ = export("novo.wav", f"--bits 24 {long} --cancelar-em 0.9")
check("cancelar não deixa arquivo", "cancelado" in output and "novo.wav" not in files())
export("multi.wav", f"--bits 24 --origem todas {long} --cancelar-em 0.6")
check("cancelar no segundo arquivo não deixa o primeiro", not any(f.startswith("multi") for f in files()))
export("w16.wav", "--bits 24 --substituir")
check("substituir troca o arquivo", digest("w16.wav") != before and wav("w16.wav")[3] == 24)
check("pasta que não existe", refused("nao/existe.wav", "--bits 24"))
check("extensão que não combina", refused("x.wav", "--formato mp3"))
check("nenhum provisório sobra", not any(".parcial" in f for f in files()) or print(files()))

# pico acima de 0 dB
run(f"gain {first} 6")
run("master 6")
output, _ = export("alto.wav", "--bits 24")
check("avisa o pico acima de 0 dB", int(output[-1].split()[-1]) > 0 or print(output))
output, _ = export("alto32.wav", "--bits 32")
check("32 bits flutuante não corta", output[-1].endswith(" 0") and wav("alto32.wav")[5] > 1.0)
run("gain " + first + " 0")
run("master -3")

# substituir nunca alcança um áudio do projeto
os.makedirs(f"{here}/projeto")
run(f'saveas "{work}/projeto/Teste.prc"')
audio = f"{here}/projeto/Teste/Áudio/a.wav"
before = hashlib.sha256(open(audio, "rb").read()).hexdigest()
check("não substitui áudio do projeto",
      refused("projeto/Teste/Áudio/a.wav", "--bits 24 --substituir")
      and hashlib.sha256(open(audio, "rb").read()).hexdigest() == before)
export("projeto/Teste/depois.wav", "--bits 24")
check("o projeto continua exportando", wav("projeto/Teste/depois.wav")[5] > 0.2)

check("console fecha", console.close())
print(f"{len(failures)} falha(s)")
sys.exit(1 if failures else 0)
