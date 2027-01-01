#include "engine/TracktionClipboard.h"

#include "core/CopyName.h"
#include "engine/Clips.h"
#include "engine/EngineContext.h"
#include "engine/Takes.h"
#include "engine/Tracks.h"

#include <algorithm>
#include <map>
#include <optional>

namespace daw {
namespace {
using ClipItem = TracktionClipboard::ClipItem;

// Cópia dos clipes pedidos, relativa ao primeiro no tempo e à faixa mais de cima.
struct Picked {
    std::vector<ClipItem> items;
    std::vector<tracktion::Clip*> clips;
    int topTrack = 0;       // índice da faixa mais de cima
    double firstBeats = 0;  // início do primeiro
    double endBeats = 0;    // fim do último
};

Result<Picked> pick(tracktion::Edit& edit, const std::vector<Id>& ids)
{
    Picked picked;
    const auto tracks = tracktion::getAudioTracks(edit);
    std::vector<int> index;
    std::vector<double> starts;
    for (const auto id : ids) {
        auto* clip = findClip(edit, id);
        if (clip == nullptr) {
            return Error{"clipe não encontrado"};
        }
        if (clip->getClipSlot() != nullptr) {
            return Error{"clipe de slot não entra na área de transferência"};
        }
        auto* track = dynamic_cast<tracktion::AudioTrack*>(clip->getParent());
        if (track == nullptr) {
            return Error{"o clipe não está na timeline"};
        }
        if (!clip->isMidi() && dynamic_cast<tracktion::AudioClipBase*>(clip) == nullptr) {
            return Error{"só clipe de áudio ou MIDI entra na área de transferência"};
        }
        const auto time = clip->getPosition().time;
        picked.clips.push_back(clip);
        picked.items.push_back({clip->state.createCopy(), 0, 0.0, time.getLength().inSeconds(), clip->isMidi()});
        index.push_back(tracks.indexOf(track));
        starts.push_back(toBeats(edit, time.getStart()).value);
        const double end = toBeats(edit, time.getEnd()).value;
        picked.endBeats = picked.items.size() == 1 ? end : std::max(picked.endBeats, end);
    }
    if (picked.items.empty()) {
        return Error{"selecione um clipe"};
    }
    picked.topTrack = *std::min_element(index.begin(), index.end());
    picked.firstBeats = *std::min_element(starts.begin(), starts.end());
    for (std::size_t i = 0; i < picked.items.size(); ++i) {
        picked.items[i].trackOffset = index[i] - picked.topTrack;
        picked.items[i].beats = starts[i] - picked.firstBeats;
    }
    return picked;
}

template <class Visit>
void visitTree(juce::ValueTree node, Visit& visit)
{
    visit(node);
    for (int index = 0; index < node.getNumChildren(); ++index) {
        visitTree(node.getChild(index), visit);
    }
}

// Takes são guardados por id no estado da faixa; a cópia ganha ids novos e os clipes apontam para eles.
// Clipe que apontava para take que não veio com a cópia perde a referência e fica só como áudio.
void renewTakeIds(tracktion::Edit& edit, juce::ValueTree& state)
{
    std::map<juce::int64, juce::int64> renamed;
    const auto takes = state.getChildWithName(takesType);
    for (int index = 0; index < takes.getNumChildren(); ++index) {
        auto node = takes.getChild(index);
        const auto fresh = static_cast<juce::int64>(edit.createNewItemID().getRawID());
        renamed[static_cast<juce::int64>(node.getProperty(takeIdProperty))] = fresh;
        node.setProperty(takeIdProperty, fresh, nullptr);
    }
    const auto relink = [&renamed](juce::ValueTree& node) {
        if (!node.hasProperty(clipTakeProperty)) {
            return;
        }
        const auto found = renamed.find(static_cast<juce::int64>(node.getProperty(clipTakeProperty)));
        if (found != renamed.end()) {
            node.setProperty(clipTakeProperty, found->second, nullptr);
        } else {
            node.removeProperty(clipTakeProperty, nullptr);
        }
    };
    visitTree(state, relink);
}

// Cola os clipes com o primeiro em `at` na faixa `top`; o que estava embaixo sai.
Result<std::vector<Id>> insertClips(tracktion::Edit& edit, EngineContext& context, const std::vector<ClipItem>& items, int top,
                                    double at)
{
    const auto tracks = tracktion::getAudioTracks(edit);
    struct Target {
        tracktion::AudioTrack* track;
        tracktion::TimeRange range;
    };
    std::vector<Target> targets;
    for (const auto& item : items) {
        const int index = top + item.trackOffset;
        if (index < 0 || index >= tracks.size()) {
            return Error{kPasteKindMismatch};
        }
        auto* track = tracks[index];
        const auto kind = item.midi ? TrackKind::midi : TrackKind::audio;
        if (!findTrackOfKind(edit, track->itemID.getRawID(), kind).ok()) {
            return Error{kPasteKindMismatch};
        }
        const auto start = toTime(edit, Beats{at + item.beats});
        const auto end = start + tracktion::TimeDuration::fromSeconds(item.seconds);
        if (!fitsInEdit(end)) {
            return Error{"o clipe passa do limite do projeto (48 h)"};
        }
        targets.push_back({track, {start, end}});
    }
    reserveItemIds(edit);
    context.beginChange(edit);
    // primeiro abre todos os vãos: um colado não pode apagar o outro
    for (const auto& target : targets) {
        tracktion::deleteRegion(static_cast<tracktion::ClipOwner&>(*target.track), target.range);
    }
    std::vector<Id> created;
    for (std::size_t i = 0; i < items.size(); ++i) {
        auto state = items[i].state.createCopy();
        tracktion::EditItemID::remapIDs(state, nullptr, edit, nullptr);
        state.removeProperty(clipTakeProperty, nullptr);  // o take continua na faixa de origem
        auto* clip = targets[i].track->insertClipWithState(state);
        if (clip == nullptr) {
            return Error{"não foi possível colar o clipe"};
        }
        clip->setStart(targets[i].range.getStart(), false, true);
        created.push_back(clip->itemID.getRawID());
    }
    return created;
}

// Insere cópias de faixa depois de `after` (nullptr = fim da lista). Devolve os ids novos.
std::vector<Id> insertTracks(tracktion::Edit& edit, const std::vector<juce::ValueTree>& sources, tracktion::Track* after)
{
    std::vector<std::string> taken;
    for (auto* track : tracktion::getAllTracks(edit)) {
        taken.push_back(track->getName().toStdString());
    }
    if (after == nullptr) {
        for (auto* track : tracktion::getTopLevelTracks(edit)) {
            if (track->isAudioTrack() || track->isFolderTrack()) {
                after = track;
            }
        }
    }
    auto parent = after != nullptr ? after->state.getParent() : edit.state;
    int index = after != nullptr ? parent.indexOf(after->state) + 1 : -1;
    std::vector<Id> created;
    for (const auto& source : sources) {
        auto state = source.createCopy();
        tracktion::EditItemID::remapIDs(state, nullptr, edit, nullptr);
        renewTakeIds(edit, state);
        const auto name = copyName(state.getProperty(tracktion::IDs::name).toString().toStdString(), taken);
        taken.push_back(name);
        state.setProperty(tracktion::IDs::name, juce::String::fromUTF8(name.c_str()), nullptr);
        state.setProperty(armedProperty, false, nullptr);
        state.removeProperty(monitorProperty, nullptr);  // como o armar: a cópia não dobra a entrada ao vivo
        parent.addChild(state, index, &edit.getUndoManager());
        index = index < 0 ? -1 : index + 1;
        // Mesmo motivo do track add: o nó de slots nasce nesta colagem, não numa leitura posterior.
        for (auto* track : tracktion::getAudioTracks(edit)) {
            if (track->state == state) {
                track->getClipSlotList();
                created.push_back(track->itemID.getRawID());
            }
        }
    }
    return created;
}

Result<std::vector<juce::ValueTree>> trackStates(tracktion::Edit& edit, const std::vector<Id>& ids)
{
    std::vector<juce::ValueTree> states;
    for (const auto id : ids) {
        const auto found = findAudioTrack(edit, id);
        if (!found.ok()) {
            return found.error();
        }
        found.value()->flushStateToValueTree();
        states.push_back(found.value()->state.createCopy());
    }
    if (states.empty()) {
        return Error{"selecione uma faixa"};
    }
    return states;
}
}  // namespace

Result<ClipboardKind> TracktionClipboard::kind() const
{
    return kind_;
}

Status TracktionClipboard::copyClips(const std::vector<Id>& ids)
{
    return context_.withEdit([this, &ids](tracktion::Edit& edit) -> Status {
        auto picked = pick(edit, ids);
        if (!picked.ok()) {
            return picked.error();
        }
        clips_ = picked.value().items;
        tracks_.clear();
        kind_ = ClipboardKind::clip;
        return success();
    });
}

Status TracktionClipboard::cutClips(const std::vector<Id>& ids)
{
    return context_.withEdit([this, &ids](tracktion::Edit& edit) -> Status {
        const auto idle = checkNotRecording(edit);
        if (!idle.ok()) {
            return idle;
        }
        auto picked = pick(edit, ids);
        if (!picked.ok()) {
            return picked.error();
        }
        for (const auto& item : picked.value().items) {
            if (item.midi) {
                return Error{"só clipe de áudio pode ser recortado"};
            }
        }
        clips_ = picked.value().items;
        tracks_.clear();
        kind_ = ClipboardKind::clip;
        reserveItemIds(edit);
        context_.beginChange(edit);
        for (auto* clip : picked.value().clips) {
            clip->removeFromParent();  // o arquivo de áudio continua no disco
        }
        return success();
    });
}

Status TracktionClipboard::copyTracks(const std::vector<Id>& ids)
{
    return context_.withEdit([this, &ids](tracktion::Edit& edit) -> Status {
        auto states = trackStates(edit, ids);
        if (!states.ok()) {
            return states.error();
        }
        tracks_ = states.value();
        clips_.clear();
        kind_ = ClipboardKind::track;
        return success();
    });
}

Result<std::vector<Id>> TracktionClipboard::pasteClips(Id trackId, Beats at)
{
    return context_.withEdit([this, trackId, at](tracktion::Edit& edit) -> Result<std::vector<Id>> {
        const auto idle = checkNotRecording(edit);
        if (!idle.ok()) {
            return idle.error();
        }
        if (kind_ == ClipboardKind::track) {
            return Error{"a área de transferência tem uma faixa; use paste track"};
        }
        if (kind_ != ClipboardKind::clip) {
            return Error{"área de transferência vazia"};
        }
        if (!isValidPosition(at)) {
            return Error{"posição inválida"};
        }
        const auto found = findAudioTrack(edit, trackId);
        if (!found.ok()) {
            return found.error();
        }
        return insertClips(edit, context_, clips_, tracktion::getAudioTracks(edit).indexOf(found.value()), at.value);
    });
}

Result<std::vector<Id>> TracktionClipboard::pasteTracks()
{
    return context_.withEdit([this](tracktion::Edit& edit) -> Result<std::vector<Id>> {
        const auto idle = checkNotRecording(edit);
        if (!idle.ok()) {
            return idle.error();
        }
        if (kind_ == ClipboardKind::clip) {
            return Error{"a área de transferência tem um clipe; use paste clip"};
        }
        if (kind_ != ClipboardKind::track) {
            return Error{"área de transferência vazia"};
        }
        context_.beginChange(edit);
        return insertTracks(edit, tracks_, nullptr);
    });
}

Result<std::vector<Id>> TracktionClipboard::duplicateClips(const std::vector<Id>& ids)
{
    return context_.withEdit([this, &ids](tracktion::Edit& edit) -> Result<std::vector<Id>> {
        const auto idle = checkNotRecording(edit);
        if (!idle.ok()) {
            return idle.error();
        }
        auto picked = pick(edit, ids);
        if (!picked.ok()) {
            return picked.error();
        }
        return insertClips(edit, context_, picked.value().items, picked.value().topTrack, picked.value().endBeats);
    });
}

Result<std::vector<Id>> TracktionClipboard::duplicateTracks(const std::vector<Id>& ids)
{
    return context_.withEdit([this, &ids](tracktion::Edit& edit) -> Result<std::vector<Id>> {
        const auto idle = checkNotRecording(edit);
        if (!idle.ok()) {
            return idle.error();
        }
        auto states = trackStates(edit, ids);
        if (!states.ok()) {
            return states.error();
        }
        auto* last = findAnyTrack(edit, ids.back());
        context_.beginChange(edit);
        return insertTracks(edit, states.value(), last);
    });
}
}  // namespace daw
