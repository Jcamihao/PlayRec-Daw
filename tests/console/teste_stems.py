"""Separação de stems pelo console, com separadores falsos (sem torch, sem pesos, sem download).

Uso (Windows): python tests/console/teste_stems.py <daw_console> <pasta de trabalho>

Confere o grupo criado, o desfazer único, cancelar, fechar o projeto e o console no meio (os processos
filhos têm de morrer e a pasta sumir) e as mensagens de erro. Rode com DAW_NO_AUDIO=1 para o console não abrir
dispositivo de áudio.
"""
import math
import os
import struct
import subprocess
import sys
import time

from console import Console

exe, folder = sys.argv[1], sys.argv[2]
tests = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
fake = os.path.join(tests, "stems", "fixtures", "separar_falso.py")
stamp = int(time.time())
work = os.path.join(folder, f"stems ação {stamp}")
os.makedirs(work)
pid_file = os.path.join(work, "pid.txt")
failures = []
checked = 0


def check(ok, name):
    global checked
    checked += 1
    if not ok:
        failures.append(name)


def alive(pid):
    out = subprocess.run(["tasklist", "/FI", f"PID eq {int(pid)}", "/NH"], capture_output=True, timeout=30).stdout
    return str(int(pid)).encode() in out.split()


def wait_for(condition, seconds=20):
    end = time.time() + seconds
    while time.time() < end:
        if condition():
            return True
        time.sleep(0.2)
    return False


def wav24(path, seconds=1.0, rate=48000):
    """WAV PCM de 24 bits estéreo, como os que o DAW grava."""
    frames = bytearray()
    for i in range(int(rate * seconds)):
        value = int(2000000 * math.sin(2 * math.pi * 220 * i / rate)) & 0xFFFFFF
        frames += value.to_bytes(3, "little") * 2
    header = b"RIFF" + struct.pack("<I", 36 + len(frames)) + b"WAVEfmt "
    header += struct.pack("<IHHIIHH", 16, 1, 2, rate, rate * 6, 6, 24) + b"data" + struct.pack("<I", len(frames))
    with open(path, "wb") as f:
        f.write(header + frames)


def status(console):
    return console.run("stems status")[-1]


def finished(console):
    wait_for(lambda: not status(console).startswith("separando"))
    return status(console)


def stem_folders():
    root = os.path.join(work, "stems")
    return sorted(os.listdir(root)) if os.path.isdir(root) else []


def setup(console, name):
    project = os.path.join(work, name + ".tracktionedit")
    console.run(f'new! "{project}"')
    track = console.run('track add audio "Guitarra ção"')[-1].split()[-1]
    clip = console.run(f'clip import {track} "{source}" 2')[-1].split()[-1]
    console.run(f'stems config python="{sys.executable}" script="{fake}"')
    return project, clip


def start_slow(console, clip, **extra):
    """Separação que fica parada no separador falso; devolve o pid do processo neto."""
    if os.path.exists(pid_file):
        os.remove(pid_file)
    console.run(f"stems sep {clip} model=htdemucs_6s")
    if not wait_for(lambda: os.path.exists(pid_file) and os.path.getsize(pid_file)):
        failures.append("o separador falso não começou: " + status(console))
        return None
    with open(pid_file) as f:
        return f.read()


source = os.path.join(work, "mix ação.wav")
wav24(source)

# 1. caminho feliz: grupo, faixas, mute e um único desfazer
console = Console(exe)
project, clip = setup(console, "feliz")
before = console.run("track ls") + console.run("clip ls")
console.run(f"stems sep {clip} model=htdemucs_6s keep=guitar,piano")
result = finished(console)
check(result.startswith("pronto"), "separação termina: " + result)
tracks = console.run("track ls")
clips = console.run("clip ls")
after = tracks + clips
text = "\n".join(tracks)
check("Stems de Guitarra ção" in text and any("Piano" in l for l in tracks)
      and sum("Guitarra" in l for l in tracks) == 3, "grupo e faixas criados: " + text)
check("Bateria" not in text, "só os stems escolhidos")
check(sum(" início " in line for line in clips) == 3, "um clipe por stem: " + str(clips))
console.run("undo")
check(console.run("track ls") + console.run("clip ls") == before, "um undo remove tudo e tira o mute")
line = console.run("redo", must=False, status=True)[1]
check(line == "ok" and console.run("track ls") + console.run("clip ls") == after, "redo refaz tudo: " + line)
console.run("undo")
check(console.run("track ls") + console.run("clip ls") == before, "segundo undo igual")
console.run("redo")

