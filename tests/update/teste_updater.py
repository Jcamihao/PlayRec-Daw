"""Atualização contra uma release falsa num servidor local, assinada pelo script de verdade.

Uso (Windows): python tests/update/teste_updater.py <daw_update_probe.exe> <pasta de trabalho vazia>
"""
import functools
import http.server
import os
import re
import shutil
import subprocess
import sys
import threading

probe, work = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])
root = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
signer = os.path.join(root, "tools", "installer", "assinar-release.ps1")
release = os.path.join(work, "release")
os.makedirs(release)
failures = []


def sign(*args):
    subprocess.run(["powershell", "-NoProfile", "-ExecutionPolicy", "Bypass", "-File", signer, *args],
                   check=True, stdout=subprocess.DEVNULL)


def key(name):
    header = os.path.join(work, name + ".h")
    sign("-GerarChave", "-Chave", os.path.join(work, name + ".bin"), "-Cabecalho", header)
    with open(header, encoding="utf-8") as f:
        return re.search(r'"([0-9a-f]{128})"', f.read()).group(1)


def publish(version, owner="dono"):
    setup = os.path.join(release, "PlayRecDAW-Setup-%s.exe" % version)
    with open(setup, "wb") as f:
        f.write(b"falso" * 100000)
    sign("-Setup", setup, "-Versao", version, "-Chave", os.path.join(work, owner + ".bin"),
         "-Cabecalho", os.path.join(work, owner + ".h"))
    return setup


class Quiet(http.server.SimpleHTTPRequestHandler):
    def log_message(self, *args):
        pass


def run(name, expected, current="0.1.0", public=None, address=None, production=False):
    args = [probe, address or url, public or owner, current, os.path.join(work, "baixado")]
    out = subprocess.run(args + (["producao"] if production else []), capture_output=True).stdout.decode("utf-8")
    ok = all(part in out for part in expected)
    print(("ok    " if ok else "FALHA ") + name + ("" if ok else ": " + out))
    if not ok:
        failures.append(name)


server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), functools.partial(Quiet, directory=release))
threading.Thread(target=server.serve_forever, daemon=True).start()
url = "http://127.0.0.1:%d/playrec-update.txt" % server.server_address[1]
owner, other = key("dono"), key("outro")

setup = publish("0.2.0")
run("versão nova baixa, confere e recusa arquivo alterado", ["BAIXADO 0.2.0", "RECUSADO"])
run("mesma versão não é oferecida", ["ATUAL"], current="0.2.0")
run("downgrade não é oferecido", ["ATUAL"], current="0.3.0")
run("chave errada", ["ERRO a assinatura"], public=other)
run("http recusado fora do teste", ["ERRO endereço de atualização sem HTTPS"], production=True)
run("sem servidor", ["ERRO"], address="http://127.0.0.1:9/playrec-update.txt")
run("sem release", ["ERRO o servidor de atualização respondeu 404"], address=url.replace(".txt", ".nada"))

with open(setup, "r+b") as f:
    f.write(b"X")
run("setup trocado no servidor", ["ERRO o arquivo baixado não confere"])
if os.path.exists(os.path.join(work, "baixado", os.path.basename(setup))):
    failures.append("arquivo recusado ficou no disco")
    print("FALHA arquivo recusado ficou no disco")
with open(setup, "ab") as f:
    f.write(b"mais")
run("setup maior que o assinado", ["ERRO resposta maior"])

publish("0.2.0")
manifest = os.path.join(release, "playrec-update.txt")
with open(manifest, "rb") as f:
    data = f.read()
with open(manifest, "wb") as f:
    f.write(data.replace(b"version=0.2.0", b"version=9.9.9"))
run("manifesto alterado", ["ERRO a assinatura"])
publish("0.2.0", "outro")
run("assinado por outro", ["ERRO a assinatura"])

server.shutdown()
shutil.rmtree(release)
print("PASSOU" if not failures else "FALHOU: %d" % len(failures))
sys.exit(1 if failures else 0)
