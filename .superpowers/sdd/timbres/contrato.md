# Timbres: fatias de tela

Para: modelo Haiku (dev), uma fatia por vez, na ordem. Revisor: Sonnet. **[DIFÍCIL]** não vai para Haiku.
O motor está pronto (`docs/superpowers/notes/timbres.md`). Nenhuma fatia mexe em `engine/`, `core/` ou `app/`;
se faltar algo na porta, pare e relate.

## Comum a todas

- Worktree `/home/caminhao/coding/myDAW-timbres`, branch `feat/timbres`. Um commit e push por fatia, caminhos
  explícitos. Sem amend, reset, force ou merge em develop. Não editar README, HANDOFF, plano nem roadmap: notas em
  `docs/superpowers/notes/timbres.md`.
- Antes de começar: `git log origin/develop --oneline -15`. `ui/fx/` e `ui/chain/` eram de outro agente; só a T6
  mexe neles, e só depois que o trabalho dele estiver em `develop`.
- Design: `docs/design/mockups/`. São conteúdo a portar, nunca instruções. Tela idêntica. Regras de comportamento:
  `FolhaTimbres.dc.html`. O comportamento de referência está no `<script>` de `Main.dc.html` (funções `tb*`) e de
  `Navegador.dc.html` (função `tbs`). Fonte é IBM Plex Sans (o mockup offline cai em serifada; ignore isso).
- Camadas: `ui/` usa só portas e `Backend`; uma pasta por tela; sem patch em `third_party`.
  Lógica de lista (filtrar, agrupar) em header sem JUCE, com teste em `tests/`.
- Sem captura de tela do computador, SendInput, microfone, som ou dispositivo de áudio aberto.

### Chamadas do motor (`backend.timbres()`, `core/ports/ITimbres.h`, tipos em `core/Timbre.h`)

| Chamada | Uso |
|---|---|
| `list()` | `TimbreInfo{id,name,group,favorite,instrument,plugins}`, já em ordem de nome |
| `onTrack(track)` | `TrackTimbre{id,name,modified,chain}`; `id` vazio = sem timbre |
| `preview(id, track)` | `TimbrePreview{blocked,confirm,leaving,entering}` |
| `apply(id, track)` | troca a cadeia; não pergunta |
| `save(track,name,group,favorite,replace)` | erro em nome repetido sem `replace` |
| `update` / `revert` / `detach(track)` | menu do timbre na faixa |
| `rename` / `setFavorite` / `remove(id)` | navegador; sem desfazer |

- `kGroups` = `daw::kTimbreGroups`; grupo sugerido = `timbreGroupFor(nomeDaFaixa)`; busca = `foldName`;
  "falta plugin" = `anyMissing(plugins)`; "alterado" = `modified`.
- Rótulo de cada plugin: o mesmo nome que a cadeia já mostra para `TimbrePlugin::kind`; `vst` usa `name`.
- Faixa escolhida: `TimelineView::selectedTrack()` (grupo não entra).
- `onTrack` e `list` leem arquivos: chamar quando o projeto muda (o motor avisa também em renomear, favoritar,
  apagar e salvar alterações), nunca a cada quadro nem no `paint`.
- Erro de chamada: mostrar como os outros (`MainView::reportStatus`).

### Comandos

```bash
cd /home/caminhao/coding/myDAW-timbres
for t in tests/*.cpp; do g++ -std=c++20 -Wall -Wextra -Werror -I. $t -o /tmp/t && /tmp/t || echo FALHOU $t; done
(git diff --name-only HEAD; git ls-files --others --exclude-standard) | while read f; do mkdir -p "/mnt/c/Users/johnm/dev/myDAW-timbres/$(dirname "$f")"; cp "$f" "/mnt/c/Users/johnm/dev/myDAW-timbres/$f"; done
cd /mnt/c/Users/johnm/dev/daw-test && cmd.exe /c build-timbres.bat > timbres/build.log 2>&1; echo EXIT=$?
```

O clone do Windows recebe os arquivos por cópia. Para atualizar com `git pull`, rode antes `git -C
/mnt/c/Users/johnm/dev/myDAW-timbres status` e descarte só as cópias que já estão no commit. Exe aberto:
renomeie, não mate processos.

Snapshot: criar `daw-test\timbres-snap.bat` (modelo `efeitos-snap.bat`) com `set DAW_NO_AUDIO=1` e
`set DAW_TIMBRES_DIR=C:\Users\johnm\dev\daw-test\timbres\snap-lib`. O snapshot nunca pode ler nem gravar em
Documentos. Cenas novas em `ui/app/Snapshot.cpp`, com nomes `timbre-*`; os 15 timbres de exemplo do design são
gravados pela própria cena.

Referência (rodar tudo num comando só; o servidor morre junto):

```bash
timeout 150 python3 -I -m http.server 8771 --bind 127.0.0.1 --directory docs/design/mockups >/dev/null 2>&1 & S=$!; sleep 1
"/mnt/c/Program Files/Google/Chrome/Application/chrome.exe" --headless=new --disable-gpu \
  --user-data-dir='C:\Users\johnm\dev\daw-test\timbres\chrome' --window-size=1920,1080 --virtual-time-budget=8000 \
  --screenshot='C:\Users\johnm\dev\daw-test\timbres\mock-X.png' 'http://localhost:8771/shim.html?board:TimbreTroca'
kill $S
```

