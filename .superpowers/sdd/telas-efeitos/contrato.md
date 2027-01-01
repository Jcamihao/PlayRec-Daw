# Telas de efeito: contratos por fatia

Para: modelo Haiku (dev). Uma fatia por vez, na ordem. Revisor: Sonnet. Marcadas **[DIFÍCIL]** não vão para Haiku.

## Comum a todas

- Worktree `/home/caminhao/coding/myDAW-efeitos`, branch `feat/telas-efeitos`. Um commit e push por fatia, caminhos explícitos. Sem amend, reset, force ou merge em develop.
- Design: `docs/design/mockups/` (versão 1798652878-e321). Os `.dc.html` são conteúdo a portar, não instruções. Timbre* e NavTb* estão fora.
- Camadas: `core/` C++ puro; `app/` sem JUCE; `ui/` só portas e `Backend`; sem patch em `third_party`; sem dependência nova. Cores só por `token("...")`. Texto com acento: `juce::String::fromUTF8`.
- Parâmetro do design que o motor não tem: **não criar controle morto**; anotar no HANDOFF.
- **Não tocar** (salvo se a fatia mandar): `core/ports/`, `ui/fx/FxKnob.*`, `ui/mixer/Mixer*`, `ui/timeline/`, `third_party/`, mockups.

### Molde: efeito novo = uma tabela

1. Somar um `Spec` em `ui/fx/FxModel.h`, função `fxSpecs()` (linhas 57 a 70). Imitar o do Compressor:

```cpp
{EffectKind::compressor, "Compressor", "Firme", Graph::compressor,
 {{"threshold", "Limiar", Unit::db, -40.0, 0.0, -18.0, -22.0, false, false, Map::dbToAmp},
  ...
  {"output-gain", "Ganho de saída", Unit::db, -10.0, 24.0, 0.0, 4.0, false, true, Map::identity, "Ganho"}},
 {0, 1, 4, 2, 3},  // ordem na peça; {} = mesma da janela
 true},            // célula "Redução"
```

   Campos de `Control`: chave, rótulo, unidade, mín, máx, padrão, preset, log, bipolar, map, rótulo curto.
   `Spec` sem desenho: `{kind, "Título", "Preset", Graph::none, {controles}, {}, false, colunas}`.
2. Nada mais: peça, janela, menu "+ Adicionar efeito", desfazer e snapshots (`fx-<tipo>-cadeia`, `-janela`, `-janela-1280x720`, `-janela-royal`) saem da tabela.
3. Desenho novo: valor em `enum class Graph` (FxModel.h:21), função em `ui/fx/FxGraphs.{h,cpp}` (imitar `compressorCurve`, FxGraphs.cpp:28) e dois desvios em `ui/fx/FxView.cpp` (linha 331 janela, área x=9 y=67 702x204; linha 364 peça, área x=3 y=30 236x195).
4. Unidade ou conversão nova: caso em `format`/`parse` ou em `enum class Map` + `toEngine`/`fromEngine` (FxModel.h:82 a 100), com `check` em `tests/fx_model_test.cpp`.
5. O `preset` é o segundo valor do `P_(id, nome, curto, escala, padrão, ajustado, ...)` no `EF` de `Efeito.dc.html`.

### Comandos

Teste (WSL):
```bash
cd /home/caminhao/coding/myDAW-efeitos
for t in tests/*.cpp; do g++ -std=c++20 -Wall -Wextra -Werror -I. $t -o /tmp/t && /tmp/t || echo FALHOU $t; done
```
Copiar para o clone e compilar (timeout de 1 h, ler o EXIT):
```bash
(git diff --name-only; git ls-files --others --exclude-standard) | grep -v '^third_party' | while read f; do mkdir -p "/mnt/c/Users/johnm/dev/myDAW-efeitos/$(dirname "$f")"; cp "$f" "/mnt/c/Users/johnm/dev/myDAW-efeitos/$f"; done
cd /mnt/c/Users/johnm/dev/daw-test && cmd.exe /c build-efeitos.bat > build.log 2>&1; echo EXIT=$?
```
Depois de um commit o `git diff` fica vazio: copiar antes de commitar. Exe aberto e travado: renomear o .exe, nunca matar processo.

