"""Detalha uma faixa de stem já separada (cascata Detalhar; ver docs/HANDOFF.md, seção Stems).

Partes (modelo -> peso em stems/modelos/detalhe/ -> faixa de origem -> stems que entrega):
  drumsep       drumsep.ckpt   bateria  -> kick, snare, toms, hihat, ride, crash
                (MDX23C, DrumSep: licença desconhecida, só uso não comercial)
  vocals_split  voz.ckpt       voz      -> lead (saída do modelo), back (entrada - lead)
                (BS-RoFormer karaoke, anvuew: GPL-3.0)
  guitar_split  guitarra.ckpt  guitarra -> solo (saída Lead), base (entrada - solo)
                (Mel-Band RoFormer, listra92: OpenRAIL++)

Chamado por separar_stems.py, com o mesmo protocolo JSON do fission.py. Os pesos são lidos com
torch.load(weights_only=True). Nunca baixa nada: os pesos ficam na pasta (baixar_modelos.py --detalhe).
Parâmetros copiados de pesos-drumsep/*.yaml e pesos-extra/{voz,guitarra}.yaml (teste-deformer).
"""
import argparse
import os
import sys
from types import SimpleNamespace

HERE = os.path.dirname(os.path.abspath(__file__))
VENDOR = os.path.join(HERE, "vendor")
# O Python embeddable (instalado com o app) não põe a pasta do script no sys.path.
sys.path.insert(0, HERE)

from separate import crash_message, emit, fail, load_wav, save_wav_f32  # noqa: E402

TAXA = 44100

PARTES = {
    "drumsep": {
        "arquivo": "drumsep.ckpt",
        "arquitetura": "mdx23c",
        # audio/model/inference do yaml do DrumSep
        "mdx": dict(dim_f=1024, n_fft=2048, hop_length=512, norm="InstanceNorm", act="gelu", subbands=4,
                    scales=5, scale=(2, 2), blocks=2, channels=128, growth=128, bottleneck=4),
        "chunk": 130560, "sobreposicao": 4, "amp": True,
        # (nome no modelo, stem do app)
        "saidas": [("kick", "kick"), ("snare", "snare"), ("toms", "toms"), ("hh", "hihat"),
                   ("ride", "ride"), ("crash", "crash")],
        "restos": [],
    },
    "vocals_split": {
        "arquivo": "voz.ckpt",
        "arquitetura": "bs_roformer",
        "modelo": dict(
            dim=256, depth=12, stereo=True, num_stems=1, time_transformer_depth=1, freq_transformer_depth=1,
            linear_transformer_depth=0,
            freqs_per_bands=(2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 12, 12, 12, 12, 12, 12, 12, 12, 24, 24, 24, 24, 24, 24, 24, 24, 48, 48, 48, 48, 48, 48, 48, 48, 128, 129),
            dim_head=64, heads=8, attn_dropout=0, ff_dropout=0, flash_attn=True, dim_freqs_in=1025,
            stft_n_fft=2048, stft_hop_length=512, stft_win_length=2048, stft_normalized=False,
            mask_estimator_depth=2, multi_stft_resolution_loss_weight=1.0,
            multi_stft_resolutions_window_sizes=(4096, 2048, 1024, 512, 256), multi_stft_hop_size=147,
            multi_stft_normalized=False, mlp_expansion_factor=4, use_torch_checkpoint=True, skip_connection=False,
        ),
        "chunk": 640000, "sobreposicao": 4, "amp": True,
        "saidas": [("Vocals", "lead")],
        "restos": [("back", "lead")],
    },
    "guitar_split": {
        "arquivo": "guitarra.ckpt",
        "arquitetura": "mel_band_roformer",
        "modelo": dict(
            dim=384, depth=4, stereo=True, num_stems=1, time_transformer_depth=1, freq_transformer_depth=1,
            num_bands=60, dim_head=64, heads=8, attn_dropout=0, ff_dropout=0, flash_attn=True, dim_freqs_in=1025,
            sample_rate=44100, stft_n_fft=2048, stft_hop_length=441, stft_win_length=2048, stft_normalized=False,
            mask_estimator_depth=2, multi_stft_resolution_loss_weight=2.0,
            multi_stft_resolutions_window_sizes=(4096, 2048, 1024, 512, 256), multi_stft_hop_size=147,
            multi_stft_normalized=False, mlp_expansion_factor=2, use_torch_checkpoint=False, skip_connection=False,
        ),
        "chunk": 132300, "sobreposicao": 1, "amp": True,
        "saidas": [("Lead", "solo")],
        "restos": [("base", "solo")],
    },
}


