#!/usr/bin/env python3
"""Baixa e confere os modelos de stems na instalação (chamado por tools/installer/instalar-stems.ps1).

Usa as mesmas verificações de SHA-256 da separação (roformer.py e separate.py). Arquivo que já existe e confere
não é baixado de novo.
"""
import argparse
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import roformer  # noqa: E402
import separate  # noqa: E402


def mostrar(**evento):
    print(evento.get("message", ""), flush=True)


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--destino", required=True)
    destino = ap.parse_args().destino

    import torch
    from demucs.pretrained import ROOT_URL

    pasta = os.path.join(destino, "torch", "hub", "checkpoints")
    os.makedirs(pasta, exist_ok=True)
    for modelo, nome in separate.DEMUCS_FILES.items():
        arquivo = os.path.join(pasta, nome)
        if not os.path.isfile(arquivo):
            print("Baixando %s..." % modelo, flush=True)
            torch.hub.download_url_to_file(ROOT_URL + "hybrid_transformer/" + nome, arquivo,
                                           hash_prefix=nome[:-len(".th")].split("-")[1])
        separate.official_demucs_checkpoint(arquivo)  # sai com erro se não conferir

    roformer.emit = mostrar
    ckpt = os.path.join(destino, roformer.CKPT_NAME)
    if not os.path.isfile(ckpt):
        print("Baixando o motor de voz (913 MB)...", flush=True)
        roformer.download_checkpoint(ckpt)
    elif not roformer.checkpoint_ok(ckpt):
        roformer.fail("o motor de voz em disco não confere com o hash esperado: apague %s" % ckpt)
    return 0


if __name__ == "__main__":
    sys.exit(main())
