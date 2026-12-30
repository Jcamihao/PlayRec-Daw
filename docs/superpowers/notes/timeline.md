# Notas do agente da timeline (2026-12-30)

## Item 1: ícone de faixa (aba Ícone do seletor de cor)

Feito no código (ui/timeline/TimelinePopups.cpp e .h):
- Layout da aba Ícone conforme SeletorCor: abas Cor/Ícone em barra campo (46 px), busca com lupa e limpar, bloco "Recentes" com o nome do ícone atual à direita, lista por categoria em 8 colunas de 30 x 28 px com cabeçalho, lista de 188 px (247 px com busca), rolagem com barra à direita, "Nenhum ícone com ..." com "Limpar busca", rodapé com "Sem ícone" e amostra na cor da faixa.
- Busca sem acento e sem maiúscula, só pelo nome. Recentes somem com busca.
- Ícone atual: fundo controle-ativo, anel selecao, selo de certo no canto.
- Categorias na ordem do design (Teclas, Cordas, Bateria, Percussão, Metais, Sopros de madeira, Voz e estúdio, Produção e notação).
- Lista abre com o ícone atual à vista quando ele está abaixo da primeira linha.

Verificado:
- Build Windows (clone C:\Users\johnm\dev\myDAW-timeline, build-timeline.bat): exit 0.
- Snapshot do app: daw-test\timeline\item1\icone-faixa.png.
- Mockup SeletorCor aba Ícone pelo shim (porta 8751): daw-test\timeline\mock-selector-icone.png.

Diferenças que sobraram:
- Fontes e cores do app não são as do mockup (pixel a pixel não bate).
- Recentes do app começam vazios; o mockup mostra exemplos.
- Ícone nos cabeçalhos de faixa (tamanho por altura), no Mixer (17 px entre número e nome, tela cheia 24 px) e na Session (17 px) NÃO feito: o ChannelModel do mixer e o SessionModel não carregam o ícone.

## Item 2 (edição) e item 3 (FolhaAtalhos): estado anterior; ver a seção "Edição na timeline" abaixo.
- Não existe folha de atalhos no app (busca por "Atalhos" em ui/ sem resultado).

## Ferramentas
- Clone Windows: C:\Users\johnm\dev\myDAW-timeline (third_party copiado de myDAW-d2).
- Build: C:\Users\johnm\dev\daw-test\build-timeline.bat. Build inteiro sem mudança ~16 min; incremental ~1,5 min.
- Chrome de mockup: C:\Users\johnm\dev\daw-test\timeline-shot.bat <nome> <w> <h> <url-sem-aspas>. URL com aspas quebra (ERR_INVALID_URL).
- Servidor de mockup: /tmp/ms8751.py (porta 8751), fora do repo.

# Notas da frente timeline

## Ícone da faixa (Mixer, Session, cabeçalho da timeline)

- `ChannelModel.icon` (ui/mixer/MixerRows.h) recebe `track.icon` em `readMixer`. A Session usa `ChannelModel` para as faixas, então `SessionModel.h` não precisou de campo novo.
- Desenho pelo `trackIconBody` de ui/timeline/TrackIconArt.h.
- Medidas aplicadas (texto dos mockups FolhaIcoFaixa, IcoSession, IcoMixer, IcoAlturas):
  - Painel do Mixer: 17 px entre o número e o nome.
  - Mixer em tela cheia: 24 px no topo do canal.
  - Barra da Session: 17 px entre o número e o nome.
  - Cabeçalho da timeline: recolhida 16 px antes do nome; compacta e normal 20 px embaixo do nome; expandida 40 px no meio do bloco.
- Os mockups Ico*.dc.html renderizam em branco no Chrome headless (conteúdo dc-import não sobe); a conferência foi pela medida escrita no FolhaIcoFaixa.
- A expandida (40 px) estourava o bloco de 34 px (c1f7859). Corrigido em a43a8c8: a faixa expandida usa o cabeçalho do design e o ícone fica dentro do bloco.
- Clique no ícone não foi alterado aqui.

## Edição na timeline (commit a42faf3)

