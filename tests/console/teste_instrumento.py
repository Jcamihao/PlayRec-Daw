"""Drum rack e Sampler SFZ pelo console, sem dispositivo de áudio: o export offline é ouvido pelos números.

Uso: python3 tests/console/teste_instrumento.py <daw_console> <pasta de trabalho no formato do console> [pasta local]

A pasta local é a mesma pasta vista pelo Python (WSL com o console do Windows); sem ela, vale a primeira.
"""
import struct
import sys
import time
import wave

from console import Console

exe, folder = sys.argv[1], sys.argv[2]
local = sys.argv[3] if len(sys.argv) > 3 else folder
stamp = int(time.time())


def sample(name, value=8000):
    with wave.open(f"{local}/{name}", "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(44100)
        w.writeframes(struct.pack("<h", value) * 44100)


def peak(name):
    """Pico (0 a 1) do WAV de 24 bits exportado; o módulo wave não lê WAVE_FORMAT_EXTENSIBLE antigo."""
    data = open(f"{local}/{name}", "rb").read()
    at = 12
    while data[at:at + 4] != b"data":
        at += 8 + struct.unpack("<I", data[at + 4:at + 8])[0]
    body = data[at + 8:]
    return max(abs(int.from_bytes(body[i:i + 3], "little", signed=True)) for i in range(0, len(body) - 2, 3)) / 8388608


failures = []


def check(label, ok):
    print(("ok    " if ok else "FALHA ") + label)
    if not ok:
        failures.append(label)


console = Console(exe, args=["--sem-audio"])
run = console.run


def export(label):
    name = f"inst-{stamp}-{label}.wav"
    run(f'export "{folder}/{name}"')
    return peak(name)


def instrument_track(kind, note):
    run(f'new! "{folder}/inst-{stamp}-{kind}.tracktionedit"')
    track = run(f"track add midi {kind}")[-1].split()[-1]
    instrument = run(f"inst add {track} {kind}")[-1].split()[-1]
    clip = run(f"clip midi {track} 0 2")[-1].split()[-1]
    run(f"note add {clip} {note} 0 1 100")
    return instrument


sample(f"bumbo-{stamp}.wav")
drum = instrument_track("drum", 36)
check("drum rack vazio exporta silêncio", export("vazio") == 0)
run(f'inst pad {drum} 0 "{folder}/bumbo-{stamp}.wav"')
check("pad carregado", "pad 0 ok volume 0 mudo 0" in run(f"inst ls {drum}"))
full = export("pad")
check(f"nota toca o pad (pico {full:.3f})", full > 0.01)
run(f"inst setpad {drum} 0 mute 1")
check("pad mudo exporta silêncio", export("mudo") == 0)
run("undo")
check("undo tira o mudo", export("undo") > 0.01)
run(f"inst setpad {drum} 0 volume -12")
quiet = export("baixo")
check(f"-12 dB baixa o pico (razão {quiet / full:.3f})", 0.2 < quiet / full < 0.3)
run("save")
run(f'open! "{folder}/inst-{stamp}-drum.tracktionedit"')
check("reabrir mantém o som", abs(export("reaberto") - quiet) < 0.01)

with open(f"{local}/piano-{stamp}.sfz", "w", encoding="utf-8") as f:
    f.write(f"<region> sample=bumbo-{stamp}.wav lokey=48 hikey=72 pitch_keycenter=60\n"
            "<region> sample=nao-existe.wav lokey=73 hikey=76 pitch_keycenter=74\n")
sampler = instrument_track("sfz", 60)
run(f'inst sfz {sampler} "{folder}/piano-{stamp}.sfz"')
check("sfz parcial", "sfz parcial teclas 25 faltam 1" in run(f"inst ls {sampler}"))
loud = export("sfz")
check(f"nota toca o sfz (pico {loud:.3f})", loud > 0.01)
run(f"inst set {sampler} volume -40")
check("volume -40 dB quase cala", export("sfz-baixo") < loud * 0.02)

# escolha de instrumento da faixa (menu da tela)
run(f'new! "{folder}/inst-{stamp}-escolha.tracktionedit"')
track = run(f"track add midi teclas")[-1].split()[-1]


def current():
    return run(f"inst atual {track}")[-1].split(maxsplit=2)


check("faixa nova sem instrumento", current()[1:] == ["0", "Sem instrumento"])
run(f"fx add {track} delay")
run(f"inst escolher {track} drum")
first = current()
check("escolhe o drum rack", first[2] == "Drum rack")
run(f"inst setpad {first[1]} 0 volume -6", must=False)
run(f'inst pad {first[1]} 0 "{folder}/bumbo-{stamp}.wav"')
run(f"inst escolher {track} sfz")
check("troca pelo sampler", current()[2] == "Sampler SFZ")
check("os efeitos ficam", any("delay" in line.lower() for line in run(f"fx ls {track}")))
run("undo")
again = current()
check("um desfazer traz o anterior com os ajustes", again[2] == "Drum rack"
      and any(line.startswith("pad 0 ok") for line in run(f"inst ls {again[1]}")))
refused = run(f"inst escolher {track} vst nao-existe", must=False, status=True)[1]
check("plugin que não abre não tira o antigo", "desconhecido" in refused and current()[2] == "Drum rack")
run(f"inst escolher {track} nenhum")
check("tirar o instrumento", current()[2] == "Sem instrumento")
run("undo")
check("desfazer devolve o tirado", current()[2] == "Drum rack")
audio = run(f"track add audio voz")[-1].split()[-1]
run(f"inst escolher {audio} drum", must=False)
check("faixa de áudio recusa", run(f"inst atual {audio}")[-1].split()[1] == "0")

console.close()
sys.exit("\n".join(failures) if failures else 0)
