#include "engine/TracktionTracks.h"

#include "engine/Tracks.h"

#include <algorithm>

namespace daw {
namespace {
// Propriedades próprias no estado da faixa; salvas junto com o projeto.
const juce::Identifier kindProperty{"dawKind"};
const juce::Identifier armedProperty{"dawArmed"};
const juce::String midiKind{"midi"};

TrackKind kindOf(const tracktion::AudioTrack& track)
{
    return track.state[kindProperty].toString() == midiKind ? TrackKind::midi : TrackKind::audio;
}

// Valores fora da faixa (arquivo editado à mão) são limitados; NaN vira 0.
GainDb gainOf(tracktion::AudioTrack& track)
{
    auto* plugin = track.getVolumePlugin();
    const double db = plugin != nullptr ? plugin->getVolumeDb() : 0.0;
    return GainDb::from(std::clamp(db, -100.0, 6.0)).value_or(*GainDb::from(0.0));
}

Pan panOf(tracktion::AudioTrack& track)
{
    auto* plugin = track.getVolumePlugin();
    const double pan = plugin != nullptr ? plugin->getPan() : 0.0;
    return Pan::from(std::clamp(pan, -1.0, 1.0)).value_or(*Pan::from(0.0));
}

TrackInfo describe(tracktion::AudioTrack& track)
{
    return TrackInfo{track.itemID.getRawID(),
                     toUtf8(track.getName()),
                     kindOf(track),
                     gainOf(track),
                     panOf(track),
                     track.isMuted(false),
                     track.isSolo(false),
                     static_cast<bool>(track.state[armedProperty])};
}

// moveTrack só posiciona com segurança "depois de outra faixa": para ir ao topo,
// move para depois da primeira e então passa a primeira para depois dela.
void moveToIndex(tracktion::Edit& edit, tracktion::AudioTrack& track,
                 juce::Array<tracktion::AudioTrack*> others, int index)
{
    const auto after = [](const tracktion::AudioTrack& preceding) {
        return tracktion::TrackInsertPoint(tracktion::EditItemID(), preceding.itemID);
    };
    if (index > 0) {
        edit.moveTrack(&track, after(*others[index - 1]));
        return;
    }
    auto* first = others.getFirst();
    edit.moveTrack(&track, after(*first));
    edit.moveTrack(first, after(track));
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
        if (!name.empty()) {
            track->setName(toJuceString(name));
        }
        if (kind == TrackKind::midi) {
            track->state.setProperty(kindProperty, midiKind, &edit.getUndoManager());
        }
        return Id{track->itemID.getRawID()};
    });
}

Status TracktionTracks::remove(Id id)
{
    return withTrack(context_, id, [this](tracktion::Edit& edit, tracktion::AudioTrack& track) {
        context_.beginChange(edit);
        edit.deleteTrack(&track);
        return success();
    });
}

Status TracktionTracks::rename(Id id, const std::string& name)
{
    return withTrack(context_, id, [this, &name](tracktion::Edit& edit, tracktion::AudioTrack& track) -> Status {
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
    return withTrack(context_, id, [this, index](tracktion::Edit& edit, tracktion::AudioTrack& track) -> Status {
        auto others = tracktion::getAudioTracks(edit);
        const int current = others.indexOf(&track);
        others.remove(current);
        if (index < 0 || index > others.size()) {
            return Error{"posição inválida"};
        }
        if (index != current) {
            context_.beginChange(edit);
            moveToIndex(edit, track, others, index);
        }
        return success();
    });
}

Status TracktionTracks::arm(Id id, bool armed)
{
    return withTrack(context_, id, [this, armed](tracktion::Edit&, tracktion::AudioTrack& track) {
        context_.markChanged();  // armar não entra no undo
        track.state.setProperty(armedProperty, armed, nullptr);
        context_.notifyListeners();  // sem UndoManager não há aviso automático
        return success();
    });
}

Result<std::vector<TrackInfo>> TracktionTracks::list() const
{
    return context_.withEdit([](tracktion::Edit& edit) -> Result<std::vector<TrackInfo>> {
        std::vector<TrackInfo> tracks;
        for (auto* track : tracktion::getAudioTracks(edit)) {
            tracks.push_back(describe(*track));
        }
        return tracks;
    });
}
}  // namespace daw
