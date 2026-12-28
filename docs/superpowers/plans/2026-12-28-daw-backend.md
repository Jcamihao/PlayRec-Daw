# Backend da base da DAW: plano de implementação

> Execução: superpowers:subagent-driven-development (um subagente por vez, revisor por tarefa, conferência do principal).

**Objetivo:** backend completo da base, operável por console no Windows.
**Arquitetura:** `core` (tipos e portas, C++ puro) ← `engine` (Tracktion) ← `app` (console, composição). O `Edit` do Tracktion é a única fonte da verdade.
**Stack:** C++20, CMake ≥ 3.22, Tracktion Engine v3.2.0, JUCE no commit 19edd538429c93d277bf95b55aaa7e3eb545f951, MSVC (Windows).
**Design:** `docs/superpowers/specs/2026-12-28-daw-base-design.md`

## Restrições globais
- Nenhum código copiado do OpenDaw. Clean Architecture, Clean Code, SOLID.
- `core/` não inclui nada de JUCE nem Tracktion. Só `engine/` e `app/` incluem.
- Sem testes automatizados nesta fase (decisão do dono). Substitui o ciclo TDD.
- WASAPI, sem ASIO. Sem telas. Sem monitoração por software.
- Antes de usar qualquer API do Tracktion/JUCE, ler o header em `third_party/`. Nunca escrever chamada de memória.
- Verificação possível no WSL: `for f in core/**/*.h; do g++ -std=c++20 -fsyntax-only -x c++ -I. $f; done` sem saída. `engine/` e `app/` ficam **não verificados** até compilar no Windows.
- Branch `feature/backend-base` a partir de `develop`. Commits convencionais em português, caminhos explícitos.

## Comportamentos obrigatórios (revisor confere; não há teste)
1. Comando sem projeto aberto devolve erro, não derruba o programa.
2. Gravar sem dispositivo de entrada ou sem faixa armada devolve erro claro.
3. Caminhos com espaço e acento (Windows) funcionam: UTF-8 convertido só em `engine/`.
4. Plugin ausente ao reabrir, ou que falha no scan, não perde o projeto nem derruba o app.
5. Id inexistente (faixa, clipe, nota, cena, plugin), inclusive após desfazer, devolve erro.

## Contrato central (`core/`)
```cpp
namespace daw {
struct Error { std::string message; };
template <class T> class Result;            // T ou Error; ok(), value(), error()
using Status = Result<std::monostate>;

using Id = std::uint64_t;                    // TrackId, ClipId, NoteId, PluginId
struct Seconds { double value; };  struct Beats { double value; };

// Só se constroem válidos: static std::optional<X> from(valor)
class Bpm;      // 20..300
class GainDb;   // -100..+12
class Pan;      // -1..+1
class Pitch;    // 0..127
class Velocity; // 1..127

enum class TrackKind { audio, midi };
enum class Quantisation { none, beat, bar };
enum class CountIn { off, oneBar, twoBars };
struct TrackInfo  { Id id; std::string name; TrackKind kind; GainDb gain; Pan pan; bool mute, solo, armed; };
struct ClipInfo   { Id id; Id track; std::string name; Beats start, length; std::optional<int> scene; };
struct Note       { Id id; Pitch pitch; Beats start, length; Velocity velocity; };
struct PluginDesc { std::string identifier, name; bool instrument; };
struct PluginInfo { Id id; std::string name; };
struct DeviceInfo { std::string name; bool input, midi; };
}
```

