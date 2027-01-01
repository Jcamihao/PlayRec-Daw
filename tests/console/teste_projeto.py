"""Projeto salvo em pasta própria: <Nome>/<Nome>.prc com as cópias de tudo que usa. Sem dispositivo de áudio,
com áudio gerado numa pasta temporária.

Uso: python3 tests/console/teste_projeto.py <daw_console> <pasta de trabalho no formato do console> [pasta local]

A pasta local é a mesma pasta vista pelo Python (WSL com o console do Windows); sem ela, vale a primeira.
"""
import hashlib
import math
import os
import shutil
import struct
import sys
import time
import wave

from console import Console

exe, folder = sys.argv[1], sys.argv[2]
local = sys.argv[3] if len(sys.argv) > 3 else folder
base = f"proj-{int(time.time())}"
os.makedirs(f"{local}/{base}/origem/kit/amostras")
os.makedirs(f"{local}/{base}/outra")
os.makedirs(f"{local}/{base}/destino")
work = f"{folder}/{base}"
here = f"{local}/{base}"


def sample(name, freq, value=8000):
    with wave.open(f"{here}/{name}", "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(44100)
        w.writeframes(b"".join(struct.pack("<h", int(value * math.sin(2 * math.pi * freq * i / 44100)))
                               for i in range(44100)))


def digest(path):
    with open(path, "rb") as f:
        return hashlib.sha256(f.read()).hexdigest()


def tree(path):
    return sorted(os.path.relpath(os.path.join(d, f), path).replace("\\", "/")
                  for d, _, files in os.walk(path) for f in files)


failures = []


def check(label, ok):
    print(("ok    " if ok else "FALHA ") + label)
    if not ok:
        failures.append(label)


sample("origem/voz.wav", 440)
sample("outra/voz.wav", 880)  # mesmo nome, outro conteúdo
sample("origem/bumbo.wav", 110)
sample("origem/kit/amostras/nota.wav", 330)
sample("origem/comum.wav", 550)
sample("origem/caixa.wav", 660, 2000)  # IR do gabinete
sample("origem/zona.wav", 220)
with open(f"{here}/origem/kit/piano.sfz", "w", encoding="utf-8") as f:
    f.write("<region> sample=amostras/nota.wav lokey=48 hikey=60 pitch_keycenter=60\n"
            "<region> sample=../comum.wav lokey=61 hikey=72 pitch_keycenter=60\n")
originals = {name: digest(f"{here}/{name}") for name in tree(here)}

console = Console(exe, args=["--sem-audio"])
run = console.run


def last(command):
    return run(command)[-1].split()[-1]


def export(path):
    run(f'export "{path}"')
    return path


def audio_of(path):
    """Só as amostras: o cabeçalho do WAV exportado leva a data."""
    with open(path, "rb") as f:
        data = f.read()
    at = 12
    while data[at:at + 4] != b"data":
        at += 8 + struct.unpack("<I", data[at + 4:at + 8])[0]
    return data[at + 8:]


def clip_count(track):
    return len([line for line in run("clip ls") if f" faixa {track} " in line])


run("untitled!")
audio = last("track add audio voz")
run(f'clip import {audio} "{work}/origem/voz.wav" 0')
run(f'clip import {audio} "{work}/origem/voz.wav" 4')
keys = last("track add midi teclas")
sampler = last(f"inst add {keys} sfz")
run(f'inst sfz {sampler} "{work}/origem/kit/piano.sfz"')
clip = last(f"clip midi {keys} 0 2")
run(f"note add {clip} 64 0 1 100")
kit = last("track add midi bateria")
drum = last(f"inst add {kit} drum")
run(f'inst pad {drum} 0 "{work}/origem/bumbo.wav"')
clip = last(f"clip midi {kit} 0 2")
run(f"note add {clip} 36 1 1 100")
cabinet = last(f"fx add {audio} ir")
run(f'fx ir {cabinet} "{work}/origem/caixa.wav"')
other = last("track add midi sampler")
zone = last(f"sampler add {other}")
run(f'sampler zone {zone} "{work}/origem/zona.wav" 40 60 80')
clip = last(f"clip midi {other} 0 2")
run(f"note add {clip} 60 0 1 100")
before = export(f"{work}/antes.wav")

# salvar como: cria <Nome>/<Nome>.prc
run(f'saveas "{work}/destino/Canção.prc"')
project = f"{here}/destino/Canção"
files = tree(project)
check("cria a pasta com o nome e o .prc dentro", "Canção.prc" in files)
check("não cria pastas vazias nem repete arquivo",
      files == ["Canção.prc", "Modelos/caixa.wav", "Samples/bumbo.wav", "Samples/piano/comum.wav",
                "Samples/piano/kit/amostras/nota.wav", "Samples/piano/kit/piano.sfz", "Samples/zona.wav", "Áudio/voz.wav"]
      or print(files))
text = open(f"{project}/Canção.prc", encoding="utf-8").read()
check("o .prc só tem caminhos relativos", "origem/voz" not in text.replace("\\", "/") and base not in text)

saved = export(f"{work}/salvo.wav")
check("salvo soa igual ao rascunho", audio_of(f"{here}/salvo.wav") == audio_of(f"{here}/antes.wav"))

# importar depois de salvo; mesmo nome com outro conteúdo ganha sufixo
run(f'clip import {audio} "{work}/outra/voz.wav" 8')
run("save")
check("nome repetido ganha sufixo", os.path.isfile(f"{project}/Áudio/voz (2).wav")
      and digest(f"{project}/Áudio/voz (2).wav") == originals["outra/voz.wav"]
      and digest(f"{project}/Áudio/voz.wav") == originals["origem/voz.wav"])
run("save")
check("salvar de novo não duplica", len(tree(project)) == len(files) + 1)

# desfazer e refazer continuam válidos depois de salvar
run("undo")
check("undo depois de salvar", clip_count(audio) == 2)
run("redo")
check("redo depois de salvar", clip_count(audio) == 3)
full = export(f"{work}/cheio.wav")

# arquivo de projeto já existente não é substituído por engano
_, line = run(f'saveas "{work}/destino/outro.prc"', status=True)
_, line = run(f'saveas "{work}/destino/outro.prc"', status=True, must=False)
check("salvar como no próprio arquivo vale", line == "ok")
_, line = run(f'saveas "{work}/destino/Canção.prc"', status=True, must=False)
check("não substitui outro projeto sem confirmar", line.startswith("erro:"))

# salvar como para outro lugar copia tudo, sem mexer no original
snapshot = {name: digest(f"{project}/{name}") for name in tree(project)}
os.makedirs(f"{here}/segundo/Cópia")
run(f'saveas "{work}/segundo/Cópia/Cópia.prc"')  # pasta já com o nome: não cria outra
copy = f"{here}/segundo/Cópia"
check("não cria <Nome>/<Nome>", os.path.isfile(f"{copy}/Cópia.prc") and not os.path.exists(f"{copy}/Cópia"))
check("salvar como mantém a estrutura",
      tree(copy) == sorted([n for n in snapshot if n != "Canção.prc"] + ["Cópia.prc"]) or print(tree(copy)))
check("o original não muda", {name: digest(f"{project}/{name}") for name in tree(project)} == snapshot)
run("undo")
check("undo depois do salvar como", clip_count(audio) == 2)
run("redo")
run("save")
console.close()  # solta os arquivos (o Windows não deixa mover pasta com arquivo aberto)

# mover e renomear a pasta, sem os arquivos de origem
shutil.move(copy, f"{here}/movido")
os.rename(f"{here}/origem", f"{here}/origem-fora")
os.rename(f"{here}/outra", f"{here}/outra-fora")
console = Console(exe, args=["--sem-audio"])
run = console.run
run(f'open "{work}/movido/Cópia.prc"')
check("reabre movido com os três clipes", clip_count(audio) == 3)
after = export(f"{work}/movido/depois.wav")
check("exporta igual depois de mover", audio_of(f"{here}/movido/depois.wav") == audio_of(f"{here}/cheio.wav"))

# arquivo ausente: salva, avisa e não perde o resto
os.remove(f"{here}/movido/depois.wav")
os.remove(f"{here}/movido/Samples/bumbo.wav")
output = run(f'saveas "{work}/destino/Falta.prc"')
check("lista o arquivo ausente", any("bumbo.wav" in line for line in output))

# falha no meio (uma pasta não pode ser criada): nada muda
os.makedirs(f"{here}/falha/Quebrado")
open(f"{here}/falha/Quebrado/Áudio", "w").close()
_, line = run(f'saveas "{work}/falha/Quebrado.prc"', status=True, must=False)
check("falha na cópia vira erro", line.startswith("erro:"))
check("falha não deixa .prc nem cópias", tree(f"{here}/falha/Quebrado") == ["Áudio"]
      or print(tree(f"{here}/falha/Quebrado")))
run("save")  # o projeto anterior continua sendo o atual
check("o projeto anterior continua", "Falta.prc" in tree(f"{here}/destino/Falta"))

# projeto antigo (.tracktionedit solto) continua abrindo e, no salvar como, passa à estrutura nova
os.makedirs(f"{here}/antigo")
run(f'new! "{work}/antigo/velho.tracktionedit"')
track = last("track add audio a")
run(f'clip import {track} "{work}/origem-fora/voz.wav" 0')
run("save")
check("salvar projeto antigo não cria pastas", tree(f"{here}/antigo") == ["velho.tracktionedit"])
run(f'open! "{work}/antigo/velho.tracktionedit"')
check("projeto antigo reabre", clip_count(track) == 1)
run(f'saveas "{work}/antigo/Novo.prc"')
check("salvar como converte o antigo", tree(f"{here}/antigo/Novo") == ["Novo.prc", "Áudio/voz.wav"])

check("originais intactos", all(digest(f"{here}/{name.replace('origem/', 'origem-fora/').replace('outra/', 'outra-fora/')}") == value
                                for name, value in originals.items()))
console.close()
if not failures:
    shutil.rmtree(here)  # só o que este teste criou
sys.exit(1 if failures else 0)