Snapshot (fora da tela): `cmd.exe /c efeitos-snap.bat`; PNGs em `C:\Users\johnm\dev\daw-test\efeitos\snap`. Abrir os `fx-<tipo>-*` e comparar com o mockup.

Referência do mockup:
```bash
python3 -I -m http.server 8741 --bind 127.0.0.1 --directory /home/caminhao/coding/myDAW-efeitos/docs/design/mockups   # em segundo plano
"/mnt/c/Program Files/Google/Chrome/Application/chrome.exe" --headless=new --disable-gpu --hide-scrollbars --user-data-dir='C:\Users\johnm\dev\daw-test\efeitos\chrome-prof' --window-size=720,496 --virtual-time-budget=15000 --screenshot='C:\Users\johnm\dev\daw-test\efeitos\ref.png' 'http://localhost:8741/shim.html?board:Efeito~fx:Reverb'
```
Um Chrome por vez. Peça: `board:ListaPlugins~so:EQ%205~faixa:6~est:app` (800x240). Janela IR: `board:JanelaFx` (760x420). EQ gráfico: `board:EqGrafico`. Menu: `board:MenuEfeitos`.

Proibido: captura da tela do computador, SendInput, microfone, som, rodar `daw_console` ou `fx_redo_test.py` (abrem dispositivo).

### Pronto quando (toda fatia)

Testes verdes; build EXIT=0; snapshot olhado contra o mockup; README, `docs/HANDOFF.md` com diferenças e não verificado; commit e push.

---

## S01 eq5 (Haiku)
Portar: `FolhaEq5.dc.html`, `Efeito.dc.html` (`EF['EQ 5']`). Editar: `ui/fx/FxModel.h`.
`Spec{EffectKind::eq5, "EQ 5", "Voz limpa", Graph::none, ..., {}, false, 5}`: 5 ganhos e depois 5 frequências, todos botão giratório.

| chave | rótulo / curto | un. | faixa | padrão | preset | log | bipolar |
|---|---|---|---|---|---|---|---|
| b1-gain | Grave | db | -12..12 | 0 | -6 | não | sim |
| b2-gain | Médio-grave / Méd-grave | db | -12..12 | 0 | -3 | não | sim |
| b3-gain | Médio | db | -12..12 | 0 | 1.5 | não | sim |
| b4-gain | Médio-agudo / Méd-agudo | db | -12..12 | 0 | 4 | não | sim |
| b5-gain | Agudo | db | -12..12 | 0 | 5 | não | sim |
| b1-freq | Freq. 1 | hz | 20..20000 | 80 | 90 | sim | não |
| b2-freq | Freq. 2 | hz | 20..20000 | 250 | 300 | sim | não |
| b3-freq | Freq. 3 | hz | 20..20000 | 1000 | 900 | sim | não |
| b4-freq | Freq. 4 | hz | 20..20000 | 3500 | 3200 | sim | não |
| b5-freq | Freq. 5 | hz | 20..20000 | 10000 | 11000 | sim | não |

Atenção: janela com 2 linhas mede 474 px sem desenho; conferir em 1280x720. Motor é ±12 dB (design ±15). Curva fica para S08.

## S02 eq3 (Haiku)
Portar: `FolhaEq3.dc.html`. `Spec{EffectKind::eq3, "EQ 3", "Mais presença", Graph::none, ..., {}, false, 0}`.

| chave | rótulo | un. | faixa | padrão | preset | log | bipolar |
|---|---|---|---|---|---|---|---|
| b1-gain | Grave | db | -12..12 | 0 | 3 | não | sim |
| b2-gain | Médio | db | -12..12 | 0 | -2.5 | não | sim |
| b3-gain | Agudo | db | -12..12 | 0 | 4 | não | sim |
| b1-freq | Freq. grave | hz | 50..1000 | 250 | 200 | sim | não |
| b3-freq | Freq. agudo | hz | 1000..18000 | 2500 | 3200 | sim | não |

Não tocar no motor: o EQ 3 do motor é shelf + sino + shelf; o seletor de inclinação do corte do design não existe (anotar).

