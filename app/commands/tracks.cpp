#include "app/Arguments.h"
#include "app/CommandRegistry.h"
#include "app/commands/Commands.h"
#include "core/ChannelTracks.h"
#include "core/TrackIcon.h"
#include "core/ports/ITracks.h"

#include <iostream>

namespace daw {
namespace {
const std::string addUsage = "track add audio|midi [nome]";
const std::string removeUsage = "track rm <id...>";
const std::string renameUsage = "track rename <id> <nome>";
const std::string moveUsage = "track move <id> <posição, 0 = primeira>";
const std::string armUsage = "track arm <id> on|off";
const std::string inputUsage = "track in <id> <nome da entrada> | track in <id> padrao";
const std::string listUsage = "track ls";
const std::string channelsUsage = "track canais [\"Entrada N=nome\"...]";
const std::string monitorUsage = "track monitor <id> off|auto|on";
const std::string iconUsage = "track icon <id> <nome>|none";

Status addTrack(ITracks& tracks, const Arguments& args)
{
    const bool validKind = !args.empty() && (args[0] == "audio" || args[0] == "midi");
    if (!validKind || args.size() > 2) {
        return usageError(addUsage);
    }
    const auto kind = args[0] == "midi" ? TrackKind::midi : TrackKind::audio;
    const auto added = tracks.add(kind, args.size() == 2 ? args[1] : std::string{});
    if (!added.ok()) {
        return added.error();
    }
    std::cout << "faixa " << added.value() << '\n';
    return Status{std::monostate{}};
}

// Uma faixa por canal de entrada sem faixa. Os argumentos fazem o papel dos nomes das Opções.
Status addChannelTracks(ITracks& tracks, const IDevices& devices, const Arguments& args)
{
    Preferences names;
    for (const auto& arg : args) {
        const auto equals = arg.find('=');
        if (equals == std::string::npos) {
            return usageError(channelsUsage);
        }
        setInputName(names, arg.substr(0, equals), arg.substr(equals + 1));
    }
    const auto created = createChannelTracks(devices, tracks, names);
    if (!created.ok()) {
        return created.error();
    }
    std::cout << "faixas criadas: " << created.value() << '\n';
    return Status{std::monostate{}};
}

Status removeTrack(ITracks& tracks, const Arguments& args)
{
    std::vector<Id> ids;
    for (const auto& arg : args) {
        const auto id = parseId(arg);
        if (!id) {
            return usageError(removeUsage);
        }
        ids.push_back(*id);
    }
    if (ids.empty()) {
        return usageError(removeUsage);
    }
    return ids.size() == 1 ? tracks.remove(ids.front()) : tracks.removeAll(ids);
}

Status renameTrack(ITracks& tracks, const Arguments& args)
{
    const auto id = args.size() == 2 ? parseId(args[0]) : std::nullopt;
    return id ? tracks.rename(*id, args[1]) : usageError(renameUsage);
}

Status moveTrack(ITracks& tracks, const Arguments& args)
{
    const auto id = args.size() == 2 ? parseId(args[0]) : std::nullopt;
    const auto index = args.size() == 2 ? parseInteger(args[1]) : std::nullopt;
    return id && index ? tracks.move(*id, *index) : usageError(moveUsage);
}

Status armTrack(ITracks& tracks, const Arguments& args)
{
    const auto id = args.size() == 2 ? parseId(args[0]) : std::nullopt;
    const auto armed = args.size() == 2 ? parseSwitch(args[1]) : std::nullopt;
    return id && armed ? tracks.arm(*id, *armed) : usageError(armUsage);
}

Status setTrackInput(ITracks& tracks, const Arguments& args)
{
    if (args.size() != 2) {
        return usageError(inputUsage);
    }
    const auto id = parseId(args[0]);
    if (!id) {
        return usageError(inputUsage);
    }
    if (args[1] == "padrao") {
        return tracks.setInput(*id, std::nullopt);
    }
    return tracks.setInput(*id, args[1]);
}

Status setTrackMonitor(ITracks& tracks, const Arguments& args)
{
    const auto id = args.size() == 2 ? parseId(args[0]) : std::nullopt;
    if (!id) {
        return usageError(monitorUsage);
    }
    if (args[1] == "off") {
        return tracks.setMonitor(*id, MonitorMode::off);
    }
    if (args[1] == "auto") {
        return tracks.setMonitor(*id, MonitorMode::automatic);
    }
    if (args[1] == "on") {
        return tracks.setMonitor(*id, MonitorMode::on);
    }
    return usageError(monitorUsage);
}

Status setTrackIcon(ITracks& tracks, const Arguments& args)
{
    const auto id = args.size() == 2 ? parseId(args[0]) : std::nullopt;
    if (!id) {
        return usageError(iconUsage);
    }
    if (args[1] == "none") {
        return tracks.setIcon(*id, std::nullopt);
    }
    const auto* icon = findTrackIcon(args[1]);
    if (icon == nullptr) {
        return Error{"ícone desconhecido: " + args[1] + " (use o nome ou o id de um ícone do catálogo, ou none)"};
    }
    return tracks.setIcon(*id, std::string{icon->id});
}

// Árvore: cada grupo seguido dos membros, recuados. O número é a posição entre irmãos.
void printLevel(const std::vector<TrackInfo>& tracks, std::optional<Id> group, const std::string& indent)
{
    int index = 0;
    for (const auto& track : tracks) {
        if (track.group != group) {
            continue;
        }
        const std::string label = track.kind == TrackKind::midi    ? "midi "
                                  : track.kind == TrackKind::group ? "group"
                                                                   : "audio";
        std::cout << indent << index++ << ": id " << track.id << ' ' << label << " \"" << track.name << "\" gain "
                  << track.gain.value() << " dB pan " << track.pan.value() << (track.mute ? " mute" : "")
                  << (track.solo ? " solo" : "") << (track.armed ? " armada" : "");
        if (track.colour) {
            std::cout << " cor " << track.colour->hex();
        }
        if (track.icon) {
            std::cout << " ícone " << *track.icon;
        }
        if (track.input) {
            std::cout << " entrada \"" << *track.input << "\"";
        }
        if (track.monitor != MonitorMode::off) {
            std::cout << (track.monitor == MonitorMode::on ? " monitor on" : " monitor auto");
        }
        std::cout << '\n';
        if (track.kind == TrackKind::group) {
            printLevel(tracks, track.id, indent + "  ");
        }
    }
}

Status printTracks(ITracks& tracks, const Arguments& args)
{
    if (!args.empty()) {
        return usageError(listUsage);
    }
    const auto list = tracks.list();
    if (!list.ok()) {
        return list.error();
    }
    printLevel(list.value(), std::nullopt, "");
    return Status{std::monostate{}};
}

using Subcommand = Status (*)(ITracks&, const Arguments&);

Subcommand findSubcommand(const std::string& name)
{
    if (name == "add") {
        return addTrack;
    }
    if (name == "rm") {
        return removeTrack;
    }
    if (name == "rename") {
        return renameTrack;
    }
    if (name == "move") {
        return moveTrack;
    }
    if (name == "arm") {
        return armTrack;
    }
    if (name == "in") {
        return setTrackInput;
    }
    if (name == "monitor") {
        return setTrackMonitor;
    }
    if (name == "icon") {
        return setTrackIcon;
    }
    if (name == "ls") {
        return printTracks;
    }
    return nullptr;
}
}  // namespace

void registerTrackCommands(CommandRegistry& registry, ITracks& tracks, const IDevices& devices)
{
    const auto help = addUsage + " | " + removeUsage + " | " + renameUsage + " | " + moveUsage + " | " + armUsage
                      + " | " + inputUsage + " | " + monitorUsage + " | " + iconUsage + " | " + listUsage + " | " + channelsUsage;
    registry.add("track", help, [&tracks, &devices, help](const Arguments& args) {
        if (!args.empty() && args[0] == "canais") {
            return addChannelTracks(tracks, devices, Arguments(args.begin() + 1, args.end()));
        }
        const auto subcommand = args.empty() ? nullptr : findSubcommand(args[0]);
        if (subcommand == nullptr) {
            return usageError(help);
        }
        return subcommand(tracks, Arguments(args.begin() + 1, args.end()));
    });
}
}  // namespace daw
