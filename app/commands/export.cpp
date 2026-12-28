#include "app/Arguments.h"
#include "app/CommandRegistry.h"
#include "app/commands/Commands.h"
#include "core/ports/IExporter.h"

namespace daw {
void registerExportCommands(CommandRegistry& registry, IExporter& exporter)
{
    registry.add("export", "export <arquivo.wav>", [&exporter](const Arguments& args) {
        return args.size() == 1 ? exporter.exportWav(toPath(args[0])) : usageError("export <arquivo.wav>");
    });
}
}  // namespace daw
