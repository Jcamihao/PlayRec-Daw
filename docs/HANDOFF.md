# Handoff

Última atualização: 2026-12-30 (branch `feat/efeitos`, fase 3 do roadmap)

## Ponto de retomada: efeitos (branch `feat/efeitos`)

**Branch de trabalho**: `feat/efeitos`, tipo feat, criada de `2c846c0` (base `develop`). Enviada ao remoto, NÃO mergeada em `develop`.

**Revisão concluída em 2026-12-30** (compilada com `build-fx.bat` e testada no Windows):
- Redo perdido: a causa era o `fx add` não gravar os padrões no estado. O undo de um ajuste apagava a propriedade, o refresh do parâmetro a recriava dentro do histórico e o redo sumia. O `fx add` agora grava os padrões sem undo. `tests/fx_redo_test.py`: 420 ciclos ok, 0 falhas; sem a correção, 218 falhas.
- Cauda do reverb: o `ReverbPlugin` do motor parava de processar quando um bloco saía quieto. Agora há `engine/DawReverbPlugin.h` (sem alterar third_party). Clique de 5 ms: pico 0,159 entre 0,05 e 0,5 s depois, 0,0055 até 1 s; antes, sem cauda. Bypass exato.
- EQ de bandas: crossfade de 10 ms ao trocar tipo, inclinação ou ligada; suavização em passos de 32 amostras; recuperação de NaN (também no reverb). Automação de -12 dB em banda (eq3 e geq31): maior passo entre amostras igual ao do seno puro.
- Para testar sem abrir dispositivo real: patch temporário só no clone Windows, em `DawEngineBehaviour` (`addSystemAudioIODeviceTypes` devolvendo `false`), removido e recompilado depois.

**Feito e verificado no Windows** (clone `C:\Users\johnm\dev\myDAW-fx`, build `build-fx.bat`, testes em `C:\Users\johnm\dev\daw-test\fx`):
- Efeitos internos do Tracktion: `eq` (4 bandas), `comp`, `reverb`, `delay`. Cadeia antes do fader; bypass (`fx off`) confere exato contra o original (diff 0).
- EQs de bandas próprios: `eq3`, `eq5`, `geq10`, `geq15`, `geq31`. Por amostra: sino +12 dB no centro, Q 8 contra Q 0,5 (1 oitava fora: ~0 dB contra +7,4 dB), corta-graves 24 dB (-3,01 dB no corte, -24,1 dB a uma oitava), corta-agudos 48 dB (-3,01 dB no corte, -53 dB a uma oitava acima), notch Q 4 (-82 dB no centro), shelves (+3 dB no corner de 100 Hz, -3 dB no de 8 kHz), geq31 +12 dB em 1 kHz.
- Automação de parâmetro de efeito (delay feedback): o export muda como esperado (energia tardia sobe).
- Compressor: threshold 0,1 reduz o pico (0,354 para 0,233); threshold 0,9 não mexe.
- Reverb com rajada de 0,2 s: cauda de 1,2 a 3,5 s; bypass sem cauda (medido antes da troca para `DawReverbPlugin`).
- Delay: eco em 1,3 s e repetição em 1,6 s com metade da amplitude.
- Ordem (`fx mv`), `fx rm` com undo, `fx on/off` com undo, validação de valor e de posição.
- Salvar e reabrir: ajustes persistem (verificado com feedback do delay e ganho de banda).
- Core: `tests/eq_design_test.cpp` passa (0 falhas), com valores analíticos.

**Limites e decisões**:
1. Não verificado: reprodução em tempo real (só export), ouvido do dono, grupo com efeito, faixa mono, outras taxas de amostragem no export, clique no `fx on|off` (bypass do motor, sem rampa), curva de `fx resp` contra o áudio além de pontos isolados.
2. Tipo, inclinação e ligada são lidos pela thread de áudio direto do `CachedValue` (sem atômico, como os plugins do próprio Tracktion). Na prática inofensivo, mas é uma corrida de dados formal.
3. Master sem efeitos.
4. Cortes de 24 e 48 dB usam Butterworth; o Q só vale no corte de 12 dB (decisão minha, ver README).
5. geq15: escolha minha (um de cada dois terços ISO de 31,5 Hz a 20 kHz). Confirmar com o dono.

**Comandos**: ver README, seção "Efeitos". `fx resp <id> <taxa> <hz...>` mostra a curva.

