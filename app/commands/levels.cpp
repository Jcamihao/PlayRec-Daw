#include "app/Arguments.h"
#include "app/CommandRegistry.h"
#include "app/commands/Commands.h"
#include "core/ports/ILevels.h"
#include "core/ports/ITracks.h"

#include <iomanip>
#include <iostream>
#include <map>
#include <sstream>

namespace daw {
namespace {
const std::string usage = "level ls | level reset <id|master>";

std::string db(GainDb value)
{
    std::ostringstream out;
    out << std::fixed << std::setprecision(1) << value.value();
    return out.str();
}

Status printLevels(ITracks& tracks, const ILevels& levels)
{
    const auto list = tracks.list();
    if (!list.ok()) {
        return list.error();
    }
    std::map<Id, LevelInfo> measured;
    for (const auto& level : levels.levels()) {
        measured.insert({level.track, level});
    }
    const auto silent = GainDb::from(-100.0).value_or(*GainDb::from(0.0));
    for (const auto& track : list.value()) {
        if (track.kind == TrackKind::group) {
            continue;  // medidor do submix: quando o motor medir
        }
        const auto found = measured.find(track.id);
        const LevelInfo fallback{track.id, silent, silent};
        const auto& info = found != measured.end() ? found->second : fallback;
        std::cout << "id " << track.id << " \"" << track.name << "\" nível " << db(info.level)
                  << " dB pico " << db(info.peak) << " dB\n";
    }
    const auto master = measured.find(levels.masterId());
    const LevelInfo silentInfo{0, silent, silent};
    const auto& info = master != measured.end() ? master->second : silentInfo;
    std::cout << "master nível " << db(info.level) << " dB pico " << db(info.peak) << " dB\n";
    return Status{std::monostate{}};
}

Status handleLevel(ILevels& levels, ITracks& tracks, const Arguments& args)
{
    if (args.size() == 1 && args[0] == "ls") {
        return printLevels(tracks, levels);
    }
    if (args.size() == 2 && args[0] == "reset") {
        if (args[1] == "master") {
            return levels.resetPeak(levels.masterId());
        }
        const auto id = parseId(args[1]);
        return id ? levels.resetPeak(*id) : usageError(usage);
    }
    return usageError(usage);
}
}  // namespace

void registerLevelCommands(CommandRegistry& registry, ILevels& levels, ITracks& tracks)
{
    registry.add("level", usage, [&levels, &tracks](const Arguments& args) {
        return handleLevel(levels, tracks, args);
    });
}
}  // namespace daw