Feito: menu de botão direito (clipe, vários, vazio, faixa, várias, grupo), aviso de ação impossível, marca de corte, Ctrl+C/X/V/E/J/D/G, Ctrl+Shift+G, Del, copiar e colar vários clipes e faixas, consolidar áudio e MIDI, bloqueio durante a gravação. Comandos de console: `duplicate clip|track`, `track rm <id...>`, `paste track` sem argumento.

Verificado: build Windows exit 0; `tests/edit_rules_test.cpp` e `timeline_zoom_test.cpp` ok; `tests/console/teste_edicao.py --pausa 1.5` com 0 falhas (sem pausa, a checagem do desfazer do consolidar falha, porque a transação ainda não fechou); snapshots em `daw-test\timeline\molde`.

Diferenças do design: menu da faixa sem "Instrumento" e "Timbre"; mantidos "Tirar do grupo" e "Separar Stems"; "Abrir no editor" desabilitado; menu de grupo sem "Ícone", como no design; faixa expandida de grupo ainda com o cabeçalho antigo. Fontes do app diferem das do navegador.

Não verificado: mouse e teclado reais, gravação real (bloqueio e aviso), som.

Ocorrência: as duas primeiras execuções de `teste_edicao.py` e os snapshots anteriores usaram o executável normal, que abre o dispositivo de áudio na partida (sem tocar e sem gravar). As últimas execuções usaram o ajuste temporário descrito no contrato.

Restante: fatias em `.superpowers/sdd/timeline-edicao/contrato.md`.

## Fatia 1: selos "Colado" e "Nova" (2,5 s)

Feito:
- Colar (clipe e faixa) e duplicar marcam os itens novos (`markPasted`, `ui/timeline/TimelineEdit.cpp`). O timer da tela (60 Hz, só enquanto há selo) apaga tudo depois de `edit::kPastedBadgeMs` (2500 ms, `ui/timeline/EditRules.h`).
- Clipe colado: selo "Colado" à direita do nome, 14 px, cor do clipe (`paintClip`, `ui/timeline/TimelineBody.cpp`).
- Faixa colada: selo "Nova" ao lado do nome, 15 px, cor da faixa (`paintTrackHeader`).
- Cena nova `editPasted` (snapshot `ed-colado`): um clipe e uma faixa com selo fixo, sem expirar.
- Selo só em colar e duplicar. Dividir e juntar não marcam.

Verificado:
- `tests/edit_rules_test.cpp` com `g++ -std=c++20 -Wall -Wextra -Werror`: ok, exit 0.
- Build Windows `build-timeline.bat`: exit 0 (`timeline/build-fatia1.log`).
- Snapshot `timeline/fatia1/ed-colado.png`: selo "Colado" e "Nova" aparecem.
- Mockup `EdClipeColado` pelo shim: `timeline/mock-colado.png`. Posição e cor do selo batem.
- Mockup `EdFaixaColada`: `timeline/mock-faixacolada.png`. A faixa nova não aparece na área visível, então o "Nova" foi conferido só pelo snapshot.

Diferenças que sobraram:
- Conteúdo do projeto do snapshot é outro (faixas e clipes diferentes), e a fonte do app não é a do mockup.
- Expiração de 2,5 s conferida só por código (sem tela ao vivo).
- Se colar de novo antes de 2,5 s, o prazo vale do último colar (ids antigos somem junto).

Ajuste temporário de snapshot: `autoInitialiseDeviceManager() false` no clone, feito e desfeito com rsync. Não commitado.

## Fatia 2: sinal de marcado em vários clipes e faixas

Feito:
- Clipes: com 2 ou mais clipes marcados (`clipSelection()`), cada um leva um círculo de 15 px no fim do cabeçalho, cor do texto do clipe, check de 12 px na cor do clipe (`paintClip`).
- Faixas: com 2 ou mais faixas marcadas (`trackSelection()`), círculo de 16 px no fim do bloco do nome, cor do texto da faixa (`paintTrackHeader`).
- Tamanho da faixa: 16 px, como no mockup `Faixas.dc.html` (linha 54, t.marcada). O contrato dizia "o mesmo sinal" (15 px); segui o mockup.
- Nome encurta quando há sinal, para não cobrir o texto.

