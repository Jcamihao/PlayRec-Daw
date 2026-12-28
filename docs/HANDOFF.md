# Handoff

Última atualização: 2026-12-28

## Ponto de retomada imediato

Tarefas 1 a 3 escritas (esqueleto, contrato, projeto/transporte/histórico/dispositivos). Próximo: tarefa 4 do plano (`docs/superpowers/plans/2026-12-28-daw-backend.md`).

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
- Submódulos adicionados com `--depth 1`; JUCE fixado em 19edd538429c93d277bf95b55aaa7e3eb545f951.
