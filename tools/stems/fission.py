"""Separa 4 stems (voz, bateria, baixo, outros) com o Stem Fission v1-Small.

Chamado por separar_stems.py. Faz o mesmo que "stem-fission <wav> --model v1-Small --weights-dir <pasta>", pela API
em Python, para informar o andamento real (um evento por trecho de 8 s). Código e pesos do Stem Fission: MIT
(LICENSE-stem-fission.txt; os pesos do codificador também pelo LICENSE-PupuM2D.txt). Nunca baixa nada: os pesos
precisam estar na pasta (o instalador dos stems os põe lá).
"""
import argparse
import math
import os
import sys

# O Python embeddable (instalado com o app) não põe a pasta do script no sys.path.
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from separate import crash_message, emit, fail, load_wav, save_wav_f32  # noqa: E402

MODELO = "v1-Small"
PESOS = ("stem-fission-v1-Small-encoder-da2aaa09.pt", "stem-fission-v1-Small-separator-967e9642.pt")


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--input", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--weights-dir", required=True)
    ap.add_argument("--device", default="auto")
    ap.add_argument("--only", default="")
    args = ap.parse_args()

    if not all(os.path.isfile(os.path.join(args.weights_dir, nome)) for nome in PESOS):
        fail('os modelos do Stem Fission não estão instalados: use "Instalar ou reparar separação de stems"')

    import torch
    from stem_fission.pipeline import CHUNK_LENGTH, SAMPLE_RATE, StemSeparator

    device = None if args.device == "auto" else args.device
    emit(type="progress", pct=0, message="carregando o Stem Fission")
    separator = StemSeparator.from_pretrained(MODELO, device=device, weights_dir=args.weights_dir)
    audio, sr = load_wav(args.input)
    audio = torch.from_numpy(audio[:2].copy())

    # Conta os trechos como o pipeline faz, para a barra andar com a fração real (commit fixado no instalador).
    samples = math.ceil(audio.shape[1] * SAMPLE_RATE / sr)
    hop = CHUNK_LENGTH // separator.overlap
    padding = CHUNK_LENGTH - hop if samples > 2 * (CHUNK_LENGTH - hop) else 0
    total = len(range(0, padding + samples, hop))
    feitos = [0]
    original = separator._separate_chunk

    def contar(chunk):
        saida = original(chunk)
        feitos[0] += 1
        emit(type="progress", pct=min(99, int(100 * feitos[0] / total)), message="separando")
        return saida

    separator._separate_chunk = contar
    stems = separator.separate(audio, sr)

    os.makedirs(args.out, exist_ok=True)
    pedidos = [s.strip() for s in args.only.split(",") if s.strip()] or list(stems)
    for nome in pedidos:
        save_wav_f32(os.path.join(args.out, nome + ".wav"), stems[nome].numpy(), sr)
        emit(type="stem", name=nome)
    emit(type="done", stems=pedidos, out_dir=args.out)


if __name__ == "__main__":
    try:
        main()
    except SystemExit:
        raise
    except Exception as e:
        fail(crash_message(e))