def escolher_dispositivo(pedido):
    import torch

    if pedido == "auto":
        if torch.cuda.is_available():
            return torch.device("cuda")
        if torch.backends.mps.is_available():
            return torch.device("mps")
        return torch.device("cpu")
    if pedido == "cuda" and not torch.cuda.is_available():
        fail("GPU indisponível (sem NVIDIA compatível, ou o torch instalado é só CPU); use CPU")
    return torch.device(pedido)


def construir(parte, device):
    if parte["arquitetura"] == "mdx23c":
        from models.mdx23c.model import TFC_TDF_net

        m = parte["mdx"]
        config = SimpleNamespace(
            audio=SimpleNamespace(num_channels=2, dim_f=m["dim_f"], n_fft=m["n_fft"], hop_length=m["hop_length"]),
            model=SimpleNamespace(norm=m["norm"], act=m["act"], num_subbands=m["subbands"], num_scales=m["scales"],
                                  scale=m["scale"], num_blocks_per_scale=m["blocks"], num_channels=m["channels"],
                                  growth=m["growth"], bottleneck_factor=m["bottleneck"]),
            training=SimpleNamespace(target_instrument=None, instruments=[n for n, _ in parte["saidas"]]),
        )
        return TFC_TDF_net(config, device)
    if parte["arquitetura"] == "bs_roformer":
        from models.bs_roformer.bs_roformer import BSRoformer

        return BSRoformer(**parte["modelo"])
    from models.bs_roformer.mel_band_roformer import MelBandRoformer

    return MelBandRoformer(**parte["modelo"])


def carregar(modelo, caminho, device):
    import torch

    estado = torch.load(caminho, map_location="cpu", weights_only=True)
    if isinstance(estado, dict) and "state_dict" in estado:
        estado = estado["state_dict"]
    modelo.load_state_dict(estado, strict=True)
    return modelo.to(device).eval()