Verificado:
- Build Windows `build-timeline.bat`: exit 0 antes e depois da restauração (`timeline/build-fatia2.log`).
- Snapshot `timeline/fatia2/ed-menu-clipes.png`: sinal nos dois clipes marcados.
- Snapshot `timeline/fatia2/selecao.png`: sinal nas duas faixas marcadas; bate com o mockup `EdSelecao` (`timeline/mock-selecao.png`).

Diferenças que sobraram:
- Não há mockup de seleção de clipes (EdSelecao é de faixas). O sinal de clipe foi conferido só pelo snapshot e pela geometria do Faixas.dc.html.
- Mockup `EdFaixas` (`timeline/mock-faixas.png`) mostra o menu de 3 faixas por cima; o sinal fica coberto ali, então a conferência de faixa é o `selecao.png`.

Ajuste temporário de snapshot feito e desfeito no clone (rsync). Não commitado.

## Fatia 3: atalhos da folha (FolhaAtalhos.dc.html)

Conferência linha a linha (33 linhas). "Já tinha" = conferido no código, não testado com teclado real.

| Atalho | Onde é tratado | Situação |
|---|---|---|
| Tab | MainView.cpp keyPressed | já tinha (em campo de texto, fica sem efeito na casca; o "próximo campo" não foi verificado) |
| M | MainView.cpp keyPressed | já tinha |
| R | MainView.cpp keyPressed | já tinha |
| Ctrl+B | MainView.cpp keyPressed (case 'B') | já tinha |
| Ctrl+T | MainView.cpp keyPressed (case 'T') | já tinha |
| Ctrl+Shift+T | MainView.cpp keyPressed (case 'T', Shift = MIDI) | já tinha |
| Ctrl+clique (faixas) | TimelineView.cpp selectRow | já tinha |
| Ctrl+G | TimelineEdit.cpp editKey | já tinha |
| Ctrl+Shift+G | TimelineEdit.cpp editKey | já tinha |
| Ctrl+Z | MainView.cpp keyPressed (case 'Z') | já tinha |
| Ctrl+Y | MainView.cpp keyPressed (case 'Y') | já tinha |
| Ctrl+clique (clipe) | TimelineView.cpp toggleClipMark | já tinha |
| Ctrl+C | TimelineEdit.cpp editKey | já tinha |
| Ctrl+X | TimelineEdit.cpp editKey | já tinha |
| Ctrl+V | TimelineEdit.cpp editKey | já tinha |
| Ctrl+E | TimelineEdit.cpp editKey | já tinha |
| Ctrl+J | TimelineEdit.cpp editKey | já tinha |
| Del | TimelineEdit.cpp editKey (também Backspace) | já tinha |
| Espaço | MainView.cpp keyPressed | já tinha |
| Ctrl+D | TimelineEdit.cpp editKey | já tinha |
| Ctrl+A | TimelineEdit.cpp editKey -> TimelineView.cpp selectAllTracks | FEITO nesta fatia: marca todas as faixas (não clipes) |
| F2 | TimelineView.cpp keyPressed | já tinha |
| Home | TimelineView.cpp keyPressed -> scrollStart | FEITO nesta fatia: rolagem ao início (só com a timeline visível) |
| Ctrl+F | MainView.cpp keyPressed (case 'F') -> Navigator.cpp focusSearch | FEITO nesta fatia: abre o navegador e põe o cursor no campo Buscar (campo de busca real, sem filtro) |
| Ctrl+N | MainView.cpp requestNew | já tinha |
| Ctrl+O | MainView.cpp requestOpen | já tinha |
| Ctrl+S | MainView.cpp saveProject | já tinha |
| Ctrl+= | TimelineView.cpp keyPressed (zoomByKey) | já tinha |
| Ctrl+- | TimelineView.cpp keyPressed (zoomByKey) | já tinha |
| Ctrl+roda | TimelineView.cpp wheelZoomOrScroll | já tinha |
| Shift+roda | TimelineView.cpp wheelZoomOrScroll (scrollView / scrollEnd) | já tinha |
| W | TimelineView.cpp keyPressed (toggleAutoWidth) | já tinha |
| H | TimelineView.cpp keyPressed (toggleAutoHeight) | já tinha |

