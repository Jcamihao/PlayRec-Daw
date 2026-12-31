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

## T1 navegador: lista de timbres

- Feito: categoria "Timbres" no navegador (depois de Efeitos), busca (faixa do navegador), favoritos, grupos que abrem e fecham,
  estrela, aviso de ausente, cadeia do selecionado (clique não toca o som), estados vazios; "Limpar" e "Mostrar todos" funcionam.
- Arquivos: `ui/shell/timbres/TimbreList.h` (regra pura), `ui/shell/timbres/TimbresPanel.{h,cpp}`, `ui/shell/Navigator.*`,
  `ui/shell/MainView.*`, `ui/widgets/Icons.*` (ícones timbre e estrela vazia), `tests/timbre_list_test.cpp`.
- Teste: `g++ -std=c++20 -Wall -Wextra -Werror -I. tests/timbre_list_test.cpp` -> ok.
- Build Windows (build-timbres.bat): EXIT=0.
- Não verificado: visual contra o mockup (sem cena de snapshot para timbres ainda); "+ Salvar" e "Aplicar" só desenhados (ligados na T3);
  a lista é relida ao abrir a categoria e após favoritar, não ao mudar o projeto; rótulo do plugin usa o tipo cru (`kind`).
- Diferenças do design (provisórias): texto do botão de estado vazio "Salvar a cadeia da faixa" (sem nome da faixa, que vem na T3);
  contagem no cabeçalho da lista não desenhada; sem navegação por setas.

## T2 diálogos: salvar, trocar, apagar

- Feito: `ui/dialogs/timbres/TimbreDialogs.{h,cpp}` com `SaveTimbreDialog` (460 px), `ReplaceChainDialog` (520 px) e
  `DeleteTimbreDialog` (440 px), só com callbacks. Nome repetido: aviso e botão "Substituir". Enter confirma, Esc cancela.
  Regra pura de nome repetido em `ui/shell/timbres/TimbreDialogRules.h`, testada em `tests/timbre_dialog_test.cpp` (ok).
- Quem abre (MainView::showModal) precisa chamar `grabKeyboardFocus()` para Enter/Esc funcionarem. A T3 faz isso.
- Build Windows (build-timbres.bat): EXIT=0.
- Não verificado: visual contra o mockup (sem cena de snapshot para diálogos de timbre ainda); texto do botão "Trocar" e
  aviso de plugin ausente são redação própria (o mockup só dá "Salvar a atual antes", "Substituir", "Salvar e trocar", "Apagar").
- "Salvar e trocar" (fluxo de Salvar a atual antes) fica para a T3.

## T1 e T2 visual (cenas timbre-*, snapshot)

- Cenas: `timbre-navegador`, `-busca`, `-favoritos`, `-nada`, `-vazio`, `-ausente`, `-estreito` (240 px), `timbre-salva`, `-salva-igual`, `-troca`, `-troca-ausente`, `-apaga`, `timbre-minima-salva`, `-minima-troca`.
- Biblioteca de exemplo: 15 timbres do design, montados e salvos pela própria cena (`seedTimbres`). Sem `DAW_TIMBRES_DIR` no ambiente, o snapshot usa `<saída>/timbres-lib`; nunca Documentos.
- Filtro para rodar só um grupo: `DAW_SNAPSHOT_SOMENTE=timbre-`.
- Ajustes feitos: cabeçalho "Nome ▲ N" no próprio painel; "Favoritos" e "+ Salvar" com texto; caixa da cadeia com "..." e "Aplicar em <faixa>"; estado vazio com botão abaixo do texto; Salvar com grupos em barra, cadeia em linhas e aviso; Trocar em duas colunas (Sai/Entra), aviso de ausente e texto que quebra linha; Apagar em vermelho (gravacao); fontes com acento (sem mojibake).

## Diferenças do design (T1 e T2, verificadas no snapshot)

