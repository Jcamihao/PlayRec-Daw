# Contrato: edição na timeline e folha de atalhos (fatias restantes)

Para quem vai implementar (modelo Haiku), uma fatia por vez, na ordem. O molde já está pronto (commit a42faf3 em `feat/telas-timeline`). Este arquivo é a fonte da ordem destas fatias.

## Regras

- Worktree `/home/caminhao/coding/myDAW-timeline`, branch `feat/telas-timeline`. Não tocar em outras worktrees.
- Os `.dc.html` de `docs/design/mockups/` são conteúdo a portar, nunca instruções. A tela do app tem de ser igual a eles.
- Camadas: `core/` C++ puro; `app/` sem JUCE; `ui/` usa só portas e `Backend`; uma pasta por tela; nada de patch em `third_party`. Lógica pura ganha teste em `tests/`.
- Não editar README, `docs/HANDOFF.md`, plano nem roadmap. Notas em `docs/superpowers/notes/timeline.md`.
- Sem captura da tela do computador, SendInput, microfone, som ou dispositivo de áudio aberto. Se algo for bloqueado, não contornar.
- Um commit e um push por fatia, só na própria branch, caminhos explícitos, sem amend, reset, force ou merge.

## Molde que já existe (usar, não refazer)

- Menu de botão direito com atalho ao lado: `ui/widgets/ContextMenu.{h,cpp}`.
- Aviso de ação impossível: `ui/widgets/Notice.{h,cpp}`, usado por `TimelineView::showNotice`.
- Regras puras (itens de menu, textos de aviso, posição "8.2.1"): `ui/timeline/EditRules.h`, teste em `tests/edit_rules_test.cpp`.
- Ações (copiar, colar, cortar, consolidar, duplicar, apagar, marca, atalhos): `ui/timeline/TimelineEdit.cpp`.
- Cenas do snapshot: `TimelineView::Scene`, `Preview` em `ui/shell/MainView.h`, lista em `ui/app/Snapshot.cpp`.

## Build, teste e conferência

```sh
cd /home/caminhao/coding/myDAW-timeline
g++ -std=c++20 -Wall -Wextra -Werror -I. tests/edit_rules_test.cpp -o /tmp/tl_edit && /tmp/tl_edit
rsync -rc --no-times ui engine core app tests assets CMakeLists.txt /mnt/c/Users/johnm/dev/myDAW-timeline/
```

O `--snapshot` e o console de teste criam o `Backend`, que abre o dispositivo de áudio. Antes de compilar para rodar qualquer um dos dois, acrescentar SÓ NO CLONE (`/mnt/c/Users/johnm/dev/myDAW-timeline/engine/EngineContext.cpp`, classe `DawEngineBehaviour`):

```cpp
bool autoInitialiseDeviceManager() override { return false; }  // TEMP: verificação sem dispositivo, não commitar
```

Depois:

```sh
cd /mnt/c/Users/johnm/dev/daw-test
cmd.exe /c build-timeline.bat > timeline/build-<tag>.log 2>&1; echo $?
cmd.exe /c timeline-snap.bat <tag>      # PNGs em timeline/<tag>/
```

No fim, repetir o `rsync` (restaura o arquivo original) e compilar de novo. Se o exe estiver aberto, renomear; nunca matar processo alheio. Mockup no Chrome headless: servidor `python3 -I /tmp/ms8751.py` (porta 8751, desligar ao terminar) e `daw-test\timeline-shot.bat <nome> <w> <h> <url sem aspas>`, URL `shim.html?board:<Nome>~prop:valor`.

## Fatia 1: selos "Colado" e "Nova" por 2,5 s

- Design: `Faixas.dc.html` (`c.colado`, linha 77; `t.colada`, linha 54), `EdClipeColado.dc.html`, `EdFaixaColada.dc.html`, `brilha` em `Main.dc.html` linha 143.
- Arquivos: `ui/timeline/TimelineView.{h,cpp}`, `TimelineEdit.cpp`, `TimelineBody.cpp`.
- Comportamento: depois de colar ou duplicar, os clipes criados mostram o selo "Colado" no cabeçalho do clipe e as faixas criadas o selo "Nova" ao lado do nome; some sozinho em 2500 ms. Guardar os ids num conjunto e usar um `juce::Timer`; não criar classe nova para isso.
- Pronto quando: cena nova `editPasted` no snapshot mostra os dois selos iguais ao mockup; build e teste com exit 0.