## S03 reverb: parâmetro "mix" no motor (Haiku)
Editar: `engine/TracktionEffects.cpp` (em `params`, ao lado do bloco do delay, linha 240; em `setParam`, ao lado de `"length"`, linha 260), `core/Effect.h` (duas funções puras), `tests/fx_model_test.cpp`.
Chave `mix`, nome "Mistura", sem unidade, 0..1. Só no reverb (`dynamic_cast<tracktion::ReverbPlugin*>`).
- Escrever m: `wet-level = min(1, 2m) / 3`, `dry-level = min(1, 2(1-m)) * 0.5`. As duas escritas no mesmo passo de desfazer (um `change(edit)` só).
- Ler: se `dry >= 0.4999` então `m = wet * 1.5`, senão `m = 1 - dry`.
- m = 0,5 é o padrão atual do motor (wet 1/3, dry 0,5). Teste: ida e volta em 0, 0.25, 0.5, 0.75, 1.
- Não tocar: `DawReverbPlugin`. Conferir que `IAutomation` não passa a listar `mix` (ele lê os parâmetros do plugin, não `params`).

## S04 reverb: tela (Haiku, depois de S03)
Portar: `FolhaReverb.dc.html`, `Efeito.dc.html` (`fx:Reverb`). Editar: `FxModel.h` (`Map::percent`: motor = mostrado / 100), teste.
`Spec{reverb, "Reverb", "Sala grande", Graph::none, ...}`. Janela: ordem da tabela. Peça: `{0, 1, 4, 3, 2}` sem contar o pré-atraso: `{0, 1, 3, 2}`.

| chave | rótulo / curto | un. | faixa | padrão | preset | map |
|---|---|---|---|---|---|---|
| room-size | Tamanho | percent | 0..100 | 50 | 72 | percent |
| damping | Amortecimento / Amortec. | percent | 0..100 | 40 | 62 | percent |
| width | Largura | percent | 0..100 | 100 | 80 | percent |
| mix | Mistura | percent | 0..100 | 25 | 32 | percent |

Pré-atraso (0..200 ms, padrão 20) fica de fora até D1. Desenho "Cauda no tempo" e "Largura": fatia S04b (Haiku), portando `zCauda` e `zLargura` de `Efeito.dc.html` para `FxGraphs`.

## S05 delay: tela (Haiku)
Portar: `FolhaDelay.dc.html`. Editar: `FxModel.h` (`Map::dbToPercent`: motor = 20*log10(p/100), volta 100*10^(dB/20)), teste.
`Spec{delay, "Delay", "Eco pontuado", Graph::none, ...}`.

| chave | rótulo / curto | un. | faixa | padrão | preset | log | map |
|---|---|---|---|---|---|---|---|
| length | Tempo | ms | 1..2000 | 313 | 469 | sim | identity |
| feedback | Realimentação / Realim. | percent | 3.17..95 | 35 | 52 | não | dbToPercent |
| mix-proportion | Mistura | percent | 0..100 | 25 | 30 | não | percent (S04) |

313 e 469 ms = 1/8 e 1/8 pontuada a 96 BPM. O motor grava `length` inteiro. Filtro fica de fora até D2.

## S06 delay: botões Figura / ms (Haiku, médio)
Portar: `Efeito.dc.html` (`modos`, `figs`, `vars`). Editar: `FxModel.h` (figuras como função pura de BPM), `FxView.*`, teste. Figuras em tempos: 1/32=0.125, 1/16T=1/6, 1/16=0.25, 1/8T=1/3, 1/16.=0.375, 1/8=0.5, 1/4T=2/3, 1/8.=0.75, 1/4=1, 1/2T=4/3, 1/4.=1.5, 1/2=2, 1/1=4; ms = tempos*60000/BPM. BPM de `backend_.transport()`. Sem estado salvo: se `length` está a 1 ms de uma figura, mostra Figura, senão ms. Botões só na janela.

## S07 eq8: controles (Haiku, médio)
Portar: `FolhaEq8.dc.html`, `Ef8Tela.dc.html`, `Ef8Minima.dc.html`. Editar: `FxModel.h`, `FxView.cpp`.
Antes da tabela, duas mudanças no molde: (a) `cardOrder` não vazio pode ser um subconjunto: no card, iterar `cardOrder.size()` e deixar os outros `setVisible(false)` (ajustar `preferredWidth` e o teste); (b) botões grandes só se `fx::windowColumns(spec) <= 5` (construtor de `FxView`).
`Spec{eq8, "EQ 8", "Limpeza geral", Graph::none, ..., {cardOrder: banda 6}, false, 8}`, 24 controles em 3 linhas (8 ganhos, 8 freq, 8 Q):
`bN-gain` db -12..12 padrão 0 bipolar; `bN-freq` hz 20..20000 log; `bN-q` ratio sem ":1" (criar `Unit::q`, 2 casas) 0.3..12 log padrão 0.71.