def separar(modelo, mix, parte, device, progresso):
    """Trechos com sobreposição e janela de fade (o mesmo esquema do demix do MSST e do mdxnet-infer).
    mix: tensor (2, n) na RAM; só o trecho em processamento vai para o dispositivo, então a memória de vídeo
    não cresce com a duração do áudio. Devolve (saídas, 2, n) na RAM."""
    import torch
    import torch.nn.functional as F

    chunk = parte["chunk"]
    passo = chunk // parte["sobreposicao"]
    borda = chunk - passo
    n = mix.shape[-1]
    if n > 2 * borda and borda > 0:
        mix = F.pad(mix, (borda, borda), mode="reflect")
    total = mix.shape[-1]

    fade = chunk // 10
    # O fade não chega a zero: na guitarra (sem sobreposição) zero apagaria uma amostra a cada emenda de trecho.
    janela = torch.ones(chunk)
    janela[:fade] = torch.linspace(0, 1, fade).clamp(min=1e-3)
    janela[-fade:] = torch.linspace(1, 0, fade).clamp(min=1e-3)
    acumulado = torch.zeros((len(parte["saidas"]), 2, total))
    peso = torch.zeros(total)

    trechos = len(range(0, total, passo))
    feitos = 0
    amp = parte["amp"] and device.type == "cuda"
    with torch.inference_mode(), torch.autocast(device_type="cuda", dtype=torch.float16, enabled=amp):
        pos = 0
        while pos < total:
            inicio = pos
            trecho = mix[:, inicio:inicio + chunk]
            tam = trecho.shape[-1]
            trecho = F.pad(trecho, (0, chunk - tam), mode="reflect" if tam > chunk // 2 else "constant")
            saida = modelo(trecho.unsqueeze(0).to(device))
            if saida.dim() == 3:
                saida = saida.unsqueeze(1)
            saida = saida[0].float().cpu()
            pos += passo
            janela_trecho = janela[:tam].clone()
            if inicio == 0:
                janela_trecho[:fade] = 1
            elif pos >= total:
                janela_trecho[-fade:] = 1
            acumulado[..., inicio:inicio + tam] += saida[..., :tam] * janela_trecho
            peso[inicio:inicio + tam] += janela_trecho
            feitos += 1
            progresso(feitos, trechos)

    est = acumulado / peso.clamp(min=1e-8)
    if n > 2 * borda and borda > 0:
        est = est[..., borda:-borda]
    return est


def reamostrar(tensor, de, para):
    if de == para:
        return tensor
    import torchaudio

    return torchaudio.functional.resample(tensor, de, para)


def ajustar(tensor, amostras):
    """Corta ou completa com silêncio: a ida e volta da reamostragem pode sobrar uma amostra."""
    import torch.nn.functional as F

    return F.pad(tensor[..., :amostras], (0, max(0, amostras - tensor.shape[-1])))


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--input", required=True, help="WAV da faixa de origem (bateria, voz ou guitarra)")
    ap.add_argument("--out", required=True)
    ap.add_argument("--model", required=True, choices=sorted(PARTES))
    ap.add_argument("--weights-dir", required=True)
    ap.add_argument("--device", default="auto", choices=["auto", "cpu", "cuda", "mps"])
    ap.add_argument("--only", default="", help="stems a gravar, separados por vírgula (vazio = todos)")
    args = ap.parse_args()

    import numpy as np
    import torch

    sys.path.insert(0, VENDOR)
    parte = PARTES[args.model]
    caminho_peso = os.path.join(args.weights_dir, parte["arquivo"])
    if not os.path.isfile(caminho_peso):
        fail('o peso do detalhe (%s) não está instalado: use "Instalar ou reparar separação de stems"'
             % parte["arquivo"])
    nomes = [n for _, n in parte["saidas"]] + [n for n, _ in parte["restos"]]
    pedidos = [s.strip() for s in args.only.split(",") if s.strip()] or nomes
    desconhecidos = [s for s in pedidos if s not in nomes]
    if desconhecidos:
        fail("stems desconhecidos para %s: %s" % (args.model, ", ".join(desconhecidos)))

    device = escolher_dispositivo(args.device)
    emit(type="progress", pct=0, message="carregando o modelo de detalhe")
    modelo = carregar(construir(parte, device), caminho_peso, device)

    audio, sr = load_wav(args.input)
    if audio.shape[0] == 1:
        audio = np.repeat(audio, 2, axis=0)
    elif audio.shape[0] > 2:
        audio = audio[:2]
    original = torch.from_numpy(np.ascontiguousarray(audio, dtype=np.float32))
    mix = reamostrar(original, sr, TAXA)

    ultimo = [-1]

    def progresso(feitos, total):
        pct = min(99, int(100 * feitos / total))
        if pct != ultimo[0]:
            ultimo[0] = pct
            emit(type="progress", pct=pct, message="separando")

    emit(type="progress", pct=0, message="separando")
    est = separar(modelo, mix, parte, device, progresso)
    if torch.isnan(est).any():
        fail("a separação gerou áudio inválido")

    # De volta à taxa e ao número de amostras da entrada. O resto é tirado do áudio original, então a soma das
    # duas partes reconstrói a faixa de origem (inclusive o que está acima de 22 kHz).
    amostras = original.shape[-1]
    resultado = {nome: ajustar(reamostrar(est[i], TAXA, sr), amostras) for i, (_, nome) in enumerate(parte["saidas"])}
    for nome, origem in parte["restos"]:
        resultado[nome] = original - resultado[origem]

    os.makedirs(args.out, exist_ok=True)
    for nome in pedidos:
        save_wav_f32(os.path.join(args.out, nome + ".wav"), resultado[nome].numpy(), sr)
        emit(type="stem", name=nome)
    emit(type="done", stems=pedidos, out_dir=args.out)


if __name__ == "__main__":
    try:
        main()
    except SystemExit:
        raise
    except Exception as e:
        fail(crash_message(e))
