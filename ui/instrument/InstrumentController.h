#pragma once

#include "core/Id.h"
#include "core/InstrumentChoice.h"

#include <juce_events/juce_events.h>

#include <functional>
#include <map>
#include <optional>
#include <string>

namespace daw {
class Backend;
}

namespace daw::ui {
// Trocas de instrumento pedidas pela tela: estado de carga do VST, avisos e o que o botão do aviso faz.
// A cadeia, o mixer e o cabeçalho da faixa leem daqui.
class InstrumentController : private juce::Timer {
public:
    explicit InstrumentController(Backend& backend) : backend_(backend) {}

    std::function<void()> onChanged;                        // o projeto ou o estado de carga mudou
    std::function<void(const InstrumentNotice&)> onNotice;  // aviso embaixo da tela
    std::function<void(const std::string&)> onError;
    std::function<void()> onPlaced;                         // abre a cadeia da faixa

    void choose(Id track, const InstrumentChoice& choice);
    void cancel(Id track);  // antes de abrir, ou fecha o cartão de "não abriu"
    void retry(Id track);
    void runNotice(InstrumentNotice::Action action);
    const InstrumentLoad* loadOn(Id track) const;
    void setPreviewLoad(Id track, InstrumentLoad load) { loads_[track] = std::move(load); }  // só o snapshot
    static double now() { return juce::Time::getMillisecondCounterHiRes() / 1000.0; }

private:
    void timerCallback() override;
    void apply(Id track, const InstrumentChoice& choice);
    std::string trackName(Id track) const;
    void notify(const InstrumentNotice& notice);
    void changed();

    Backend& backend_;
    std::map<Id, InstrumentLoad> loads_;
    std::optional<Id> retryTrack_;
    InstrumentChoice retryChoice_;
};
}  // namespace daw::ui
