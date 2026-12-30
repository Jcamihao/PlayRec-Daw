#include "app/Arguments.h"
#include "app/CommandRegistry.h"
#include "app/Subcommands.h"
#include "app/commands/Commands.h"
#include "core/ports/IClipboard.h"

namespace daw {
namespace {
const std::string copyUsage = "copy clip <clipe> | copy track <faixa>";
const std::string cutUsage = "cut clip <clipe>";
const std::string pasteUsage = "paste clip <faixa> <início> | paste track [faixa de referência]";

std::optional<Beats> parseBeats(const std::string& text)
{
    const auto number = parseNumber(text);
    return number ? std::optional<Beats>{Beats{*number}} : std::nullopt;
}

Status copyClipCommand(IClipboard& clipboard, const Arguments& args)
{
    const auto clip = args.size() == 1 ? parseId(args[0]) : std::nullopt;
    return clip ? clipboard.copyClip(*clip) : usageError(copyUsage);
}

Status copyTrackCommand(IClipboard& clipboard, const Arguments& args)
{
    const auto track = args.size() == 1 ? parseId(args[0]) : std::nullopt;
    return track ? clipboard.copyTrack(*track) : usageError(copyUsage);
}

Status cutClipCommand(IClipboard& clipboard, const Arguments& args)
{
    const auto clip = args.size() == 1 ? parseId(args[0]) : std::nullopt;
    return clip ? clipboard.cutClip(*clip) : usageError(cutUsage);
}

Status pasteClipCommand(IClipboard& clipboard, const Arguments& args)
{
    const auto track = args.size() == 2 ? parseId(args[0]) : std::nullopt;
    const auto at = args.size() == 2 ? parseBeats(args[1]) : std::nullopt;
    return track && at ? clipboard.paste(*track, *at) : usageError(pasteUsage);
}

Status pasteTrackCommand(IClipboard& clipboard, const Arguments& args)
{
    if (args.size() > 1) {
        return usageError(pasteUsage);
    }
    std::optional<Id> reference;
    if (args.size() == 1) {
        reference = parseId(args[0]);
        if (!reference) {
            return usageError(pasteUsage);
        }
    }
    return clipboard.paste(reference, Beats{0.0});
}
}  // namespace

void registerClipboardCommands(CommandRegistry& registry, IClipboard& clipboard)
{
    addSubcommands<IClipboard>(registry, "copy", copyUsage, clipboard,
                               {{"clip", copyClipCommand}, {"track", copyTrackCommand}});
    addSubcommands<IClipboard>(registry, "cut", cutUsage, clipboard, {{"clip", cutClipCommand}});
    addSubcommands<IClipboard>(registry, "paste", pasteUsage, clipboard,
                               {{"clip", pasteClipCommand}, {"track", pasteTrackCommand}});
}
}  // namespace daw