Portas, uma por arquivo em `core/ports/`:
```cpp
struct IProject  { Status create(path); Status open(path); Status save(); Status close(); bool hasUnsavedChanges() const; };
struct ITransport{ Status play(); Status stop(); Status record(); Status seek(Seconds); Result<Seconds> position() const;
                   Status setTempo(Bpm); Status setLoop(Beats from, Beats to); Status setLoopEnabled(bool);
                   Status setMetronome(bool); Status setCountIn(CountIn); };
struct IHistory  { Status undo(); Status redo(); };
struct IDevices  { Result<std::vector<DeviceInfo>> list() const; Status selectOutput(name); Status selectInput(name); Status enableMidiInput(name); };
struct ITracks   { Result<Id> add(TrackKind, name); Status remove(Id); Status rename(Id, name); Status move(Id, int index);
                   Status arm(Id, bool); Result<std::vector<TrackInfo>> list() const; };
struct IMixer    { Status setGain(Id, GainDb); Status setPan(Id, Pan); Status setMute(Id, bool); Status setSolo(Id, bool); Status setMasterGain(GainDb); };
struct IClips    { Result<Id> importAudio(Id track, path, Beats at); Result<Id> addMidi(Id track, Beats at, Beats length);
                   Status move(Id, Id track, Beats at); Result<Id> split(Id, Beats at); Status remove(Id);
                   Result<std::vector<ClipInfo>> list() const; };
struct INotes    { Result<Id> add(Id clip, Note); Status update(Id clip, Note); Status remove(Id clip, Id note);
                   Result<std::vector<Note>> list(Id clip) const; };
struct IPlugins  { Result<std::vector<PluginDesc>> scan(); Result<Id> load(Id track, identifier); Status remove(Id);
                   Status showWindow(Id); Result<std::vector<PluginInfo>> list(Id track) const; };
struct ISession  { Status ensureScenes(int count); Result<Id> addMidiClip(Id track, int scene, Beats length);
                   Result<Id> importAudio(Id track, int scene, path); Status launchClip(Id track, int scene);
                   Status launchScene(int scene); Status stopTrack(Id); Status stopAll(); Status setQuantisation(Quantisation); };
struct IExporter { Status exportWav(path); };
struct IChangeListener { void projectChanged(); };   // registrado via IProject::addListener / removeListener
```
(`path` = `std::filesystem::path`; `name`/`identifier` = `const std::string&` em UTF-8. Todas as portas têm destrutor virtual.)

## Tarefas
Cada tarefa de motor entrega: adaptador em `engine/`, comandos de console em `app/commands/<area>.cpp`, linha no `README.md` por comando, verificação do `core`, commit.

### Task 1: Esqueleto

Criar `CMakeLists.txt`, `.gitignore` (`build/`), `README.md` (requisitos e passos no Windows: `git clone --recurse-submodules`, `cmake -B build`, `cmake --build build --config Release`). Submódulos HTTPS `third_party/tracktion_engine` (tag v3.2.0, sem recursão: o JUCE dele usa SSH) e `third_party/JUCE` (commit acima). Alvos: `daw_core` (interface), `daw_engine` (estático), `daw_console`. Commit `chore: esqueleto do projeto`.
### Task 2: Contrato

Todos os tipos e portas acima em `core/`. Verificação com g++. Commit `feat(core): tipos e portas`.
### Task 3: Projeto, transporte, histórico, dispositivos

`engine/EngineContext` (dono de `tracktion::Engine` e do `Edit` atual, compartilhado pelos adaptadores), `TracktionProject`, `TracktionTransport`, `TracktionHistory`, `TracktionDevices`. `app/CommandRegistry` (`add(nome, ajuda, handler)`, lê linhas, roda o loop de mensagens do JUCE, stdin em outra thread). Comandos: `new open save close play stop rec seek pos tempo loop click countin undo redo devices out in midiin quit`.
### Task 4: Faixas e mixer

`TracktionTracks`, `TracktionMixer`. Comandos: `track add|rm|rename|move|arm|ls`, `gain pan mute solo master`. Faixa MIDI e de áudio são `AudioTrack`; o tipo fica em propriedade própria no estado da faixa.
### Task 5: Clipes, notas, gravação

`TracktionClips`, `TracktionNotes`; gravação liga a entrada às faixas armadas. Comandos: `clip import|midi|mv|split|rm|ls`, `note add|set|rm|ls`.
### Task 6: VST3

`TracktionPlugins`; hospedagem VST3 habilitada no CMake; janela do plugin via `UIBehaviour` do Tracktion. Comandos: `plugin scan|load|rm|show|ls`.
### Task 7: Session view

`TracktionSession` sobre `ClipSlot`, `SceneList`, `LaunchHandle`, `LaunchQuantisation`. Comandos: `scene count`, `slot midi|import`, `launch clip|scene`, `stop track|all`, `quantize`.
### Task 8: Exportar e fechar

`TracktionExporter` (`Renderer::renderToFile`, só a timeline), comando `export`. Atualizar `docs/HANDOFF.md` com a lista "NÃO verificado" e o roteiro de conferência no Windows ("Pronto quando" do design). Commit `feat(engine): exportar WAV`.
