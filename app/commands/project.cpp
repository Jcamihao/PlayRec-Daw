#include "app/Arguments.h"
#include "app/CommandRegistry.h"
#include "app/commands/Commands.h"
#include "core/ports/IProject.h"
#include <iostream>

namespace daw {
namespace {
// Salvo, mas sem os arquivos ausentes: listar.
Status reportSave(IProject& project, Status status)
{
    for (const auto& path : project.takeSaveWarnings()) {
        std::cout << "aviso: ficou fora da pasta do projeto: " << path << '\n';
    }
    return status;
}

using PathOperation = Status (IProject::*)(const std::filesystem::path&);
using Operation = Status (IProject::*)();

// "<nome>" recusa descartar alterações não salvas; "<nome>!" força.
void addDiscardingCommand(CommandRegistry& registry, IProject& project, const std::string& name,
                          const std::string& parameters, const CommandHandler& handler)
{
    registry.add(name, name + parameters, [&project, name, handler](const Arguments& args) {
        if (project.hasUnsavedChanges()) {
            return Status{Error{"há alterações não salvas; use save ou " + name + "!"}};
        }
        return handler(args);
    });
    registry.add(name + "!", name + "!" + parameters + " (descarta alterações)", handler);
}

CommandHandler pathHandler(IProject& project, const std::string& name, PathOperation operation)
{
    const auto usage = name + " <arquivo>";
    return [&project, operation, usage](const Arguments& args) {
        return args.size() == 1 ? (project.*operation)(toPath(args[0])) : usageError(usage);
    };
}

void addSimpleCommand(CommandRegistry& registry, IProject& project, const std::string& name, Operation operation)
{
    registry.add(name, name, [&project, operation, name](const Arguments& args) {
        return args.empty() ? (project.*operation)() : usageError(name);
    });
}
}  // namespace

void registerProjectCommands(CommandRegistry& registry, IProject& project)
{
    addDiscardingCommand(registry, project, "new", " <arquivo>", pathHandler(project, "new", &IProject::create));
    addDiscardingCommand(registry, project, "open", " <arquivo>", pathHandler(project, "open", &IProject::open));
    registry.add("save", "save", [&project](const Arguments& args) {
        return args.empty() ? reportSave(project, project.save()) : usageError("save");
    });
    addDiscardingCommand(registry, project, "untitled", "", [&project](const Arguments& args) {
        return args.empty() ? project.createUntitled() : usageError("untitled");
    });
    registry.add("saveas", "saveas <arquivo>", [&project](const Arguments& args) {
        return args.size() == 1 ? reportSave(project, project.saveAs(toPath(args[0]), false))
                                : usageError("saveas <arquivo>");
    });
    addDiscardingCommand(registry, project, "close", "", [&project](const Arguments& args) {
        return args.empty() ? project.close() : usageError("close");
    });
    addDiscardingCommand(registry, project, "quit", "", [&registry](const Arguments&) {
        registry.requestQuit();
        return Status{std::monostate{}};
    });
}
}  // namespace daw
