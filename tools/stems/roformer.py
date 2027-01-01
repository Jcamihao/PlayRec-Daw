import argparse
import hashlib
import json
import os
import struct
import sys
import time
import urllib.request

import numpy as np
import torch

# O Python embeddable (instalado com o app) não põe a pasta do script no sys.path.
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import wav_io  # noqa: E402

CKPT_NAME = "MelBandRoformer.ckpt"
# revisão, tamanho e SHA-256 fixados (metadados do Hugging Face em 2026-12-30)
CKPT_URL = ("https://huggingface.co/KimberleyJSN/melbandroformer/resolve/"
            "ac9b0614ab3cd7f77219e18ba494dfd93956c348/MelBandRoformer.ckpt")
CKPT_BYTES = 913106900
CKPT_SHA256 = "87201f4d31afb5bc79993230fc49446918425574db48c01c405e44f365c7559e"

# KimberleyJensen mel-band roformer vocal model (SDR vocals 10.98 on Multisong).
# https://github.com/ZFTurbo/Music-Source-Separation-Training
PARAMS = dict(
    dim=384,
    depth=6,
    stereo=True,
    num_stems=1,
    time_transformer_depth=1,
    freq_transformer_depth=1,
    num_bands=60,
    dim_head=64,
    heads=8,
    attn_dropout=0,
    ff_dropout=0,
    flash_attn=True,
    dim_freqs_in=1025,
    sample_rate=44100,
    stft_n_fft=2048,
    stft_hop_length=441,
    stft_win_length=2048,
    stft_normalized=False,
    mask_estimator_depth=2,
    multi_stft_resolution_loss_weight=1.0,
    multi_stft_resolutions_window_sizes=(4096, 2048, 1024, 512, 256),
    multi_stft_hop_size=147,
    multi_stft_normalized=False,
)
CHUNK_SIZE = 352800  # 8s at 44100
NUM_OVERLAP = 2
# batching >1 triggers pathological MPS paths (same runtime as fp32), so 1 it is
BATCH_SIZE = 1


def emit(**kwargs):
    print(json.dumps(kwargs), flush=True)


def fail(message):
    emit(type="error", message=str(message))
    sys.exit(1)


def crash_message(e):
    """top-level crash handler text: unreadable stderr tails (a bare python
    traceback or an unrelated warnings.warn line) become actionable errors"""
    msg = f"{e}"
    low = msg.lower()
    if "no kernel image" in low or "invalid device function" in low:
        return (
            "a GPU não é compatível com o torch instalado; desmarque 'Usar GPU' e separe de novo"
        )
    return msg[:400] or e.__class__.__name__


def load_wav(path):
    try:
        return wav_io.load_wav(path)
    except Exception as e:
        fail(f"não foi possível ler o WAV {path}: {e}")


def save_wav_f32(path, data, sr):
    """write a 32-bit float wav (fmt tag 3); values above 1.0 are preserved"""
    channels, _ = data.shape
    payload = data.T.astype("<f4").tobytes()
    block_align = channels * 4
    header = b"RIFF" + struct.pack("<I", 36 + len(payload)) + b"WAVE"
    header += b"fmt " + struct.pack(
        "<IHHIIHH", 16, 3, channels, sr, sr * block_align, block_align, 32
    )
    header += b"data" + struct.pack("<I", len(payload))
    with open(path, "wb") as f:
        f.write(header)
        f.write(payload)


def checkpoint_ok(path):
    if os.path.getsize(path) != CKPT_BYTES:
        return False
    digest = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            digest.update(chunk)
    return digest.hexdigest() == CKPT_SHA256


