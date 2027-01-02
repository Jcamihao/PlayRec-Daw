# PlayRec DAW

DAW em C++ (Tracktion Engine + JUCE), Windows com WASAPI. O app gráfico é `PlayRecDAW`; o console continua `daw_console`.

## Instalar, projetos e atualização

- **Instalador:** `tools\installer\build-setup.bat` gera `build\installer\PlayRecDAW-Setup-<versão>.exe`. O assistente pergunta a pasta do app, a pasta dos projetos, se instala a separação de stems (NVIDIA ou processador, com Python próprio) e se associa o `.prc`.
- **Projetos:** cada projeto é uma pasta `Nome/Nome.prc` com `Gravações`, `Áudio`, `Samples`, `Modelos`, `Exportações` e `stems`. Os arquivos usados são copiados para dentro; projetos `.tracktionedit` antigos continuam abrindo.
- **Atualização:** o app procura versão nova na última Release do GitHub e só instala manifesto assinado (detalhes em `docs/HANDOFF.md`).
- **Antes de distribuir:** conferir `tools/installer/AVISOS-DE-TERCEIROS.txt` (licenças) e assinar com certificado.

## Novidades da 0.3.0

- **Detalhar** (menu da faixa de stem): bateria em 6 peças, voz em principal e back, guitarra em base e solo. Precisa reparar a separação de stems; os modelos têm licença restrita (ver `tools/installer/AVISOS-DE-TERCEIROS.txt`).
- Timbre salvo não depende mais da pasta do projeto.

## Novidades da 0.2.1

- **Opções > Modelos de IA:** estado do Python e dos modelos, botão para instalar ou reparar a separação de stems e ajustes do Separar Stems.

## Novidades da 0.2.0

- **Opções** (`Ctrl+,`): áudio, MIDI, aparência, gravação e clipes, arquivos, plugins, projeto e sobre. Por padrão o app procura plugins, reabre o último projeto, verifica atualização e faz cópia automática; tudo se desliga ali.
- **Arquivo > Exportar áudio:** WAV, FLAC ou MP3; música toda ou trecho; master ou uma faixa por arquivo.
- **Separar Stems:** 4 instrumentos com o Stem Fission (reserva `htdemucs`) ou 6 com o `htdemucs_6s`.
- **Uma faixa por canal de entrada**, **Duplicar faixa** no menu, telas novas de inicialização e atualização.
- Áudio seguindo o andamento, acerto do MIDI ao gravar, quantização dos disparos e "ir para a próxima cena".
- Mapeamento de MIDI e teclas só por arquivo `mapas.txt` (a tela ainda não foi desenhada).

## Requisitos

- Windows 10/11
- Visual Studio 2022 (MSVC, C++20)
- CMake 3.22 ou superior
- Git

## Clonar e compilar

```bat
git clone https://github.com/<dono>/daw.git
cd daw
git submodule update --init
git submodule update --init --recursive third_party/NeuralAmpModelerCore
cmake -B build
cmake --build build --config Release
```

O `git submodule update --init` não usa `--recursive`: o JUCE dentro do Tracktion usa SSH e não é necessário, pois o projeto usa `third_party/JUCE` direto.

## Atalhos do app

