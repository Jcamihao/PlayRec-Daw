#include "app/Arguments.h"
#include "app/Subcommands.h"
#include "app/commands/Commands.h"
#include "core/ports/IPlugins.h"

#include <iostream>

namespace daw {
namespace {
const std::string scanUsage = "plugin scan";
const std::string loadUsage = "plugin load <faixa> \"<identificador>\"";
const std::string removeUsage = "plugin rm <id>";
const std::string showUsage = "plugin show <id>";
const std::string listUsage = "plugin ls <faixa>";

Status scanPlugins(IPlugins& plugins, const Arguments& args)
{
    if (!args.empty()) {
        return usageError(scanUsage);
    }
    const auto found = plugins.scan({});
    if (!found.ok()) {
        return found.error();
    }
    for (const auto& plugin : found.value()) {
        std::cout << (plugin.instrument ? "instrumento \"" : "efeito \"") << plugin.name << "\"  \""
                  << plugin.identifier << "\"\n";
    }
    return Status{std::monostate{}};
}

Status loadPlugin(IPlugins& plugins, const Arguments& args)
{
    const auto track = args.size() == 2 ? parseId(args[0]) : std::nullopt;
    if (!track) {
        return usageError(loadUsage);
    }
    const auto loaded = plugins.load(*track, args[1]);
    if (!loaded.ok()) {
        return loaded.error();
    }
    std::cout << "plugin " << loaded.value() << '\n';
    return Status{std::monostate{}};
}

Status removePlugin(IPlugins& plugins, const Arguments& args)
{
    const auto id = args.size() == 1 ? parseId(args[0]) : std::nullopt;
    return id ? plugins.remove(*id) : usageError(removeUsage);
}

Status showPlugin(IPlugins& plugins, const Arguments& args)
{
    const auto id = args.size() == 1 ? parseId(args[0]) : std::nullopt;
    return id ? plugins.showWindow(*id) : usageError(showUsage);
}

Status printPlugins(IPlugins& plugins, const Arguments& args)
{
    const auto track = args.size() == 1 ? parseId(args[0]) : std::nullopt;
    if (!track) {
        return usageError(listUsage);
    }
    const auto list = plugins.list(*track);
    if (!list.ok()) {
        return list.error();
    }
    for (const auto& plugin : list.value()) {
        std::cout << "id " << plugin.id << " \"" << plugin.name << "\"\n";
    }
    return Status{std::monostate{}};
}
}  // namespace

void registerPluginCommands(CommandRegistry& registry, IPlugins& plugins)
{
    const auto help = scanUsage + " | " + loadUsage + " | " + removeUsage + " | " + showUsage + " | " + listUsage;
    addSubcommands<IPlugins>(registry, "plugin", help, plugins,
                             {{"scan", scanPlugins},
                              {"load", loadPlugin},
                              {"rm", removePlugin},
                              {"show", showPlugin},
                              {"ls", printPlugins}});
}
}  // namespace daw
