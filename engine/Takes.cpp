#include "engine/Takes.h"

#include "engine/Clips.h"

#include <vector>

namespace daw {
namespace {
// Folga para o arredondamento das conversões entre beats e tempos.
constexpr double beatTolerance = 1.0e-6;

// Notas do clipe MIDI como vistas por ele (um corte desloca o conteúdo): só as que começam dentro.
void copyNotes(tracktion::Edit& edit, tracktion::MidiClip& clip, juce::ValueTree& node)
{
    const auto time = clip.getPosition().time;
    const double length = toBeats(edit, time.getEnd()).value - toBeats(edit, time.getStart()).value;
    const double offset = clip.getOffsetInBeats().inBeats();
    for (auto* note : clip.getSequence().getNotes()) {
        const double start = note->getStartBeat().inBeats() - offset;
        if (start < -beatTolerance || start >= length - beatTolerance) {
            continue;
        }
        juce::ValueTree item(takeNoteType);
        item.setProperty(takeNoteStartProperty, start, nullptr);
        item.setProperty(takeNoteLengthProperty, note->getLengthBeats().inBeats(), nullptr);
        item.setProperty(takeNotePitchProperty, note->getNoteNumber(), nullptr);
        item.setProperty(takeNoteVelocityProperty, note->getVelocity(), nullptr);
        node.addChild(item, -1, nullptr);
    }
}
}  // namespace

std::optional<TakeRef> findTake(tracktion::Edit& edit, Id id)
{
    for (auto* track : tracktion::getAudioTracks(edit)) {
        const auto takes = track->state.getChildWithName(takesType);
        for (int index = 0; index < takes.getNumChildren(); ++index) {
            auto node = takes.getChild(index);
            if (takeIdOf(node) == id) {
                return TakeRef{track, node};
            }
        }
    }
    return std::nullopt;
}

std::set<Id> timelineClipIds(tracktion::Edit& edit)
{
    std::set<Id> ids;
    for (auto* track : tracktion::getAudioTracks(edit)) {
        for (auto* clip : track->getClips()) {
            ids.insert(clipIdOf(*clip));
        }
    }
    return ids;
}

Id createTake(tracktion::Edit& edit, tracktion::AudioTrack& track, tracktion::Clip& clip)
{
    auto& undo = edit.getUndoManager();
    auto takes = track.state.getOrCreateChildWithName(takesType, &undo);
    const int number = static_cast<int>(takes.getProperty(takeNextProperty, 1));
    takes.setProperty(takeNextProperty, number + 1, &undo);

    const auto id = static_cast<Id>(edit.createNewItemID().getRawID());
    const auto time = clip.getPosition().time;
    juce::ValueTree node(takeType);
    node.setProperty(takeIdProperty, static_cast<juce::int64>(id), nullptr);
    node.setProperty(takeNameProperty, juce::String("take ") + juce::String(number), nullptr);
    node.setProperty(takeStartProperty, time.getStart().inSeconds(), nullptr);
    node.setProperty(takeLengthProperty, time.getLength().inSeconds(), nullptr);
    if (auto* audio = dynamic_cast<tracktion::AudioClipBase*>(&clip)) {
        node.setProperty(takeOffsetProperty, clip.getPosition().offset.inSeconds(), nullptr);
        node.setProperty(takeFileProperty, audio->getOriginalFile().getFullPathName(), nullptr);
    } else if (auto* midi = dynamic_cast<tracktion::MidiClip*>(&clip)) {
        copyNotes(edit, *midi, node);
    }
    takes.addChild(node, -1, &undo);
    clip.state.setProperty(clipTakeProperty, static_cast<juce::int64>(id), &undo);
    return id;
}

void cutRegion(tracktion::Edit& edit, tracktion::AudioTrack& track, tracktion::TimeRange range,
               const std::set<Id>& keep)
{
    juce::Array<tracktion::Clip*> targets;
    for (auto* clip : track.getClips()) {
        if (keep.count(clipIdOf(*clip)) == 0 && clip->getPosition().time.overlaps(range)) {
            targets.add(clip);
        }
    }
    // O material antigo vira take antes de sair da timeline: nada se perde.
    for (auto* clip : targets) {
        if (!takeOfClip(*clip)) {
            createTake(edit, track, *clip);
        }
    }
    for (auto* clip : targets) {
        tracktion::deleteRegion(*clip, range);
    }
}

void captureRecording(tracktion::Edit& edit, const std::set<Id>& before)
{
    struct Fresh {
        tracktion::AudioTrack* track;
        tracktion::Clip* clip;
    };
    std::vector<Fresh> fresh;
    for (auto* track : tracktion::getAudioTracks(edit)) {
        for (auto* clip : track->getClips()) {
            if (before.count(clipIdOf(*clip)) == 0) {
                fresh.push_back({track, clip});
            }
        }
    }
    if (fresh.empty()) {
        return;
    }
    std::set<Id> keep;
    for (const auto& item : fresh) {
        keep.insert(clipIdOf(*item.clip));
    }
    for (const auto& item : fresh) {
        createTake(edit, *item.track, *item.clip);
    }
    for (const auto& item : fresh) {
        cutRegion(edit, *item.track, item.clip->getPosition().time, keep);
    }
}
}  // namespace daw
