"""Timbres pelo console, sem dispositivo de áudio (DAW_NO_AUDIO) e com pasta própria (DAW_TIMBRES_DIR).

Uso: python tests/console/teste_timbres.py <daw_console> <pasta de trabalho, no formato que o console entende>
"""
import os
import struct
import sys
import time
import wave

from console import Console

exe, folder = sys.argv[1], sys.argv[2]
work = os.path.join(folder, f"timbres {int(time.time())}")
library = os.path.join(work, "biblioteca")
os.makedirs(library)
console = Console(exe, env=dict(os.environ, DAW_NO_AUDIO="1", DAW_TIMBRES_DIR=library))
run = console.run
failures = []


def check(condition, what):
    if not condition:
        failures.append(what)


def fails(command, text):
    _, line = run(command, must=False, status=True)
    check(line.startswith("erro:") and text in line, f"{command}: esperava erro com '{text}', veio '{line}'")


def last_id(output):
    return output[-1].split()[-1]


def chain(track):
    return run(f"timbre show {track}")[1:]


def header(track):
    return run(f"timbre show {track}")[0]


def effects(track):
    """Cadeia com todos os ajustes, sem os ids (mudam ao recriar)."""
    result = []
    for line in run(f"fx ls {track}"):
        words = line.split()
        result.append(words[3:] + run(f"fx params {words[2]}"))
    return result


def effect_id(track, index):
    return run(f"fx ls {track}")[index].split()[2]


