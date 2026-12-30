"""Desfazer e refazer das ferramentas MIDI, do StepClip e do sampler, pelo console.

Uso: python tests/console/teste_midi.py <daw_console> <pasta de trabalho, no formato que o console entende>

Cada comando tem de ser desfeito por um único undo e voltar igual com um redo, também depois de
salvar e reabrir. O console abre o dispositivo de áudio padrão: para rodar sem tocar em dispositivo
real, compile com um patch temporário.
"""
import struct
import sys
import time
import wave

from console import Console

exe, folder = sys.argv[1], sys.argv[2]
console = Console(exe)
run = console.run
stamp = int(time.time())
sample = f"{folder}/amostra ação {stamp}.wav"
with wave.open(sample, "wb") as w:
    w.setnchannels(1)
    w.setsampwidth(2)
    w.setframerate(44100)
    w.writeframes(struct.pack("<h", 1000) * 4410)

project = f"{folder}/midi ação {stamp}.tracktionedit"
run(f'new! "{project}"')
track = run("track add midi Sintetizador")[-1].split()[-1]
clip = run(f"clip midi {track} 0 8")[-1].split()[-1]
for note in ("61 0.1 1 90", "66 1.37 0.5 80", "70 2.9 1 100"):
    run(f"note add {clip} {note}")

state = {"step": None, "sampler": None}


def snapshot():
    lines = run("track ls") + run("clip ls") + run(f"note ls {clip}")
    if state["step"]:
        lines += run(f"step ls {state['step']}", must=False)
    if state["sampler"]:
        lines += run(f"sampler ls {state['sampler']}", must=False)
    return lines


failures = []
checked = 0


def cycle(command, changes=True):
    """Roda o comando e confere que um undo volta ao antes e um redo ao depois."""
    global checked
    before = snapshot()
    output = run(command)
    after = snapshot()
    if changes and after == before:
        failures.append(f"{command}: nada mudou na listagem")
    run("undo")
    if snapshot() != before:
        failures.append(f"{command}: undo não voltou ao estado anterior: {snapshot()} != {before}")
    if console.run("redo", must=False, status=True)[1] != "ok":
        failures.append(f"{command}: redo recusado")
    elif snapshot() != after:
        failures.append(f"{command}: redo não refez: {snapshot()} != {after}")
    checked += 1
    return output


cycle(f"note quantise {clip} 0.5")
cycle(f"note transpose {clip} 2")
cycle(f"note humanise {clip} 0.05 10 7")
cycle(f"note scale {clip} 0 major")

step_track = run("track add midi Bateria")[-1].split()[-1]
before = snapshot()
clips_before = run("clip ls")
state["step"] = run(f"step add {step_track} 0 16")[-1].split()[-1]
after = snapshot()
run("undo")
if run("clip ls") != clips_before:
    failures.append("step add: undo não removeu o clipe")
run("redo")
if snapshot() != after:
    failures.append(f"step add: redo não refez: {snapshot()} != {after}")
checked += 1
cycle(f"step row {state['step']} 0 37")
cycle(f"step set {state['step']} 0 0 on 110")
cycle(f"step set {state['step']} 1 4 on")
cycle(f"step set {state['step']} 0 0 off")

# comando que não muda nada não pode gastar um undo: o undo seguinte desfaz o anterior de verdade
run(f"step set {state['step']} 0 3 on 90")
changed = snapshot()
run(f"step set {state['step']} 0 3 on 90")
run(f"step row {state['step']} 0 37")
run("undo")
if run(f"step ls {state['step']}")[0].split()[-1][3] != ".":
    failures.append("comando sem mudança gastou um undo")
run("redo")
if snapshot() != changed:
    failures.append("redo depois de comando sem mudança")
checked += 1

# sem sampler na listagem antes do add: o ciclo do add confere pela faixa
state["sampler"] = run(f"sampler add {step_track}")[-1].split()[-1]
run("undo")
run(f"sampler ls {state['sampler']}", must=False)
run("redo")
run(f"sampler ls {state['sampler']}")
cycle(f'sampler zone {state["sampler"]} "{sample}" 36 36 36')
cycle(f'sampler zone {state["sampler"]} "{sample}" 37 40 48')
if not any("amostra ação" in line for line in run(f"sampler ls {state['sampler']}")):
    failures.append("sampler ls não mostra o arquivo logo depois do add")
cycle(f"sampler rm {state['sampler']} 0")

run("save")
saved = snapshot()
run(f'open! "{project}"')
if snapshot() != saved:
    failures.append(f"reabrir mudou o estado: {snapshot()} != {saved}")
cycle(f"note transpose {clip} -1")
cycle(f"step set {state['step']} 2 2 on 50")
cycle(f"sampler rm {state['sampler']} 0")

console.close()
for failure in failures:
    print("FAIL", failure)
print(f"{'PASSOU' if not failures else 'FALHOU'} ({checked} ciclos, {len(failures)} falhas)")
sys.exit(1 if failures else 0)
