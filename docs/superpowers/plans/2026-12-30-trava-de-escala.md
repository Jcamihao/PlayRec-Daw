# Fase 11: trava de escala

Data: 2026-12-30. Branch: `feat/midi-sampler`.

## Objetivo
Backend da trava de escala: definir escala (raiz + tipo), dizer se uma altura está dentro, e puxar as notas de um clipe para a escala mais próxima.

## Passos
1. `core/Scale.h`: tipos de escala, intervalos, `inScale`, `snapToScale` (empate vai para baixo), `scaleFromName`, `snapNotes`.
2. `tests/scale_test.cpp` (standalone).
3. `INotes::snapToScale` + adaptador (uma transação de undo).
4. Comando `note scale <clipe> <raiz 0..11> <escala>`.

## Fora desta fase (decisão de UI)
A trava em si (bloquear notas fora da escala ao desenhar, mostrar a escala no piano roll) é da tela. O backend só entrega a função. Guardar a escala no projeto fica para quando a tela pedir.

## Critério de pronto
Teste core verde, syntax-check do engine e do console, commit e push.
