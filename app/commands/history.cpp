#include "app/Arguments.h"
#include "app/CommandRegistry.h"
#include "app/commands/Commands.h"
#include "core/ports/IHistory.h"

namespace daw {
void registerHistoryCommands(CommandRegistry& registry, IHistory& history)
{
    registry.add("undo", "undo", [&history](const Arguments&) { return history.undo(); });
    registry.add("redo", "redo", [&history](const Arguments&) { return history.redo(); });
}
}  // namespace daw
