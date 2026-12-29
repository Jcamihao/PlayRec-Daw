#pragma once

#include "app/Arguments.h"
#include "app/CommandRegistry.h"

#include <map>

namespace daw {
template <class Port>
using Subcommand = Status (*)(Port&, const Arguments&);

// Comando "<nome> <subcomando> <argumentos>": encaminha os argumentos restantes.
template <class Port>
void addSubcommands(CommandRegistry& registry, const std::string& name, const std::string& help, Port& port,
                    std::map<std::string, Subcommand<Port>> subcommands)
{
    registry.add(name, help, [&port, help, subcommands](const Arguments& args) {
        const auto found = args.empty() ? subcommands.end() : subcommands.find(args[0]);
        if (found == subcommands.end()) {
            return usageError(help);
        }
        return found->second(port, Arguments(args.begin() + 1, args.end()));
    });
}
}  // namespace daw