# 1b. Detalhar: as peças entram logo abaixo da origem, sem grupo novo; a origem fica muda; um undo volta tudo
det = Console(exe)
_, parte = setup(det, "detalhar")
antes = det.run("track ls")
det.run(f"stems sep {parte} model=drumsep")
result = finished(det)
check(result.startswith("pronto"), "detalhar termina: " + result)
linhas = det.run("track ls")
pos = next(i for i, l in enumerate(linhas) if "Guitarra" in l)
abaixo = linhas[pos + 1:pos + 7]
pecas = ["Bumbo", "Caixa", "Tons e surdo", "Hi-hat", "Condução", "Crash"]
check(all(any(p in l for l in abaixo) for p in pecas), "peças logo abaixo da origem: " + "\n".join(linhas))
check("Stems de" not in "\n".join(linhas), "Detalhar não cria grupo")
check(" mute" in linhas[pos], "origem fica muda")
det.run("undo")
check(det.run("track ls") == antes, "um undo volta as faixas e o mute")
det.run("redo")
det.close()

# 1c. Detalhar um stem que está num grupo: as partes entram no mesmo grupo, logo abaixo dele, sem grupo aninhado
det = Console(exe)
_, mix = setup(det, "detalhar no grupo")
det.run(f"stems sep {mix} model=htdemucs_6s keep=guitar,piano")
finished(det)
antes = det.run("track ls")
stem = next(l.split()[1] for l in det.run("clip ls") if '_guitarra"' in l)
det.run(f"stems sep {stem} model=guitar_split")
result = finished(det)
check(result.startswith("pronto"), "detalhar no grupo termina: " + result)
linhas = det.run("track ls")
texto = "\n".join(linhas)
pos = next(i for i, l in enumerate(linhas) if l.startswith(" ") and '"Guitarra"' in l)
recuo = len(linhas[pos]) - len(linhas[pos].lstrip())
check([l.split('"')[1] for l in linhas[pos + 1:pos + 3]] == ["Solo", "Base"]
      and all(len(l) - len(l.lstrip()) == recuo for l in linhas[pos + 1:pos + 3]), "partes no grupo da origem: " + texto)
check(sum(" group " in l for l in linhas) == 1, "sem grupo novo: " + texto)
check(" mute" in linhas[pos], "stem de origem fica mudo")
det.run("undo")
check(det.run("track ls") == antes, "um undo volta o Detalhar no grupo")
det.close()

# 2. mute=off e erros de uso
line = console.run(f"stems sep {clip} keep=guitar", must=False, status=True)[1]
check(line.startswith("erro:"), "guitarra não existe no roformer_hybrid")
line = console.run("stems cancel", must=False, status=True)[1]
check(line.startswith("erro:"), "cancelar sem separação")

# 3. cancelar: responde na hora, mata o neto e apaga a pasta
console.close()
env = dict(os.environ, FALSO_PID=pid_file, FALSO_SILENCIO="60")
console = Console(exe, env=env)
project, clip = setup(console, "cancelar")
folders = stem_folders()
pid = start_slow(console, clip)
line = console.run(f"stems sep {clip}", must=False, status=True)[1]
check("andamento" in line, "segunda separação recusada: " + line)
started = time.time()
console.run("stems cancel")
check(time.time() - started < 2, "cancelar não trava o console")
result = finished(console)
check(result.startswith("cancelado"), "estado cancelado: " + result)
check(pid and wait_for(lambda: not alive(pid)), "cancelar mata o processo neto")
check(stem_folders() == folders, "cancelar apaga a pasta")

# 4. fechar o projeto no meio e abrir outro
pid = start_slow(console, clip)
console.run("close!", must=False)
project, clip = setup(console, "outro")
result = finished(console)
check(result.startswith("cancelado"), "trocar de projeto cancela: " + result)
check(pid and wait_for(lambda: not alive(pid)), "trocar de projeto mata o neto")
time.sleep(1)
check("Stems de" not in "\n".join(console.run("track ls")), "nada entra no projeto novo")
check(stem_folders() == folders, "trocar de projeto apaga a pasta")

