#include "engine/TracktionHistory.h"

#include "engine/EngineContext.h"
#include "engine/MixerParameters.h"

namespace daw {
Status TracktionHistory::undo()
{
    return context_.withEdit([this](tracktion::Edit& edit) -> Status {
        const auto idle = checkNotRecording(edit);
        if (!idle.ok()) {
            return idle;
        }
        if (!edit.getUndoManager().canUndo()) {
            return Error{"nada para desfazer"};
        }
        context_.markChanged();
        edit.undo();
        refreshMixerParameters(edit);
        return success();
    });
}

Status TracktionHistory::redo()
{
    return context_.withEdit([this](tracktion::Edit& edit) -> Status {
        const auto idle = checkNotRecording(edit);
        if (!idle.ok()) {
            return idle;
        }
        if (!edit.getUndoManager().canRedo()) {
            return Error{"nada para refazer"};
        }
        context_.markChanged();
        edit.redo();
        refreshMixerParameters(edit);
        return success();
    });
}
}  // namespace daw
