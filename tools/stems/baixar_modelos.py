#!/usr/bin/env python3
"""Baixa e confere os modelos de stems na instalação (chamado por tools/installer/instalar-stems.ps1).

Usa as mesmas verificações de SHA-256 da separação (roformer.py e separate.py). Arquivo que já existe e confere
não é baixado de novo. Com --fission (placa NVIDIA), baixa também os pesos do Stem Fission v1-Small.
"""
import argparse
import hashlib
import os
import sys
import threading
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import roformer  # noqa: E402
import separate  # noqa: E402

# Pesos do Stem Fission v1-Small (MIT; o codificador também pelo MIT do PupuM2D): nome -> (SHA-256, bytes).
FISSION_URL = "https://huggingface.co/facebook/stem-fission/resolve/main/"
FISSION = {
    "stem-fission-v1-Small-encoder-da2aaa09.pt":
        ("da2aaa09c546e89a4cb7329797e0dc8c7430befb42652e62fe184f6b71b3ceee", 1612655987),
    "stem-fission-v1-Small-separator-967e9642.pt":
        ("967e9642af28005e741453542be00846cccb0dbd58bff67c0164514f60ebcef3", 161745483),
}


def mostrar(**evento):
    texto = evento.get("message", "")
    if not texto.startswith("Baixando o motor de voz ("):  # a porcentagem repetida vira a barra do instalador
        print(texto, flush=True)


# Detalhar (pasta stems/modelos/detalhe): nome -> (URL, SHA-256, bytes). Os SHA-256 são os dos arquivos testados.
DETALHE = {
    "drumsep.ckpt": (
        "https://github.com/openmirlab/mdxnet-infer/releases/download/weights-drumsep-v1/"
        "aufr33-jarredou_DrumSep_model_mdx23c_ep_141_sdr_10.8059.ckpt",
        "d2a4aa53eb584d21eead358a4e66d1882ad182911be018f052b5da73be9096d0", 437652699),
    "voz.ckpt": (
        "https://huggingface.co/anvuew/karaoke_bs_roformer/resolve/0d4423d42e12cf2ba39ae09171028507b8a2a7be/"
        "karaoke_bs_roformer_anvuew.ckpt",
        "206d04757cb5f75ca3b55f8a0a48f5c26aa2351d4ff3c7adbfc9affa30ea3ae4", 204486925),
    "guitarra.ckpt": (
        "https://huggingface.co/listra92/MyModels/resolve/aae55d81e0bce315bcb17bcf46c40f23cce41f5b/"
        "misc/model_mel_band_roformer_ep_72_sdr_3.2232.ckpt",
        "b3c47bca33609ca1ba0bb2d2076410bfd1eb941b051b72afc1f3e24d12b17eef", 337073664),
}

# Demucs htdemucs e htdemucs_6s mais o motor de voz, em bytes.
TOTAL_BYTES = 84141911 + 54996327 + roformer.CKPT_BYTES


def sha256(arquivo):
    soma = hashlib.sha256()
    with open(arquivo, "rb") as f:
        for bloco in iter(lambda: f.read(1 << 20), b""):
            soma.update(bloco)
    return soma.hexdigest()


def vigiar_progresso(destino, total):
    """Soma o que já está na pasta (inclui o arquivo parcial) e avisa o instalador."""
    while True:
        feito = 0
        for raiz, _, arquivos in os.walk(destino):
            for nome in arquivos:
                try:
                    feito += os.path.getsize(os.path.join(raiz, nome))
                except OSError:
                    pass
        print("@@PROG %d %d" % (min(feito, total), total), flush=True)
        time.sleep(0.5)


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--destino", required=True)
    ap.add_argument("--fission", action="store_true")
    ap.add_argument("--detalhe", action="store_true", help="baixa os pesos do Detalhar (stems/modelos/detalhe)")
    args = ap.parse_args()
    destino = args.destino
    total = TOTAL_BYTES + (sum(tamanho for _, tamanho in FISSION.values()) if args.fission else 0)
    if args.detalhe:
        total += sum(tamanho for _, _, tamanho in DETALHE.values())

    import torch
    from demucs.pretrained import ROOT_URL

    pasta = os.path.join(destino, "torch", "hub", "checkpoints")
    os.makedirs(pasta, exist_ok=True)
    threading.Thread(target=vigiar_progresso, args=(destino, total), daemon=True).start()
    for modelo, nome in separate.DEMUCS_FILES.items():
        arquivo = os.path.join(pasta, nome)
        if not os.path.isfile(arquivo):
            print("Baixando %s..." % modelo, flush=True)
            torch.hub.download_url_to_file(ROOT_URL + "hybrid_transformer/" + nome, arquivo,
                                           hash_prefix=nome[:-len(".th")].split("-")[1], progress=False)
        separate.official_demucs_checkpoint(arquivo)  # sai com erro se não conferir

    if args.fission:
        pasta_fission = os.path.join(destino, "fission")
        os.makedirs(pasta_fission, exist_ok=True)
        for nome, (esperado, _) in FISSION.items():
            arquivo = os.path.join(pasta_fission, nome)
            if not os.path.isfile(arquivo):
                print("Baixando o Stem Fission (%s)..." % nome, flush=True)
                torch.hub.download_url_to_file(FISSION_URL + nome, arquivo, hash_prefix=esperado, progress=False)
            elif sha256(arquivo) != esperado:
                roformer.fail("o modelo em disco não confere com o hash esperado: apague %s" % arquivo)

    if args.detalhe:
        pasta_detalhe = os.path.join(destino, "detalhe")
        os.makedirs(pasta_detalhe, exist_ok=True)
        for nome, (url, esperado, _) in DETALHE.items():
            arquivo = os.path.join(pasta_detalhe, nome)
            if not os.path.isfile(arquivo):
                print("Baixando o Detalhar (%s)..." % nome, flush=True)
                try:
                    torch.hub.download_url_to_file(url, arquivo, hash_prefix=esperado, progress=False)
                except Exception as e:
                    roformer.fail("falha no download de %s: %s" % (nome, e))
            elif sha256(arquivo) != esperado:
                roformer.fail("o modelo em disco não confere com o hash esperado: apague %s" % arquivo)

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
