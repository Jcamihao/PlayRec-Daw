"""Separador falso para testes: grava WAVs silenciosos e fala o protocolo. Não separa nada."""
import argparse, json, os, sys, time, wave

ap = argparse.ArgumentParser()
ap.add_argument("--input"); ap.add_argument("--out"); ap.add_argument("--model", default="")
ap.add_argument("--only", default=""); ap.add_argument("--device", default="cpu"); ap.add_argument("--shifts", default="1")
ap.add_argument("--ckpt-dir", default="")
a, _ = ap.parse_known_args()
modo = os.environ.get("FALSO_MODO", "ok")
nomes = [s for s in a.only.split(",") if s] or (["vocals"] if a.ckpt_dir else ["drums", "bass", "other", "vocals"])
os.makedirs(a.out, exist_ok=True)
if os.environ.get("FALSO_PID"):
    with open(os.environ["FALSO_PID"], "w") as f:
        f.write(str(os.getpid()))
time.sleep(float(os.environ.get("FALSO_SILENCIO", "0")))  # como um modelo carregando: nada na saída
for i in range(int(os.environ.get("FALSO_PASSOS", "2"))):
    print(json.dumps({"type": "progress", "stage": "separate", "pct": int(100 * i / 2)}), flush=True)
    time.sleep(float(os.environ.get("FALSO_ESPERA", "0")))
if modo == "erro":
    print(json.dumps({"type": "error", "message": "falha simulada"}), flush=True)
    sys.exit(1)
for nome in nomes:
    with wave.open(os.path.join(a.out, nome + ".wav"), "wb") as w:
        w.setnchannels(2); w.setsampwidth(2); w.setframerate(44100); w.writeframes(b"\x00\x00\x00\x00" * 441)
    print(json.dumps({"type": "stem", "name": nome}), flush=True)
print(json.dumps({"type": "done", "stems": nomes, "out_dir": a.out}), flush=True)
