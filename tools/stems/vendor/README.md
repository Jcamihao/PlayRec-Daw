# Vendored model code

Patched copies of the model definitions from
[Music-Source-Separation-Training](https://github.com/ZFTurbo/Music-Source-Separation-Training)
(MIT), which builds on lucidrains' BS-RoFormer implementation (MIT).

Patches applied for Apple Silicon (MPS) inference:

- complex mask math is done in real/imag components — MPS does not support
  complex `scatter_add_` (mel-band variant) or reliable complex multiply
- `torch.istft` is replaced with a manual overlap-add (it depends on
  `aten::unfold_backward`, which is not implemented on MPS)
- the STFT and band-split run in fp32 (fp16 accumulation overflows on loud
  material); the attention stack runs in fp16 for speed
- the mel filter bank is precomputed (`mel_bank_44100_2048_60.npy`) so librosa
  is not a runtime dependency

## Detalhar (tools/stems/detalhar.py)

- `models/bs_roformer/bs_roformer.py`: cópia de Music-Source-Separation-Training
  (MIT), commit f5e7ad6a1caadba7bdc3a5187d1f2d2e364b0fcf, sem alteração (voz split, BS-RoFormer).
- `models/bs_roformer/attend.py`: trocado pelo do mesmo MSST (o bs_roformer.py importa
  `rotate_queries_and_keys` e `run_in_slices`, que a versão antiga não tinha). A classe `Attend` usada pelo
  mel-band continua com a mesma lógica. Resultado do guitar_split depois da troca: SDR solo 36,18 dB
  (antes 36,19 dB).
- `models/mdx23c/model.py` (+ `__init__.py`): cópia de mdxnet-infer 0.1.0 (MIT,
  `LICENSE-mdxnet-infer.txt`), só sem o import de `MDX23CConfig`: recebe um objeto com .audio/.model/.training.
- O mel-band vendorizado acima (`mel_band_roformer.py`) serve o guitar_split; os parâmetros estão em detalhar.py,
  copiados de pesos-extra/guitarra.yaml.
- Pesos (não ficam no repositório): drumsep.ckpt (DrumSep, aufr33/jarredou, licença desconhecida, uso não comercial),
  voz.ckpt (karaoke_bs_roformer_anvuew, GPL-3.0), guitarra.ckpt (model_mel_band_roformer_ep_72, listra92, OpenRAIL++).
  Baixados por `baixar_modelos.py --detalhe` para stems/modelos/detalhe/, com SHA-256 conferido.
