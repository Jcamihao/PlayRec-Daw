# Amp NAM (bloco do prompt 5): notas

Branch `feat/amp-nam`. Feito: motor, peça, janela do amp e efeito Gate (fatias A1 a A9 de `.superpowers/sdd/amp-nam/contrato.md`).

## Dependência

- `third_party/NeuralAmpModelerCore` (submódulo, commit 98e6836, versão 0.7.0, MIT). O Eigen (MPL2, compilado
  com `EIGEN_MPL2_ONLY`) é submódulo dele. Em clone novo:
  `git submodule update --init third_party/NeuralAmpModelerCore && git -C third_party/NeuralAmpModelerCore submodule update --init Dependencies/eigen`.
  O `AudioDSPTools` não é usado.
- Antes de distribuir o app, incluir os textos das licenças MIT (NAM, nlohmann/json) e MPL2 (Eigen).

## Como funciona

- `fx add <faixa> amp`, `fx ir <id> modelo.nam`, `fx set <id> input|bass|mid|treble|gate|output <valor>`.
- Ordem do sinal: entrada, gate, modelo, grave/médio/agudo, saída. Mono: os dois canais são somados.
- Sem modelo (nenhum, ausente ou inválido) o som passa limpo.
- Taxa diferente da do modelo: reamostragem cúbica, sem filtro anti-aliasing (`core/RateBridge.h`).
- O modelo é carregado em outra thread quando escolhido na tela (A9) e na de mensagens no console e ao abrir o
  projeto; a de áudio só tenta o lock.

## Testes

- `tests/amp_core_test.cpp` (reamostragem, gate, tom), junto dos demais.
- Alvo `daw_amp_test <pasta example_models>` (`tests/nam/`): carrega WaveNet, LSTM e A2 em 44,1, 48 e 96 kHz,
  arquivo ausente e inválido, e conta alocações por `operator new` no processamento. Alocação feita pelo Eigen
  com `malloc` não é contada.
- Build no Windows: `C:\Users\johnm\dev\daw-test\build-amp.bat` (compila e roda o `daw_amp_test`).
- Snapshot com modelo: `amp-snap-nam.bat` (variável `DAW_SNAPSHOT_NAM`); sem modelo: `amp-snap.bat`.

## Diferenças do design

- Ordem dos grupos da lista é alfabética; o desenho usa outra nos dados de exemplo.
- A peça do Gate não tem o botão de recolher "<".
- O Gate abre janela pela linha do mixer (genérica); no desenho ele vive só na aba.
- O texto de rodapé sobre automação na janela do amp é meu, não do desenho.
- No snapshot todas as linhas mostram "Só amp" porque são cópias do mesmo modelo.
- Na peça a entrada segue como barra; o desenho no tempo fica só na janela (como no desenho).

## Não verificado

- Som de verdade, CPU, latência e estalos: nada foi tocado. Os desenhos com sinal e o "carregando" dos snapshots são fingidos.
- Console, salvar/abrir projeto, desfazer/refazer e exportação com amp ou gate: não executados.
- Cliques, arrastar arquivo, menus, seletor de arquivo, busca digitada e a carga em segundo plano rodando na tela: não exercitados.
- A carga em segundo plano dentro do app (plugin com o laço de mensagens) não foi executada; só o `core/LatestJob.h` tem teste, com ThreadSanitizer.

## Revisão de A3, A6 e A9

Corrigido:
- Cancelar (ou escolher outro modelo) esperava a thread na de mensagens: a tela travava durante a leitura. Agora `core/LatestJob.h` descarta o pedido sem esperar; só o destrutor do efeito espera.
- Desfazer durante a carga era sobrescrito quando a carga terminava. Agora o resultado é descartado se o `nam_path` mudou.
- `fx ir <id> ""` durante a primeira carga não a cancelava, e o modelo voltava.
- Escolher o modelo que já está carregado marcava o projeto como alterado.
- Gate: uma amostra infinita o deixava aberto até o reset.

Limites que ficaram:
- Fechar o app ou o projeto durante a leitura espera a etapa terminar.
- Salvar durante a carga grava o modelo anterior.
- Abrir projeto, desfazer/refazer e o console carregam na thread de mensagens; o console lê o arquivo duas vezes (valida e carrega), agora com a varredura nas duas.

## A1: pasta de modelos e lista com grupos

- Biblioteca: `Documentos/PlayRec DAW/Modelos` (`nam::kLibraryFolder`). Subpasta vira grupo (aninhada: "A/B"); raiz primeiro; ordem sem diferença de maiúscula.
- Lógica pura em `ui/fx/AmpModels.h` (sem JUCE), teste em `tests/amp_models_test.cpp`.
- `FxView::siblingModels`: sem modelo ou modelo dentro da biblioteca, lista a biblioteca inteira; fora dela, os .nam da pasta do modelo (como antes).
- Menu do nome (`FxView::showModelMenu`): título por grupo quando há subpasta.
- Sem modelo: botão "Lista" no lugar de "Carregar" (abre o menu da biblioteca; sem arquivos, cai em "Carregar .nam").

### Verificado