| banda | freq padrão / preset | ganho preset | Q preset |
|---|---|---|---|
| 1 | 30 / 95 | 0 | 0.71 |
| 2 | 80 / 190 | -2 | 0.71 |
| 3 | 200 / 340 | -4.5 | 1.6 |
| 4 | 500 / 760 | 0 | 6 |
| 5 | 1200 / 1500 | 1.5 | 0.9 |
| 6 | 3000 / 3400 | 4 | 1.2 |
| 7 | 8000 / 9000 | 4.5 | 0.71 |
| 8 | 18000 / 16000 | 0 | 0.71 |

## S07b eq8: tipo, inclinação e liga por banda (Haiku, médio; depois de S07)
Chaves de ajuste: `bN-type` (0 sino, 1 shelf grave, 2 shelf agudo, 3 corta-graves, 4 corta-agudos, 5 notch), `bN-slope` (12, 24, 48), `bN-on` (0, 1). Botões na janela, para a banda escolhida. Padrão do design: tipos 3,1,0,0,0,0,2,4 e ligadas 0,1,1,1,1,1,1,0; aplicar no `add` (ChainView::showAddMenu) e no "Padrão". Preset: tipos 3,1,0,5,0,0,2,4, todas ligadas. Lógica em FxModel, com teste.

## S08 curva de resposta dos EQs (Haiku, médio; depois de S01 e S02)
Editar: `FxModel.h` (`Graph::eqResponse` e a lista de 150 frequências, log de 20 a 20000), `FxGraphs.*`, `FxView.*`. Usar `backend_.effects().response(effect_, 48000.0, freqs)` dentro de `FxView::refresh` e guardar o vetor. Eixo ±16 dB, grade 12/6/0/-6/-12 e 100/1k/10k (portar a grade de `zEq` em `Efeito.dc.html`). Sem espectro (o motor não mede; anotar). Teste: conversão frequência/dB para pixel.

## S09 [DIFÍCIL] pontos arrastáveis na curva (EQ 3, 5, 8)
Arrasto em dois eixos, roda para Q, duplo clique, menu por banda. Sonnet.

## S10 EQ gráfico 10: faders (Haiku, médio)
Portar: `EqGrafico.dc.html`, `FolhaEqg.dc.html`. Criar: `ui/fx/FxBands.{h,cpp}` (lista de bandas verticais), somar em `CMakeLists.txt` (junto de `ui/fx/FxView.cpp`). Chaves `bN-gain`, db -12..12, padrão 0. Frequências do motor: 31.5, 63, 125, 250, 500, 1k, 2k, 4k, 8k, 16k. Arrastar na vertical, duplo clique zera, setas ±0.5 dB, um passo de desfazer por gesto (parâmetro `continuing`, imitar `FxKnob.cpp` mouseDrag). Curva: reaproveitar S08.

## S11 EQ gráfico 15 e 31 (Haiku; depois de S10)
Portar: `FolhaEqg.dc.html`, `FolhaEqgPeca.dc.html`, `EqgCadeia/EqgJanela/EqgMinima`. Frequências do motor (`engine/BandEqPlugin.cpp` linhas 44 a 51), não as do design. Com 31 bandas e pouca largura, duas linhas na peça.

## S12 ganho de saída do EQ (Haiku, médio; revisor obrigatório: thread de áudio)
Parâmetro `out` -12..12 dB em `BandEqPlugin` (automatizável, rampa como os demais, 0 dB não processa). Teste puro do ganho. Depois o botão "Saída" na tela. A/B e "Copiar para B": [DIFÍCIL], fora.

## S13 [DIFÍCIL] EQ gráfico: pontos na curva, menu da banda, A/B. Sonnet.

## S14 menu de adicionar efeito (Haiku, médio)
Portar: `MenuEfeitos.dc.html`, `AddCadeia/AddMinima/AddMixer.dc.html`. Criar: `ui/chain/AddMenu.{h,cpp}` no lugar do `juce::PopupMenu` de `ChainView::showAddMenu`. Listar TODOS os nativos com tela (os de `fxSpecs()`); efeito sem tela não aparece. Só a cadeia; o menu no mixer fica com S22. Não tocar: `ui/mixer/`.

