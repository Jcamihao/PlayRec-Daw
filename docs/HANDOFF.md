# Handoff

Última atualização: 2026-12-30

## Ponto de retomada imediato

RESOLVIDO (2026-12-30): o ASIO compila com o JUCE 8.0.6 do projeto usando só os headers ASIO que o JUCE 8.0.13 distribui (GPLv3), copiados para `C:\Users\johnm\dev\asio-sdk\common`, fora do repositório. Script: `C:\Users\johnm\dev\daw-test\build-asio-on.bat` (saída em `myDAW-asio\build-asio-on`, exit 0, console e app). Não rodado: falta o dono testar com ASIO4ALL. A cópia do JUCE 8.0.13 que sobrou em `asio-sdk\JUCE-8.0.13-nao-usado` pode ser apagada. O registro abaixo é o histórico da tentativa anterior.

Histórico: ASIO sem SDK separado com JUCE 8.0.13 não compila com o Tracktion 3.2 atual. Nada de ASIO foi commitado; o submódulo `third_party/JUCE` continua em 8.0.6 (commit `19edd53`), e o CMake continua com `DAW_ASIO` OFF e `DAW_ASIO_SDK_DIR`.

Verificado: a tag `8.0.13` existe no remoto (commit `7c9d378`) e traz os headers ASIO no próprio JUCE (`modules/juce_audio_devices/native/asio/asio.h` e `iasiodrv.h`, fonte bundled, GPLv3, conforme `CHANGE_LIST.md` e `BREAKING_CHANGES.md`). Com `JUCE_ASIO=1` e sem SDK externo, o JUCE usa esses headers.

Build Windows com JUCE 8.0.13 (cópia `C:\Users\johnm\dev\myDAW-asio`, via `build-asio.bat`): falhou no `daw_engine` (Tracktion 3.2.0, commit `0a5f4e6`). Erros exatos, únicos:
- `tracktion_engine/modules/tracktion_engine/audio_files/formats/tracktion_FloatAudioFileFormat.h(40,30)`: C3668, `createWriterFor` com `override` que não substitui nada. Também C2259 (classe abstrata) em `tracktion_AudioFormatManager.cpp(64,43)`, `(64,59)`, `(84,44)`, `(90,51)`. Motivo: JUCE mudou `AudioFormat::createWriterFor` (BREAKING_CHANGES linha 522).
- `tracktion_PluginScanHelpers.h(181,29)` e `plugins/tracktion_PluginManager.cpp(73,25)`: C2280, `AudioPluginFormatManager::addDefaultFormats()` removido (BREAKING_CHANGES linha 383; trocado por `addDefaultFormatsToManager()`).
- `plugins/external/tracktion_ExternalPlugin.cpp(961,21)`: C2664, `AudioProcessor::updateTrackProperties` não aceita a initializer list (`TrackProperties` mudou, BREAKING_CHANGES linhas 361 e 679).

Decisão: parado, conforme pedido. Sem patch em `third_party`. Não remendei o Tracktion. Patch do CMake (com ASIO ON no Windows, sem SDK) guardado fora do repo, para reaplicar quando o motor for compatível.

Caminhos para o dono escolher:
1. Subir o Tracktion para uma versão compatível com JUCE 8.0.11+ (não verificado se existe). Recomendado: é o único caminho que mantém o JUCE atual e ASIO sem SDK separado.
2. Ficar no JUCE 8.0.6 e usar ASIO com SDK baixado pela Steinberg, aceitando a licença (caminho antigo do README). Exige decisão de licença do dono.

NÃO verificado: o exit code do `build-asio.bat` (o log para sem o resumo do MSBuild; o `echo` do wrapper mascarou o código). Os erros acima são reais no log.

Verificado nesta rodada: testes de core `audio_setup_test`, `monitor_gate_test` e `monitor_block_test` passaram no WSL (`-Wall -Wextra -Werror`).

Estado anterior (ainda válido, sem o ASIO):

Baixa latência, item 28 do roadmap (branch `feat/baixa-latencia`, criada a partir de `feat/monitor`). Estado: código pronto e build Windows verde (`C:\Users\johnm\dev\myDAW-asio\build-asio`, exit 0). Teste do core verde no Windows (MSVC /W4 /WX) e no WSL.

O que foi feito:
- Core puro: `core/AudioSetup.h` (tipo de driver `wasapi`, `wasapi-ll`, `asio`; latência em ms; validação de buffer e taxa) e porta `core/ports/IAudioSetup.h`.
- Engine: `engine/TracktionAudioSetup.h/.cpp`. Tipos JUCE usados: "Windows Audio" (wasapi), "Windows Audio (Low Latency Mode)" (wasapi-ll), "ASIO". O modo exclusivo do WASAPI não é exposto (não foi pedido).
- Console: `drivers`, `driver`, `buffer [n]`, `rate [hz]`, `latency` (`app/commands/audio.cpp`). README atualizado.
- Preferência: a troca chama `saveSettings()` do Tracktion, que grava o XML do dispositivo (tipo, placa, taxa, buffer). Na abertura, `loadSettings()` restaura. Isso é PRESUMIDO pelo código do motor, não rodado.
- CMake: `DAW_ASIO` (OFF por padrão) e `DAW_ASIO_SDK_DIR`. Ligado, define `JUCE_ASIO=1`, exige `iasiodrv.h` na pasta do SDK e para com erro se não achar.
- Testes: `tests/audio_setup_test.cpp` (standalone, sem JUCE). Verificado no Windows e no WSL.