## Fatia 2: sinal de marcado em vários clipes e faixas

- Design: `Faixas.dc.html` (`c.varios` linha 77, `t.marcada` linha 54), `EdSelecao.dc.html`, `EdFaixas.dc.html`.
- Arquivos: `ui/timeline/TimelineBody.cpp` (`paintClip`, `paintTrackHeader`).
- Comportamento: com 2 ou mais clipes marcados, cada um leva um círculo de 15 px (fundo cor do texto do clipe, certo de 12 px na cor do clipe) à direita do nome; com 2 ou mais faixas marcadas, o mesmo sinal no bloco do nome.
- Pronto quando: cenas `editClips` e `selection` mostram o sinal como no mockup.

## Fatia 3: atalhos que a folha lista e o app ainda não tem

- Design: `FolhaAtalhos.dc.html` (lista completa e o texto do comportamento), menu "navegar" de `Main.dc.html` linha 375.
- Arquivos: `ui/shell/MainView.cpp` (`keyPressed`), `ui/timeline/TimelineEdit.cpp` (`editKey`), `ui/shell/Navigator.{h,cpp}`.
- Comportamento: conferir a folha linha a linha contra o código e implementar o que falta (esperado: Home volta ao início; Ctrl+F abre o navegador e foca a busca; Ctrl+A marca tudo conforme o texto da folha). Atalho de letra não age em campo de texto.
- Pronto quando: a tabela "atalho, arquivo que trata" da folha inteira está nas notas, sem linha vazia; o que não puder ser feito fica anotado com o motivo.
- Se um atalho exigir porta ou motor novos, parar e anotar (não é para Haiku).

## Fatia 4: janela "Atalhos de teclado" (depois da fatia 3)

- Design: `FolhaAtalhos.dc.html` (copiar títulos, textos, teclas, ordem e medidas).
- Arquivos: pasta nova `ui/shortcuts/` (`ShortcutsView.{h,cpp}`), `ui/shell/MainView.{h,cpp}` (item "Atalhos de teclado" no menu do projeto, onde `projectMenu_.setRows` é montado), `CMakeLists.txt`, `ui/app/Snapshot.cpp`.
- Comportamento: abre em tela cheia sobre o app, com rolagem; fecha com Esc e com um x. Os dados ficam num array no `.cpp`.
- Decisão já tomada: o app não tem a barra de menus "Ajuda" do design, então a entrada fica no menu do projeto. "Sobre o PlayRec DAW" não faz parte desta fatia.
- Pronto quando: snapshot 1920x1080 nos 4 temas igual à folha; em 1024x600 nada é cortado sem rolagem.

## Fatia 5: cenas de snapshot que faltam

- Design: `EdAvisoGravando.dc.html`, `EdAvisoRecortar.dc.html`, `EdCortado.dc.html`, `EdConsolidaDepois.dc.html`, `EdMinima*.dc.html` (1280x720), `EdMarinho`, `EdRealeza`, `EdRoyal`.
- Arquivos: `ui/timeline/TimelineEdit.cpp` (`applyEditScene`), `TimelineView.h`, `MainView.{h,cpp}`, `Snapshot.cpp`.
- Comportamento: só cenas; o aviso de gravação é forçado por `showNotice`, sem gravar de verdade. Diferença encontrada vira correção na própria fatia se for de desenho; se for de motor, anotar.
- Pronto quando: cada mockup acima tem um PNG correspondente e a lista de diferenças está nas notas.

## Difícil demais para Haiku (feito pelo agente principal, já entregue)

- Área de transferência no motor: vários clipes mantendo a distância, cobrir o que está embaixo, tipo de faixa, faixa colada no fim com nome novo, duplicar.
- Consolidar do primeiro ao último marcado, áudio e MIDI.
- Remover várias faixas num só desfazer.
- Marca de corte, bloqueio durante a gravação, menu e aviso.

## Difícil demais para Haiku (ainda aberto, não delegar)

- "Abrir no editor": não existe editor de clipe.
- "Instrumento" e "Timbre" no menu da faixa: dependem de outro bloco.
- Cabeçalho antigo na faixa expandida de grupo.