**Dívida de teste**: os testes de áudio usaram arquivos em `daw-test\fx` (geradores `gera-fx.py`, `gera-seg.py`, `gera-burst.py`; analisadores `analisa-fx.py`, `fx-seg.py`). Não estão no repositório.

---

## Ponto de retomada imediato

Monitor de entrada por faixa (branch `feat/monitor`, base `feat/telas-session` + `feat/automacao` mergeada com `--no-ff`). Estado: core (`MonitorMode`, `ITracks::setMonitor`, `track monitor`, campo `dawMonitor`) e gate puro (`core/MonitorGate.h`, teste em `tests/monitor_gate_test.cpp`, passa com g++ no WSL). SEM áudio.

BLOQUEIO do áudio por faixa (verificado nos headers, sem alterar third_party):
- A entrada ao vivo vira um nó fixo montado em `EditNodeBuilder::createLiveInputsNode` e somada ao clipe DENTRO do nó da faixa.
- O modo de monitor é do dispositivo (`InputDevice::setMonitorMode`), não da faixa. Duas faixas na mesma entrada não podem ter modos diferentes.
- `isLivePlayEnabled` só é consultado ao montar o grafo ("static node-type in the graph", `InputDevice.cpp`). Gate por clipe em tempo real pede reconstruir o grafo a cada borda de clipe, ou mudar third_party.
- Decisão pendente do dono: (a) aceitar patch controlado em third_party (recomendado: menor risco); (b) reconstruir grafo nas bordas (glitch, custo alto); (c) auto só pelo estado armado (muda a regra dele). Não escolher sozinho.
- Ao mesclar `feat/automacao`, `engine/RecordingInputs.cpp` ainda desliga o monitor do dispositivo a cada `connectArmedInputs`; isso não muda com o gate pronto.

Verificado nesta sessão:
- Merge `feat/automacao` em `feat/monitor` (--no-ff, sem conflito).
- Gate: `tests/monitor_gate_test.cpp` (g++ -std=c++20 -Wall -Wextra -Werror) passa: off/auto/on, sobre clipe, fora, bordas, parado e loop.
- Build Windows: fontes do merge copiados para `C:\Users\johnm\dev\myDAW-session` (md5 conferido arquivo a arquivo) e `build-session.bat` terminou com exit 0; `daw_console.exe` e `PlayRecDAW.exe` regerados.
- Export: o nó de entrada ao vivo só é montado fora de render (`EditNodeBuilder.cpp`: `if (! params.forRendering)`). Isso é leitura do código, não teste.

NÃO verificado: ouvido do dono; monitor real com entrada e saída (não ligado de propósito, risco de microfonia); buffer sintético pelo nó (o nó não existe).

**Branch `feat/automacao` (2026-12-30), SEM merge.** Feito: porta `IAutomation` (core), adaptador `TracktionAutomation` (engine, curvas do Tracktion) e comandos `auto ls|sel|pts|add|mv|rm` (console, README). Verificado no Windows (clone `myDAW-session`, build `build-session` verde) com áudio gerado em `daw-test\auto`: export com rampa de volume 1.0 -> 0.0 confere por amostra (RMS por meio segundo), ponto extra muda o trecho, undo volta à rampa, remover todos os pontos volta ao fader (0.2503 RMS, 0 dB), salvar e reabrir mantém os pontos. Não feito: UI da linha de automação na timeline (seletor no cabeçalho, pontos, indicador), fader e pan seguindo a automação na tela, `--snapshot` com as cenas Auto*. Limites: parâmetro de plugin ao apagar a última curva fica no último valor (não há fader guardado); o Tracktion grava o valor automatizado no fader enquanto a curva toca (por isso o valor do fader é guardado na faixa, `dawAutoBase*`); reprodução normal (não só export) não foi conferida por áudio.

**Revisão de automação e monitor (2026-12-30, em `feat/monitor`).** Corrigidos: os pontos não acompanhavam a mudança de BPM (o Tracktion guarda segundos; agora `remapOnTempoChange`); desfazer até a curva sumir deixava o fader no último valor automatizado; undo/redo com um único ponto movia o ponto e perdia o refazer; ajuste de fader/pan feito com a curva ativa era descartado ao apagar o último ponto; export logo após mudar o BPM podia usar a curva antiga (correção preventiva); console e README chamavam tempos de "compasso". Verificado por export com áudio gerado em `daw-test\auto\rev`: volume, pan e um parâmetro do Surge XT Effects, com undo/redo, BPM, salvar e reabrir. Não verificado: reprodução em tempo real, grupo, e o estado de um plugin salvo depois de a curva tocar (pode guardar o valor automatizado em vez do ajuste anterior).

