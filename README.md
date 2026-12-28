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
| `close` | Fecha o projeto sem salvar |
| `play` | Toca |
| `stop` | Para |
| `rec` | Grava nas faixas armadas |
| `seek <segundos>` | Move a posição |
| `pos` | Mostra a posição em segundos |
| `tempo <bpm>` | Define o andamento (20 a 999) |
| `loop <inicio> <fim>` | Define o loop em tempos |
| `loop on\|off` | Liga ou desliga o loop |
| `click on\|off` | Metrônomo |
| `countin off\|1\|2` | Contagem antes de gravar, em compassos |
| `undo` | Desfaz |
| `redo` | Refaz |
| `devices` | Lista dispositivos de áudio e entradas MIDI |
| `out <nome>` | Escolhe a saída de áudio |
| `in <nome>` | Escolhe a entrada de áudio |
| `midiin <nome>` | Ativa uma entrada MIDI |
| `quit` | Sai sem salvar |

## Estrutura

- `core/`: tipos e portas, C++ puro (sem JUCE nem Tracktion).
- `engine/`: adaptadores sobre o Tracktion Engine.
- `app/`: console e composição.
- `third_party/`: submódulos (Tracktion Engine v3.2.0, JUCE).
