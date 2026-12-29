# DAW

Base de DAW em C++ (Tracktion Engine + JUCE), Windows com WASAPI.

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
cmake -B build
cmake --build build --config Release
```

O `git submodule update --init` não usa `--recursive`: o JUCE dentro do Tracktion usa SSH e não é necessário, pois o projeto usa `third_party/JUCE` direto.

## Comandos

Rodar `daw_console`. Aspas em nomes e caminhos com espaço. Cada comando responde `ok` ou `erro: ...`.

| Comando | O que faz |
| --- | --- |
| `help` | Lista os comandos |
| `new <arquivo>` | Cria projeto (não sobrescreve) |
| `open <arquivo>` | Abre projeto |
| `save` | Salva o projeto |
| `close` | Fecha o projeto |
| `play` | Toca |
| `stop` | Para o transporte e os slots; o próximo `play` toca a timeline |
| `rec` | Grava nas faixas armadas: áudio pela entrada escolhida com `in`, MIDI pelas entradas ativas (`midiin`). Sem monitoração do áudio por software |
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
| `clip ls` | Lista os clipes da timeline e dos slots (com a cena e a cor própria, se houver) |
| `note add <clipe> <altura> <início> <duração> [velocidade]` | Cria nota (início relativo ao clipe; velocidade padrão 100) |
| `note set <clipe> <nota> <altura> <início> <duração> <velocidade>` | Altera a nota |
| `note rm <clipe> <nota>` | Apaga a nota |
| `note ls <clipe>` | Lista as notas |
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
| `export <arquivo.wav>` | Exporta a timeline em WAV 24 bits (sem os slots; não sobrescreve; transporte parado) |
| `undo` | Desfaz |
| `redo` | Refaz |
| `devices` | Lista dispositivos de áudio e entradas MIDI |
| `out <nome>` | Escolhe a saída de áudio |
| `in <nome>` | Escolhe a entrada de áudio |
| `midiin <nome>` | Ativa uma entrada MIDI |
| `quit` | Sai |
| `new!`, `open!`, `close!`, `quit!` | Igual, descartando alterações não salvas |

Com alterações não salvas, `new`, `open`, `close` e `quit` recusam. Fim da entrada (EOF; Ctrl+Z+Enter no Windows) sai mesmo assim, com aviso em stderr. Durante a gravação, `save`, `undo` e `redo` recusam e o projeto conta como não salvo. `export` recusa enquanto um áudio está sendo preparado; repita o comando.

## Estrutura

- `core/`: tipos e portas, C++ puro (sem JUCE nem Tracktion).
- `engine/`: adaptadores sobre o Tracktion Engine.
- `app/`: console e composição.
- `third_party/`: submódulos (Tracktion Engine v3.2.0, JUCE).