**Branch `feat/layout` (2026-12-30), SEM merge, aguarda o dono.** Commits: mixer de largura fixa (`3afe268`), navegador redimensionável 240 a 460 (`2160caa`), cabeçalho da timeline 310 a 480 (`140a6a8`), correção do navegador em 240 px (`10fa85e`) e cenas de snapshot (`a30d6af`). Tela cheia do mixer: canais de 120 px, até 560 px do topo; painel inferior: altura original de 278 px; canal e master com 140 px de largura fixos (slot de plugin, pan, M S R, pico, nível, fader com escala sem sobreposição e visor). Tela cheia: canais e master de 120 px fixos, até 560 px do topo, rolagem horizontal. Session: colunas de 140 px fixas. Clipes de áudio com a duração da cena (o nome do WAV de silêncio agora inclui os segundos). Verificado por snapshot (`snap-layout`) em 1, 7 e 20 faixas, 1024x600 a 3840x2160. Não verificado: nome longo com reticências no mixer; arrasto real da borda (sem clique por coordenada, proibido); preferências gravadas ao soltar a borda (código, não rodado).

Fases 1 e 2 das telas (casca e timeline) e a entrada por faixa com nível/pico estão na `develop`. A fase 4 (session) está na `feat/telas-session`, enviada ao remoto, SEM merge. Executável: `C:\Users\johnm\dev\myDAW\build\PlayRecDAW_artefacts\Release\PlayRecDAW.exe`. Compilar com `C:\Users\johnm\build-feat.bat` (um app aberto trava o link).

A fase 3 das telas (mixer) está na branch `feat/telas-mixer`, revisada e enviada ao remoto, ainda SEM merge: falta o dono conferir e aprovar (seção 9). O executável certo é o `PlayRecDAW.exe`; o `PlayRec DAW.exe` na mesma pasta é um artefato antigo.

## Requisitos do dono para as telas (2026-12-29)

- Telas idênticas ao design (`docs/design/mockups/`).
- Nome PlayRec DAW; ícone do `FolhaLogo` no tema padrão `espaco`; título em Archivo.
- Navegador aberto por padrão, Ctrl+B recolhe; responsivo em qualquer resolução; abre com projeto vazio.
- Ctrl+T faixa de áudio, Ctrl+Shift+T faixa MIDI.
- Cabeçalho de faixa: entrada, mudo, solo, armar, volume, pan, alvo de automação (linha só com alvo selecionado).
- Todo medidor: dB do fader, nível e pico retido (clique zera).
- Animações no navegador e nas faixas.
- Automação, medidores e animações ainda não estão no design: não inventar.

## 1. Projeto

DAW pessoal (nome provisório "daw"), para uso próprio, sem pagar Ableton. A fase 1 é o backend completo, operado por console. As telas vêm depois, na linha visual do Ableton e do OpenDaw. O objetivo final inclui um gerador de faixas estilo Suno.

## 2. Repositório

Código local em `/home/caminhao/coding/myDAW` (WSL) e `C:\Users\johnm\dev\myDAW` (build no Windows). Remoto privado `origin` = `git@github.com:Jcamihao/myDAW.git` (criado pelo dono em 2026-12-29). Branches: `master`, `develop` e a de trabalho.

### Branch de trabalho

- Branch atual: `feat/monitor` (tipo feat, base `develop`). Contém `feat/telas-session` e `feat/automacao` (merge --no-ff). Enviada ao remoto (origin/feat/monitor) nesta sessão, SEM merge em develop.
- `feat/telas-timeline` foi mergeada na `develop` em 2026-12-29 (6c18be3) e apagada.

## 3. Stack

C++20, CMake 3.22 ou superior, Tracktion Engine v3.2.0, JUCE no commit 19edd538429c93d277bf95b55aaa7e3eb545f951, SoundTouch, MSVC (Visual Studio 2022), Windows com WASAPI. Dependências como submódulos Git em `third_party/`.

Camadas: `core/` (tipos e portas, C++ puro) ← `engine/` (Tracktion) ← `app/` (console e composição). O `Edit` do Tracktion é a única fonte da verdade.

## 4. Como rodar

No Windows:

```bat
git submodule update --init
cmake -B build
cmake --build build --config Release
```

Depois rodar `daw_console`. Os comandos estão no `README.md` (`help` lista no console).

### Armadilhas de ambiente