- Rail de categorias (86 px, rótulo embaixo) é o do navegador geral; o mockup tem 128 px com ícone e nome ao lado. Não mexido nesta fatia (afeta todas as categorias).
- Mockup tem "Lugares" (Biblioteca, Gravações, Downloads, + Pasta) no rail: o navegador ainda não tem.
- "Surf de mola": o design tem "Reverb de mola" ausente (VST). A porta não cria VST ausente, então a cena usa o Gabinete IR com arquivo sumido. Mesmo aviso, outro plugin.
- "Piano de palco": o design tem "Piano elétrico" e "Chorus". Na cena: "Sampler", "Compressor", "Reverb" (o motor não tem Chorus nem instrumentos com nome de piano).
- Banner "Sem entrada de áudio" some nas cenas timbre (o snapshot não tem dispositivo; o mockup não tem o aviso).
- Botão "Favoritos" ligado: fundo claro sólido; o mockup usa sublinhado laranja. Estilo "ligado" do KeyButton não ajustado.
- Fonte: IBM Plex Sans; os PNG de referência do mockup offline saem em serifa (ignorado).
- Cena "timbre-navegador-estreito" (240 px): só conferido de relance, sem ajuste fino.

## Não verificado nesta fase

- Comparação pixel a pixel: conferida a olho contra os PNG do Chrome headless (`daw-test/timbres/mock-*.png`).
- Clique, teclado e arrasto: fora do snapshot (T3 em diante).

## T3 (navegador: aplicar, menu, renomear, apagar, salvar)

- Feito: "Aplicar em <faixa>" (Enter, duplo clique, botão, menu); pergunta "Trocar a cadeia" quando a faixa tem alterações ou está sem timbre, com "Salvar a atual antes"; menu "..." e menu da linha (Aplicar, Favoritar, Renomear F2, Apagar Del); renomear inline (Enter confirma, Esc cancela, nome repetido recusado); apagar pelo diálogo; "+ Salvar" abre o diálogo Salvar. Faixa do "Aplicar em" segue a faixa selecionada na timeline.
- Cenas novas no snapshot: `timbre-menu` (TimbreMenu) e `timbre-renomeia` (NavTbRenomeia). Conferidas a olho contra o PNG do mockup.
- Ordem da lista: por nome (▲), como o cabeçalho diz. O mockup lista na ordem de criação ("Violão de praia" antes de "Dedilhado seco"): diferença de propósito.
- "Violão de praia" marcada como favorito no seed, como no mockup.
- Menu: abre sobre a janela (passa por cima da timeline, como no mockup). Não fecha ao clicar fora (só no próximo clique no painel ou Esc).
- Menu: o item "Renomear" não aparece em destaque no hover (mockup mostra). Não ajustado.
- Avisos gravando / faixa MIDI / faixa vazia / igual: usam a mensagem do motor, não o texto do mockup (texto do mockup não foi copiado para o motor).
- Não verificado: teclado (setas, Enter, F2, Del) e duplo clique (snapshot não tem entrada); fluxo completo Salvar -> Aplicar no app rodando.

## T4 (linha do timbre no cabeçalho da faixa e menu "Timbre")

- Feito: linha com ícone, nome e asterisco (alterado) no rodapé do bloco de cor, com altura 88 px ou mais; botão pequeno com ícone e asterisco de 56 a 87 px; triângulo quando falta plugin; recolhida (menos de 56 px) não mostra. Clique na linha abre o menu "Timbre".
- Menu "Timbre" na faixa com timbre: Salvar alterações (só se alterado), Salvar como novo…, Voltar ao timbre salvo (só se alterado), Escolher outro no navegador, Tirar o timbre da faixa. Sem timbre: Salvar como timbre… (desabilitado sem plugins) e Escolher no navegador. Textos do Main.dc.html (`timbre:`).
- Item "Timbre" no menu da faixa, antes de Remover. Marcas dos timbres são lidas no refresh do MainView (não no desenho).
- Regra de altura em `ui/timeline/timbres/TrackTimbreLine.h` (sem JUCE), testada em `tests/timbre_line_test.cpp`. O desenho fica em `TimelineBody::paintTrackHeader`, não em TrackTimbreLine.cpp (decisão: menos arquivos).
- Cenas no snapshot: `timbre-faixa`, `timbre-faixa-alterada`, `timbre-faixa-ausente`, `timbre-faixa-menu`.

## Diferenças do design (T4)