- Testes C++ em `tests/*.cpp` verdes (g++ -std=c++20 -Wall -Wextra -Werror).
- Build Windows `build-amp.bat`: EXIT=0.
- Snapshot `fx-amp-cadeia.png` (sem modelo): "Lista" aparece, sem sobreposição com "Carregar .nam".

### Não verificado

- Menu com grupos e setas com biblioteca cheia: não exercitados na tela.
- Ordem de grupos e busca com acento: ASCII apenas (sem ICU).

## A2: janela do amp (feita depois da extração da cola)

- `ui/fx/FxGlue.{h,cpp}`: cola tela e Backend, base de `FxView` e de `AmpWindow`. Extração sem mudança de comportamento: os 448 PNGs de snapshot saíram iguais byte a byte.
- `ui/fx/amp/AmpWindow.{h,cpp}` (900x480). A coluna "Só amp"/"Amp e gab." sai de `metadata.gear_type` do arquivo.
- Ordem dos grupos: alfabética (regra da A1); o desenho usa outra ordem nos dados de exemplo.
- O snapshot usa uma pasta de modelos própria (`midia/Modelos`), nunca a do usuário.

## A3: remover o modelo

- `setIr(id, "")` no amp limpa o modelo num passo de desfazer (console: `fx ir <id> ""`). Botão "Remover" na janela. Desfazer e console não executados (exigem o app com áudio).

## A4: tamanho da rede

- O `.nam` não traz o nome do tamanho. "Standard" (canais 16 e 8) e "Lite" (12 e 6) saem da forma da WaveNet, pelos tamanhos fixos do treinador oficial (conhecimento sobre o treinador, não conferido no código dele). Qualquer outra forma não mostra nada.
- Janela: "Só o amp. Rede Standard, 48 kHz."; peça: "Só o amp, Standard".

## A5: estados ausente e inválido no snapshot

- Cenas `fx-amp-ausente-{cadeia,janela}` e `fx-amp-invalido-{cadeia,janela}` (só com `DAW_SNAPSHOT_NAM`), comparadas com o mockup; ícone, borda, botões e textos ajustados.

## A6: efeito Gate

- `fx add <faixa> gate`; controles `threshold` (-80 a 0 dB, -50), `attack` (0,1 a 50 ms, 1), `hold` (0 a 500 ms, 50), `release` (10 a 1000 ms, 150). Canais ligados (o mais alto abre os dois).
- Motor em `engine/GatePlugin.h`; `core/NoiseGate.h` recebe os tempos (testado em `tests/amp_core_test.cpp`). O gate do amp segue com os tempos fixos.
- Na aba, sem botão de abrir janela (como no desenho). Pela linha do mixer a janela genérica ainda abre, com o mesmo desenho.
- Desenho com sinal (entrada e saída no tempo) não foi visto: o snapshot não toca áudio.

## A7: entrada no tempo com o gate

- O medidor do amp passou a dar também o nível depois do gate e o ganho do gate. Desenho e botão "Gate ligado/desligado" na janela (a peça segue com a barra, como no desenho).
- O botão desliga o gate no mínimo e religa no limiar de antes (ou -50 dB).
- Cenas `fx-{amp,gate}-sinal-{cadeia,janela}` usam um sinal de exemplo (`FxGlue::demoSignal`): o snapshot não toca áudio.

## A8: curva do próprio modelo

- Na carga do modelo (nunca na thread de áudio), uma varredura logarítmica de 32768 amostras a -18 dB passa pela rede (`core/SweepResponse.h`); a curva sai por `IEffects::response`, sem porta nova.
- Média de 100 Hz a 5 kHz em 0 dB: mostra o formato, não o ganho do modelo.
- Limite: o amp não é linear, então a curva vale para esse nível de teste; harmônicos entram um pouco na conta.

## A9: carga em segundo plano

- Portas novas em `IEffects`: `loadModel`, `modelLoad`, `cancelModelLoad`. A tela usa essas; o console segue com `setIr`, que espera a carga.
- O caminho só é gravado (um passo de desfazer) quando a carga termina. Cancelar mantém o modelo e o caminho de antes. Erro vai para a barra de status.
- Como no desenho, o som passa limpo enquanto carrega; render e exportação seguem com o modelo atual.
- A porcentagem anda por etapas (leitura 40, preparo 60, varredura até 99): o NAM não informa o andamento da leitura. Cancelar durante a leitura espera a etapa acabar.
- Abrir projeto continua carregando de forma síncrona.
- Cena `fx-amp-carregando-{cadeia,janela}` é fingida (`FxGlue::demoLoading`, 40%).

## A2: tentativa anterior bloqueada (histórico)

- Motivo: `AmpWindow` reaproveitando knobs precisa da cola de `FxView` (`set`, `refresh`, `changed`, `valueOf`, mapeamento de valor). Tudo privado em `FxView`.
- Sem extrair essa cola, a alternativa é duplicar ~200 linhas de backend na janela nova, ou criar um `FxView` dentro da janela (conflito de layout: 720 px fixos e cabeçalho próprio).
- Recomendação: extrair a cola para um helper compartilhado (`ui/fx/FxGlue.{h,cpp}`), sem mudar comportamento, e só então criar `ui/fx/amp/AmpWindow`. Precisa de decisão do dono sobre mexer em `FxView` além do mínimo do contrato.
