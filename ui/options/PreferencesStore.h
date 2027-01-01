#pragma once

#include "core/Preferences.h"

#include <juce_events/juce_events.h>

#include <functional>

namespace daw::ui {
// As preferências em uso, gravadas no mesmo arquivo de configurações do tema. Mudar avisa os ouvintes.
class PreferencesStore : public juce::ChangeBroadcaster {
public:
    static PreferencesStore& instance();
    const Preferences& current() const { return current_; }
    void update(const std::function<void(Preferences&)>& change);

private:
    PreferencesStore();
    Preferences current_;
};

bool windowsReducesAnimations();  // Windows com "efeitos de animação" desligados

inline const Preferences& preferences() { return PreferencesStore::instance().current(); }
}  // namespace daw::ui