- Não usar `--recursive` nos submódulos: o JUCE dentro do Tracktion usa SSH e não é necessário.
- Os submódulos foram adicionados com `--depth 1`.
- A máquina WSL é fraca e não tem CMake. Lá só se confere com `g++ -fsyntax-only`, um processo por vez, com `nice -n 19 ionice -c3 taskset -c 0,1`:
  `g++ -std=c++20 -fsyntax-only -I. -Ithird_party/tracktion_engine/modules -Ithird_party/JUCE/modules -DJUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1 -DJUCE_WEB_BROWSER=0 -DJUCE_USE_CURL=0 -DJUCE_PLUGINHOST_VST3=1 -DTRACKTION_ENABLE_TIMESTRETCH_SOUNDTOUCH=1 <arquivo.cpp>`
- Placa do dono: Behringer UMC2. Monitorar pelo botão Direct Monitor da própria placa (não há monitoração por software).

### Roteiro de conferência no Windows ("Pronto quando" do design)

Trocar `<id>`, `<clipe>` e `<plugin>` pelos valores que o console mostrar.

1. Compilar sem erro (os três comandos acima).
2. Dispositivos: `devices`, `out <nome>`, `in <nome>` (UMC2), `midiin <nome>`.
3. Projeto: `new "C:\musica teste\não.tracktionedit"` (caminho com espaço e acento).
4. Gravar áudio: `track add audio voz`, `track arm <id> on`, `rec`, `stop`, `clip ls`, `seek 0`, `play`. Conferir o som e o arquivo gravado na pasta do projeto.
5. MIDI em VST3: `track add midi synth`, `plugin scan`, `plugin load <id> <plugin>`, `plugin show <plugin id>`, `clip midi <id> 0 4`, `note add <clipe> 60 0 1`, `play`. Repetir com `track arm <id> on` e o teclado ao vivo.
6. Mixer: `gain`, `pan`, `mute`, `solo`, `master`, ouvindo cada um.
7. Session view: `scene count 2`, `slot midi <id> 0 4`, `slot import <faixa de áudio> 0 <arquivo>`, `launch scene 0`, `quantize beat`, `launch clip`, `stop track <id>`, `stop all`, `stop`.
8. Desfazer e refazer: `undo` e `redo` depois de criar faixa, nota e clipe de slot.
9. Persistência: `save`, `close`, `open <arquivo>`, conferir `track ls`, `clip ls`, `plugin ls <id>` e o som.
10. Exportar: `stop`, `export "C:\musica teste\saída.wav"`. Ouvir o WAV (timeline, VST3, mixer e master; sem slots). Repetir o mesmo comando deve dar erro. Depois do export, `play` deve continuar soando.
11. Erros: comando sem projeto, `rec` sem faixa armada, id inexistente. Nenhum pode derrubar o programa.

## 5. Planos

- Design: `docs/superpowers/specs/2026-12-28-daw-base-design.md`
- Plano do backend (8 tarefas): `docs/superpowers/plans/2026-12-28-daw-backend.md`

- Decisão do dono (2026-12-29): o app terá troca de tema, com vários temas. As telas nascem com todas as cores vindas de tokens nomeados por função, sem cor fixa no código.

- Decisão do dono (2026-12-29): a lista lateral de faixas permite agrupar, desagrupar e recolher/expandir grupos. Feito no backend com `FolderTrack`. Isso revoga "sem grupos" no mixer.

- Pedido do dono (2026-12-29): takes e comping. Na `develop` desde 2026-12-29: takes próprios no estado da faixa (sem `CompManager`), comandos `take ls|use|rename|rm`, detalhes no README ("Takes e comp"). Revisado em 2026-12-29 (loop, parada fora do `stop`, mudança de tempo, grupos, duas faixas armadas, export conferido por amostra, takes MIDI injetados no XML). Falta: gravação MIDI real e desconexão de dispositivo durante a gravação (não testadas; ao desconectar, o motor pode descartar o que está sendo gravado).
- Pedido do dono (2026-12-29): o usuário escolhe a cor de cada faixa e de cada clipe gravado; a cor aparece na timeline, Session view, mixer e lista lateral. Falta no backend.

- Pedido do dono (2026-12-29): painel navegador na lateral para escolher plugins VST3, samples e afins, com busca, filtros e favoritos. O backend só tem `plugin scan`/`load` e importação de áudio.

