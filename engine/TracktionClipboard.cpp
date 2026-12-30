#include "engine/TracktionClipboard.h"

#include "engine/Clips.h"
#include "engine/EngineContext.h"
#include "engine/Takes.h"
#include "engine/Tracks.h"

#include <map>

namespace daw {
namespace {
Status checkAudioClip(tracktion::Clip& clip)
{
    if (clip.getClipSlot() != nullptr) {
        return Error{"clipe de slot não entra na área de transferência"};
    }
    if (clip.isMidi() || dynamic_cast<tracktion::AudioClipBase*>(&clip) == nullptr) {
        return Error{"só clipe de áudio entra na área de transferência"};
    }
    if (dynamic_cast<tracktion::AudioTrack*>(clip.getParent()) == nullptr) {
        return Error{"o clipe não está numa faixa de áudio"};
    }
    return success();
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

Status insertClip(tracktion::Edit& edit, EngineContext& context, const juce::ValueTree& source, std::optional<Id> trackId,
                  Beats at)
{
    if (!trackId) {
        return Error{"selecione a faixa de destino"};
    }
    const auto track = findTrackOfKind(edit, *trackId, TrackKind::audio);
    if (!track.ok()) {
        return track.error();
    }
    if (!isValidPosition(at)) {
        return Error{"posição inválida"};
    }
    auto state = source.createCopy();
    tracktion::EditItemID::remapIDs(state, nullptr, edit, nullptr);
    state.removeProperty(clipTakeProperty, nullptr);  // o take continua na faixa de origem: o colado é só áudio
    context.beginChange(edit);
    auto* clip = track.value()->insertClipWithState(state);
    if (clip == nullptr) {
        return Error{"não foi possível colar o clipe"};
    }
    clip->setStart(toTime(edit, at), false, true);
    if (!fitsInEdit(clip->getPosition().time.getEnd())) {
        clip->removeFromParent();
        return Error{"o clipe passa do limite do projeto (48 h)"};
    }
    return success();
}

Status insertTrack(tracktion::Edit& edit, EngineContext& context, const juce::ValueTree& source, Id origin,
                  std::optional<Id> trackId)
{
    tracktion::Track* reference = origin != 0 ? findAnyTrack(edit, origin) : nullptr;
    if (reference == nullptr && trackId) {
        reference = findAnyTrack(edit, *trackId);
    }
    if (reference == nullptr) {
        return Error{"selecione a faixa abaixo da qual a cópia entra"};
    }
    auto parent = reference->state.getParent();
    const int index = parent.indexOf(reference->state) + 1;
    auto state = source.createCopy();
    tracktion::EditItemID::remapIDs(state, nullptr, edit, nullptr);
    renewTakeIds(edit, state);
    const auto name = state.getProperty(tracktion::IDs::name).toString();
    state.setProperty(tracktion::IDs::name, name + " (cópia)", nullptr);
    state.setProperty(armedProperty, false, nullptr);
    state.removeProperty(monitorProperty, nullptr);  // como o armar: a cópia não dobra a entrada ao vivo
    context.beginChange(edit);
    parent.addChild(state, index, &edit.getUndoManager());
    // Mesmo motivo do track add: o nó de slots nasce nesta colagem, não numa leitura posterior.
    for (auto* track : tracktion::getAudioTracks(edit)) {
        if (track->state == state) {
            track->getClipSlotList();
        }
    }
    return success();
}
}  // namespace

Result<ClipboardKind> TracktionClipboard::kind() const
{
    return kind_;
}

Status TracktionClipboard::copyClip(Id clipId)
{
    return context_.withEdit([this, clipId](tracktion::Edit& edit) -> Status {
        const auto idle = checkNotRecording(edit);
        if (!idle.ok()) {
            return idle;
        }
        auto* clip = findClip(edit, clipId);
        if (clip == nullptr) {
            return Error{"clipe não encontrado"};
        }
        const auto audio = checkAudioClip(*clip);
        if (!audio.ok()) {
            return audio;
        }
        clip_ = clip->state.createCopy();
        track_ = {};
        trackOrigin_ = 0;
        kind_ = ClipboardKind::clip;
        return success();
    });
}

Status TracktionClipboard::cutClip(Id clipId)
{
    return context_.withEdit([this, clipId](tracktion::Edit& edit) -> Status {
        const auto idle = checkNotRecording(edit);
        if (!idle.ok()) {
            return idle;
        }
        auto* clip = findClip(edit, clipId);
        if (clip == nullptr) {
            return Error{"clipe não encontrado"};
        }
        const auto audio = checkAudioClip(*clip);
        if (!audio.ok()) {
            return audio;
        }
        clip_ = clip->state.createCopy();
        track_ = {};
        trackOrigin_ = 0;
        kind_ = ClipboardKind::clip;
        reserveItemIds(edit);
        context_.beginChange(edit);
        clip->removeFromParent();  // o arquivo de áudio continua no disco
        return success();
    });
}

Status TracktionClipboard::copyTrack(Id trackId)
{
    return context_.withEdit([this, trackId](tracktion::Edit& edit) -> Status {
        const auto idle = checkNotRecording(edit);
        if (!idle.ok()) {
            return idle;
        }
        const auto found = findAudioTrack(edit, trackId);
        if (!found.ok()) {
            return found.error();
        }
        auto* track = found.value();
        track->flushStateToValueTree();
        track_ = track->state.createCopy();
        clip_ = {};
        trackOrigin_ = trackId;
        kind_ = ClipboardKind::track;
        return success();
    });
}

Status TracktionClipboard::pasteClip(Id trackId, Beats at)
{
    return context_.withEdit([this, trackId, at](tracktion::Edit& edit) -> Status {
        const auto idle = checkNotRecording(edit);
        if (!idle.ok()) {
            return idle;
        }
        if (kind_ == ClipboardKind::track) {
            return Error{"a área de transferência tem uma faixa; use paste track"};
        }
        if (kind_ != ClipboardKind::clip) {
            return Error{"área de transferência vazia"};
        }
        return insertClip(edit, context_, clip_, trackId, at);
    });
}

Status TracktionClipboard::pasteTrack(std::optional<Id> trackId)
{
    return context_.withEdit([this, trackId](tracktion::Edit& edit) -> Status {
        const auto idle = checkNotRecording(edit);
        if (!idle.ok()) {
            return idle;
        }
        if (kind_ == ClipboardKind::clip) {
            return Error{"a área de transferência tem um clipe; use paste clip"};
        }
        if (kind_ != ClipboardKind::track) {
            return Error{"área de transferência vazia"};
        }
        return insertTrack(edit, context_, track_, trackOrigin_, trackId);
    });
}
}  // namespace daw
