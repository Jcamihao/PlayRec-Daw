"""Undo e redo de todos os parâmetros de todos os efeitos, pelo console, sem salvar no meio.

Uso: python tests/fx_redo_test.py <daw_console> <pasta de trabalho, no formato que o console entende>

Cria um projeto por efeito na pasta. O console abre o dispositivo de áudio padrão (inclusive o
microfone): para rodar sem tocar em dispositivo real, compile com um patch temporário.
"""
import re
import subprocess
import sys
import time

KINDS = ["eq", "comp", "reverb", "delay", "eq3", "eq5", "eq8", "geq10", "geq15", "geq31", "ir", "drive"]
LINE = re.compile(r'^(\S+) ".*?" = (-?[\d.]+)')

exe, folder = sys.argv[1], sys.argv[2]
console = subprocess.Popen([exe], stdin=subprocess.PIPE, stdout=subprocess.PIPE, encoding="utf-8", errors="replace")


def run(command, must_succeed=True):
    console.stdin.write(command + "\n")
    console.stdin.flush()
    lines = []
    while True:
        line = console.stdout.readline()
        if not line:
            sys.exit("console fechou em: " + command)
        line = line.rstrip("\r\n")
        if line == "ok" or line.startswith("erro:"):
            if must_succeed and line != "ok":
                sys.exit(f"{command}: {line}")
            return lines, line
        lines.append(line)


def params(effect):
    found = {}
    for line in run(f"fx params {effect}")[0]:
        match = LINE.match(line)
        if match:
            limits = line[line.rindex("(") + 1:-1].split(" a ")
            found[match[1]] = (float(match[2]), float(limits[0]), float(limits[1]))
    return found


def other_value(key, value, low, high):
    if key == "type" or key.endswith("-type"):
        return (int(value) + 1) % 6
    if key.endswith("-slope"):
        return 24 if value != 24 else 48
    if key.endswith("-on"):
        return 1 - int(value)
    step = (high - low) * 0.1
    return round(value + step if value + step <= high else value - step, 3)


failures = []
checked = 0


def check(label, effect, key, expected):
    got = params(effect)[key][0]
    if abs(got - expected) > 0.002:
        failures.append(f"{label}: {key} = {got}, esperado {expected}")


def cycle(kind, effect, key):
    global checked
    before, low, high = params(effect)[key]
    run(f"fx set {effect} {key} {other_value(key, before, low, high)}")
    after = params(effect)[key][0]
    if abs(after - before) <= 0.002:
        failures.append(f"{kind}: {key} não mudou")
        return
    run("undo")
    check(f"{kind} undo", effect, key, before)
    _, status = run("redo", must_succeed=False)
    if status != "ok":
        failures.append(f"{kind} redo de {key}: {status}")
        return
    check(f"{kind} redo", effect, key, after)
    checked += 1


stamp = int(time.time())
for kind in KINDS:
    project = f"{folder}/redo-{kind}-{stamp}.tracktionedit"
    run(f'new! "{project}"')
    track = run("track add audio")[0][-1].split()[-1]
    effect = run(f"fx add {track} {kind}")[0][-1].split()[-1]
    for key in list(params(effect)):
        cycle(kind, effect, key)
    # Depois de salvar e reabrir o estado vem do arquivo, não do "fx add".
    run("save")
    run(f'open! "{project}"')
    cycle(kind + " reaberto", effect, next(iter(params(effect))))

console.stdin.write("quit!\n")
console.stdin.close()
console.wait(timeout=60)
for failure in failures:
    print("FAIL", failure)
print(f"{'PASSOU' if not failures else 'FALHOU'} ({checked} ciclos ok, {len(failures)} falhas)")
sys.exit(1 if failures else 0)