- Pedido do dono (2026-12-29): barra superior nos moldes da do Ableton. Proposta, a confirmar com o dono: incluir tap tempo, fórmula de compasso, seguir o cursor, teclado do computador como MIDI, taxa de amostragem e CPU; deixar de fora Link, groove, escala, automação, punch, capture e mapeamento de teclas/MIDI.

- Ordem do backend: `docs/superpowers/plans/2026-12-29-backend-roadmap.md` (fonte única, aprovado incluir em 2026-12-29).

- Cores de faixa/clipe e grupos (submix, um nível) estão na `develop` desde 2026-12-29: comandos `group` e `color` no README. Não verificado: audição real, gravação MIDI, janela de plugin em grupo.

## 6. Onde parou

### Telas, fase 4: session (branch `feat/telas-session`, 2026-12-30)

Código em `ui/session/` (`SessionModel`: leitura do backend; `SessionGrid`: grade de slots, cenas, faixas e canais; `SessionView`: barra superior, rolagem e estado vazio). Integração em `ui/shell/CentralView` e `MainView`. Leituras novas no port `ISession` (cenas, quantização, lançamentos, faixas na session), implementadas em `engine/TracktionSession`. A timeline deixou de mostrar clipes de slot. Plano: `docs/superpowers/plans/2026-12-30-telas-session.md`.

Revisão da fase 4 (2026-12-30). Corrigido:

- Menus do slot ("Novo clipe MIDI", "Cor", "Apagar clipe") não respondiam ao clique: o fundo do cartão engolia o clique antes dos botões.
- Textos com acento quebrados, abas e botão do painel acesos na Session, barras de rolagem sem tema (e a horizontal sobrando).
- Estado do canal ("Session, cena N", "Timeline", "Timeline muda") e o aviso na barra, que o backend já permitia.
- Projeto novo não tem cenas: a tela mostra no mínimo 8 linhas e cria a cena na primeira ação no slot (ler não altera o projeto).
- Quantização de lançamento ligada na barra de transporte (Nenhuma, Tempo, Compasso).
- Clique sob o cabeçalho, a faixa de canais ou a coluna de cenas não alcança mais o que está rolado por baixo.
- Menu e seletor fecham quando a faixa, a cena ou o clipe somem, ao trocar de vista ou de projeto; Esc e Del agem no menu aberto; Ctrl+T não sai mais da Session.
- A grade só desenha o que está visível (consumo de CPU no nível do da timeline).
- Snapshot com os dados do mockup (7 faixas, tocando, na fila, parando). Esses estados são injetados só no `--snapshot`.

Verificado em 2026-12-30:

- Build Release Windows no clone próprio `C:\Users\johnm\dev\myDAW-session` (`build-session`); o clone do dono não foi tocado.
- PNGs em `C:\Users\johnm\dev\daw-test\snap-session\rev-final`, comparados com o mockup pelo shim.
- Por código temporário dentro do próprio processo (não versionado): lançar clipe e cena, fila, parada, parar o transporte, ler 200 vezes sem mexer no desfazer, salvar e reabrir slots e quantização, criar clipe pelo menu, remover faixa ou clipe com menu aberto, trocar de projeto e de vista.
- No app aberto, por UI Automation: Session, Timeline, "+ Faixa", "+ Cena", quantização e desfazer.
- Console: faixas, ganho, mudo, solo, master, desfazer, refazer, slot MIDI, lançar, parar, salvar, fechar e reabrir.
- `ui/` sem Tracktion e sem cor literal.

Diferenças que restam em relação ao mockup, por falta de backend: progresso de loop ("Loop 3 de 4", "Entra no 14"), gravando, preparando, arquivo ausente, "Abrir no piano roll" (desabilitado), arrastar do navegador para o slot, e o slot vazio de faixa armada ("gravar neste slot"), que fica sem ação.

Não verificado: clique e teclado reais, importar áudio pelo diálogo de arquivo, audição do áudio dos slots, escala do Windows de 125% a 200%.

### Telas, fase 3: mixer (branch `feat/telas-mixer`, 2026-12-29)

Código em `ui/mixer/` (`BottomPanel`: abas e painel inferior; `MixerView`, `MixerStrips`, `MixerMaster`: mixer do painel, segundo `Mixer.dc.html`; `MixerTela.cpp`: tela cheia, segundo `Canais.dc.html`/`MixerTela`). Plano: `docs/superpowers/plans/2026-12-29-telas-mixer.md`.

A tela cheia abre com um clique na aba "Mixer" já ativa (o design não mostra como abrir; é decisão aberta). Fecha com novo clique na aba, Timeline, Session, botão do painel inferior ou o chevron.

