#include "engine/TracktionHistory.h"

#include "engine/EngineContext.h"

namespace daw {
Status TracktionHistory::undo()
{
    return context_.withEdit([](tracktion::Edit& edit) -> Status {
        if (!edit.getUndoManager().canUndo()) {
            return Error{"nada para desfazer"};
        }
        edit.undo();
        return success();
    });
}

Status TracktionHistory::redo()
{
    return context_.withEdit([](tracktion::Edit& edit) -> Status {
        if (!edit.getUndoManager().canRedo()) {
            return Error{"nada para refazer"};
        }
        edit.redo();
        return success();
    });
}
}  // namespace daw
