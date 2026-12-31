#pragma once

#include "core/ports/ILevels.h"
#include "engine/EngineContext.h"

#include <map>

// Interno ao engine/: não incluir de app/.
namespace daw {
// Lê os medidores do motor: LevelMeterPlugin por faixa e os níveis do master no
// contexto de reprodução. O pico é nosso: fica até resetPeak (design: clique zera).
class TracktionLevels : public ILevels {
public:
    explicit TracktionLevels(EngineContext& context) : context_(context) {}

    std::vector<LevelInfo> levels() const override;
    Status resetPeak(Id track) override;
    Id masterId() const override;

private:
    // Um cliente de medição por faixa; troca de medidor quando o plugin troca.
    struct Channel {
        ~Channel();
        Channel() = default;
        Channel(const Channel&) = delete;
        Channel& operator=(const Channel&) = delete;

        void attach(tracktion::LevelMeasurer* measurer);
        // L/R, com nível MIDI como alternativa. A leitura zera o medidor do motor, e timeline e mixer
        // leem no mesmo tick: o valor é guardado por um instante para os dois verem o mesmo.
        double levelDb() const;
        double read() const;
        mutable double cachedDb = -100.0;
        mutable juce::uint32 readAt = 0;
        mutable double shownDb = -100.0;  // sobe na hora, desce aos poucos (balística do medidor)

        juce::WeakReference<tracktion::LevelMeasurer> measurer;
        std::unique_ptr<tracktion::LevelMeasurer::Client> client;
    };

    Channel& channelFor(Id id) const;
    LevelInfo makeInfo(Id id, double levelDb) const;

    EngineContext& context_;
    mutable std::map<Id, Channel> channels_;
    mutable std::map<Id, double> peaks_;
};
}  // namespace daw
