"""Leitura de WAV (tools/stems/wav_io.py). Precisa do numpy; sem ele, o teste é pulado.
Rodar: python tests/stems/teste_wav_io.py
"""
import importlib.util
import os
import struct
import sys
import tempfile

if importlib.util.find_spec("numpy") is None:
    print("wav_io: PULADO (numpy não instalado)")
    sys.exit(0)

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "..", "tools", "stems"))
sys.dont_write_bytecode = True
import wav_io  # noqa: E402

CASOS = [  # código do formato, bits, bytes de duas amostras (+0.5 e -0.5)
    (1, 16, struct.pack("<hh", 16384, -16384)),
    (1, 24, bytes([0, 0, 0x40, 0, 0, 0xC0])),
    (1, 32, struct.pack("<ii", 1 << 30, -(1 << 30))),
    (3, 32, struct.pack("<ff", 0.5, -0.5)),
    (0xFFFE, 24, bytes([0, 0, 0x40, 0, 0, 0xC0])),
]

falhas = 0
with tempfile.TemporaryDirectory() as pasta:
    for codigo, bits, dados in CASOS:
        fmt = struct.pack("<HHIIHH", codigo, 1, 48000, 48000 * bits // 8, bits // 8, bits)
        if codigo == 0xFFFE:
            fmt += struct.pack("<HHIH", 22, bits, 4, 1) + bytes(14)
        corpo = b"WAVEfmt " + struct.pack("<I", len(fmt)) + fmt + b"data" + struct.pack("<I", len(dados)) + dados
        caminho = os.path.join(pasta, "t.wav")
        with open(caminho, "wb") as f:
            f.write(b"RIFF" + struct.pack("<I", len(corpo)) + corpo)
        audio, taxa = wav_io.load_wav(caminho)
        if taxa != 48000 or audio.shape != (1, 2) or abs(audio[0, 0] - 0.5) > 1e-4 or abs(audio[0, 1] + 0.5) > 1e-4:
            falhas += 1
            print("FALHOU:", codigo, bits, audio, taxa)
print("wav_io: %s" % ("todos os testes passaram" if not falhas else "%d falha(s)" % falhas))
sys.exit(1 if falhas else 0)
