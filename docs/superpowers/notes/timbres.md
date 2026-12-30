# Timbres (prompt 4): notas

Branch `feat/timbres`. Feito: motor, porta, console e testes. Telas não feitas: fatias em
`.superpowers/sdd/timbres/contrato.md`.

## Como funciona

- Timbre é a cadeia inteira de uma faixa ou grupo: efeitos, sampler e VST3, na ordem, com ligado e ajustes.
  Volume, pan e cor ficam de fora. Modelo `.nam`, IR e samples são guardados pelo caminho, não copiados.
- Arquivo: `Documentos/PlayRec DAW/Timbres/<id>.timbre` (XML). `DAW_TIMBRES_DIR` troca a pasta (testes).
  Arquivo fora do formato (versão, nome, grupo, tipo de plugin, DOCTYPE, mais de 32 MB) é ignorado.
- A faixa guarda no projeto só o id (`dawTimbre`). Aplicar, salvar o vínculo e desvincular são um passo de desfazer.
  Renomear, favoritar, apagar e "Salvar alterações" mexem só no arquivo e não têm desfazer.
- "Alterado" compara o estado atual da cadeia com o do arquivo. Automação e janela não contam.
- Porta: `core/ports/ITimbres.h`; regras puras: `core/Timbre.h`; motor: `engine/TracktionTimbres.cpp`;
  console: `timbre ls|show|preview|apply|save|update|revert|detach|rename|fav|rm`.
- `DAW_NO_AUDIO=1` faz o motor não abrir dispositivo de áudio.

## Testes

- `tests/timbre_test.cpp` (regras puras).
- `tests/console/teste_timbres.py <daw_console> <pasta>` (Python do Windows). Não abre dispositivo de áudio.
- Build: `C:\Users\johnm\dev\daw-test\build-timbres.bat`, clone `C:\Users\johnm\dev\myDAW-timbres`.

## Não verificado

- VST3 numa cadeia (salvar, aplicar, ausente, "alterado"): nenhum foi carregado. Um VST3 que devolve estado
  diferente a cada leitura apareceria sempre como alterado.
- Aplicar ou salvar durante a gravação: o bloqueio existe e não foi executado (pede dispositivo).
- Grupo (submix) com timbre, e som de qualquer timbre aplicado.

## Diferenças do design

- Os nomes dos plugins vêm do motor. A tela usa `TimbrePlugin::kind` para mostrar o mesmo rótulo da cadeia.
- "Falta plugin" também vale para arquivo ausente (modelo, IR ou sample); `missingFile` diz qual.
