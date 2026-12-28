#include "app/Arguments.h"
#include "app/CommandRegistry.h"
#include "app/commands/Commands.h"
#include "core/ports/IProject.h"

namespace daw {
namespace {
using PathOperation = Status (IProject::*)(const std::filesystem::path&);
using Operation = Status (IProject::*)();

void addPathCommand(CommandRegistry& registry, IProject& project, const std::string& name, PathOperation operation)
{
    const auto usage = name + " <arquivo>";
    registry.add(name, usage, [&project, operation, usage](const Arguments& args) {
        return args.size() == 1 ? (project.*operation)(toPath(args[0])) : usageError(usage);
    });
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
    addPathCommand(registry, project, "new", &IProject::create);
    addPathCommand(registry, project, "open", &IProject::open);
    addSimpleCommand(registry, project, "save", &IProject::save);
    addSimpleCommand(registry, project, "close", &IProject::close);
}
}  // namespace daw
