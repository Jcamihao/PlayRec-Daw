#include "app/Arguments.h"
#include "app/CommandRegistry.h"
#include "app/Subcommands.h"
#include "app/commands/Commands.h"
#include "core/Status.h"
#include "core/ports/ITimbres.h"

#include <iostream>

namespace daw {
namespace {
const std::string helpText = "timbre ls|show|preview|apply|save|update|revert|detach|rename|fav|rm";
const std::string showUsage = "timbre show <faixa>";
const std::string previewUsage = "timbre preview <id> <faixa>";
const std::string applyUsage = "timbre apply <id> <faixa>";
const std::string saveUsage = "timbre save <faixa> \"<nome>\" <Violão|Guitarra|Piano|Outros> [fav] [substituir]";
const std::string updateUsage = "timbre update <faixa>";
const std::string revertUsage = "timbre revert <faixa>";
const std::string detachUsage = "timbre detach <faixa>";
const std::string renameUsage = "timbre rename <id> \"<nome>\"";
const std::string favUsage = "timbre fav <id> on|off";
const std::string rmUsage = "timbre rm <id>";

void print(const std::vector<TimbrePlugin>& plugins, const char* prefix)
{
    for (const auto& plugin : plugins) {
        std::cout << prefix << plugin.kind << " \"" << plugin.name << "\" " << (plugin.enabled ? "ligado" : "desligado")
                  << (plugin.instrument ? " instrumento" : "") << (plugin.missing ? " ausente" : "");
        if (!plugin.missingFile.empty()) {
            std::cout << " sem-arquivo " << plugin.missingFile;
        }
        std::cout << '\n';
    }
}

Status ls(ITimbres& timbres, const Arguments& args)
{
    if (!args.empty()) {
        return usageError("timbre ls");
    }
    for (const auto& timbre : timbres.list()) {
        std::cout << timbre.id << ' ' << timbre.group << " \"" << timbre.name << '"' << (timbre.favorite ? " fav" : "")
                  << (timbre.instrument ? " instrumento" : "") << (anyMissing(timbre.plugins) ? " falta" : "") << '\n';
        print(timbre.plugins, "  ");
    }
    return Status{std::monostate{}};
}

Status show(ITimbres& timbres, const Arguments& args)
{
    const auto track = args.size() == 1 ? parseId(args[0]) : std::nullopt;
    if (!track) {
        return usageError(showUsage);
    }
    const auto state = timbres.onTrack(*track);
    if (!state.ok()) {
        return state.error();
    }
    const auto& value = state.value();
    if (value.id.empty()) {
        std::cout << "sem timbre\n";
    } else {
        std::cout << "timbre " << value.id << " \"" << value.name << '"' << (value.modified ? " alterado" : "") << '\n';
    }
    print(value.chain, "  ");
    return Status{std::monostate{}};
}

Status preview(ITimbres& timbres, const Arguments& args)
{
    const auto track = args.size() == 2 ? parseId(args[1]) : std::nullopt;
    if (!track) {
        return usageError(previewUsage);
    }
    const auto plan = timbres.preview(args[0], *track);
    if (!plan.ok()) {
        return plan.error();
    }
    if (!plan.value().blocked.empty()) {
        std::cout << "bloqueado " << plan.value().blocked << '\n';
    }
    std::cout << "confirmar " << (plan.value().confirm ? "sim" : "não") << '\n';
    print(plan.value().leaving, "sai ");
    print(plan.value().entering, "entra ");
    return Status{std::monostate{}};
}

Status apply(ITimbres& timbres, const Arguments& args)
{
    const auto track = args.size() == 2 ? parseId(args[1]) : std::nullopt;
    return track ? timbres.apply(args[0], *track) : usageError(applyUsage);
}

Status save(ITimbres& timbres, const Arguments& args)
{
    const auto track = args.size() >= 3 && args.size() <= 5 ? parseId(args[0]) : std::nullopt;
    if (!track) {
        return usageError(saveUsage);
    }
    bool favorite = false, replace = false;
    for (std::size_t i = 3; i < args.size(); ++i) {
        if (args[i] == "fav") {
            favorite = true;
        } else if (args[i] == "substituir") {
            replace = true;
        } else {
            return usageError(saveUsage);
        }
    }
    const auto saved = timbres.save(*track, args[1], args[2], favorite, replace);
    if (!saved.ok()) {
        return saved.error();
    }
    std::cout << "timbre " << saved.value() << '\n';
    return Status{std::monostate{}};
}

Status update(ITimbres& timbres, const Arguments& args)
{
    const auto track = args.size() == 1 ? parseId(args[0]) : std::nullopt;
    return track ? timbres.update(*track) : usageError(updateUsage);
}

Status revert(ITimbres& timbres, const Arguments& args)
{
    const auto track = args.size() == 1 ? parseId(args[0]) : std::nullopt;
    return track ? timbres.revert(*track) : usageError(revertUsage);
}

Status detach(ITimbres& timbres, const Arguments& args)
{
    const auto track = args.size() == 1 ? parseId(args[0]) : std::nullopt;
    return track ? timbres.detach(*track) : usageError(detachUsage);
}

Status rename(ITimbres& timbres, const Arguments& args)
{
    return args.size() == 2 ? timbres.rename(args[0], args[1]) : usageError(renameUsage);
}

Status fav(ITimbres& timbres, const Arguments& args)
{
    const auto on = args.size() == 2 ? parseSwitch(args[1]) : std::nullopt;
    return on ? timbres.setFavorite(args[0], *on) : usageError(favUsage);
}

Status rm(ITimbres& timbres, const Arguments& args)
{
    return args.size() == 1 ? timbres.remove(args[0]) : usageError(rmUsage);
}
}  // namespace

void registerTimbreCommands(CommandRegistry& registry, ITimbres& timbres)
{
    addSubcommands<ITimbres>(registry, "timbre", helpText, timbres,
                             {{"ls", ls},
                              {"show", show},
                              {"preview", preview},
                              {"apply", apply},
                              {"save", save},
                              {"update", update},
                              {"revert", revert},
                              {"detach", detach},
                              {"rename", rename},
                              {"fav", fav},
                              {"rm", rm}});
}
}  // namespace daw
