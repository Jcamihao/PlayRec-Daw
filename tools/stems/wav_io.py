"""Leitura de WAV para os separadores: PCM 8/16/24/32 bits, float 32/64 e WAVE_FORMAT_EXTENSIBLE.

O módulo wave do Python não lê float nem (antes do 3.12) extensible, e o DAW grava em 24 ou 32 bits.
"""
import struct

import numpy as np


def load_wav(path):
    """Devolve (audio float32 no formato [canais, amostras], taxa). Levanta ValueError se não der."""
    fmt = data = None
    with open(path, "rb") as f:
        header = f.read(12)
        if len(header) < 12 or header[:4] not in (b"RIFF", b"RF64") or header[8:12] != b"WAVE":
            raise ValueError("não é um arquivo WAV")
        big_size = None
        while fmt is None or data is None:
            chunk = f.read(8)
            if len(chunk) < 8:
                break
            tag, size = chunk[:4], struct.unpack("<I", chunk[4:])[0]
            if tag == b"ds64":
                body = f.read(size + (size & 1))
                big_size = struct.unpack("<Q", body[8:16])[0]
                continue
            if tag == b"data" and size == 0xFFFFFFFF and big_size is not None:
                size = big_size
            if tag == b"fmt ":
                fmt = f.read(size + (size & 1))
            elif tag == b"data":
                data = f.read(size)
            else:
                f.seek(size + (size & 1), 1)
    if fmt is None or data is None or len(fmt) < 16:
        raise ValueError("WAV incompleto")
    code, channels, rate = struct.unpack("<HHI", fmt[:8])
    bits = struct.unpack("<H", fmt[14:16])[0]
    if code == 0xFFFE and len(fmt) >= 26:
        code = struct.unpack("<H", fmt[24:26])[0]
    if channels == 0:
        raise ValueError("WAV sem canais")
    width = (bits + 7) // 8
    if width:
        data = data[: len(data) - len(data) % (width * channels)]
    if code == 3 and width in (4, 8):
        audio = np.frombuffer(data, dtype="<f%d" % width).astype(np.float32)
    elif code == 1 and width == 1:
        audio = (np.frombuffer(data, dtype=np.uint8).astype(np.float32) - 128.0) / 128.0
    elif code == 1 and width == 2:
        audio = np.frombuffer(data, dtype="<i2").astype(np.float32) / 32768.0
    elif code == 1 and width == 3:
        raw = np.frombuffer(data, dtype=np.uint8).reshape(-1, 3).astype(np.int32)
        value = raw[:, 0] | (raw[:, 1] << 8) | (raw[:, 2] << 16)
        audio = (value - ((value & 0x800000) << 1)).astype(np.float32) / 8388608.0
    elif code == 1 and width == 4:
        audio = np.frombuffer(data, dtype="<i4").astype(np.float32) / 2147483648.0
    else:
        raise ValueError("formato de WAV não suportado (código %d, %d bits)" % (code, bits))
    if audio.size == 0:
        raise ValueError("WAV vazio")
    return np.ascontiguousarray(audio.reshape(-1, channels).T), rate