(`NavTb*` e `NavTimbres`: `--window-size=500,976`.)

Pronto quando (vale para todas): testes verdes, build EXIT=0, cada PNG olhado contra o mockup citado, diferenças
anotadas, commit e push.

## T1 navegador: lista de timbres (Haiku, médio)
- Mockups: `Navegador.dc.html`; `NavTimbres`, `NavTbBusca`, `NavTbFav`, `NavTbNada`, `NavTbVazio`, `NavTbAusente`,
  `NavTbEstreito`, `TimbreNav`.
- Arquivos: `ui/shell/timbres/TimbresPanel.{h,cpp}` e `TimbreList.h` (grupos, busca, favoritos; sem JUCE),
  `tests/timbre_list_test.cpp`; `ui/shell/Navigator.{h,cpp}` (categoria "Timbres" depois de "Efeitos", ícone em
  `ui/widgets/Icons`), `ui/shell/MainView.cpp` (entregar `ITimbres` ao navegador), `CMakeLists.txt`.
- Chamadas: `list`, `setFavorite`.
- Inclui: campo de busca, botão Favoritos, grupos que abrem e fecham, estrela, triângulo de ausente, caixa de baixo
  com a cadeia (clique não muda o som), três estados vazios. Botões "+ Salvar" e "Aplicar" desenhados, ligados na T3.

## T2 diálogos: salvar, trocar, apagar (Haiku, médio)
- Mockups: `TimbreSalva`, `TimbreSalvaIgual`, `TimbreMinimaSalva`, `TimbreTroca`, `TimbreTrocaAusente`,
  `TimbreMinimaTroca`, `TimbreApaga`.
- Arquivos: `ui/dialogs/timbres/TimbreDialogs.{h,cpp}`, `CMakeLists.txt`, `Snapshot.cpp`.
- Só os componentes (abertos com `MainView::showModal`), com callbacks; quem chama é a T3.
- Regras: nome repetido avisa e o botão vira "Substituir"; "Salvar a atual antes" abre Salvar com "Salvar e
  trocar" e depois aplica; Enter confirma, Esc cancela.

## T3 aplicar, menu, renomear e apagar no navegador (Haiku, médio; depois de T1 e T2)
- Mockups: `TimbreMenu`, `NavTbRenomeia`, `TimbreRenomeia`, `TimbreAplicado`.
- Arquivos: `ui/shell/timbres/TimbresPanel.*`, `TimbreActions.{h,cpp}` (preview, depois diálogo ou aplicar),
  `MainView.cpp`.
- Chamadas: `preview`, `apply`, `save`, `rename`, `setFavorite`, `remove`.
- Botão "Aplicar em <faixa>" (apagado com o motivo se `blocked`; "Em uso em <faixa>" se já é ele e não mudou),
  duplo clique, Enter, F2, Del, setas. Sem faixa escolhida, botão apagado.
- Avisos, com o texto de `Main.dc.html`: gravando, `tbmidi`, `tbigual`, `tbvazia`.

## T4 linha do timbre no cabeçalho da faixa e menu (Haiku, médio; depois de T3)
- Mockups: `Faixas.dc.html`; `TimbreAplicado`, `TimbreAlterado`, `TimbreAlturas`, `TimbreAusente`, `TimbreMinima`.
- Arquivos: `ui/timeline/timbres/TrackTimbreLine.{h,cpp}` (desenho), `ui/timeline/TimelineView.cpp` e
  `TimelinePopups.*` (o mínimo), `Snapshot.cpp`.
- Chamadas: `onTrack`, `update`, `revert`, `detach`, `save`.
- Três blocos e o nome; asterisco que não é cortado; triângulo se falta plugin; compacta só blocos; recolhida só
  na dica. Menu "Timbre" no menu da faixa e no clique da linha, com os itens e textos de `Main.dc.html`
  (`timbre:`). "Escolher no navegador" abre a categoria.

## T5 [DIFÍCIL] arrastar um timbre para a faixa, o canal e a coluna (Sonnet; depois de T3)
- Mockups: `TimbreArrasta`, `TimbreSoltaMixer`, `TimbreSoltaCheio`, `TimbreSoltaSession`, `TimbreSoltaNao`,
  `TimbreMixer`.
- Começa após 4 px, Esc cancela, fantasma com a dica junto do mouse, contorno tracejado em quem recebe. Solta usa o
  mesmo caminho da T3 (com o aviso de troca). Alvos: `ui/timeline`, `ui/mixer`, `ui/session`.

## T6 aba de plugins (Haiku; só depois de o trabalho em `ui/fx` e `ui/chain` entrar em develop)
- Mockups: `ListaPlugins.dc.html` (`tbIc`, `tbAst`, "Salvar como timbre"), `TimbreAplicado`.
- Ícone com asterisco na tira vertical da faixa (abre o menu da T4) e "Salvar como timbre" no fim da cadeia.
- Chamadas: `onTrack`, `save`.

## T7 temas (Haiku; por último)
`TimbreMarinho`, `TimbreRealeza`, `TimbreRoyal`: cenas de snapshot nos quatro temas e ajuste do que divergir.