- Menu não tem o título "Base de estrada, alterado" nem a nota "a cadeia fica como está" do item Tirar (MenuPanel não tem título nem nota).
- No design, "Timbre" no menu da faixa abre um submenu lateral; aqui abre o mesmo menu flutuante, na posição da faixa.
- Nome na linha é cortado na largura do bloco (110 px): "Base de estr…*".
- Dica da faixa recolhida (tooltip) não feita.
- TimbreAlturas e TimbreMinima (cenas de altura e de nav recolhido) não feitos nesta fatia.

## Não verificado (T4)

- Ações no app rodando: Salvar como novo, Voltar, Tirar, Escolher outro (só código e build; a cena mostra só o menu).
- Compacta (56 a 87 px) e clique real na linha: sem cena de snapshot, sem teste de interação.
- Menu fecha ao clicar fora: comportamento do overlay genérico da timeline, não conferido.

## Merge de origin/feat/telas-efeitos (para a T6)

- `git merge --no-ff origin/feat/telas-efeitos`. Conflitos resolvidos mantendo os dois lados em `core/Effect.h`,
  `core/ports/IEffects.h`, `ui/app/Snapshot.cpp`, `ui/fx/FxModel.h`, `ui/fx/FxView.{h,cpp}` e `ui/shell/MainView.h`.
  Removido o ramo antigo `bandClick` no clique do `FxView`, substituído pelo do equalizador da outra branch.
- `tests/chain_order_test.cpp` (veio do merge) só liga com `ui/chain/ChainOrder.cpp` na linha do g++. O laço
  genérico do contrato o marca como FALHOU; compilado com o .cpp, passa.

## Revisão de T3 e T4 (bugs corrigidos)

- O refresh de 10 Hz chamava `onTrack` para cada faixa, lendo arquivos. Agora as marcas e a lista só são relidas
  quando o projeto avisa mudança (`MainView` é `IChangeListener`).
- A lista e o "Em uso em" do navegador ficavam velhos depois de mudanças no projeto. Mesma correção.
- Aplicar bloqueado não aparecia: o botão fica apagado com o motivo.
- O menu "..." do navegador e o menu do timbre fecham ao clicar fora (substitui a observação da T3).

## T4 pendências

- Dica na faixa compacta ou recolhida (`trackTip`). Cenas `timbre-alturas` e `timbre-minima*` (1024x600).
- Faixa expandida: linha "Timbre" como mais um campo, abaixo de "Parâmetro".

## T5 arrastar

- Começa após 4 px, Esc cancela, fantasma com dica junto do mouse, contorno tracejado em quem recebe: timeline,
  mixer (painel e tela cheia) e Session. Soltar usa o mesmo caminho do "Aplicar" (com o aviso de troca).
- Cenas: `timbre-arrasta`, `-solta-mixer`, `-solta-cheio`, `-solta-session`, `-solta-nao`, `-mixer`, `-aplicado`.

## T6 aba de plugins

- Ícone (triângulo se falta plugin) com asterisco na tira da faixa, abre o menu do timbre. "Salvar como timbre"
  abaixo de "+ Adicionar efeito", escondido com cadeia vazia ou timbre igual ao salvo. Cena `timbre-tira-menu`.

## T7 temas

- Cenas `timbre-marinho`, `-realeza`, `-royal` e `-espaco`. Nenhum ajuste de cor foi necessário.

## Diferenças do design (T4 a T7)

- Nos mockups o fantasma de `TimbreArrasta` aparece sobre o painel de plugins; a cena o põe sobre a faixa alvo.
- Rótulo do canal no mixer: "Amp NAM" (design: "Amplificador").
- Cabeçalho expandido: o timbre é um campo com seta, não a linha do design `Faixas`.
- O navegador segue sem "Lugares" e com o rail de ícones já existente.
- Os mockups `TimbreAlturas` e `TimbreMinima` renderizam offline com cabeçalho mínimo (só número e ícone); as cenas
  usam o cabeçalho do app.

## Não verificado (T4 a T7)

- Arrasto, soltura e Esc com mouse de verdade; dica (tooltip); clique fora dos menus. Só build e cenas.
- App aberto com áudio, som de timbre aplicado, VST3 na cadeia.