Licença do ASIO SDK (pesquisa, 2026-12-30; NÃO aceita, NÃO versionada): a Steinberg distribui o SDK sob "ASIO SDK Licensing Agreement", e o download exige aceitar o acordo. Desde outubro de 2025 há também a opção GPLv3 (dual license). Escolha de licença é decisão do dono. O repositório não contém o SDK, e nenhum header do SDK foi copiado de outro lugar (o JUCE do submódulo não traz os headers; as cópias achadas em outras pastas do PC não foram usadas). Sem patch em `third_party`.

NÃO verificado:
- Rodar o console no Windows (`drivers`, `buffer`, `latency`). A execução foi bloqueada pelo classificador de permissão, então não há saída real dos comandos. Só o build e o teste do core rodaram.
- Trocar driver, buffer ou taxa com placa real (abriria dispositivo; proibido nesta tarefa).
- Latência medida. O dono mediu cerca de 10 ms com WASAPI pelo ASIO4ALL; o item só mostra o que o driver informa.
- Persistência da preferência (reabrir o app com outro driver).
- ASIO: não compilado (sem SDK). `driver asio` responde "driver indisponível".

Como o dono testa (com fone, volume baixo):
1. `drivers`: deve listar `wasapi` e `wasapi-ll` (e `asio` só se compilado).
2. `driver wasapi-ll`, depois `latency`: ver buffer, taxa e latência em ms. Comparar com os 10 ms do WASAPI comum.
3. `buffer` lista os tamanhos aceitos; `buffer 128` (se aceito) e `latency` de novo.
4. Fechar, reabrir e conferir se o driver escolhido voltou.

Monitor de entrada por faixa (branch `feat/monitor`, base `feat/telas-session` + `feat/automacao` mergeada com `--no-ff`). Estado: core (`MonitorMode`, `ITracks::setMonitor`, `track monitor`, campo `dawMonitor`) e gate puro (`core/MonitorGate.h`).

Caminho A escolhido pelo dono: plugin interno próprio, sem alterar third_party.

Estado: core (`MonitorMode`, `ITracks::setMonitor`, `track monitor`, campo `dawMonitor`), gate puro (`core/MonitorGate.h`, teste `tests/monitor_gate_test.cpp`) e agora o áudio por faixa.

Como funciona (verificado no código e nos testes sintéticos):
- `MonitorPlugin` (`engine/MonitorPlugin.h/.cpp`, tipo `dawMonitor`) fica no índice 0 de cada faixa de áudio, antes dos outros plugins. Instrumento entra depois dele. Não é `ExternalPlugin`, então some de `plugin ls` e das listas do console/UI. Faixa MIDI não recebe.
- Entrada: o plugin registra um `InputDeviceInstance::Consumer` na instância de entrada que a faixa usa (a de `track in`, ou a padrão sem escolha), com a faixa armada ou não. Modo `off` não registra nada. Havendo faixa com monitor ligado, o sync aloca o contexto de reprodução. `WaveInputDeviceInstance::acceptInputBuffer` chama os consumidores dentro de `consumeNextAudioBlock` (`DeviceManager.cpp:1544`), que roda antes de `fillNextNodeBlock` (grafo), no mesmo callback. O plugin soma o bloco atual: 0 blocos de latência extra, além da que o próprio dispositivo já tem.
- Buffer: `engine/MonitorBlock.h` guarda só o último bloco (até 8192 frames, 2 canais, sem alocação). Se o grafo não lê um bloco, o próximo o substitui; a fila não cresce.
- Gate: `monitorAudible(modo, tocando, sobre clipe)`. Os trechos dos clipes de áudio da faixa são publicados (buffer triplo: leitura sem lock e sem corrida com o escritor) por `syncMonitors` (`engine/TracktionMonitor.cpp`).
- Quando `syncMonitors` roda: no fim de qualquer operação de `EngineContext::withEdit` que chamou `beginChange` (toda mudança de projeto, inclusive clipes), em `notifyListeners` (abrir projeto, undo/redo), e onde o motor recria as instâncias de entrada (sem isso o consumidor se perde): play, rec, export, religação das faixas armadas e reinício do dispositivo (`TracktionDevices` também escuta o `juce::AudioDeviceManager`, porque trocar buffer ou taxa não avisa pelo `DeviceManager` do Tracktion). Leituras (níveis, transporte) não sincronizam.
- Monitor do dispositivo: `syncMonitors` mantém `setMonitorMode(off)` em todos os dispositivos de onda. Quem toca é o plugin. A UMC2 segue no Direct Monitor da placa, como antes.
- Mono: mesmo sinal nos dois canais. Estéreo: L com L, R com R.
- Export: `applyToBuffer` não faz nada quando `fc.isRendering`.
- Projeto antigo: o plugin entra direto na árvore, sem UndoManager (`pluginList.insertPlugin` sempre usa o do Edit), e o primeiro sync roda antes de limpar o histórico. Abrir não marca o projeto como alterado nem cria passo de desfazer. Faixa nova recebe o plugin na mesma transação da criação.
- Registro do tipo: `registerMonitorType` no construtor de `EngineContext`.
- Modo independente por faixa, mesmo com a mesma entrada: cada plugin tem o seu modo.

