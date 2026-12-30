# Amp NAM (bloco do prompt 5): notas

Branch `feat/amp-nam`. Feito: o motor do amp e a peça básica na cadeia (a janela usa o molde genérico).
O que falta está fatiado em `.superpowers/sdd/amp-nam/contrato.md`.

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
- O modelo é carregado e aquecido na thread de mensagens; a de áudio só tenta o lock.

## Testes

- `tests/amp_core_test.cpp` (reamostragem, gate, tom), junto dos demais.
- Alvo `daw_amp_test <pasta example_models>` (`tests/nam/`): carrega WaveNet, LSTM e A2 em 44,1, 48 e 96 kHz,
  arquivo ausente e inválido, e conta alocações por `operator new` no processamento. Alocação feita pelo Eigen
  com `malloc` não é contada.
- Build no Windows: `C:\Users\johnm\dev\daw-test\build-amp.bat` (compila e roda o `daw_amp_test`).
- Snapshot com modelo: `amp-snap-nam.bat` (variável `DAW_SNAPSHOT_NAM`); sem modelo: `amp-snap.bat`.

## Diferenças do design

- Janela: é a genérica (720 px), sem a lista lateral de modelos, o desenho de entrada no tempo, "Voltar ao
  padrão", "Remover" e o botão do gate.
- "Resposta" mostra só a curva do grave, médio e agudo; o motor não mede a resposta do modelo.
- A linha de informação diz "Só o amp, 48 kHz"; o design diz "Só o amp, Standard" (tamanho da rede não é lido).
- A lista (seta ao lado do nome) e as setas andam pelos `.nam` da mesma pasta, sem grupos por subpasta.
- Sem modelo não há o botão "Lista" (a pasta de modelos ainda não existe) e o texto foi ajustado.
- Sem estado "carregando" (a carga é síncrona) e sem marcas de automação.
- Gate do amp com ataque, segura e soltura fixos (1, 50 e 150 ms). O efeito Gate separado não foi feito.

## Não verificado

- Som de verdade, uso de CPU e latência: nada foi tocado.
- Console do efeito, salvar/abrir projeto, desfazer/refazer e exportação com o amp: não executados.
- Cliques, soltar arquivo, lista, setas e seletor de arquivo na tela: não exercitados.
- Estados "modelo não encontrado" e "inválido" na tela: sem snapshot.