Decisões desta fatia:
- Ctrl+A marca só faixas. Marcar clipes junto faria Del e Ctrl+C agirem sobre clipes (eles têm prioridade sobre faixas), o que contraria o uso de "tudo".
- Home e Ctrl+A valem só com a timeline na tela (o foco passa pela timeline só nessa condição).
- Campo Buscar do navegador: antes era texto pintado; agora é um TextEditor transparente com o mesmo texto de vazio. Sem efeito de busca ainda (a folha não pede filtro).

Verificado: build Windows exit 0 (timeline/build-fatia3.log); tests/edit_rules_test.cpp exit 0.
Não verificado: teclas reais (sem entrada de teclado no teste); aparência do campo Buscar contra o mockup (falta snapshot com o ajuste temporário do clone).

## Fatia 4: janela Atalhos de teclado

Arquivo: ui/shortcuts/ShortcutsView.cpp (aberta pelo menu do projeto, item "Atalhos de teclado"; Esc fecha).
Conteúdo: 7 seções de FolhaAtalhos (teclas, roda, estados), 3 colunas com largura >= 1500 px e 1 coluna abaixo disso, com rolagem.

Diferenças em relação ao design:
- Botão X de fechar no canto superior direito: adicionado (o contrato pede fechar; o mockup não mostra).
- Barra de rolagem à direita em 1920x1080: aparece porque o conteúdo passa da altura; o mockup não tem barra.
- Metas de fonte: o título usa a escala 0,9 do tema; textos longos quebram linha como no mockup. Sobra cerca de 5 px de deriva acumulada no pé das colunas, por causa de métrica de fonte.

Verificado: build Windows exit 0; snapshots atalhos-espaco, atalhos-marinho (1920x1080) e atalhos-1024x600 (uma coluna, rolagem, nada cortado) comparados com o mockup no Chrome headless.
Não verificado: abrir com tecla e clique reais (sem entrada de teclado no teste).

## Fatia 5: telas de edição (gravando, recorte, cortado, consolidado, temas, mínima)

Cenas novas em applyEditScene (ui/timeline/TimelineEdit.cpp) e em applyPreview (ui/shell/MainView.cpp); snapshots em ui/app/Snapshot.cpp (ed-gravando, ed-recortar, ed-cortado, ed-consolidada, ed-tema-marinho/realeza/royal, ed-*-1024x600).

Ajustes de desenho feitos nesta fatia:
- Aviso (ui/widgets/Notice.cpp): o motivo agora quebra linha na largura livre (até o botão ou o x) e o aviso cresce em altura; a posição usa a altura real. Avisos de uma linha ficam como antes.
- Menu de clipes com três clipes marcados nas cenas de menu (como no mockup).

Diferenças que ficaram:
- Conteúdo de amostra: nomes de clipe e de faixa do projeto de teste (ex.: "bateria_verso-20.0s") não são os do mockup.
- Painel inferior: ed-cortado e ed-consolidada mostram o mixer; o mockup mostra o piano roll (aba "clipe"). A aba não entra no estado da prévia, então não foi reproduzida.
- Menu de clipe: falta o item "Abrir no editor" que o mockup mostra (não implementado no app).
- Escala 1024x600: o app reduz a timeline para caber (FitView), então a geometria não bate pixel a pixel com o mockup 1024x600. O contrato fala em 1280x720; a implementação segue o mockup (1024x600) porque é o que está em docs/design/mockups.

Verificado: build Windows exit 0; ed-gravando e ed-recortar comparados com o mockup (aviso com 2 linhas na posição do mockup); ed-clipes, ed-faixas e ed-marca 1024x600 comparados em estrutura.
Não verificado: os temas marinho/realeza/royal depois do último ajuste (não revisados visualmente de novo); teclas e cliques reais; cena ed-gravando-1024x600 após o ajuste de medida do aviso.