def download_checkpoint(dest):
    """baixa o checkpoint por HTTPS, com retomada; só aceita o arquivo com o hash fixado"""
    part = dest + ".part"
    os.makedirs(os.path.dirname(dest), exist_ok=True)
    start = os.path.getsize(part) if os.path.exists(part) else 0
    if start < CKPT_BYTES:
        headers = {"User-Agent": "playrec-daw"}
        if start:
            headers["Range"] = f"bytes={start}-"
        req = urllib.request.Request(CKPT_URL, headers=headers)
        last_emit = 0.0
        try:
            with urllib.request.urlopen(req, timeout=60) as res:
                if not res.geturl().startswith("https://"):
                    fail("download recusado: o servidor redirecionou para um endereço sem HTTPS")
                mode = "ab" if res.status == 206 and start > 0 else "wb"
                with open(part, mode) as f:
                    while True:
                        chunk = res.read(1 << 20)
                        if not chunk:
                            break
                        f.write(chunk)
                        if f.tell() > CKPT_BYTES:
                            break
                        now = time.time()
                        if now - last_emit >= 1.0:
                            emit(type="progress", stage="separate", pct=0,
                                 message="Baixando o motor de voz (%d MB): %d%%"
                                 % (CKPT_BYTES // (1024 * 1024), f.tell() * 100 // CKPT_BYTES))
                            last_emit = now
        except Exception as e:
            fail(f"falha no download do motor de voz: {e}")
    size = os.path.getsize(part)
    if size < CKPT_BYTES:
        fail(f"download do motor de voz incompleto ({size} bytes); separe de novo para continuar")
    if not checkpoint_ok(part):
        os.remove(part)
        fail("o arquivo baixado não confere com o hash esperado e foi apagado")
    os.replace(part, dest)
    emit(type="progress", stage="separate", pct=0, message="Motor de voz baixado")


def resolve_device():
    if torch.cuda.is_available():
        return "cuda", True
    if torch.backends.mps.is_available():
        return "mps", True
    return "cpu", False


def load_model(ckpt_path, device, use_half):
    from models.bs_roformer.mel_band_roformer import MelBandRoformer

    model = MelBandRoformer(**PARAMS)
    ckpt = torch.load(ckpt_path, map_location="cpu", weights_only=True)
    if isinstance(ckpt, dict) and "state_dict" in ckpt:
        ckpt = ckpt["state_dict"]
    model.load_state_dict(ckpt, strict=True)
    model.to(device)
    if use_half:
        model.half()
        # band_split accumulates large stft magnitudes and overflows fp16
        model.band_split.to(torch.float32)
    model.eval()
    return model


def separate(model, mix, device, use_half, on_progress):
    """chunked inference with overlap; mix is a (2, n) tensor on device"""
    total = mix.shape[-1]
    step = CHUNK_SIZE // NUM_OVERLAP
    border = CHUNK_SIZE - step
    fade_size = CHUNK_SIZE // 10
    length_init = total
    if length_init > 2 * border and border > 0:
        mix = torch.nn.functional.pad(mix, (border, border), mode="reflect")

    window = torch.ones(CHUNK_SIZE, device=device)
    window[:fade_size] = torch.linspace(0, 1, fade_size, device=device)
    window[-fade_size:] = torch.linspace(1, 0, fade_size, device=device)

    result = torch.zeros(mix.shape, device=device)
    counter = torch.zeros(mix.shape, device=device)

    with torch.inference_mode():
        i = 0
        batch_data = []
        batch_locations = []
        while i < mix.shape[-1]:
            part = mix[:, i : i + CHUNK_SIZE]
            chunk_len = part.shape[-1]
            pad_mode = "reflect" if chunk_len > CHUNK_SIZE // 2 else "constant"
            part = torch.nn.functional.pad(part, (0, CHUNK_SIZE - chunk_len), mode=pad_mode, value=0)
            if use_half:
                part = part.to(torch.float16)
            batch_data.append(part)
            batch_locations.append((i, chunk_len))
            i += step
            if len(batch_data) >= BATCH_SIZE or i >= mix.shape[-1]:
                arr = torch.stack(batch_data, dim=0)
                x = model(arr)
                for j, (start, seg_len) in enumerate(batch_locations):
                    win = window[:seg_len].clone()
                    if start == 0:
                        win[:fade_size] = 1
                    elif i >= mix.shape[-1]:
                        win[-fade_size:] = 1
                    result[..., start : start + seg_len] += x[j, :, :seg_len].float() * win
                    counter[..., start : start + seg_len] += win
                batch_data.clear()
                batch_locations.clear()
                on_progress(i / mix.shape[-1])

    est = result / counter.clamp(min=1e-8)
    if length_init > 2 * border and border > 0:
        est = est[..., border:-border]
    return est


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--input", required=True)
    parser.add_argument("--out", required=True)
    parser.add_argument("--ckpt-dir", required=True)
    parser.add_argument("--device", default="auto")
    args = parser.parse_args()

    vendor = os.path.join(os.path.dirname(os.path.abspath(__file__)), "vendor")
    sys.path.insert(0, vendor)

    # fail fast before the ~913MB checkpoint download on GPU-less machines
    if args.device == "cuda" and not torch.cuda.is_available():
        fail("GPU engine not available (no supported NVIDIA/AMD GPU, or the GPU build of torch is not installed)")

    ckpt_path = os.path.join(args.ckpt_dir, CKPT_NAME)
    if not os.path.exists(ckpt_path):
        emit(type="progress", stage="separate", pct=0, message="Vai baixar o motor de voz (913 MB, uma vez, pesos de terceiros)")
        download_checkpoint(ckpt_path)
    elif not checkpoint_ok(ckpt_path):
        fail(f"o motor de voz em disco não confere com o hash esperado: apague {ckpt_path} e separe de novo")

    if args.device == "auto":
        device, use_half = resolve_device()
    else:
        device = args.device
        use_half = device in ("cuda", "mps")
    emit(type="progress", stage="separate", pct=0, message=f"loading vocals engine on {device}")

    started = time.time()
    try:
        model = load_model(ckpt_path, device, use_half)
    except Exception as e:
        fail(f"vocals engine load failed: {e}")

    audio, sr = load_wav(args.input)
    if audio.shape[0] == 1:
        audio = np.repeat(audio, 2, axis=0)
    elif audio.shape[0] > 2:
        audio = audio[:2]
    if sr != PARAMS["sample_rate"]:
        import torchaudio

        audio = torchaudio.functional.resample(torch.from_numpy(audio), sr, PARAMS["sample_rate"]).numpy()
        sr = PARAMS["sample_rate"]
    mix = torch.from_numpy(audio).to(device)

    last_emit = 0.0

    def on_progress(frac):
        nonlocal last_emit
        now = time.time()
        if now - last_emit >= 0.5:
            emit(type="progress", stage="separate", pct=min(99, int(frac * 100)))
            last_emit = now

    emit(type="progress", stage="separate", pct=0, message="separating")
    try:
        est = separate(model, mix, device, use_half, on_progress)
    except Exception as e:
        if device == "mps":
            emit(type="progress", stage="separate", pct=0, message=f"gpu failed ({e}), falling back to cpu")
            device = "cpu"
            use_half = False
            try:
                model = load_model(ckpt_path, device, use_half)
            except Exception as e2:
                fail(f"vocals engine load failed on cpu: {e2}")
            mix = mix.to("cpu").float()
            est = separate(model, mix, device, use_half, on_progress)
        else:
            fail(f"separation failed: {e}")

    vocals = est.cpu().numpy()
    if np.isnan(vocals).any():
        fail("separation produced invalid audio")
    os.makedirs(args.out, exist_ok=True)
    save_wav_f32(os.path.join(args.out, "vocals.wav"), vocals, sr)
    emit(type="stem", name="vocals")
    emit(
        type="done",
        stems=["vocals"],
        out_dir=args.out,
        seconds=round(time.time() - started, 1),
    )


if __name__ == "__main__":
    try:
        main()
    except SystemExit:
        raise
    except Exception as e:
        fail(crash_message(e))
