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

## Estrutura

- `core/`: tipos e portas, C++ puro (sem JUCE nem Tracktion).
- `engine/`: adaptadores sobre o Tracktion Engine.
- `app/`: console e composição.
- `third_party/`: submódulos (Tracktion Engine v3.2.0, JUCE).