def wav(name, value=1000):
    path = os.path.join(work, name)
    with wave.open(path, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(44100)
        w.writeframes(struct.pack("<h", value) * 441)
    return path


project = os.path.join(work, "projeto.tracktionedit")
run(f'new! "{project}"')
one = last_id(run("track add audio Guitarra"))
two = last_id(run("track add audio Outra"))

fails(f'timbre save {one} "Vazio" Guitarra', "não tem plugins")
run(f"fx add {one} comp")
run(f"fx add {one} delay")
run(f"fx add {one} eq8")
ir = wav("gabinete.wav")
run(f"fx add {one} ir")
run(f'fx ir {effect_id(one, 3)} "{ir}"')
run(f"fx set {effect_id(one, 1)} length 320")
run(f"fx off {effect_id(one, 2)}")

fails(f'timbre save {one} "  " Guitarra', "nome")
fails(f'timbre save {one} "Base" Banda', "grupo")
timbre = last_id(run(f'timbre save {one} "Base de estrada" Guitarra fav'))
listing = run("timbre ls")
check(listing[0] == f'{timbre} Guitarra "Base de estrada" fav', f"ls: {listing}")
check(len(listing) == 5 and "desligado" in listing[3], f"ls sem os quatro plugins: {listing}")
check(header(one) == f'timbre {timbre} "Base de estrada"', f"recém-salvo conta como alterado: {header(one)}")

# alterado, voltar ao salvo e um passo de desfazer
saved = effects(one)
run(f"fx set {effect_id(one, 1)} length 500")
check(header(one).endswith("alterado"), "ajuste não marcou alterado")
altered = effects(one)
run(f"timbre revert {one}")
check(effects(one) == saved and not header(one).endswith("alterado"), f"revert: {effects(one)} != {saved}")
run("undo")
check(effects(one) == altered and header(one).endswith("alterado"), "um undo do revert não voltou")
run("redo")
check(effects(one) == saved, "redo do revert")
for change in (f"fx off {effect_id(one, 0)}", f"fx mv {effect_id(one, 0)} 2", f"fx rm {effect_id(one, 0)}",
               f"fx add {one} reverb"):
    run(change)
    check(header(one).endswith("alterado"), f"{change}: não marcou alterado")
    run("undo")
    check(not header(one).endswith("alterado"), f"undo de {change}: continua alterado")

# aplicar em faixa vazia e em faixa com cadeia
check(run(f"timbre preview {timbre} {two}")[0] == "confirmar não", "faixa vazia não devia perguntar")
run(f"timbre apply {timbre} {two}")
check(effects(two) == saved, f"apply: {effects(two)} != {saved}")
check(header(two) == f'timbre {timbre} "Base de estrada"', f"aplicado conta como alterado: {header(two)}")
check(run(f"fx ir {effect_id(two, 3)}")[1] == "estado carregado", "IR não carregou ao aplicar")
run("undo")
check(effects(two) == [] and header(two) == "sem timbre", "um undo do apply não esvaziou a faixa")
run("redo")
check(effects(two) == saved, "redo do apply")
run(f"timbre detach {two}")
check(header(two) == "sem timbre" and effects(two) == saved, "detach")
run(f"fx add {two} reverb")
preview = run(f"timbre preview {timbre} {two}")
check(preview[0] == "confirmar sim" and sum(l.startswith("sai ") for l in preview) == 5, f"preview: {preview}")
before = effects(two)
run(f"timbre apply {timbre} {two}")
check(effects(two) == saved, "apply sobre cadeia")
run("undo")
check(effects(two) == before, "um undo do apply sobre cadeia não voltou")
run("redo")

# nome repetido, renomear, favorito, salvar alterações
fails(f'timbre save {two} "BASE DE ESTRADA" Outros', "já existe")
other = last_id(run(f'timbre save {two} "Voz de frente" Outros'))
fails(f'timbre rename {other} "base de estrada"', "já existe")
run(f'timbre rename {other} "Ação à tarde"')
check(header(two) == f'timbre {other} "Ação à tarde"', f"rename: {header(two)}")
run(f"timbre fav {other} on")
check(f'{other} Outros "Ação à tarde" fav' in run("timbre ls"), "favorito")
check(run("timbre ls")[0].startswith(other), "ordem sem acento")
run(f"fx set {effect_id(two, 1)} length 700")
run(f"timbre update {two}")
check(not header(two).endswith("alterado"), "update não limpou o alterado")
replaced = last_id(run(f'timbre save {two} "Base de Estrada" Guitarra substituir'))
check(replaced == timbre, "substituir devia manter o id")
check(header(one).endswith("alterado"), "a outra faixa do timbre substituído devia ficar alterada")

# salvo no projeto
run("save")
run(f'open! "{project}"')
check(header(two) == f'timbre {timbre} "Base de Estrada"', f"reabrir: {header(two)}")

# arquivo ausente
os.remove(ir)
check(any("sem-arquivo" in l for l in run("timbre ls")), "IR apagado não aparece como ausente")
run(f"timbre apply {timbre} {one}")
check(any("sem-arquivo" in l for l in chain(one)), "faixa não mostra o arquivo ausente")

# apagar: a faixa fica com a cadeia e perde só o nome
kept = effects(one)
run(f"timbre rm {timbre}")
check(header(one) == "sem timbre" and effects(one) == kept, "rm")
fails(f"timbre apply {timbre} {one}", "não encontrado")
fails("timbre rm ../projeto", "não encontrado")

# instrumento
keys = last_id(run("track add midi Piano"))
sampler = last_id(run(f"sampler add {keys}"))
run(f'sampler zone {sampler} "{wav("nota.wav")}" 0 60 127')
run(f"fx add {keys} reverb")
piano = last_id(run(f'timbre save {keys} "Piano de sala" Piano'))
check(any(l.endswith(" instrumento") and '"Piano de sala"' in l for l in run("timbre ls")), "ls: instrumento")
check(run(f"timbre preview {piano} {one}")[0].startswith("bloqueado"), "preview em áudio")
fails(f"timbre apply {piano} {one}", "faixa MIDI")
midi = last_id(run("track add midi Outro"))
run(f"timbre apply {piano} {midi}")
check(chain(midi) == chain(keys) and not header(midi).endswith("alterado"), f"instrumento: {chain(midi)}")
run(f"timbre apply {other} {midi}")
check(chain(midi)[0].split()[0] == "sampler" and len(chain(midi)) == 1 + len(chain(two)),
      f"timbre sem instrumento devia manter o sampler: {chain(midi)}")
check(not header(midi).endswith("alterado"), "com instrumento mantido não é alterado")
run("undo")
check(chain(midi) == chain(keys), "undo com instrumento")

# Gate e instrumento próprio (Drum rack) vão e voltam no timbre
kit = last_id(run("track add midi Kit"))
run(f"inst escolher {kit} drum")
run(f"fx add {kit} gate")
rack = last_id(run(f'timbre save {kit} "Kit com gate" Outros'))
check(any(l.endswith(" instrumento") and '"Kit com gate"' in l for l in run("timbre ls")), "ls: drum rack com gate")
check([l.split()[0] for l in chain(kit)] == ["drum", "gate"], f"cadeia drum+gate: {chain(kit)}")
target = last_id(run("track add midi Kit2"))
run(f"timbre apply {rack} {target}")
check(chain(target) == chain(kit), f"aplicar drum+gate: {chain(target)}")
run("undo")
check(chain(target) == [], f"undo drum+gate: {chain(target)}")

# arquivos inválidos ficam de fora
count = len([l for l in run("timbre ls") if not l.startswith(" ")])
for name, text in (("0" * 32, "lixo"), ("1" * 32, "<TIMBRE version='1' name='x' group='Outros'/>"),
                   ("2" * 32, "<TIMBRE version='9' name='x' group='Outros'><PLUGIN id='1' type='comp'/></TIMBRE>"),
                   ("3" * 32, "<TIMBRE version='1' name='x' group='Outros'><PLUGIN id='1' type='nada'/></TIMBRE>"),
                   ("curto", "<TIMBRE/>")):
    with open(os.path.join(library, name + ".timbre"), "w", encoding="utf-8") as f:
        f.write(text)
check(len([l for l in run("timbre ls") if not l.startswith(" ")]) == count, "arquivo inválido entrou na lista")

# timbre salvo depois do projeto não pode depender da pasta dele
moved_ir = wav("sala.wav", 500)
run(f'new! "{os.path.join(work, "rascunho.tracktionedit")}"')
run(f'saveas "{os.path.join(work, "Show")}"')
track = last_id(run("track add audio Voz"))
run(f"fx add {track} ir")
run(f'fx ir {effect_id(track, 0)} "{moved_ir}"')
run("save")
portable = last_id(run(f'timbre save {track} "Portátil" Outros'))
check(not header(track).endswith("alterado"), f"portátil recém-salvo: {header(track)}")
run(f'new! "{os.path.join(work, "depois.tracktionedit")}"')
os.rename(os.path.join(work, "Show"), os.path.join(work, "Show movido"))
os.remove(moved_ir)
track = last_id(run("track add audio Voz"))
run(f"timbre apply {portable} {track}")
check(not any("sem-arquivo" in l for l in chain(track)), f"timbre perdeu o arquivo: {chain(track)}")
check(run(f"fx ir {effect_id(track, 0)}")[1] == "estado carregado", "IR do timbre não carregou")

check(console.close(), "console não fechou")
for failure in failures:
    print("FALHOU:", failure)
print("teste_timbres:", "ok" if not failures else f"{len(failures)} falhas")
sys.exit(1 if failures else 0)
