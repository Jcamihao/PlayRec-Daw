#include "app/Subcommands.h"
#include "app/commands/Commands.h"
#include "core/ports/ISampler.h"

#include <iostream>

namespace daw {
namespace {
const std::string addUsage = "sampler add <faixa MIDI>";
const std::string zoneUsage = "sampler zone <sampler> <arquivo de áudio> <nota baixa> <nota raiz> <nota alta>  (drum rack: baixa = raiz = alta)";
const std::string removeUsage = "sampler rm <sampler> <zona>";
const std::string listUsage = "sampler ls <sampler>";

Status addSampler(ISampler& samplers, const Arguments& args)
{
    const auto track = args.size() == 1 ? parseId(args[0]) : std::nullopt;
    if (!track) {
        return usageError(addUsage);
    }
    const auto added = samplers.add(*track);
    if (!added.ok()) {
        return added.error();
    }
    std::cout << "sampler " << added.value() << '\n';
    return Status{std::monostate{}};
}

Status addZone(ISampler& samplers, const Arguments& args)
{
    const bool validCount = args.size() == 5;
    const auto sampler = validCount ? parseId(args[0]) : std::nullopt;
    const auto low = validCount ? parseInteger(args[2]) : std::nullopt;
    const auto root = validCount ? parseInteger(args[3]) : std::nullopt;
    const auto high = validCount ? parseInteger(args[4]) : std::nullopt;
    if (!sampler || !low || !root || !high) {
        return usageError(zoneUsage);
    }
    return samplers.addZone(*sampler, toPath(args[1]), *low, *root, *high);
}

Status removeZone(ISampler& samplers, const Arguments& args)
{
    const auto sampler = args.size() == 2 ? parseId(args[0]) : std::nullopt;
    const auto zone = args.size() == 2 ? parseInteger(args[1]) : std::nullopt;
    if (!sampler || !zone) {
        return usageError(removeUsage);
    }
    return samplers.removeZone(*sampler, *zone);
}

Status printZones(ISampler& samplers, const Arguments& args)
{
    const auto sampler = args.size() == 1 ? parseId(args[0]) : std::nullopt;
    if (!sampler) {
        return usageError(listUsage);
    }
    const auto zones = samplers.zones(*sampler);
    if (!zones.ok()) {
        return zones.error();
    }
    for (const auto& zone : zones.value()) {
        const auto media = zone.file.u8string();
        std::cout << "zona " << zone.index << " baixa " << zone.low << " raiz " << zone.root << " alta " << zone.high
                  << " " << std::string(media.begin(), media.end()) << '\n';
    }
    return Status{std::monostate{}};
}
}  // namespace

void registerSamplerCommands(CommandRegistry& registry, ISampler& samplers)
{
    const auto help = addUsage + " | " + zoneUsage + " | " + removeUsage + " | " + listUsage;
    addSubcommands<ISampler>(registry, "sampler", help, samplers,
                             {{"add", addSampler}, {"zone", addZone}, {"rm", removeZone}, {"ls", printZones}});
}
}  // namespace daw