| Atalho | O que faz |
| --- | --- |
| `Ctrl+N` / `Ctrl+O` / `Ctrl+S` | Novo, abrir, salvar |
| `Ctrl+Z` / `Ctrl+Y` (ou `Ctrl+Shift+Z`) | Desfazer, refazer |
| `Ctrl+B` | Recolhe ou abre o navegador |
| `Ctrl+F` | Abre o navegador e põe o cursor na busca |
| `Ctrl+A` | Seleciona tudo |
| `Ctrl+D` | Duplica o clipe ou a faixa escolhida |
| `F2` | Renomeia |
| `Home` | Volta ao início |
| `Ctrl+T` | Cria faixa de áudio vazia |
| `Ctrl+Shift+T` | Cria faixa MIDI vazia |
| Espaço | Tocar ou parar |
| `Tab` | Alterna entre Session e Timeline |
| `M` | Abre ou fecha o mixer em tela cheia |
| `R` | Grava; `R` de novo para |
| `Ctrl+G` / `Ctrl+Shift+G` | Agrupa as faixas marcadas (duas ou mais, marcadas com `Ctrl`+clique), desagrupa |
| `Ctrl+C` | Copia o clipe de áudio selecionado; sem clipe, copia a faixa selecionada (clipes, takes, plugins, cor, volume, pan, entrada) |
| `Ctrl+X` | Recorta o clipe de áudio selecionado (só clipe de áudio) |
| `Ctrl+V` | Cola o clipe na agulha, na faixa selecionada; faixa copiada entra abaixo da original |
| `Ctrl+J` | Junta dois ou mais clipes de áudio marcados (`Ctrl`+clique) da mesma faixa num clipe novo; o vão vira silêncio e os arquivos originais ficam intactos |
| `Ctrl+E` | Corta o clipe selecionado no ponto em que você clicou nele |
| `Ctrl+=` / `Ctrl+-` (ou os do numérico) | Zoom da timeline; a agulha fica parada se estiver visível, senão o centro |
| `Ctrl` + roda | Zoom da timeline com o compasso sob o mouse parado (para cima aproxima) |
| `Shift` + roda | Rola a timeline na horizontal a partir de onde está: para baixo avança, para cima volta |
| `Delete` | Apaga o clipe, a faixa ou o ponto de automação escolhido. Na faixa com linha de automação (botão Automação do cabeçalho): clique na linha cria ponto, arrastar move |
| `W` | Ajusta a largura: do compasso 1 ao fim do último clipe (folga de 4%). Fica aceso enquanto vale; zoom ou rolagem apagam; de novo volta ao zoom de antes |
| `H` | Ajusta a altura: as faixas dividem a área visível (32 a 160 px; recolhida fica em 32). Fica aceso; abrir painel ou criar faixa reajusta; de novo volta às alturas de antes |

O app abre sempre com um projeto vazio "Sem título"; o primeiro salvar pergunta o nome e leva junto o que foi gravado.

## Comandos

Rodar `daw_console`. Aspas em nomes e caminhos com espaço. Cada comando responde `ok` ou `erro: ...`.

