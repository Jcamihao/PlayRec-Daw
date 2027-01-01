import argparse
import hashlib
import json
import os
import struct
import sys
import time

import numpy as np

# O Python embeddable (instalado com o app) não põe a pasta do script no sys.path.
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import wav_io  # noqa: E402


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


# Modelo -> arquivo oficial. O trecho depois do "-" é o começo do SHA-256, como publicado em
# demucs/remote/files.txt
DEMUCS_FILES = {
    "htdemucs": "955717e8-8726e21a.th",
    "htdemucs_6s": "5c90dfd2-34c22ccb.th",
}


def official_demucs_checkpoint(path):
    if not isinstance(path, (str, os.PathLike)):
        return False
    name = os.path.basename(path)
    if name not in DEMUCS_FILES.values():
        return False
    expected = name[:-len(".th")].split("-")[1]
    digest = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            digest.update(chunk)
    if not digest.hexdigest().startswith(expected):
        fail(f"checkpoint do demucs corrompido ou alterado: apague {path} e separe de novo")
    return True


def warn_download(torch, model):
    name = DEMUCS_FILES.get(model)
    if name and not os.path.isfile(os.path.join(torch.hub.get_dir(), "checkpoints", name)):
        emit(type="progress", stage="model", pct=0,
             message=f"Vai baixar o modelo {model} do site do demucs (pesos de terceiros)")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--input", required=True)
    parser.add_argument("--out", required=True)
    parser.add_argument("--model", default="htdemucs")
    parser.add_argument("--device", default="auto")
    parser.add_argument("--shifts", type=int, default=1)
    parser.add_argument("--overlap", type=float, default=0.25)
    parser.add_argument("--only", default="")
    args = parser.parse_args()

    import torch
    import types

    # Os checkpoints do demucs são pickles com o modelo inteiro e não abrem com
    # weights_only=True. Carregar pickle executa código: o modo antigo só vale para
    # os dois arquivos oficiais, conferidos pelo SHA-256; o resto usa o modo seguro
    _torch_load = torch.load

    def _load_checked(f, *a, **k):
        k["weights_only"] = not official_demucs_checkpoint(f)
        return _torch_load(f, *a, **k)

    torch.load = _load_checked

    import demucs.apply as dapply

    raw_tqdm = dapply.tqdm
    is_module = not hasattr(raw_tqdm, "update")
    real_tqdm = raw_tqdm.tqdm if is_module else raw_tqdm

    # demucs runs one tqdm per "leg" (bag model x shift), each sweeping 0-100
    # on its own. The UI expects a single monotonic sweep for the whole call,
    # so legs are counted globally: pct = (legs_done + leg_frac) / legs.
    # legs_total is filled in once the model is loaded (the patch installs
    # before that point)
    leg_state = {"done": 0, "total": 0, "last": -1.0, "legs": 0}

    class ProgressTqdm(real_tqdm):
        def __init__(self, *a, **kw):
            super().__init__(*a, **kw)
            if self.total:
                leg_state["total"] = self.total

        def update(self, n=1):
            super().update(n)
            self._report(False)

        def close(self):
            self._report(True)
            if self.total and self.n >= self.total:
                leg_state["done"] += 1
            super().close()

        def _report(self, force):
            legs = leg_state["legs"]
            if not legs:
                return
            total = leg_state["total"] or self.total or 0
            if not total:
                return
            frac = min(1.0, max(0.0, self.n / total))
            now = time.time()
            if force or now - leg_state["last"] >= 0.5:
                global_pct = int(
                    ((leg_state["done"] + frac) / legs) * 100
                )
                emit(type="progress", stage="separate", pct=min(99, global_pct))
                leg_state["last"] = now

    # Modelos baixados pelo instalador, ao lado do app (tools/stems -> stems/modelos).
    hub = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "stems", "modelos", "torch", "hub")
    if os.path.isfile(os.path.join(hub, "checkpoints", DEMUCS_FILES.get(args.model, "-"))):
        torch.hub.set_dir(os.path.normpath(hub))

    dapply.tqdm = types.SimpleNamespace(tqdm=ProgressTqdm) if is_module else ProgressTqdm

    if args.device == "auto":
        if torch.cuda.is_available():
            device = "cuda"
        elif torch.backends.mps.is_available():
            device = "mps"
        else:
            device = "cpu"
    else:
        device = args.device
    if device == "cuda" and not torch.cuda.is_available():
        fail("GPU engine not available (no supported NVIDIA/AMD GPU, or the GPU build of torch is not installed)")
    emit(type="progress", stage="model", pct=0, message=f"loading {args.model} on {device}")

    from demucs.apply import apply_model
    from demucs.pretrained import REMOTE_ROOT, ROOT_URL
    from demucs.repo import BagOnlyRepo, RemoteRepo

    warn_download(torch, args.model)
    # Não usa demucs.pretrained.get_model: o 4.1 procura primeiro no Hugging Face, sem revisão
    # fixada, e importa a classe que o arquivo mandar. Só os dois checkpoints oficiais, por HTTPS
    try:
        remote = RemoteRepo({name.split("-")[0]: ROOT_URL + "hybrid_transformer/" + name
                             for name in DEMUCS_FILES.values()})
        model = BagOnlyRepo(REMOTE_ROOT, remote).get_model(args.model)
    except Exception as e:
        fail(f"model load failed: {e}")
    model.to(device)
    model.eval()
    leg_state["legs"] = max(1, len(getattr(model, "models", [1]))) * max(1, args.shifts)

    audio, sr = load_wav(args.input)
    target_sr = model.samplerate
    if sr != target_sr:
        import torchaudio

        t = torch.from_numpy(audio)
        t = torchaudio.functional.resample(t, sr, target_sr)
        audio = t.numpy()
        sr = target_sr
    if audio.shape[0] > 2:
        audio = audio[:2]
    if audio.shape[0] == 1:
        audio = np.repeat(audio, 2, axis=0)

    mix = torch.from_numpy(audio).to(device)[None]

    emit(type="progress", stage="separate", pct=0, message="separating")
    try:
        sources = apply_model(
            model,
            mix,
            device=device,
            shifts=args.shifts,
            split=True,
            overlap=args.overlap,
            progress=True,
        )
    except Exception as e:
        if device == "mps":
            emit(
                type="progress",
                stage="separate",
                pct=0,
                message=f"mps failed ({e}), falling back to cpu",
            )
            model = model.cpu()
            mix = mix.cpu()
            device = "cpu"
            sources = apply_model(
                model,
                mix,
                device=device,
                shifts=args.shifts,
                split=True,
                overlap=args.overlap,
                progress=True,
            )
        else:
            fail(f"separation failed: {e}")

    wanted = None
    if args.only:
        wanted = [s.strip() for s in args.only.split(",") if s.strip()]
        unknown = [s for s in wanted if s not in model.sources]
        if unknown:
            fail(f"unknown stems requested: {', '.join(unknown)}")
        if not wanted:
            fail("no valid stems requested")
        emit(type="progress", stage="separate", pct=0, message=f"writing {len(wanted)} stems")

    os.makedirs(args.out, exist_ok=True)
    out_cpu = sources[0].cpu().numpy()
    written = []
    for i, name in enumerate(model.sources):
        path = os.path.join(args.out, f"{name}.wav")
        if wanted is not None and name not in wanted:
            # stem não escolhido: grava mesmo assim (fica oculto) para poder ser
            # adicionado depois sem separar de novo. Não sobrescreve o que já
            # existe (ex.: vocals.wav do motor de vocal, gravado antes)
            if not os.path.exists(path):
                save_wav_f32(path, out_cpu[i], sr)
            continue
        save_wav_f32(path, out_cpu[i], sr)
        written.append(name)
        emit(type="stem", name=name)

    emit(type="done", stems=written, out_dir=args.out)


if __name__ == "__main__":
    try:
        main()
    except SystemExit:
        raise
    except Exception as e:
        fail(crash_message(e))
