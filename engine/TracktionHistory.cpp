#include "engine/TracktionHistory.h"

#include "engine/EngineContext.h"

namespace daw {
Status TracktionHistory::undo()
{
    return context_.withEdit([this](tracktion::Edit& edit) -> Status {
        if (!edit.getUndoManager().canUndo()) {
            return Error{"nada para desfazer"};
        }
        context_.markChanged();
        edit.undo();
        return success();
    });
}

Status TracktionHistory::redo()
{
    return context_.withEdit([this](tracktion::Edit& edit) -> Status {
        if (!edit.getUndoManager().canRedo()) {
            return Error{"nada para refazer"};
        }
        context_.markChanged();
        edit.redo();
        return success();
    });
}
}  // namespace daw
