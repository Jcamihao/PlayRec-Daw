#include "engine/TracktionTracks.h"

#include "engine/Colours.h"
#include "engine/RecordingInputs.h"
#include "engine/Tracks.h"
#include "engine/TracktionMonitor.h"

#include <algorithm>

namespace daw {
namespace {
// Valores fora da faixa (arquivo editado à mão) são limitados; NaN vira 0.
GainDb gainOf(tracktion::Track& track)
{
    auto* plugin = volumePluginOf(track);
    const double db = plugin != nullptr ? plugin->getVolumeDb() : 0.0;
    return GainDb::from(std::clamp(db, -100.0, 6.0)).value_or(*GainDb::from(0.0));
}

Pan panOf(tracktion::Track& track)
{
    auto* plugin = volumePluginOf(track);
    const double pan = plugin != nullptr ? plugin->getPan() : 0.0;
    return Pan::from(std::clamp(pan, -1.0, 1.0)).value_or(*Pan::from(0.0));
}

// Ícone do item: id do catálogo, guardado como texto no estado (vai para o projeto e tem undo).
const juce::Identifier iconProperty{"dawIcon"};

std::optional<std::string> iconOf(const juce::ValueTree& state)
{
    const auto id = toUtf8(state.getProperty(iconProperty).toString());
    return id.empty() ? std::nullopt : std::optional<std::string>{id};
}

TrackInfo describe(tracktion::Track& track, std::optional<Id> group)
{
    return TrackInfo{track.itemID.getRawID(),
                     toUtf8(track.getName()),
                     kindOf(track),
                     gainOf(track),
                     panOf(track),
                     track.isMuted(false),
                     track.isSolo(false),
                     isArmed(track),
                     group,
                     colourOf(track.state),
                     inputOf(track),
                     monitorOf(track),
                     iconOf(track.state),
                     toUtf8(track.state.getProperty(juce::Identifier{"dawStem"}).toString())};
}

// Ordem de árvore: cada faixa seguida dos membros, se for grupo.
void appendTracks(tracktion::Edit& edit, tracktion::Track* parent, std::optional<Id> group,
                  std::vector<TrackInfo>& tracks)
{
    for (auto* track : siblingsOf(edit, parent)) {
        tracks.push_back(describe(*track, group));
        if (track->isFolderTrack()) {
            appendTracks(edit, track, track->itemID.getRawID(), tracks);
        }
    }
}
}  // namespace

Result<Id> TracktionTracks::add(TrackKind kind, const std::string& name)
{
    return context_.withEdit([this, kind, &name](tracktion::Edit& edit) -> Result<Id> {
        context_.beginChange(edit);
        const auto track = edit.insertNewAudioTrack(tracktion::TrackInsertPoint::getEndOfTracks(edit), nullptr);
        if (track == nullptr) {
            return Error{"não foi possível criar a faixa (limite atingido?)"};
        }
        // O nó de slots é criado com undo na primeira vez que alguém o pede. Criá-lo aqui, dentro do add,
        // evita que uma leitura (clip ls) faça isso depois e ponha um desfazer invisível por cima do último.
        track->getClipSlotList();
        if (!name.empty()) {
            track->setName(toJuceString(name));
        }
        if (kind == TrackKind::midi) {
            track->state.setProperty(kindProperty, midiKind, &edit.getUndoManager());
        } else {
            ensureMonitorPlugin(edit, *track, &edit.getUndoManager());
        }
        return Id{track->itemID.getRawID()};
    });
}

Status TracktionTracks::addForInputs(const std::vector<ChannelTrack>& tracks)
{
    return context_.withEdit([this, &tracks](tracktion::Edit& edit) -> Status {
        const auto idle = checkNotRecording(edit);
        if (!idle.ok()) {
            return idle;
        }
        context_.beginChange(edit);
        auto& undo = edit.getUndoManager();
        for (const auto& wanted : tracks) {
            const auto track = edit.insertNewAudioTrack(tracktion::TrackInsertPoint::getEndOfTracks(edit), nullptr);
            if (track == nullptr) {
                return Error{"não foi possível criar todas as faixas (limite atingido?)"};
            }
            track->getClipSlotList();  // ver add()
            track->setName(toJuceString(wanted.name));
            track->state.setProperty(inputProperty, toJuceString(wanted.input), &undo);
            if (wanted.colour) {
                writeColour(track->state, wanted.colour, undo);
            }
            ensureMonitorPlugin(edit, *track, &undo);  // o monitor continua off
        }
        context_.notifyListeners();
        return success();
    });
}

Status TracktionTracks::remove(Id id)
{
    return withAnyTrack(context_, id, [this](tracktion::Edit& edit, tracktion::Track& track) -> Status {
        const auto idle = checkNotRecording(edit);  // sem a faixa, o motor apagaria o arquivo gravado
        if (!idle.ok()) {
            return idle;
        }
        context_.beginChange(edit);
        edit.deleteTrack(&track);  // grupo: as faixas dentro vão junto, num só undo
        return success();
    });
}

Status TracktionTracks::removeAll(const std::vector<Id>& ids)
{
    return context_.withEdit([this, &ids](tracktion::Edit& edit) -> Status {
        const auto idle = checkNotRecording(edit);
        if (!idle.ok()) {
            return idle;
        }
        // Valida tudo antes: ou saem todas, ou nenhuma.
        for (const auto id : ids) {
            if (findAnyTrack(edit, id) == nullptr) {
                return Error{"faixa não encontrada"};
            }
        }
        if (ids.empty()) {
            return success();
        }
        context_.beginChange(edit);
        for (const auto id : ids) {
            if (auto* track = findAnyTrack(edit, id)) {  // pode já ter saído junto com o grupo
                edit.deleteTrack(track);
            }
        }
        return success();
    });
}

Status TracktionTracks::rename(Id id, const std::string& name)
{
    return withAnyTrack(context_, id, [this, &name](tracktion::Edit& edit, tracktion::Track& track) -> Status {
        if (name.empty()) {
            return Error{"nome vazio"};
        }
        context_.beginChange(edit);
        track.setName(toJuceString(name));
        return success();
    });
}

Status TracktionTracks::move(Id id, int index)
{
    return withAnyTrack(context_, id, [this, index](tracktion::Edit& edit, tracktion::Track& track) -> Status {
        // Posição entre os irmãos do mesmo nível: não troca de grupo.
        const auto parent = track.getParentTrack();
        const int count = siblingsOf(edit, parent).size();
        if (index < 0 || index >= count) {
            return Error{"posição inválida"};
        }
        if (index != siblingsOf(edit, parent).indexOf(&track)) {
            context_.beginChange(edit);
            placeTrack(edit, track, parent, index);
        }
        return success();
    });
}

Status TracktionTracks::arm(Id id, bool armed)
{
    return withAnyTrack(context_, id, [this, armed](tracktion::Edit& edit, tracktion::Track& track) -> Status {
        if (track.isFolderTrack()) {
            return Error{"grupo não pode ser armado; arme uma faixa dentro dele"};
        }
        context_.markChanged();  // armar não entra no undo
        track.state.setProperty(armedProperty, armed, nullptr);
        const auto connected = connectArmedInputs(edit);
        edit.restartPlayback();  // MIDI ao vivo na faixa armada, antes de gravar
        context_.notifyListeners();  // sem UndoManager não há aviso automático
        return connected;
    });
}

Status TracktionTracks::setColour(Id id, std::optional<Colour> colour)
{
    return withAnyTrack(context_, id, [this, colour](tracktion::Edit& edit, tracktion::Track& track) {
        context_.beginChange(edit);
        writeColour(track.state, colour, edit.getUndoManager());
        return success();
    });
}

Status TracktionTracks::setIcon(Id id, std::optional<std::string> icon)
{
    return withAnyTrack(context_, id, [this, &icon](tracktion::Edit& edit, tracktion::Track& track) {
        context_.beginChange(edit);
        if (icon) {
            track.state.setProperty(iconProperty, toJuceString(*icon), &edit.getUndoManager());
        } else {
            track.state.removeProperty(iconProperty, &edit.getUndoManager());
        }
        context_.notifyListeners();
        return success();
    });
}

Status TracktionTracks::setInput(Id id, std::optional<std::string> device)
{
    return withAnyTrack(context_, id, [this, &device](tracktion::Edit& edit, tracktion::Track& track) -> Status {
        if (track.isFolderTrack()) {
            return Error{"grupo não tem entrada; escolha em cada faixa"};
        }
        if (device && !device->empty() && kindOf(track) != TrackKind::midi) {
            const auto channels = inputChannelNames(edit.engine);
            const auto choice = parseInput(*device, channels);
            if (!choice) {
                std::string list;
                for (const auto& channel : inputChannelsOf(channels)) {
                    list += (list.empty() ? "" : " | ") + channel.label;
                }
                return Error{"entrada não encontrada: " + *device +
                             (list.empty() ? std::string{" (nenhuma entrada disponível)"} : " (use: " + list + ")")};
            }
            for (auto* other : tracktion::getAudioTracks(edit)) {
                const auto theirs = inputOf(*other);
                if (other == &track || !theirs || kindOf(*other) == TrackKind::midi) {
                    continue;
                }
                if (const auto used = parseInput(*theirs, channels); used && inputsClash(*choice, *used)) {
                    return Error{"a faixa \"" + toUtf8(other->getName()) + "\" usa " + inputKey(*used) +
                                 ": o mesmo par não pode ser mono e estéreo ao mesmo tempo"};
                }
            }
            device = inputKey(*choice);
        } else if (device && !device->empty()) {
            const auto names = inputDeviceNames(edit.engine, true);
            const auto wanted = toJuceString(*device);
            const auto found = std::any_of(names.begin(), names.end(),
                                           [&wanted](const std::string& name) {
                                               return toJuceString(name).equalsIgnoreCase(wanted);
                                           });
            if (!found) {
                std::string list;
                for (const auto& name : names) {
                    list += (list.empty() ? "" : " | ") + name;
                }
                return Error{"entrada não encontrada: " + *device +
                             (list.empty() ? std::string{" (nenhuma entrada disponível)"}
                                           : " (use: " + list + ")")};
            }
        } else {
            device = std::nullopt;
        }
        context_.beginChange(edit);
        track.state.setProperty(inputProperty, device ? toJuceString(*device) : juce::String{},
                                &edit.getUndoManager());
        const auto connected = connectArmedInputs(edit);  // vale já para a gravação
        edit.restartPlayback();
        context_.notifyListeners();
        return connected;
    });
}

Status TracktionTracks::setMonitor(Id id, MonitorMode mode)
{
    return withAnyTrack(context_, id, [this, mode](tracktion::Edit& edit, tracktion::Track& track) -> Status {
        if (track.isFolderTrack()) {
            return Error{"grupo não tem monitor; escolha em cada faixa"};
        }
        context_.beginChange(edit);
        track.state.setProperty(monitorProperty, monitorName(mode), &edit.getUndoManager());
        context_.notifyListeners();
        return success();
    });
}

Result<std::vector<TrackInfo>> TracktionTracks::list() const
{
    return context_.withEdit([](tracktion::Edit& edit) -> Result<std::vector<TrackInfo>> {
        std::vector<TrackInfo> tracks;
        appendTracks(edit, nullptr, std::nullopt, tracks);
        return tracks;
    });
}
}  // namespace daw
