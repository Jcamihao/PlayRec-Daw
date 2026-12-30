# Fase 12: step sequencer (StepClip)

Data: 2026-12-30. Branch: `feat/midi-sampler`.

## Objetivo
Clipe de passos (StepClip do Tracktion) na faixa MIDI: uma grade de linhas (cada linha = uma altura) por passos, com passos ligados/desligados e velocidade.

## Passos
1. `core/StepPattern.h`: tipos `StepCell`, `StepRow`; validação de passos (2..64), tamanho do passo e velocidade.
2. `core/ports/IStepClips.h`: `add`, `setPitch`, `setStep`, `list`.
3. `engine/TracktionStepClips`: cria `tracktion::StepClip` com `insertNewClip(TrackItem::Type::step)` dentro da mesma transação; altera canal (altura) e padrão 0 (passos) com o UndoManager do clipe.
4. Comandos `step add|row|set|ls`; wiring no Backend, main e CMake.
5. Teste standalone `tests/step_pattern_test.cpp`.

## Limites conhecidos
- Linhas = canais criados pelo Tracktion (8 por padrão). Sem comando para mudar a quantidade de linhas nesta fase.
- `StepClip::isMidi()` devolve falso no Tracktion; `clip ls` pode classificar o clipe como áudio. Conferir no console.
- Sem slot de sessão nesta fase.

## Critério de pronto
Teste core verde, syntax-check do engine e do console, commit e push. Teste de desfazer/refazer no console Windows fica registrado como não verificado se não rodar.