# 5. sair do console no meio
pid = start_slow(console, clip)
started = time.time()
check(console.close(timeout=20), "quit! durante a separação encerra o console")
check(time.time() - started < 10, "quit! não demora")
check(pid and wait_for(lambda: not alive(pid)), "quit! mata o neto")
check(stem_folders() == folders, "quit! apaga a pasta")

# 6. projeto sem título salvo durante a separação: os stems acompanham o projeto salvo
env = dict(os.environ, FALSO_SILENCIO="4")
console = Console(exe, env=env)
console.run("untitled", must=False)
track = console.run("track add audio Voz")[-1].split()[-1]
clip = console.run(f'clip import {track} "{source}" 0')[-1].split()[-1]
console.run(f'stems config python="{sys.executable}" script="{fake}"')
console.run(f"stems sep {clip} model=htdemucs_6s keep=vocals")
saved = os.path.join(work, "salvo depois", "p.tracktionedit")
os.makedirs(os.path.dirname(saved))
console.run(f'saveas "{saved}"')
result = finished(console)
check(result.startswith("pronto"), "salvar no meio conclui: " + result)
target = os.path.join(os.path.dirname(saved), "p", "stems")  # <Nome>/<Nome>.prc
check(os.path.isdir(target) and any("Voz_voz.wav" in os.listdir(os.path.join(target, d)) for d in os.listdir(target)),
      "stems foram para a pasta do projeto salvo")
check(os.path.isdir(target) and len(os.listdir(target)) == 1, "não sobra cópia parcial da separação")
console.run("save")
console.close()

# 7. clipe que não é WAV: o DAW converte antes de chamar o separador
aiff = os.path.join(work, "mix ação.aiff")
samples = b"".join(struct.pack(">h", int(8000 * math.sin(i / 20))) for i in range(44100))
with open(aiff, "wb") as f:
    rate = bytes([0x40, 0x0E, 0xAC, 0x44, 0, 0, 0, 0, 0, 0])  # 44100 em float de 80 bits
    comm = b"COMM" + struct.pack(">IhIh", 18, 1, 44100, 16) + rate
    sound = b"SSND" + struct.pack(">III", len(samples) + 8, 0, 0) + samples
    f.write(b"FORM" + struct.pack(">I", 4 + len(comm) + len(sound)) + b"AIFF" + comm + sound)
console = Console(exe)
project, clip = setup(console, "aiff")
track = console.run("track add audio Teclado")[-1].split()[-1]
clip = console.run(f'clip import {track} "{aiff}" 0')[-1].split()[-1]
console.run(f"stems sep {clip} model=htdemucs_6s keep=piano mute=off")
result = finished(console)
check(result.startswith("pronto"), "AIFF separa: " + result)
check(" mute" not in "\n".join(console.run("track ls")), "mute=off não muta")
check(not any("_entrada.wav" in files for _, _, files in os.walk(os.path.join(work, "stems"))),
      "WAV temporário apagado")
console.close()

# 8. erros legíveis
console = Console(exe)
project, clip = setup(console, "erros")
console.run('stems config python="C:\\nao existe\\python.exe"')
console.run(f"stems sep {clip} model=htdemucs_6s")
result = finished(console)
check(result.startswith("erro") and "Python" in result, "sem Python: " + result)
broken = os.path.join(work, "quebrado.py")
with open(broken, "w", encoding="utf-8") as f:
    f.write("raise SystemExit('estourou antes do protocolo')\n")
console.run(f'stems config python="{sys.executable}" script="{broken}"')
console.run(f"stems sep {clip} model=htdemucs_6s")
result = finished(console)
check(result.startswith("erro") and "estourou antes do protocolo" in result, "erro do Python aparece: " + result)
real = os.path.join(os.path.dirname(tests), "tools", "stems", "separar_stems.py")
probe = subprocess.run([sys.executable, "-c", "import importlib.util as u;print(u.find_spec('demucs') is None)"],
                       capture_output=True, text=True, timeout=60).stdout.strip()
if probe == "True":
    console.run(f'stems config script="{real}"')
    console.run(f"stems sep {clip}")
    result = finished(console)
    check(result.startswith("erro") and "demucs" in result, "sem demucs: " + result)
check("Stems de" not in "\n".join(console.run("track ls")), "erros não mexem no projeto")
console.close()

for failure in failures:
    print("FAIL", failure)
print(f"{'PASSOU' if not failures else 'FALHOU'} ({checked} checagens, {len(failures)} falhas)")
sys.exit(1 if failures else 0)
