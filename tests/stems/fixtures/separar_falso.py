"""separar_stems.py com os separadores falsos, para os testes de console (stems config script=...)."""
import os
import runpy
import sys

AQUI = os.path.dirname(os.path.abspath(__file__))
FALSO = os.path.join(AQUI, "falso_separador.py")
ORQUESTRADOR = os.path.join(AQUI, "..", "..", "..", "tools", "stems", "separar_stems.py")
sys.argv += ["--sem-verificacao", "--separador-demucs", FALSO, "--separador-voz", FALSO,
             "--separador-detalhe", FALSO, "--pasta-modelos", os.path.join(AQUI, "modelos-inexistentes"),
             "--pasta-detalhe", os.path.join(AQUI, "modelos-inexistentes")]
runpy.run_path(ORQUESTRADOR, run_name="__main__")
