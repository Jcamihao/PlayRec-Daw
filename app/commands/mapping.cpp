#include "app/Arguments.h"
#include "app/CommandRegistry.h"
#include "app/commands/Commands.h"
#include "core/Mapping.h"
#include "core/ports/ITransport.h"

#include <fstream>
#include <iostream>
#include <sstream>

namespace daw {
namespace {
const std::string mapUsage = "map add <fonte> <alvo> | map learn <alvo>|off | map rm <fonte> | map ls | map pickup on|off"
                             " | map save|load <arquivo>  (fonte: cc:1:7, note:1:36, key:q; alvo: play, volume:1, clip:1:2...)";
const std::string midiUsage = "midi cc|note <canal> <número> <valor>  (entrada simulada)";
const std::string keyUsage = "key <tecla>  (entrada simulada)";
const std::string recordQuantiseUsage = "recq off|4|8|16|32  (acertar o MIDI ao gravar)";

Status mapCommand(MapRouter& router, const Arguments& args)
{
    const auto verb = args.empty() ? std::string{} : args[0];
    if (verb == "ls" && args.size() == 1) {
        std::cout << router.serialise();
        return success();
    }
    if (verb == "add" && args.size() == 3) {
        const auto target = parseTarget(args[2]);
        return target ? router.bind(args[1], *target) : usageError(mapUsage);
    }
    if (verb == "learn" && args.size() == 2) {
        const auto target = parseTarget(args[1]);
        if (!target && args[1] != "off") {
            return usageError(mapUsage);
        }
        router.learn(target);
        return success();
    }
    if (verb == "rm" && args.size() == 2) {
        return router.unbind(args[1]) ? success() : Status{Error{"fonte não mapeada"}};
    }
    if (verb == "pickup" && args.size() == 2) {
        const auto on = parseSwitch(args[1]);
        if (!on) {
            return usageError(mapUsage);
        }
        router.setPickup(*on);
        return success();
    }
    if (verb == "save" && args.size() == 2) {
        std::ofstream file{toPath(args[1]), std::ios::binary};
        file << router.serialise();
        return file.good() ? success() : Status{Error{"não foi possível gravar o mapa"}};
    }
    if (verb == "load" && args.size() == 2) {
        std::ifstream file{toPath(args[1]), std::ios::binary};
        if (!file) {
            return Error{"mapa não encontrado"};
        }
        std::ostringstream text;
        text << file.rdbuf();
        router.load(text.str());
        return success();
    }
    return usageError(mapUsage);
}

Status midiCommand(MapRouter& router, const Arguments& args)
{
    const bool note = !args.empty() && args[0] == "note";
    const auto channel = args.size() == 4 ? parseInteger(args[1]) : std::nullopt;
    const auto number = args.size() == 4 ? parseInteger(args[2]) : std::nullopt;
    const auto value = args.size() == 4 ? parseInteger(args[3]) : std::nullopt;
    const auto byte = [](int v) { return v >= 0 && v <= 127; };
    if (!(note || (!args.empty() && args[0] == "cc")) || !channel || !number || !value || *channel < 1
        || *channel > 16 || !byte(*number) || !byte(*value)) {
        return usageError(midiUsage);
    }
    return router.midi({note, *channel, *number, *value});
}
}  // namespace

void registerMappingCommands(CommandRegistry& registry, MapRouter& router, ITransport& transport)
{
    registry.add("map", mapUsage, [&router](const Arguments& args) { return mapCommand(router, args); });
    registry.add("midi", midiUsage, [&router](const Arguments& args) { return midiCommand(router, args); });
    registry.add("key", keyUsage, [&router](const Arguments& args) {
        return args.size() == 1 ? router.key(args[0]) : usageError(keyUsage);
    });
    registry.add("recq", recordQuantiseUsage, [&transport](const Arguments& args) {
        const auto division = args.size() == 1 ? parseInteger(args[0]) : std::nullopt;
        const bool off = args.size() == 1 && args[0] == "off";
        if (!off && !(division && (*division == 4 || *division == 8 || *division == 16 || *division == 32))) {
            return usageError(recordQuantiseUsage);
        }
        transport.setRecordQuantise(off ? 0 : *division);
        return success();
    });
}
}  // namespace daw
