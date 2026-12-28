# Handoff

Última atualização: 2026-12-28

## Ponto de retomada imediato

Tarefas 1 a 7 escritas (esqueleto, contrato, projeto/transporte/histórico/dispositivos, faixas/mixer, clipes/notas/gravação, VST3, Session view). Próximo: tarefa 8 do plano (`docs/superpowers/plans/2026-12-28-daw-backend.md`).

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
- Session view (tarefa 7) nunca rodou: lançamento, quantização, loop de slot, notas em slot, desfazer de cenas.
- Áudio em slot usa SoundTouch (LGPL, ligado no CMake) para seguir o andamento; qualidade e compilação no MSVC não conferidas.
- `stop` do transporte para os slots e devolve as faixas à timeline. `stop track|all` só para os clipes: a timeline da faixa fica muda até o `stop`.
- `launch scene` para as faixas com slot vazio (como no Ableton). Faixa lançada e gravada antes do `stop` grava num slot livre (comportamento do Tracktion).
- Quantização "beat" é calculada no motor; no arquivo aparece como `quarter` do Tracktion.
- `clip mv` e `clip split` recusam clipe de slot.
- Nota gravada ganha id no `stop` (e ao abrir o projeto). Se o motor parar a gravação sozinho, `note ls` mostra id 0 até um `stop`.
- Volume máximo +6 dB (limite do fader do Tracktion); `GainDb` mudou de +12 para +6.
- VST3 (tarefa 6): scan, carga e janela nunca rodaram. O scan usa processo filho (o próprio executável) com limite de 300 s por arquivo. Arquivos recém-bloqueados saem no log (stderr).
- Arquivo que trava ou cai no scan vai para a lista negra do JUCE e não é retentado; não há comando para limpar. O filho travado pode sobrar no Gerenciador de Tarefas.
- Carga roda dentro do app: plugin que cai ao carregar (ou ao reabrir o projeto) derruba o app. Plugin ausente aparece como "(ausente)" e mantém o estado salvo.
- O scan bloqueia o loop de mensagens até terminar.
- Submódulos adicionados com `--depth 1`; JUCE fixado em 19edd538429c93d277bf95b55aaa7e3eb545f951.
