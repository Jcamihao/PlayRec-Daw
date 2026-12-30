#include "engine/TracktionStepClips.h"

#include "engine/Clips.h"
#include "engine/Tracks.h"

#include "core/Pitch.h"

namespace daw {
namespace {
// Clipe de passos pelo id; nullptr se não existe ou não é StepClip.
tracktion::StepClip* findStepClip(tracktion::Edit& edit, Id id)
{
    return dynamic_cast<tracktion::StepClip*>(findClip(edit, id));
}

Status checkRowAndStep(tracktion::StepClip& clip, int row, int step)
{
    if (row < 0 || row >= clip.getChannels().size()) {
        return Error{"linha inexistente"};
    }
    if (step < 0 || step >= clip.getPattern(0).getNumNotes()) {
        return Error{"passo inexistente"};
    }
    return success();
}
}  // namespace

Result<Id> TracktionStepClips::add(Id trackId, Beats at, int steps, Beats stepLength)
{
    return context_.withEdit([this, trackId, at, steps, stepLength](tracktion::Edit& edit) -> Result<Id> {
        const auto track = findTrackOfKind(edit, trackId, TrackKind::midi);
        if (!track.ok()) {
            return track.error();
        }
        if (!isValidPosition(at) || !validStepCount(steps) || !validStepLength(stepLength)) {
            return Error{"posição, passos ou tamanho do passo inválidos"};
        }
        const auto start = toTime(edit, at);
        const auto end = toTime(edit, Beats{at.value + steps * stepLength.value});
        if (!fitsInEdit(end) || end <= start) {
            return Error{"o clipe passa do limite do projeto (48 h)"};
        }
        context_.beginChange(edit);
        auto* clip = dynamic_cast<tracktion::StepClip*>(
            track.value()->insertNewClip(tracktion::TrackItem::Type::step, "Passos", {start, end}, nullptr));
        if (clip == nullptr) {
            return Error{"não foi possível criar o clipe de passos"};
        }
        clip->createDefaultPatternIfEmpty();
        auto pattern = clip->getPattern(0);
        pattern.setNumNotes(steps);
        pattern.setNoteLength(tracktion::BeatDuration::fromBeats(stepLength.value));
        return idOf(clip, "não foi possível criar o clipe de passos");
    });
}

Status TracktionStepClips::setPitch(Id clipId, int row, int pitch)
{
    return context_.withEdit([this, clipId, row, pitch](tracktion::Edit& edit) -> Status {
        auto* clip = findStepClip(edit, clipId);
        if (clip == nullptr) {
            return Error{"clipe de passos não encontrado"};
        }
        if (row < 0 || row >= clip->getChannels().size()) {
            return Error{"linha inexistente"};
        }
        if (!Pitch::from(pitch)) {
            return Error{"altura deve estar entre 0 e 127"};
        }
        if (clip->getChannels()[row]->noteNumber.get() == pitch) {
            return success();  // uma transação vazia faria o undo seguinte pular para a anterior
        }
        context_.beginChange(edit);
        clip->getChannels()[row]->noteNumber.setValue(pitch, &edit.getUndoManager());
        return success();
    });
}

Status TracktionStepClips::setStep(Id clipId, int row, int step, bool on, int velocity)
{
    return context_.withEdit([this, clipId, row, step, on, velocity](tracktion::Edit& edit) -> Status {
        auto* clip = findStepClip(edit, clipId);
        if (clip == nullptr) {
            return Error{"clipe de passos não encontrado"};
        }
        if (!validVelocity(velocity)) {
            return Error{"velocidade deve estar entre 1 e 127"};
        }
        const auto valid = checkRowAndStep(*clip, row, step);
        if (!valid.ok()) {
            return valid;
        }
        auto pattern = clip->getPattern(0);
        if (pattern.getNote(row, step) == on && (!on || pattern.getVelocity(row, step) == velocity)) {
            return success();  // nada muda: não gasta um undo
        }
        context_.beginChange(edit);
        pattern.setNote(row, step, on);
        if (on) {
            pattern.setVelocity(row, step, velocity);
        }
        return success();
    });
}

Result<std::vector<StepRow>> TracktionStepClips::list(Id clipId) const
{
    return context_.withEdit([clipId](tracktion::Edit& edit) -> Result<std::vector<StepRow>> {
        auto* clip = findStepClip(edit, clipId);
        if (clip == nullptr) {
            return Error{"clipe de passos não encontrado"};
        }
        const auto pattern = clip->getPattern(0);
        const int steps = pattern.getNumNotes();
        std::vector<StepRow> rows;
        for (int row = 0; row < clip->getChannels().size(); ++row) {
            StepRow out;
            out.pitch = clip->getChannels()[row]->noteNumber.get();
            for (int step = 0; step < steps; ++step) {
                out.cells.push_back(StepCell{pattern.getNote(row, step), pattern.getVelocity(row, step)});
            }
            rows.push_back(out);
        }
        return rows;
    });
}
}  // namespace daw
