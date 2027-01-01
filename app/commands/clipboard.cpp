#include "app/Arguments.h"
#include "app/CommandRegistry.h"
#include "app/Subcommands.h"
#include "app/commands/Commands.h"
#include "core/ports/IClipboard.h"

namespace daw {
namespace {
const std::string copyUsage = "copy clip <clipe...> | copy track <faixa...>";
const std::string cutUsage = "cut clip <clipe...>";
const std::string pasteUsage = "paste clip <faixa> <início> | paste track";
const std::string duplicateUsage = "duplicate clip <clipe...> | duplicate track <faixa...>";

std::optional<std::vector<Id>> parseIds(const Arguments& args)
{
    std::vector<Id> ids;
    for (const auto& text : args) {
        const auto id = parseId(text);
        if (!id) {
            return std::nullopt;
        }
        ids.push_back(*id);
    }
    return ids.empty() ? std::nullopt : std::optional{ids};
}

template <class T>
Status done(const Result<T>& result)
{
    return result.ok() ? Status{std::monostate{}} : Status{result.error()};
}

Status copyClipCommand(IClipboard& clipboard, const Arguments& args)
{
    const auto ids = parseIds(args);
    return ids ? clipboard.copyClips(*ids) : usageError(copyUsage);
}

Status copyTrackCommand(IClipboard& clipboard, const Arguments& args)
{
    const auto ids = parseIds(args);
    return ids ? clipboard.copyTracks(*ids) : usageError(copyUsage);
}

Status cutClipCommand(IClipboard& clipboard, const Arguments& args)
{
    const auto ids = parseIds(args);
    return ids ? clipboard.cutClips(*ids) : usageError(cutUsage);
}

Status pasteClipCommand(IClipboard& clipboard, const Arguments& args)
{
    const auto track = args.size() == 2 ? parseId(args[0]) : std::nullopt;
    const auto at = args.size() == 2 ? parseNumber(args[1]) : std::nullopt;
    return track && at ? done(clipboard.pasteClips(*track, Beats{*at})) : usageError(pasteUsage);
}

Status pasteTrackCommand(IClipboard& clipboard, const Arguments& args)
{
    return args.empty() ? done(clipboard.pasteTracks()) : usageError(pasteUsage);
}

Status duplicateClipCommand(IClipboard& clipboard, const Arguments& args)
{
    const auto ids = parseIds(args);
    return ids ? done(clipboard.duplicateClips(*ids)) : usageError(duplicateUsage);
}

Status duplicateTrackCommand(IClipboard& clipboard, const Arguments& args)
{
    const auto ids = parseIds(args);
    return ids ? done(clipboard.duplicateTracks(*ids)) : usageError(duplicateUsage);
}
}  // namespace

void registerClipboardCommands(CommandRegistry& registry, IClipboard& clipboard)
{
    addSubcommands<IClipboard>(registry, "copy", copyUsage, clipboard,
                               {{"clip", copyClipCommand}, {"track", copyTrackCommand}});
    addSubcommands<IClipboard>(registry, "cut", cutUsage, clipboard, {{"clip", cutClipCommand}});
    addSubcommands<IClipboard>(registry, "paste", pasteUsage, clipboard,
                               {{"clip", pasteClipCommand}, {"track", pasteTrackCommand}});
    addSubcommands<IClipboard>(registry, "duplicate", duplicateUsage, clipboard,
                               {{"clip", duplicateClipCommand}, {"track", duplicateTrackCommand}});
}
}  // namespace daw
