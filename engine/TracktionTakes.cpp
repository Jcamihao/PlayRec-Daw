#include "engine/TracktionTakes.h"

#include "engine/Clips.h"
#include "engine/EngineContext.h"
#include "engine/NoteIds.h"
#include "engine/Takes.h"
#include "engine/Tracks.h"

#include <algorithm>

namespace daw {
namespace {
// Folga em segundos para o arredondamento de beats para tempos.
constexpr double timeTolerance = 1.0e-6;

Span spanOf(tracktion::Edit& edit, tracktion::TimeRange range)
{
    const auto start = toBeats(edit, range.getStart());
    const auto end = toBeats(edit, range.getEnd());
    return Span{start, Beats{end.value - start.value}};
}

// Trechos do take no comp, ordenados pelo início.
std::vector<Span> usesOf(tracktion::Edit& edit, tracktion::AudioTrack& track, Id id)
{
    std::vector<Span> uses;
    for (auto* clip : track.getClips()) {
        if (takeOfClip(*clip) == id) {
            uses.push_back(spanOf(edit, clip->getPosition().time));
        }
    }
    std::sort(uses.begin(), uses.end(), [](const Span& a, const Span& b) { return a.start.value < b.start.value; });
    return uses;
}

// Põe no comp o trecho do take: áudio pelo arquivo com offset; MIDI com as notas recortadas no trecho.
Status placeTake(tracktion::Edit& edit, tracktion::AudioTrack& track, Id id, const juce::ValueTree& node,
                 tracktion::TimeRange range)
{
    auto& undo = edit.getUndoManager();
    const auto name = node.getProperty(takeNameProperty).toString();
    const auto whole = takeRange(node);

    if (kindOf(track) == TrackKind::midi) {
        auto clip = track.insertMIDIClip(name, range, nullptr);
        if (clip == nullptr) {
            return Error{"não foi possível criar o clipe do take"};
        }
        const double takeStart = toBeats(edit, whole.getStart()).value;
        const double from = toBeats(edit, range.getStart()).value;
        const double to = toBeats(edit, range.getEnd()).value;
        for (int index = 0; index < node.getNumChildren(); ++index) {
            const auto item = node.getChild(index);
            const double noteStart = takeStart + numberOf(item, takeNoteStartProperty);
            const double noteEnd = noteStart + numberOf(item, takeNoteLengthProperty);
            const double first = std::max(noteStart, from);
            const double last = std::min(noteEnd, to);
            if (last - first <= timeTolerance) {
                continue;
            }
            auto* added = clip->getSequence().addNote(static_cast<int>(item.getProperty(takeNotePitchProperty)),
                                                      tracktion::BeatPosition::fromBeats(first - from),
                                                      tracktion::BeatDuration::fromBeats(last - first),
                                                      static_cast<int>(item.getProperty(takeNoteVelocityProperty)),
                                                      0, &undo);
            if (added != nullptr) {
                assignNoteId(edit, *added);
            }
        }
        clip->state.setProperty(clipTakeProperty, static_cast<juce::int64>(id), &undo);
        return success();
    }

    const auto file = juce::File(node.getProperty(takeFileProperty).toString());
    const double offset = numberOf(node, takeOffsetProperty) + (range.getStart().inSeconds() - whole.getStart().inSeconds());
    auto clip = track.insertWaveClip(name, file,
                                     tracktion::ClipPosition{range, tracktion::TimeDuration::fromSeconds(offset)},
                                     false);
    if (clip == nullptr) {
        return Error{"não foi possível criar o clipe do take"};
    }
    clip->state.setProperty(clipTakeProperty, static_cast<juce::int64>(id), &undo);
    return success();
}
}  // namespace

Result<std::vector<TakeInfo>> TracktionTakes::list(Id trackId) const
{
    return context_.withEdit([trackId](tracktion::Edit& edit) -> Result<std::vector<TakeInfo>> {
        const auto idle = checkNotRecording(edit);
        if (!idle.ok()) {
            return idle.error();
        }
        const auto track = findAudioTrack(edit, trackId);
        if (!track.ok()) {
            return track.error();
        }
        std::vector<TakeInfo> takes;
        const auto nodes = track.value()->state.getChildWithName(takesType);
        for (int index = 0; index < nodes.getNumChildren(); ++index) {
            const auto node = nodes.getChild(index);
            const auto id = takeIdOf(node);
            const auto span = spanOf(edit, takeRange(node));
            takes.push_back(TakeInfo{id, trackId, node.getProperty(takeNameProperty).toString().toStdString(),
                                     span.start, span.length, usesOf(edit, *track.value(), id)});
        }
        return takes;
    });
}

Status TracktionTakes::use(Id takeId, std::optional<Span> span)
{
    return context_.withEdit([this, takeId, span](tracktion::Edit& edit) -> Status {
        const auto idle = checkNotRecording(edit);
        if (!idle.ok()) {
            return idle;
        }
        const auto found = findTake(edit, takeId);
        if (!found) {
            return Error{"take não encontrado"};
        }
        const auto whole = takeRange(found->node);
        auto range = whole;
        if (span) {
            if (!isValidPosition(span->start) || !isValidLength(span->length)) {
                return Error{"intervalo inválido"};
            }
            range = tracktion::TimeRange{toTime(edit, span->start),
                                         toTime(edit, Beats{span->start.value + span->length.value})};
            const double from = range.getStart().inSeconds();
            const double to = range.getEnd().inSeconds();
            if (from < whole.getStart().inSeconds() - timeTolerance || to > whole.getEnd().inSeconds() + timeTolerance) {
                return Error{"o intervalo sai do take"};
            }
        }
        if (range.getEnd().inSeconds() - range.getStart().inSeconds() <= timeTolerance) {
            return Error{"intervalo inválido"};
        }
        if (!fitsInEdit(range.getEnd())) {
            return Error{"o clipe passa do limite do projeto (48 h)"};
        }
        if (kindOf(*found->track) != TrackKind::midi
            && !juce::File(found->node.getProperty(takeFileProperty).toString()).existsAsFile()) {
            return Error{"arquivo de áudio do take não encontrado"};
        }
        context_.beginChange(edit);
        cutRegion(edit, *found->track, range, {});
        return placeTake(edit, *found->track, takeId, found->node, range);
    });
}

Status TracktionTakes::rename(Id takeId, const std::string& name)
{
    return context_.withEdit([this, takeId, &name](tracktion::Edit& edit) -> Status {
        const auto idle = checkNotRecording(edit);
        if (!idle.ok()) {
            return idle;
        }
        auto found = findTake(edit, takeId);
        if (!found) {
            return Error{"take não encontrado"};
        }
        if (name.empty()) {
            return Error{"nome vazio"};
        }
        context_.beginChange(edit);
        found->node.setProperty(takeNameProperty, toJuceString(name), &edit.getUndoManager());
        return success();
    });
}

Status TracktionTakes::remove(Id takeId)
{
    return context_.withEdit([this, takeId](tracktion::Edit& edit) -> Status {
        const auto idle = checkNotRecording(edit);
        if (!idle.ok()) {
            return idle;
        }
        const auto found = findTake(edit, takeId);
        if (!found) {
            return Error{"take não encontrado"};
        }
        for (auto* clip : found->track->getClips()) {
            if (takeOfClip(*clip) == takeId) {
                return Error{"o take está no comp; apague ou troque os trechos dele antes"};
            }
        }
        // Só sai o registro do take: o arquivo de áudio continua no disco.
        context_.beginChange(edit);
        found->node.getParent().removeChild(found->node, &edit.getUndoManager());
        return success();
    });
}
}  // namespace daw
