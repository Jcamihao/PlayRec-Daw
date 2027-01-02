#pragma once

#include "core/MidiEvent.h"
#include "core/Status.h"

#include <charconv>
#include <cmath>
#include <map>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>

// Mapa de teclas e de controles MIDI. Puro: quem executa é o IMapTargets.
// Fonte: "cc:<canal>:<número>", "note:<canal>:<nota>" ou "key:<tecla>".
// Faixas e cenas valem pela posição (1 = primeira): o mapa é do app e serve a qualquer projeto.
namespace daw {
enum class TargetKind {
    play, stop, record, metronome, loop, stopAll, nextScene,  // sem número
    scene, stopTrack, volume, pan, mute, solo, arm,           // um número (cena ou faixa)
    clip                                                      // faixa e cena
};

struct Target {
    TargetKind kind = TargetKind::play;
    int first = 0;
    int second = 0;
    bool operator==(const Target&) const = default;
};

inline bool isContinuous(TargetKind kind) { return kind == TargetKind::volume || kind == TargetKind::pan; }

namespace detail {
struct TargetName {
    TargetKind kind;
    const char* name;
    int numbers;
};
inline constexpr TargetName targetNames[] = {
    {TargetKind::play, "play", 0},         {TargetKind::stop, "stop", 0},
    {TargetKind::record, "record", 0},     {TargetKind::metronome, "metronome", 0},
    {TargetKind::loop, "loop", 0},         {TargetKind::stopAll, "stopall", 0},
    {TargetKind::nextScene, "nextscene", 0}, {TargetKind::scene, "scene", 1},
    {TargetKind::stopTrack, "stoptrack", 1}, {TargetKind::volume, "volume", 1},
    {TargetKind::pan, "pan", 1},           {TargetKind::mute, "mute", 1},
    {TargetKind::solo, "solo", 1},         {TargetKind::arm, "arm", 1},
    {TargetKind::clip, "clip", 2},
};
}  // namespace detail

// "play", "volume:2", "clip:1:3".
inline std::optional<Target> parseTarget(std::string_view text)
{
    const auto name = text.substr(0, text.find(':'));
    for (const auto& entry : detail::targetNames) {
        if (name != entry.name) {
            continue;
        }
        Target target{entry.kind};
        auto rest = text.substr(name.size());
        for (int i = 0; i < entry.numbers; ++i) {
            if (rest.size() < 2 || rest.front() != ':') {
                return std::nullopt;
            }
            rest.remove_prefix(1);
            int& number = i == 0 ? target.first : target.second;
            const auto [last, error] = std::from_chars(rest.data(), rest.data() + rest.size(), number);
            if (error != std::errc{} || number < 1) {
                return std::nullopt;
            }
            rest.remove_prefix(static_cast<std::size_t>(last - rest.data()));
        }
        return rest.empty() ? std::optional{target} : std::nullopt;
    }
    return std::nullopt;
}

inline std::string targetText(const Target& target)
{
    for (const auto& entry : detail::targetNames) {
        if (entry.kind == target.kind) {
            std::string text = entry.name;
            if (entry.numbers > 0) {
                text += ":" + std::to_string(target.first);
            }
            if (entry.numbers > 1) {
                text += ":" + std::to_string(target.second);
            }
            return text;
        }
    }
    return {};
}

inline std::string midiSource(const MidiEvent& event)
{
    return std::string{event.note ? "note:" : "cc:"} + std::to_string(event.channel) + ":" + std::to_string(event.number);
}

inline std::string keySource(std::string_view key) { return "key:" + std::string{key}; }

// Fontes gravadas não têm espaço (o arquivo separa por espaço).
inline bool isSource(std::string_view source)
{
    return (source.starts_with("cc:") || source.starts_with("note:") || source.starts_with("key:"))
           && source.back() != ':' && source.find_first_of(" \t\r\n") == std::string_view::npos;
}

// O que o mapa controla. value: posição de 0 a 1 dos contínuos; vazio se o alvo não existe.
class IMapTargets {
public:
    virtual ~IMapTargets() = default;
    virtual std::optional<double> value(const Target& target) = 0;
    virtual Status set(const Target& target, double value) = 0;  // contínuos
    virtual Status trigger(const Target& target) = 0;            // botões
};

class MapRouter {
public:
    // Distância aceita entre o botão físico e o valor na tela (pouco mais de 2 passos de CC).
    static constexpr double tolerance = 0.02;

