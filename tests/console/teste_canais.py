"""Uma faixa por canal de entrada com canais simulados. Sem dispositivo de áudio.

Uso: python teste_canais.py <daw_console.exe>
"""
import os
import sys
import tempfile
from pathlib import Path

from console import Console

exe = sys.argv[1]
failures = 0


def check(ok, what):
    global failures
    print(("ok   " if ok else "FALHA ") + what)
    failures += 0 if ok else 1


def audio(console):
    return [line for line in console.run("track ls") if " audio " in line]


console = Console(exe, env=dict(os.environ, DAW_NO_AUDIO="1", DAW_SIM_INPUTS="32"), args=["--sem-audio"])
project = Path(tempfile.mkdtemp(prefix="daw-canais-")) / "canais.tracktionedit"
console.run(f'new "{project}"')
before = len(audio(console))
console.run("track add audio Voz")
voz = audio(console)[-1].split(" id ")[1].split()[0]
console.run(f'track in {voz} "Entrada 3"')
output = console.run('track canais "Entrada 1=Bumbo"')
tracks = audio(console)
check("faixas criadas: 31" in output, "31 canais sem faixa")
check(len(tracks) == before + 32, "32 faixas além das que o projeto já tinha")
check(any('"Bumbo"' in t and 'entrada "Entrada 1"' in t for t in tracks), "nome dado ao canal 1")
check(any('"Simulado 32"' in t and 'entrada "Entrada 32"' in t for t in tracks), "canal 32 com o nome do driver")
check(not any("armada" in t or "monitor" in t for t in tracks), "nada armado nem com monitor")
_, status = console.run("track canais", must=False, status=True)
check(status.startswith("erro:"), "de novo: nada a criar")
console.run("undo")
check(len(audio(console)) == before + 1, "um desfazer tira as 31")
console.close()
sys.exit(1 if failures else 0)