Commits: f25615f, 7b88f1d, bcd21cf (implementação) e 0549251, 0285281 (revisão).

A revisão corrigiu: tela cheia diferente do design e sem caminho para abrir; medidores da timeline zerados porque o mixer lia antes (`TracktionLevels` agora guarda a leitura por 40 ms); fader e pan com atraso de até 100 ms; Del, F2 e Ctrl+G agindo na timeline escondida; "1 faixas"; arco de pan em faixa muda; "-100" cortado na escala.

Verificado em 2026-12-29:

- Build Release Windows verde e console sem regressão (criar faixa, `level ls`, master, desfazer, refazer, salvar).
- Snapshots em `C:\Users\johnm\dev\daw-test\snap-mixer-rev` (painel, tela cheia, grupo aberto e recolhido, solo, vazio, 4 temas, 1024x600 a 3840x2160), comparados com o mockup. Diferenças só de dados e de fonte (o shim não tem Google Fonts).
- No app aberto, por mensagens dirigidas à janela do próprio processo e UI Automation: botão do painel, chevron, aba Mixer para tela cheia, voltar pela Timeline, mudo, solo, arrasto de pan, fader e master (cada arrasto volta com um único desfazer) e faixas removidas por desfazer com o mixer aberto, sem travamento.
- `ui/mixer`, `ui/widgets`, `ui/shell` e `ui/transport` sem Tracktion e sem cor literal.

**Não verificado:** medidores, nível e pico com áudio real (inclusive o clique no pico); mouse real; escala do Windows de 125% a 200%; remover faixa pelo menu com o mixer aberto.

**Limites conhecidos:** inserts de plugin são cortados quando não cabem (sem rolagem); não há renomear nem selecionar faixa pelo mixer; o "+" de plugin está inativo; grupo não tem medidor. Projeto novo nasce com master em -3 dB (valor gravado pelo motor; não alterado).

### Telas, fase 2: timeline (branch `feat/telas-timeline`, 2026-12-29)

Código em `ui/timeline/` (`TimelineView`: régua, estado, menus e atualização a 10 Hz; `TimelineBody`: pintura própria e lista de áreas clicáveis; `TimelinePopups`: menu e seletor de cor). Plano: `docs/superpowers/plans/2026-12-29-telas-timeline.md`. Atalhos da timeline: Ctrl+T, Ctrl+Shift+T, Ctrl+G (agrupar), Ctrl+Shift+G (desagrupar), F2, Del/Backspace e Esc. Arrastar o fader ou o pan conta como um único passo de desfazer (`IMixer::setGain/setPan` com `continuing`).

A revisão corrigiu: fidelidade ao design (linha recolhida e expandida, cartão de projeto vazio, seleção, medidores, chevrons), animação de remover, seleção múltipla e agrupar, atalhos que não chegavam à timeline, repintura só quando o estado muda, popups presos à tela e cores literais trocadas por tokens.

Verificado em 2026-12-29:

- Build Release do app e do console.
- `--snapshot` em 10 resoluções (960x540 a 3840x2160) e 4 temas; comparação visual com o mockup nas telas principais.
- No app aberto, por mensagens de janela e UI Automation: mudo, solo, armar, "+ Faixa", menus, cor, entrada, recolher, remover (inclusive durante a reprodução e com clipe gravado), desfazer e refazer, tocar, parar, gravar, salvar como, novo e reabrir. Sem travamento.
- Console: ganho, pan, mudo, solo, renomear, mover, agrupar, remover, desfazer, refazer, salvar e reabrir.
- `ui/` não usa Tracktion; `core/` não inclui JUCE nem Tracktion. As cores literais que restam são a matemática de cor do seletor.

**Não verificado** (exige mouse e teclado reais, que não foram tomados porque o PC estava em uso): atalhos de teclado, arrastar fader, pan, clipe, divisor de altura e cabeçalho para dentro de grupo, seleção com Ctrl/Shift e agrupar pela tela, digitar o novo nome, animações vistas ao vivo, escala do Windows de 125% a 200%.

**Limites conhecidos (fora do escopo ou sem backend):**