Testes:
- `tests/monitor_block_test.cpp` (g++ -std=c++20 -Wall -Wextra -Werror): OK (latência zero, sub-blocos, mono e estéreo, bloco não lido, corte no máximo, trechos e buffer triplo, gate com trechos).
- Windows, clone `myDAW-session` (`build-session.bat`, exit 0). Teste sintético em `C:\Users\johnm\dev\daw-test\monitor-synth\monitor_synth_test.cpp` (fonte fora do repo; alvo ligado só no CMakeLists do clone). 26 checagens OK: índice 0, MIDI sem monitor, fora da lista de plugins, padrão off, on/off/auto, auto sobre clipe importado silencia e fora do clipe toca, render nunca tem entrada, mono, salvar/fechar/reabrir mantém índice 0 e modo. Entrada falsa entregue pelo mesmo consumidor (`inputConsumer()`).
- Integração: `daw-test\monitor-rev\monitor_rev_test.cpp` (fora do repo), 40 checagens OK. Usa o dispositivo virtual do Tracktion (`HostedAudioDevice`), o callback e o grafo reais: faixa não armada, off/on/auto, sobre clipe, armada sem duplicar, reconfiguração do dispositivo, export, undo/redo, projeto antigo, fechar com consumidor registrado.
- ATENÇÃO para rodar qualquer teste que crie `EngineContext`: o motor abre o dispositivo padrão (inclusive o microfone) sozinho. Só no clone e só para o teste, sobrescrever em `DawEngineBehaviour` `autoInitialiseDeviceManager` e `addSystemAudioIODeviceTypes` retornando `false`, e restaurar depois. A execução anterior do teste sintético não fez isso, então a afirmação de que nenhum dispositivo foi aberto estava errada.

NÃO verificado:
- Som real, com fone. Latência só pelo código (0 blocos extra), não medida.
- Gravação não mudou: só por código. Gravação usa o buffer do dispositivo, não a saída da faixa. Falta gravar de verdade e comparar.
- Duas faixas na mesma entrada com modos diferentes: por código, não rodado.
- Troca de placa real e reconexão física (só a reconfiguração do dispositivo virtual).

Limites conhecidos:
- Trecho de clipe decidido pelo início do bloco: bloco que cruza a borda segue a decisão do início.
- Mais de 256 clipes de áudio por faixa: os excedentes não entram no gate.
- Mais de 8192 frames por callback: cortados (no uso normal o DeviceManager manda blocos menores).
- Lock: o Tracktion já segura `consumerLock` dentro do callback. `addConsumer` no `syncMonitors` (thread de mensagens) pega o mesmo lock por instante, só quando o sync roda após mudança.
- Faixa tocando slot da Session: o modo `auto` olha só os clipes da timeline.
- Monitor `on` ou `auto` sem `track in` usa a entrada padrão, e um projeto salvo assim já abre monitorando (cuidado com caixa de som).

Roteiro de teste de ouvido (com fone, volume baixo; monitor on com caixa de som causa microfonia):
1. Build: `C:\Users\johnm\dev\daw-test\build-session.bat` no clone, ou o build normal do dono.
2. `new "C:\musica teste\monitor.tracktionedit"`, `track add audio voz`, `track in <id> <nome da entrada>` (a UMC2).
3. `track monitor <id> on`: ouvir a entrada direto, sem gravar. `track monitor <id> off`: silêncio.
4. `track monitor <id> auto`: parado, ouve. Com `play` sobre um clipe de áudio da faixa, silencia; fora do clipe, volta.
5. Duas faixas na mesma entrada, uma `on` e outra `off`: só a `on` deve tocar.
6. Faixa armada (`track arm <id> on`) e `rec`: a gravação deve sair igual à de antes desta mudança. Conferir o arquivo.
7. `export` com monitor `on`: o WAV não contém a voz ao vivo.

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

- Branch atual: `feat/baixa-latencia` (tipo feat, criada a partir de `feat/monitor`, ainda sem merge em `develop`). Commits de código e de docs, push feito só da própria branch.
- Branch anterior: `feat/monitor` (tipo feat, base `develop`). Contém `feat/telas-session` e `feat/automacao` (merge --no-ff) e agora o monitor por faixa (plugin interno). Enviada ao remoto (origin/feat/monitor), SEM merge em develop.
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
