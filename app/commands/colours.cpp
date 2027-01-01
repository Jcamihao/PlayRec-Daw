#include "app/Arguments.h"
#include "app/CommandRegistry.h"
#include "app/commands/Commands.h"
#include "core/Colour.h"
#include "core/ports/IClips.h"
#include "core/ports/ITracks.h"

namespace daw {
namespace {
const std::string trackUsage = "color track <id> <#RRGGBB>|default";
const std::string clipUsage = "color clip <id> <#RRGGBB>|default";

// Serve a faixa/grupo (ITracks) e o clipe (IClips): ambos têm setColour com a mesma forma.
template <class Port>
Status applyColour(Port& port, const Arguments& args, const std::string& usage)
{
    const auto id = args.size() == 2 ? parseId(args[0]) : std::nullopt;
    if (!id) {
        return usageError(usage);
    }
    if (args[1] == "default") {
        return port.setColour(*id, std::nullopt);
    }
    const auto colour = Colour::from(args[1]);
    if (!colour) {
        return Error{"cor inválida; use #RRGGBB ou default"};
    }
    return port.setColour(*id, *colour);
}
}  // namespace

void registerColourCommands(CommandRegistry& registry, ITracks& tracks, IClips& clips)
{
    const auto help = trackUsage + " | " + clipUsage;
    registry.add("color", help, [&tracks, &clips, help](const Arguments& args) {
        if (args.empty()) {
            return usageError(help);
        }
        const Arguments rest(args.begin() + 1, args.end());
        if (args[0] == "track") {
            return applyColour(tracks, rest, trackUsage);
        }
        if (args[0] == "clip") {
            return applyColour(clips, rest, clipUsage);
        }
        return usageError(help);
    });
}
}  // namespace daw