- A forma de onda e as notas dos clipes são o desenho sintético do design; não há porta de picos.
- Sem rolagem horizontal além do compasso 32.
- Automação e canal MIDI aparecem inertes (sem backend).
- A preferência "seguirWindows" das animações não é respeitada e o esmaecimento de conteúdo (150 ms) não existe.
- Sem medidor de grupo e sem reordenar faixas arrastando (o design só mostra entrar e sair de grupo).
- Takes na tela ficam para a fase 5. As cores recentes do seletor valem só na sessão.
- O nome padrão de faixa sem nome segue a posição (`Track 1` passa a `Track 3` ao ser reordenada); comportamento do motor, anterior a esta fase.

**Armadilha de ambiente:** se uma DAW antiga estiver aberta a partir de `build\`, o link falha com LNK1104. Na revisão o build de teste foi para `C:\Users\johnm\dev\daw-test\build-rev`; o executável de `C:\Users\johnm\dev\myDAW\build` precisa ser recompilado depois que ela for fechada.

### Telas, fase 1 (branch `feat/telas-base`, 2026-12-29)

App `PlayRecDAW` (`build\PlayRecDAW_artefacts\Release\PlayRecDAW.exe`): casca, barra de transporte, temas, diálogos e navegador recolhível (Ctrl+B). Abre sempre com um projeto "Sem título"; o áudio gravado nele fica em `%APPDATA%\DAW\rascunhos` e é copiado ao salvar. Atalhos no `README.md`. `--snapshot <pasta>` gera os PNGs das telas.

Pendências e não verificado:

- Listas e busca do navegador são só visuais; a lista de plugins depende de tornar o scan assíncrono.
- Rascunho descartado que tenha áudio gravado fica em disco (nunca se apaga áudio). Falta o dono decidir se há limpeza.
- O primeiro "salvar como" zera o histórico de desfazer.
- Escala do Windows de 125% a 200% e troca de monitor só foram simuladas por tamanho lógico.
- Mouse e teclado reais não foram exercitados pela automação; contagem "Conta N", medidor de CPU e progresso de exportação não existem.

### Backend

Tarefas 1 a 8 escritas: esqueleto, contrato, projeto/transporte/histórico/dispositivos, faixas/mixer, clipes/notas/gravação, VST3, Session view e exportação WAV. Conferência feita só com `g++ -fsyntax-only` no WSL.

### NÃO verificado

- Verificado em 2026-12-29 (console, sem som): `help`, `devices`, `new`/`save`/`close`/`open` com espaço e acento no caminho, `track add`/`ls` (persistem), `scene count`, `plugin scan` (achou TONEX) e erros sem projeto, sem faixa armada e id inexistente.
- Conferido de ouvido pelo dono em 2026-12-29 (entrada e saída no fifine): gravar, tocar, mixer (`gain`, `pan`), `undo`, export WAV e `launch clip` de áudio em slot.
- MIDI e VST3 conferidos pelo dono em 2026-12-29: Surge XT 1.4.2 (instalado via `winget`, `SurgeSynth.SurgeXT`) carrega, toca notas de clipe MIDI e abre a janela.
- Não verificado: teclado MIDI ao vivo, `master`, `mute`, `solo`, `redo`, `launch scene`, `stop track`/`stop all` e quantização.
- O `.exe` aberto trava o link do build: feche a DAW antes de compilar.
- Fim da entrada (EOF; Ctrl+Z+Enter no Windows) sai sem salvar; só avisa em stderr. `quit!` mostra o mesmo aviso.
- Gravando, `save`, `undo` e `redo` recusam, e `new`, `open`, `close` e `quit` tratam o projeto como não salvo. Conferir no Windows.
- `click` e `countin` não têm undo.
- Gravação: `track arm` e `rec` ligam a entrada padrão (áudio) e todas as entradas MIDI ativas às faixas armadas. `midiin` e mudança na lista de dispositivos religam as faixas armadas. Conferir no Windows com a UMC2, inclusive MIDI ao vivo e o arquivo gravado na pasta do projeto.
- Várias faixas de áudio armadas gravam a mesma entrada (não há escolha de entrada por faixa). **Resolvido em 2026-12-29**: `track in` por faixa; conferido com gravação real no fifine. Não conferido: duas portas na UMC2 (ouvir cada canal), undo do `track in`, nível MIDI em faixa MIDI.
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
- Export (tarefa 8) nunca rodou. Sai em WAV 24 bits, na taxa do dispositivo de saída, do zero até o fim do último clipe da timeline, sem cauda de reverb/delay.
- Export recusa arquivo que já existe (assim nenhum áudio do projeto é sobrescrito) e exige o transporte parado.
- Export bloqueia o console até terminar. Falha de escrita no meio (disco cheio) pode deixar WAV cortado e responder `ok`.
- Export recusa o projeto se algum clipe de áudio (timeline ou slot) está com o arquivo ausente.
- Export responde "áudio ainda sendo preparado, tente de novo" se o proxy de um clipe (MP3, OGG, FLAC ou áudio esticado) não está pronto, e pede a geração. Conferir no Windows que a tentativa seguinte passa.
- Conferir se o export marca o projeto como "com alterações não salvas".

### Entrada por faixa e nível/pico (branch `feat/entrada-e-nivel`, 2026-12-29)

Item 1 do `PROMPT-CONTINUAR.md`. Plano: `docs/superpowers/plans/2026-12-29-entrada-e-nivel.md`. Core: `TrackInfo.input`, `ITracks::setInput`, `LevelInfo`, `ILevels`. Engine: `dawInput` no estado da faixa, roteamento por faixa em `RecordingInputs`, `TracktionLevels` (lê `LevelMeterPlugin` por faixa e `masterLevels` do contexto de reprodução; pico nosso, retido até reset). Console: `track in`, `track ls` mostra `entrada "..."`, `level ls`, `level reset`. Conferido no Windows (build verde + scripts): validações com lista de portas, `track ls`, `save`/`open` preservando, `rec` com WAV gravado, `level` se mexendo com `play`/`click`, `level reset`. Medidor de grupo (submix) ainda não sai no `level ls` nem na tela.

## 7. O que falta

1. Dono conferir o mixer e responder as decisões da seção 9; depois, merge de `feat/telas-mixer` em `develop`.
2. Testar o que falta do roteiro (ver "NÃO verificado"); pode ser junto com as telas.
3. Telas fases 4 a 7 (session view, takes, piano roll/plugins, navegador) e testes automatizados.
4. Gerador de IA (fase própria; ACE-Step como serviço local separado).

## 8. Desafios e riscos

- Sem testes e sem telas na fase 1: defeitos podem aparecer só na fase de telas.
- Carga de plugin roda dentro do app; um plugin ruim derruba o programa. Sem comando para limpar a lista negra do scan.
- Várias faixas de áudio armadas gravam a mesma entrada.
- `click`, `countin`, `track arm` e os destinos de entrada ficam fora do undo.
- Nome de faixa é cortado em 64 caracteres sem aviso.
- Fechar durante a gravação deixa o WAV gravado sem clipe no projeto.
- Licenças: JUCE (AGPLv3 ou comercial), Tracktion (GPLv3 ou comercial), SoundTouch (LGPL). Distribuir o programa exige abrir o código ou comprar licença.

## 9. Decisões abertas do dono

- Mixer em tela cheia: abrir pelo clique na aba "Mixer" já ativa (como está) ou outro controle.
- Volume inicial do master: manter -3 dB (padrão do motor) ou começar em 0 dB.
- Aprovar o merge de `feat/telas-mixer` em `develop`.

- Licença LGPL do SoundTouch: manter (ligado hoje, estático) ou tirar (clipes de áudio em slot deixam de seguir o andamento).
- Quais features de `docs/referencias/features.md` entram em fases futuras.

## 10. Regras e convenções

- Clean Architecture, Clean Code e SOLID. Nenhum código copiado do OpenDaw.
- `core/` não inclui JUCE nem Tracktion. Headers públicos de `engine/` também não; `app/` nunca inclui JUCE.
- Antes de usar uma API do Tracktion ou do JUCE, ler o header em `third_party/`.
- Toda escrita no projeto chama `EngineContext::beginChange` ou `markChanged`.
- Commits convencionais em português, caminhos explícitos, sem amend ou reset.

### Regras de git

- `master` é produção; `develop` é o ambiente de testes. Nenhuma recebe commit direto de feature ou correção.
- Toda tarefa abre `feat/<nome>` ou `fix/<nome>` a partir da `develop` atualizada.
- Terminou e conferiu: `git merge --no-ff` na `develop`, push e apagar a branch (local e remota).
- `develop` para `master` só a pedido explícito do dono, com tag `vX.Y.Z` anotada.
- Nunca `push --force`. Deploy só com pedido.
- Repositório novo nasce com `master` e `develop`.

## 11. Onde estão os detalhes

- Comandos do console: `README.md`
- Design e plano: `docs/superpowers/`
- Prompt das telas: `docs/design/PROMPT-TELAS.md`
- Referências visuais e ideias: `docs/referencias/` (`LEIA.md`, `features.md`)