| Comando | O que faz |
| --- | --- |
| `help` | Lista os comandos |
| `new <arquivo>` | Cria projeto (não sobrescreve) |
| `open <arquivo>` | Abre projeto |
| `save` | Salva o projeto |
| `untitled` | Projeto vazio sem título (rascunho em `%APPDATA%\DAW\rascunhos`) |
| `saveas <arquivo>` | Grava em outro arquivo levando o áudio do rascunho; não sobrescreve |
| `close` | Fecha o projeto |
| `play` | Toca |
| `stop` | Para o transporte e os slots; o próximo `play` toca a timeline |
| `rec` | Grava nas faixas armadas: áudio pela entrada escolhida com `in`, MIDI pelas entradas ativas (`midiin`). Para ouvir a entrada ao vivo, use `track monitor` |
| `seek <segundos>` | Move a posição |
| `pos` | Mostra a posição em segundos |
| `tempo <bpm>` | Define o andamento (20 a 300) |
| `loop <inicio> <fim>` | Define o loop em tempos |
| `loop on\|off` | Liga ou desliga o loop |
| `click on\|off` | Metrônomo (sem undo) |
| `countin off\|1\|2` | Contagem antes de gravar, em compassos (sem undo; vale para todos os projetos) |
| `track add audio\|midi [nome]` | Cria faixa e mostra o id |
| `track rm <id>` | Remove a faixa ou grupo (grupo: apaga também as faixas dentro) |
| `track rename <id> <nome>` | Renomeia a faixa |
| `track move <id> <posição>` | Reordena entre os irmãos do mesmo nível (0 = primeira); não muda de grupo |
| `track arm <id> on\|off` | Arma para gravação (sem undo) |
| `track in <id> <nome>\|padrao` | Entrada desta faixa: canal mono ("Entrada 1", "Entrada 2") ou par ("Entrada 1+2") da placa aberta (o erro lista as disponíveis) ou entrada MIDI (faixas MIDI). Sem escolha: áudio usa a porta padrão e MIDI, todas as ativas. Tem undo |
| `track monitor <id> off\|auto\|on` | Ouve a entrada da faixa pelo software, passando pelos efeitos dela (padrão `off`). `auto` silencia enquanto toca um clipe de áudio da faixa. Tem undo. Com caixa de som, `on` causa microfonia |
| `track icon <id> <nome>\|none` | Põe o ícone do catálogo do design (FolhaMusica) na faixa ou no grupo; `none` tira. Aceita o nome ou o id sem acento (`violao`). Tem undo |
| `track canais ["Entrada N=nome"...]` | Cria, num só desfazer, uma faixa de áudio por canal de entrada aberto ainda sem faixa (entrada escolhida, sem armar nem monitor). Sem placa, `DAW_SIM_INPUTS=32` simula os canais |
| `track ls` | Lista em árvore: cada grupo seguido dos membros, recuados. O número é a posição entre irmãos; mostra a cor quando há |
| `group add <nome> <faixa> [faixa...]` | Cria grupo (submix) com as faixas, na ordem atual, na posição da primeira; mostra o id. Faixa já em grupo ou id repetido recusa |
| `group rm <grupo>` | Desagrupa: as faixas voltam ao nível de cima, na mesma posição e ordem; o grupo some |
| `group move <faixa> <grupo>\|none` | Move a faixa para o fim do grupo, ou para fora (logo depois do grupo). Um nível só |
| `color track <id> <#RRGGBB>\|default` | Cor da faixa ou do grupo (tem undo; sem `default`, volta ao padrão) |
| `color clip <id> <#RRGGBB>\|default` | Cor do clipe da timeline ou do slot |
| `clip import <faixa> <arquivo> <início>` | Importa áudio numa faixa de áudio (posições e durações em tempos) |
| `clip midi <faixa> <início> <duração>` | Cria clipe MIDI vazio numa faixa MIDI |
| `clip mv <clipe> <faixa> <início>` | Move o clipe (faixa do mesmo tipo) |
| `clip split <clipe> <posição>` | Corta o clipe na posição e mostra o id da segunda parte |
| `clip rm <clipe>` | Apaga o clipe |
| `clip join <clipe> <clipe> [...]` | Junta clipes de áudio da mesma faixa num clipe novo (arquivo `Consolidado*.wav` na pasta do projeto); os originais saem da timeline e os arquivos ficam no disco. Recusa clipes com take |
| `copy clip <clipe>` / `copy track <faixa>` | Copia para a área de transferência (clipe de áudio ou faixa) |
| `cut clip <clipe>` | Recorta um clipe de áudio para a área de transferência |
| `paste clip <faixa> <início>` / `paste track [faixa]` | Cola o clipe na faixa e posição, ou a faixa abaixo da original (ou da faixa indicada) |
| `clip ls` | Lista os clipes da timeline e dos slots (com a cena, a cor própria e o take de origem, se houver) |
| `take ls <faixa>` | Lista os takes da faixa (id, nome, início, duração) e, em " no comp", os trechos que o comp usa |
| `take use <take> [<início> <duração>]` | Põe no comp o trecho do take (sem intervalo, o take inteiro). Substitui o que houver no intervalo do comp. Intervalo fora do take recusa |
| `take rename <take> <nome>` | Renomeia o take (tem undo) |
| `take rm <take>` | Remove o take; recusa se algum trecho do comp usa ele. Nunca apaga o arquivo de áudio |
| `note add <clipe> <altura> <início> <duração> [velocidade]` | Cria nota (início relativo ao clipe; velocidade padrão 100) |
| `note set <clipe> <nota> <altura> <início> <duração> <velocidade>` | Altera a nota |
| `note rm <clipe> <nota>` | Apaga a nota |
| `note ls <clipe>` | Lista as notas |
| `note quantise <clipe> <grade em batidas> [força 0..1]` | Puxa o início das notas para a grade (1 = semínima, 0.25 = semicolcheia; força 1 cola de vez) |
| `note transpose <clipe> <semitons>` | Soma semitons; recusa tudo se alguma nota sair de 0..127 |
| `note scale <clipe> <raiz 0..11> <escala>` | Puxa as notas para a escala mais perto (empate vai para baixo). Escalas: major, minor, harmonic-minor, dorian, mixolydian, pentatonic, minor-pentatonic. A trava visual é da tela |
| `note humanise <clipe> <variação de tempo> <variação de velocidade> [semente]` | Sorteia desvio de início e de velocidade; mesma semente, mesmo resultado |
| `step add <faixa> <início> <passos 2..64> [tamanho do passo, padrão 0.25]` | Cria clipe de passos (StepClip) na faixa MIDI; duração = passos x tamanho do passo |
| `step row <clipe> <linha> <altura>` | Altura da linha (cada linha é um canal do StepClip, 8 por padrão) |
| `step set <clipe> <linha> <passo> <on|off> [velocidade]` | Liga ou desliga um passo |
| `step ls <clipe>` | Mostra a grade (# ligado, . desligado) |
| `sampler add <faixa MIDI>` | Cria um sampler como instrumento da faixa (depois do monitor, antes dos efeitos) |
| `sampler zone <sampler> <arquivo> <nota baixa> <nota raiz> <nota alta>` | Adiciona zona (arquivo de áudio tocado naquela faixa de notas). Drum rack: baixa = raiz = alta, uma zona por pad. Até 64 zonas |
| `sampler rm <sampler> <zona>` | Apaga a zona |
| `sampler ls <sampler>` | Lista as zonas |
| `stems sep <clipe> [model=roformer_hybrid, htdemucs_6s, drumsep, vocals_split ou guitar_split] [keep=vocals,drums,...] [mute=on ou off] [gpu=on ou off]` | Separa o clipe de áudio em stems (roda em segundo plano). Cria grupo com uma faixa por stem. `drumsep` (bateria em peças), `vocals_split` (principal e back) e `guitar_split` (solo e base) são o Detalhar: as faixas entram logo abaixo da original, sem grupo novo |
| `stems status` | Andamento e resultado da separação |
| `stems cancel` | Cancela a separação em andamento |
| `stems config [python=<caminho>] [script=<caminho de tools/stems/separar_stems.py>]` | Python e script usados pelo separador |
| `plugin scan` | Procura plugins VST3 e lista os identificadores |
| `plugin load <faixa> <identificador>` | Carrega o plugin na faixa e mostra o id |
| `plugin rm <id>` | Remove o plugin |
| `plugin show <id>` | Abre a janela do plugin |
| `plugin ls <faixa>` | Lista os plugins da faixa |
| `scene count <n>` | Garante pelo menos n cenas (1 a 256). Cenas começam em 0 |
| `slot midi <faixa> <cena> <duração>` | Cria clipe MIDI no slot (duração em tempos); notas com `note` |
| `slot import <faixa> <cena> <arquivo>` | Importa áudio no slot; toca em loop no andamento do projeto |
| `launch clip <faixa> <cena>` | Lança o clipe e para os outros da faixa; inicia o transporte se parado |
| `launch scene <cena>` | Lança a cena; faixa com slot vazio para |
| `stop track <faixa>` | Para os clipes da faixa (na quantização) |
| `stop all` | Para todos os clipes (na quantização) |
| `quantize none\|beat\|bar` | Quantização de lançamento (padrão: bar) |
| `gain <id> <dB>` | Volume da faixa ou grupo (-100 a +6) |
| `pan <id> <valor>` | Pan (-1 a 1) |
| `mute <id> on\|off` | Silencia a faixa |
| `solo <id> on\|off` | Solo da faixa |
| `master <dB>` | Volume master (-100 a +6) |
| `level ls` | Nível e pico em dB por faixa e master. O nível se mexe com o transporte tocando; o pico fica até `level reset` |
| `level reset <id\|master>` | Zera o pico de uma faixa ou do master |
| `export <arquivo.wav>` | Exporta a timeline em WAV 24 bits (sem os slots; não sobrescreve; transporte parado) |
| `export <arquivo> [opções]` | `--formato wav\|flac\|mp3`, `--bits 16\|24\|32`, `--kbps`, `--taxa`, `--origem master\|todas\|id,id`, `--trecho 1.1.1 3.1.1`, `--cauda`, `--mono`, `--normalizar`, `--sem-dither`, `--substituir`, `--cancelar-em 0..1` |
| `undo` | Desfaz |
| `redo` | Refaz |
| `devices` | Lista dispositivos de áudio e entradas MIDI |
| `drivers` | Tipos de driver de áudio disponíveis (`*` marca o em uso) |
| `driver <wasapi\|wasapi-ll\|asio>` | Troca o tipo de driver e abre a placa padrão dele; a escolha fica salva |
| `buffer [amostras]` | Mostra o buffer atual e os tamanhos aceitos pela placa; com número, define |
| `rate [hz]` | Mostra a taxa atual e as aceitas pela placa; com número, define |
| `latency` | Driver, placa, buffer, taxa e a latência que o driver informa (amostras e ms) |
| `out <nome>` | Escolhe a saída de áudio |
| `in <nome>` | Escolhe a entrada de áudio |
| `midiin <nome>` | Ativa uma entrada MIDI |
| `quit` | Sai |
| `new!`, `open!`, `close!`, `quit!` | Igual, descartando alterações não salvas |

Com alterações não salvas, `new`, `open`, `close` e `quit` recusam. Fim da entrada (EOF; Ctrl+Z+Enter no Windows) sai mesmo assim, com aviso em stderr. Durante a gravação, `save`, `undo` e `redo` recusam e o projeto conta como não salvo. `export` recusa enquanto um áudio está sendo preparado; repita o comando.

## Automação

Cada faixa ou grupo pode ter uma linha de automação de um alvo: volume, pan, parâmetro de um efeito interno ou de um plugin externo. A linha toca na reprodução e no export. Os valores são de 0 a 1 (fração do intervalo do parâmetro).

| Comando | Efeito |
|---|---|
| `auto ls <id>` | Lista os alvos da faixa (número, nome); `*` marca o selecionado |
| `auto sel <id> off\|<número>` | Escolhe o alvo da linha (`off` esconde a linha) |
| `auto pts <id>` | Lista os pontos do alvo selecionado (índice, posição em tempos, valor) |
| `auto add <id> <tempo> <0..1>` | Cria um ponto; devolve o índice |
| `auto mv <id> <ponto> <tempo> <0..1>` | Move um ponto (não passa dos vizinhos); devolve o índice |
| `auto rm <id> <ponto>` | Apaga um ponto |

As posições são em tempos e acompanham mudanças de andamento. Os pontos são ligados por trechos retos. Cada alteração é um passo de desfazer. O alvo fica salvo no projeto.

## Efeitos

Cada faixa ou grupo tem uma cadeia de efeitos (internos do motor e VST3 de efeito), antes do fader. VST3 entra com `plugin load` e aparece como `vst` em `fx ls`. Efeito novo entra no fim da cadeia. O master não tem efeitos ainda.

| Comando | Efeito |
|---|---|
| `fx ls <faixa>` | Lista os efeitos da faixa (posição, id, tipo, nome, ligado/desligado) |
| `fx add <faixa> eq\|eq3\|eq5\|eq8\|geq10\|geq15\|geq31\|comp\|reverb\|delay\|ir\|drive` | Cria o efeito e mostra o id |
| `fx rm <id>` | Remove o efeito (tem undo) |
| `fx on\|off <id>` | Liga ou desliga (desligado = bypass, sem processar) |
| `fx mv <id> <posição>` | Reordena entre os efeitos da faixa (0 = primeiro) |
| `fx params <id>` | Lista chave, nome, valor, unidade e intervalo de cada parâmetro |
| `fx set <id> <chave> <valor>` | Ajusta um parâmetro, na unidade de `fx params` |
| `fx ir <id> [arquivo.wav]` | Sem arquivo: mostra o IR salvo e se está carregado (e o motivo, se não). Com arquivo: troca o IR (tem undo); arquivo inválido não muda nada |
| `fx resp <id> <taxa> <hz...>` | Ganho em dB da curva de um EQ de bandas, nas frequências dadas |

Tipos:
- `eq`: EQ de 4 bandas do motor (chaves low-*, mid-*-1, mid-*-2, high-*; Hz, dB e Q).
- `eq3`, `eq5` e `eq8`: bandas `b1` a `b3` (`b5` ou `b8`).
- `geq10`, `geq15`, `geq31`: gráfico de 10 oitavas ISO; 15 de dois em dois terços ISO de 31,5 Hz a 20 kHz; 31 terços de oitava de 20 Hz a 20 kHz.
- `comp`, `reverb`, `delay`: parâmetros em `fx params`. Delay: tempo (`length`) de 1 a 2000 ms, sem automação; `filter` (200 a 20000 Hz, 20000 = desligado) é um passa-baixas nas repetições. Reverb: `mix` (0 a 1) grava `wet-level` e `dry-level` juntos; `pre-delay` (0 a 200 ms) atrasa só o som refletido.
- `ir` (gabinete IR): `volume` (-24 a +12 dB), `low-cut` (20 a 1000 Hz), `high-cut` (2000 a 20000 Hz), `mix` (0 a 1). Cortes de 12 dB/oitava, só na saída do IR; no extremo (20 Hz e 20000 Hz) ficam desligados. O IR é um .wav mono ou estéreo de até 20 s, salvo no projeto. Sem IR, ou com IR ausente ou inválido, o som passa limpo e `fx ir` mostra o motivo. Sem IR de terceiros no repositório.
- `drive` (overdrive ou distortion): `drive` (0 a 40 dB), `tone` (500 a 16000 Hz, passa-baixa depois da distorção), `level` (-30 a +6 dB) automatizáveis; `type` (0 overdrive, 1 distortion) com undo, sem automação. Oversampling 4x; a latência vai para o motor (compensação).

Os EQs de bandas têm ainda `out` (ganho de saída, -12 a +12 dB, automatizável; em 0 dB não processa).

Cada banda de `eq3`, `eq5`, `eq8` e dos gráficos tem:
- `bN-freq` (20 a 20000 Hz), `bN-gain` (-12 a +12 dB), `bN-q` (0,1 a 18): automatizáveis.
- `bN-type`: 0 sino, 1 shelf grave, 2 shelf agudo, 3 corta-graves, 4 corta-agudos, 5 notch.
- `bN-slope`: 12, 24 ou 48 dB/oitava (só cortes). Cortes de 24 e 48 usam seções Butterworth: o Q vale só no corte de 12 dB.
- `bN-on`: 0 desligada, 1 ligada.

Gráficos: padrão em sinos nas frequências ISO com Q pela largura da banda, ganho 0 (transparente).

Limites conhecidos:
- Frequência, ganho e Q têm suavização de 20 ms (em passos de 32 amostras). Trocar tipo, inclinação ou ligada faz um crossfade de 10 ms. `fx on|off` é o bypass do motor, sem rampa.
- A curva de resposta (`fx resp`) é a do ajuste atual, não considera a suavização.
- Reverb: usa o algoritmo e os parâmetros do `ReverbPlugin` do motor, em uma classe própria (`engine/DawReverbPlugin.h`, tipo `dawReverb`). O original parava de processar quando um bloco saía quieto, mesmo com eco ainda nos atrasos, e sons de poucos milissegundos perdiam a cauda. A cópia processa sempre.

Separação de stems: clique direito no clipe de áudio na timeline, "Separar Stems" (ou o comando `stems sep`). Precisa do Python com as bibliotecas do separador (Windows, Prompt de Comando):

```bat
python -m pip install --upgrade pip
python -m pip install torch torchaudio demucs==4.1.0 numpy einops beartype rotary-embedding-torch packaging
```

GPU, downloads na primeira separação e licença dos pesos: docs/HANDOFF.md, seção Stems. Testes sem torch nem pesos: `python tests/stems/teste_separar_stems.py` e `python tests/console/teste_stems.py <daw_console> <pasta>`; MIDI: `python tests/console/teste_midi.py <daw_console> <pasta>`.

Testes: `tests/midi_tools_test.cpp` (quantizar, transpor, humanizar, sem motor), `tests/eq_design_test.cpp` (curvas e filtro, sem motor) e `tests/fx_redo_test.py <daw_console> <pasta>` (undo e redo de todos os parâmetros de todos os efeitos, incluindo `ir` e `drive`).

Na interface gráfica, a aba **Plugins** do painel de baixo mostra a cadeia da faixa selecionada. Hoje o **Compressor**, o **EQ 3** e o **EQ 5** têm peça e janela próprias (botão de janela ou duplo clique no cabeçalho); os demais efeitos aparecem como uma peça estreita com o nome. Arraste o botão giratório (Shift = fino), duplo clique volta ao padrão, clique no número para digitar (vírgula decimal). Cada gesto é um passo de desfazer.

## Amp, instrumentos e timbres

- **Amp NAM** (`fx add <faixa> amp`, `fx ir <id> modelo.nam`): carrega modelos `.nam`; a biblioteca da tela é `Documentos/PlayRec DAW/Modelos` (subpasta vira grupo). Sem modelo o som passa limpo. **Gate** é um efeito separado (`fx add <faixa> gate`).
- **Instrumentos** (faixa MIDI): Drum rack, Sampler SFZ ou VST3, pelo menu da faixa, pela peça na aba Plugins ou pela categoria Instrumentos do navegador. Console: `inst escolher <faixa> drum|sfz|nenhum|vst [identificador]`, `inst atual`, `inst pad`, `inst sfz`, `inst set`.
- **Timbres**: a cadeia inteira da faixa (instrumento, efeitos, ordem, ajustes e caminhos de arquivo) salva com nome em `Documentos/PlayRec DAW/Timbres` (`DAW_TIMBRES_DIR` troca a pasta). Na tela: categoria Timbres do navegador, menu "Timbre" da faixa e arrasto para a faixa. Console: `timbre ls|show|preview|apply|save|update|revert|detach|rename|fav|rm`.

Antes de distribuir o app, incluir as licenças MIT (NeuralAmpModelerCore, nlohmann/json) e MPL2 (Eigen).

## Takes e comp

- Toda gravação na timeline vira um take, nomeado "take N" (N cresce por faixa e nunca é reutilizado).
- Gravar sobre um trecho ocupado corta o que havia nele. Antes de cortar, o clipe antigo que ainda não era take (importado, ou gravado antes) vira take. Nada é apagado.
- Um `undo` desfaz a gravação inteira: o take e os cortes.
- Com loop ligado, cada volta vira um take; o comp fica como se cada volta fosse gravada por cima da anterior (a última, mesmo parcial, por cima).
- Se o clipe antigo foi movido, trocado de faixa ou teve notas editadas, o corte guarda um take novo com o conteúdo atual.
- Durante a gravação, `seek`, `tempo`, `loop`, `track rm`, `in`, `out` e `midiin` recusam. Com loop ligado, `rec` exige o transporte parado.
- Takes e trechos persistem em `save`/`open`. `track rm` leva os takes (`undo` restaura). `clip mv` e `clip split` mantêm a ligação ao take.
- `take ls`, `take use`, `take rename` e `take rm` recusam durante a gravação.
- Ferramentas MIDI (`note quantise|transpose|humanise`): uma operação = um desfazer; testes em `tests/midi_tools_test.cpp`.
- Takes MIDI guardam cópia das notas. A gravação MIDI não foi testada (o ambiente de teste não tem dispositivo MIDI).

## Áudio: driver, buffer e latência

- `wasapi`: WASAPI em modo compartilhado. `wasapi-ll`: WASAPI de baixa latência (modo compartilhado com período mínimo, quando a placa suporta). `asio`: só aparece se o app foi compilado com ASIO (ver abaixo).
- Latência: `latency` mostra o que o driver informa, em amostras e em ms (amostras ÷ taxa). Não é medida de ponta a ponta: não inclui o conversor da placa nem o tempo do sistema.
- Buffer e taxa só aceitam valores que a placa diz suportar (`buffer` e `rate` sem número listam). Trocar driver, buffer ou taxa é recusado durante gravação.
- A escolha (driver, placa, buffer e taxa) é salva no ajuste de áudio do motor a cada troca e volta na próxima abertura.
- Os comandos não tocam som: só trocam a placa aberta. Teste de ouvido com fone e volume baixo.

### ASIO (opcional, desligado por padrão)

O repositório não contém os headers ASIO. O JUCE 8.0.13 os distribui sob GPLv3 em `modules/juce_audio_devices/native/asio/`; copiar essa pasta (com o `LICENSE.txt`) para `common/` dentro de uma pasta fora do repositório e apontar o CMake para ela. O JUCE do projeto continua em 8.0.6.

```
cmake -B build -DDAW_ASIO=ON -DDAW_ASIO_SDK_DIR=C:\caminho\asio-sdk
```

Um binário com ASIO só pode ser distribuído nos termos da GPLv3 (ou do acordo proprietário da Steinberg). Sem a opção, o CMake compila sem ASIO e `driver asio` responde que o driver não está disponível.

## Estrutura

- `core/`: tipos e portas, C++ puro (sem JUCE nem Tracktion).
- `engine/`: adaptadores sobre o Tracktion Engine.
- `app/`: console e composição.
- `third_party/`: submódulos (Tracktion Engine v3.2.0, JUCE).

## Interface gráfica (PlayRecDAW)

Build: o target `PlayRecDAW` sai em `build\Release\PlayRecDAW.exe` (ou `build\PlayRecDAW_artefacts\Release\`, conforme o gerador).

Modo snapshot (sem abrir a janela): `PlayRecDAW.exe --snapshot <pasta> --sem-audio` grava os PNGs de todas as cenas (temas, tamanhos, diálogos e telas) e sai com código 0. `--sem-audio` (ou `DAW_NO_AUDIO=1`, que também vale no `daw_console`) não abre nenhum dispositivo. `DAW_SNAPSHOT_SOMENTE=<prefixo>` roda só parte das cenas (algumas dependem do estado deixado pelas anteriores) e `DAW_SNAPSHOT_NAM=<modelo.nam>` gera as cenas do amp com modelo.

Temas: mercurio, espaco, realeza, marinho, royal (JSON embutido em `assets/temas`). A troca é imediata e a escolha fica salva entre execuções. O padrão na primeira execução é `mercurio`.

Atalhos: ver [Atalhos do app](#atalhos-do-app).

Fontes embutidas (SIL OFL, licenças em `assets/fonts`): IBM Plex Sans, Doto e Archivo (instância estática 800, largura 120, gerada de Archivo[wdth,wght]).

Ícone do app: `assets/icon/playrec-256.png` e `playrec-32.png` (símbolo do FolhaLogo com as cores do tema espaco).

Lacunas conhecidas:
- Exportação em MP3 mono vai até 128 kbps (limite do codificador do Windows).
- Diálogo Áudio e MIDI sem medidor de entrada ("Sinal").
- CPU e taxa de amostragem não são lidas do motor (aparecem desativadas/em branco).
- Aviso "Ausente" (plugin faltando) não ligado: não há porta para isso.
- Quantização, seguir cursor, compasso 4/4, piano roll, teclado, navegador e painéis ficam desativados nesta fase.
- MIDI pode ser ligado no diálogo, mas não desligado (o motor só habilita).
- Janela sem barra nativa; título próprio.
- Comparação com o mockup feita por valores de CSS; não há render pixel a pixel do HTML.
