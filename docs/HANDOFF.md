# Handoff

Última atualização: 2026-12-28

## Ponto de retomada imediato

Tarefas 1 a 5 escritas (esqueleto, contrato, projeto/transporte/histórico/dispositivos, faixas/mixer, clipes/notas/gravação). Próximo: tarefa 6 do plano (`docs/superpowers/plans/2026-12-28-daw-backend.md`).

## Branch de trabalho

- Branch: feature/backend-base
- Tipo: feature
- Base: develop
- Remoto: sem remoto

## NÃO verificado

- Nada compilado. CMake não instalado nesta máquina (WSL).
- `engine/` e `app/` sem conferência no Windows. No WSL passaram só em `g++ -fsyntax-only` contra os headers reais (sem link, sem MSVC, ramo Windows de `app/ConsoleInput.cpp` não checado).
- Fim da entrada (EOF) sai sem salvar.
- `click` e `countin` não têm undo.
- Gravação: `track arm` e `rec` ligam a entrada padrão (áudio) e todas as entradas MIDI ativas às faixas armadas. `midiin` e mudança na lista de dispositivos religam as faixas armadas. Conferir no Windows com a UMC2, inclusive MIDI ao vivo e o arquivo gravado na pasta do projeto.
- Várias faixas de áudio armadas gravam a mesma entrada (não há escolha de entrada por faixa).
- `clip ls` e comandos de clipe cobrem a timeline; slots da Session view ficam para a tarefa 7.
- Nota gravada ganha id no `stop` (e ao abrir o projeto). Se o motor parar a gravação sozinho, `note ls` mostra id 0 até um `stop`.
- Volume máximo +6 dB (limite do fader do Tracktion); `GainDb` mudou de +12 para +6.
- Submódulos adicionados com `--depth 1`; JUCE fixado em 19edd538429c93d277bf95b55aaa7e3eb545f951.