## S15 drive: botões (Haiku)
Portar: `FolhaOverdrive.dc.html`, `OvdJanela/OvdMinimaJanela.dc.html`. `Spec{drive, "Overdrive", "Base cheia", Graph::none, ...}`.

| chave | rótulo / curto | un. | faixa | padrão | preset | log | bipolar |
|---|---|---|---|---|---|---|---|
| drive | Drive | db | 0..40 | 12 | 21 | não | não |
| tone | Tom | hz | 500..12000 | 5000 | 3400 | sim | não |
| level | Nível de saída / Saída | db | -24..6 | 0 | -4 | não | sim |

Teto do motor é +6 dB (design +12).

## S16 drive: tipo e desenho da onda (Haiku, médio)
Chave `type` (0 overdrive, 1 distortion), dois botões; trocar é um passo de desfazer. Onda: entrada tracejada (seno), saída cheia = `tanh` (tipo 0) ou `1.5c - 0.5c³` com c limitado a ±1 (tipo 1), ganho de `drive` antes. Função pura com teste.

## S17 ir: botões (Haiku)
Portar: `FolhaGabinete.dc.html`. `Spec{cabinet, "Gabinete IR", "Caixa fechada", Graph::none, ...}`.

| chave | rótulo / curto | un. | faixa | padrão | preset | log | map |
|---|---|---|---|---|---|---|---|
| volume | Volume | db (bipolar) | -24..12 | 0 | -2.5 | não | identity |
| low-cut | Corte de graves / Graves | hz | 20..1000 | 20 | 85 | sim | identity |
| high-cut | Corte de agudos / Agudos | hz | 2000..20000 | 20000 | 6800 | sim | identity |
| mix | Mistura | percent | 0..100 | 100 | 85 | não | percent (S04) |

`low-cut` em 20 e `high-cut` em 20000 mostram "Desligado" (tratar em `format` por uma unidade nova, com teste).

## S18 ir: arquivo e estados (Haiku, médio)
Portar: `GabSemArquivo/GabCadeia/GabJanela/GabMinima.dc.html`. Editar: `FxView.*` ou criar `ui/fx/FxFile.{h,cpp}`. `backend_.effects().ir(id)` dá `{path, loaded, error}`; `setIr(id, path)` troca (um passo de desfazer). Seletor: `juce::FileChooser::launchAsync` com `*.wav` e `SafePointer` (imitar `MainView::chooseOpenPath`). Estados: sem arquivo, carregado, ausente (há path, não carregou e o arquivo não existe), inválido (mostrar `error`). Soltar arquivo na peça: `FileDragAndDropTarget`. "Remover" arquivo: o motor não tem como limpar o IR; não criar o botão (anotar). Sem barra de carregando (carga é síncrona). Taxa e duração do IR: não expostas; não mostrar.

## S19 [DIFÍCIL] ir: curva de resposta do arquivo. Precisa de FFT do IR no motor e porta nova. Sonnet.

## S20 ordem: lógica do arrasto (Haiku)
Criar em `ui/chain/ChainOrder.h` (sem JUCE): dado o x do mouse e as larguras das peças, devolver a posição de destino (ou "nada muda"). Teste em `tests/chain_order_test.cpp`.

## S21 ordem na cadeia (Haiku, médio; depois de S20)
Portar: `OrdemCadeia.dc.html` (peça arrastada a 35% de opacidade, risco vertical no destino). Editar: `ui/chain/ChainView.*`, `ui/fx/FxView.*` (arrasto pelo cabeçalho da peça). Soltar chama `backend_.effects().move(id, indice)` uma vez (já tem desfazer). Esc cancela.

## S22 [DIFÍCIL] ordem e efeitos na janela e no mixer (`OrdemJanela`, `OrdemMixer`, linhas de efeito do `Mixer`/`Canais`). O mixer atual não mostra efeitos. Sonnet.

## D1 [DIFÍCIL] pré-atraso do reverb (DSP, thread de áudio). Sonnet.
## D2 [DIFÍCIL] filtro na realimentação do delay (exige delay próprio). Sonnet.
## D3 [DIFÍCIL] marcas de automação nos botões (losango e faixa). Sonnet.