    explicit MapRouter(IMapTargets& targets) : targets_(targets) {}

    // "Esperar passar pelo valor" (true) ou "Pular para o valor".
    void setPickup(bool wait) { pickup_ = wait; }
    bool pickup() const { return pickup_; }

    // Uma fonte tem um alvo; um alvo pode ter várias fontes.
    Status bind(const std::string& source, const Target& target)
    {
        if (!isSource(source)) {
            return Error{"fonte inválida (cc:canal:número, note:canal:nota ou key:tecla)"};
        }
        if (isContinuous(target.kind) && !source.starts_with("cc:")) {
            return Error{"volume e pan só aceitam controle (CC)"};
        }
        bindings_[source] = Binding{target, false, 0.0, std::nullopt, false};
        return success();
    }

    bool unbind(const std::string& source) { return bindings_.erase(source) > 0; }
    void clear() { bindings_.clear(); }

    // Modo de mapa: a próxima fonte que chegar fica com o alvo. Vazio cancela.
    void learn(std::optional<Target> target) { learning_ = target; }
    bool learning() const { return learning_.has_value(); }

    Status midi(const MidiEvent& event) { return incoming(midiSource(event), event.value / 127.0, event.note); }
    // Tecla: cada aperto dispara uma vez.
    Status key(std::string_view name) { return incoming(keySource(name), 1.0, true); }

    std::string serialise() const
    {
        std::string text;
        for (const auto& [source, binding] : bindings_) {
            text += source + " " + targetText(binding.target) + "\n";
        }
        return text;
    }

    // Troca o mapa inteiro; linha que não se entende é pulada.
    void load(const std::string& text)
    {
        clear();
        std::istringstream lines{text};
        for (std::string line; std::getline(lines, line);) {
            std::istringstream words{line};
            std::string source;
            std::string target;
            if (words >> source >> target) {
                if (const auto parsed = parseTarget(target)) {
                    bind(source, *parsed);
                }
            }
        }
    }

private:
    struct Binding {
        Target target;
        bool engaged = false;        // o controle já alcançou o valor e o está levando
        double sent = 0.0;           // valor que ficou na tela depois do último envio
        std::optional<double> last;  // posição anterior do controle físico
        bool down = false;           // botão apertado (dispara só na subida)
    };

    // momentary: nota ou tecla, que disparam em qualquer valor acima de zero.
    Status incoming(const std::string& source, double value, bool momentary)
    {
        if (learning_ && value > 0.0) {
            const auto bound = bind(source, *learning_);
            if (bound.ok()) {
                learning_.reset();
                // O gesto de ensinar não executa o alvo.
                bindings_[source].down = !momentary;
                bindings_[source].last = value;
            }
            return bound;
        }
        const auto found = bindings_.find(source);
        if (found == bindings_.end()) {
            return success();
        }
        auto& binding = found->second;
        if (isContinuous(binding.target.kind)) {
            return move(binding, value);
        }
        const bool down = momentary ? value > 0.0 : value >= 0.5;
        const bool pressed = down && (momentary || !binding.down);
        binding.down = down;
        return pressed ? targets_.trigger(binding.target) : success();
    }

    Status move(Binding& binding, double value)
    {
        const auto current = targets_.value(binding.target);
        const auto last = binding.last;
        binding.last = value;
        if (!current) {
            return success();  // faixa que este projeto não tem
        }
        if (pickup_) {
            // Mexeram no controle pela tela: espera passar de novo.
            if (binding.engaged && std::abs(*current - binding.sent) > tolerance) {
                binding.engaged = false;
            }
            if (!binding.engaged) {
                binding.engaged = std::abs(value - *current) <= tolerance
                                  || (last && (*last - *current) * (value - *current) <= 0.0);
                if (!binding.engaged) {
                    return success();
                }
            }
        }
        const auto status = targets_.set(binding.target, value);
        binding.sent = targets_.value(binding.target).value_or(value);
        return status;
    }

    IMapTargets& targets_;
    std::map<std::string, Binding> bindings_;
    std::optional<Target> learning_;
    bool pickup_ = true;
};
}  // namespace daw
