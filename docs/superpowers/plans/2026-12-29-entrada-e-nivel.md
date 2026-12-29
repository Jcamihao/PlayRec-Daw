# Plano — canal de entrada por faixa e nível/pico (feat/entrada-e-nivel)

Item 1 da ordem de `docs/PROMPT-CONTINUAR.md`. Backend apenas: portas do core, engine e console. Os medidores aparecem nas telas (fases 2 e 3 de `2026-12-29-telas.md`), que usam a porta nova.

## A. Canal de entrada por faixa (roadmap fase 21)

Hoje: todas as faixas de áudio armadas gravam a entrada padrão; todas as MIDI recebem todos os MIDI ativos. Passa a valer:

- `TrackInfo.input` (`std::optional<std::string>`): nome do dispositivo como em `devices`; `nullopt` = padrão (áudio: entrada padrão; MIDI: todos os ativos).
- `ITracks::setInput(Id, std::optional<std::string>)`: só faixa de áudio/MIDI (grupo → erro). Valida: o nome tem de existir na lista de entradas do tipo da faixa (erro `entrada não encontrada: <nome>`). Persiste na propriedade `dawInput` do estado da faixa (entra no undo, como a cor).
- Roteamento (`engine/RecordingInputs.cpp`): faixa armada com `dawInput` ligada recebe só esse dispositivo; sem `dawInput`, comportamento atual. Dispositivo pedido ausente na hora de armar → erro nominal ("a faixa <nome> não encontrou a entrada <dispositivo>").
- Console: `track in <id> <nome>` e `track in <id> padrao`; `track ls` mostra ` entrada "<nome>"` quando definida.

## B. Nível e pico (roadmap fase 7, medidores)

- `core/LevelInfo.h`: `struct LevelInfo { Id track; GainDb level; GainDb peak; }` — valor atual e maior pico desde o último reset (design: "leitura de nível e pico em todo medidor"; clicar zera o pico).
- `core/ports/ILevels.h`: `levels()` devolve uma linha por faixa de áudio/MIDI, grupo (silencioso até o motor medir submix) e master; `resetPeak(Id)` zera o pico de uma faixa ou do master; `masterId()` dá o id do master.
- Motor: medidor do Tracktion. Cada `AudioTrack` tem `LevelMeterPlugin` com `LevelMeasurer`; o master, `EditPlaybackContext::masterLevels` (só com contexto de reprodução ativo — medidor se mexe é com o transporte tocando, como em qualquer DAW). `engine/TracktionLevels` mantém um `LevelMeasurer::Client` por faixa (registro sob demanda, `WeakReference` no measurer para não pendurar), faz a média L/R em dB e guarda o pico até `resetPeak`. Faixa MIDI: sem áudio, usa o nível MIDI (atividade).
- Plugin do medidor criado junto da faixa em `track add`; projeto aberto sem medidor ganha um ao abrir, sem marcar alteração.
- Console: `level ls` (nível e pico em dB por faixa e master) e `level reset <id|master>`.

## Arquivos

| Camada | Arquivos |
|---|---|
| core | `TrackInfo.h` (+input), `ports/ITracks.h` (+setInput), `LevelInfo.h` (novo), `ports/ILevels.h` (novo) |
| engine | `Tracks.h` (dawInput), `TracktionTracks.{h,cpp}`, `RecordingInputs.cpp`, `TracktionLevels.{h,cpp}` (novo), `Backend.{h,cpp}`, `TracktionProject.cpp` (garantir medidor ao abrir) |
| app | `commands/tracks.cpp` (`track in`), `commands/levels.cpp` (novo), `Commands.h`, `main.cpp` |
| docs | `README.md` (comandos), handoff |

## Pronto quando

- `g++ -fsyntax-only` verde em todo arquivo tocado (WSL).
- Build MSVC Release sem erro no Windows (clone `C:\Users\johnm\dev\myDAW`, via cmd.exe daqui).
- Console no Windows: `new`, `track add`, `track in` com nome válido/inválido, `track ls`, `level ls` antes e durante `play`, `level reset`; nada derruba o app; `save`/`open` preservam a entrada escolhida.
- Sem regressão nos comandos existentes.
