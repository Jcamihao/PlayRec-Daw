# Fase 5: ferramentas MIDI (quantizar, transpor, humanizar)

Data: 2026-12-30. Branch: `feat/midi-sampler`.

## Objetivo
Operações sobre as notas de um clipe MIDI: quantizar o início, transpor e humanizar. Cada operação é uma transação de undo só.

## Passos
1. `core/MidiTools.h`: funções puras sobre `std::vector<Note>` (ordem e id preservados). Sem motor.
2. `tests/midi_tools_test.cpp`: teste standalone (g++, sem JUCE nem Tracktion).
3. `core/ports/INotes.h` ganha `quantise`, `transpose`, `humanise`.
4. `engine/TracktionNotes.cpp`: helper `transformNotes` aplica o resultado com `beginChange` uma vez e os setters com o UndoManager.
5. `app/commands/notes.cpp`: `note quantise|transpose|humanise`.
6. README e HANDOFF.

## Critério de pronto
- Teste core verde (g++ -Wall -Wextra -Werror).
- `g++ -fsyntax-only` do engine e do comando sem erro.
- Commit e push da branch.

## Fora desta fase
Teste no console Windows (depende do clone e do build; registrado no HANDOFF).
