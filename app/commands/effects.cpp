#include "app/Arguments.h"
#include "app/CommandRegistry.h"
#include "app/Subcommands.h"
#include "app/commands/Commands.h"
#include "core/ports/IEffects.h"

#include <iomanip>
#include <iostream>
#include <sstream>

namespace daw {
namespace {
const std::string helpText = "fx ls|add|rm|on|off|mv|params|set|resp|ir";
const std::string lsUsage = "fx ls <faixa>";
const std::string addUsage = "fx add <faixa> eq|comp|reverb|delay|eq3|eq5|eq8|geq10|geq15|geq31|ir|drive|amp|gate";
const std::string irUsage = "fx ir <id> [arquivo.wav|modelo.nam]";
const std::string respUsage = "fx resp <id> <taxa> <hz> [hz...]";
const std::string rmUsage = "fx rm <id>";
const std::string switchUsage = "fx on|off <id>";
const std::string mvUsage = "fx mv <id> <posição>";
const std::string paramsUsage = "fx params <id>";
const std::string setUsage = "fx set <id> <parâmetro> <valor>";

std::string number(double value)
{
    std::ostringstream out;
    out << std::fixed << std::setprecision(3) << value;
    return out.str();
}

Status ls(IEffects& effects, const Arguments& args)
{
    const auto track = args.size() == 1 ? parseId(args[0]) : std::nullopt;
    if (!track) {
        return usageError(lsUsage);
    }
    const auto list = effects.list(*track);
    if (!list.ok()) {
        return list.error();
    }
    for (std::size_t i = 0; i < list.value().size(); ++i) {
        const auto& effect = list.value()[i];
        std::cout << i << " id " << effect.id << " " << effectKindName(effect.kind) << " \"" << effect.name << "\" "
                  << (effect.enabled ? "ligado" : "desligado") << '\n';
    }
    return Status{std::monostate{}};
}

Status add(IEffects& effects, const Arguments& args)
{
    const auto track = args.size() == 2 ? parseId(args[0]) : std::nullopt;
    const auto kind = args.size() == 2 ? parseEffectKind(args[1]) : std::nullopt;
    if (!track || !kind) {
        return usageError(addUsage);
    }
    const auto added = effects.add(*track, *kind);
    if (!added.ok()) {
        return added.error();
    }
    std::cout << "efeito " << added.value() << '\n';
    return Status{std::monostate{}};
}

Status rm(IEffects& effects, const Arguments& args)
{
    const auto id = args.size() == 1 ? parseId(args[0]) : std::nullopt;
    return id ? effects.remove(*id) : usageError(rmUsage);
}

Status toggle(IEffects& effects, const Arguments& args, bool enabled)
{
    const auto id = args.size() == 1 ? parseId(args[0]) : std::nullopt;
    return id ? effects.setEnabled(*id, enabled) : usageError(switchUsage);
}

Status on(IEffects& effects, const Arguments& args) { return toggle(effects, args, true); }
Status off(IEffects& effects, const Arguments& args) { return toggle(effects, args, false); }

Status mv(IEffects& effects, const Arguments& args)
{
    const auto id = args.size() == 2 ? parseId(args[0]) : std::nullopt;
    const auto index = args.size() == 2 ? parseInteger(args[1]) : std::nullopt;
    if (!id || !index) {
        return usageError(mvUsage);
    }
    return effects.move(*id, *index);
}

Status params(IEffects& effects, const Arguments& args)
{
    const auto id = args.size() == 1 ? parseId(args[0]) : std::nullopt;
    if (!id) {
        return usageError(paramsUsage);
    }
    const auto list = effects.params(*id);
    if (!list.ok()) {
        return list.error();
    }
    for (const auto& param : list.value()) {
        std::cout << param.key << " \"" << param.name << "\" = " << number(param.value);
        if (!param.unit.empty()) {
            std::cout << " " << param.unit;
        }
        std::cout << " (" << number(param.min) << " a " << number(param.max) << ")\n";
    }
    return Status{std::monostate{}};
}

Status resp(IEffects& effects, const Arguments& args)
{
    const auto id = args.size() >= 3 ? parseId(args[0]) : std::nullopt;
    const auto rate = args.size() >= 3 ? parseNumber(args[1]) : std::nullopt;
    if (!id || !rate) {
        return usageError(respUsage);
    }
    std::vector<double> freqs;
    for (std::size_t i = 2; i < args.size(); ++i) {
        const auto hz = parseNumber(args[i]);
        if (!hz) {
            return usageError(respUsage);
        }
        freqs.push_back(*hz);
    }
    const auto db = effects.response(*id, *rate, freqs);
    if (!db.ok()) {
        return db.error();
    }
    for (std::size_t i = 0; i < freqs.size(); ++i) {
        std::cout << number(freqs[i]) << " Hz " << number(db.value()[i]) << " dB\n";
    }
    return Status{std::monostate{}};
}

Status ir(IEffects& effects, const Arguments& args)
{
    const auto id = !args.empty() && args.size() <= 2 ? parseId(args[0]) : std::nullopt;
    if (!id) {
        return usageError(irUsage);
    }
    if (args.size() == 2) {
        return effects.setIr(*id, args[1]);
    }
    const auto info = effects.ir(*id);
    if (!info.ok()) {
        return info.error();
    }
    const auto& state = info.value();
    std::cout << "arquivo " << (state.path.empty() ? std::string("nenhum") : state.path) << '\n';
    std::cout << "estado " << (state.loaded ? "carregado" : "não carregado") << '\n';
    if (!state.detail.empty()) {
        std::cout << "modelo " << state.detail << '\n';
    }
    if (!state.error.empty()) {
        std::cout << "motivo " << state.error << '\n';
    }
    return Status{std::monostate{}};
}

Status set(IEffects& effects, const Arguments& args)
{
    const auto id = args.size() == 3 ? parseId(args[0]) : std::nullopt;
    const auto value = args.size() == 3 ? parseNumber(args[2]) : std::nullopt;
    if (!id || !value) {
        return usageError(setUsage);
    }
    return effects.setParam(*id, args[1], *value);
}
}  // namespace

void registerEffectCommands(CommandRegistry& registry, IEffects& effects)
{
    addSubcommands<IEffects>(registry, "fx", helpText, effects,
                             {{"ls", ls},
                              {"add", add},
                              {"rm", rm},
                              {"on", on},
                              {"off", off},
                              {"mv", mv},
                              {"params", params},
                              {"set", set},
                              {"resp", resp},
                              {"ir", ir}});
}
}  // namespace daw
