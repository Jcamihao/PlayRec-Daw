#pragma once

#include <juce_graphics/juce_graphics.h>

#include <map>
#include <string>

namespace daw::ui {
// Um tema: nome e cores por token (ex.: "fundo", "destaque"). Vem do JSON embutido.
class Theme {
public:
    // Lê temas/tema-<id>.json. Token ausente vira magenta, para o erro aparecer na tela.
    static Theme load(const juce::String& id);

    const juce::String& id() const { return id_; }
    const juce::String& name() const { return name_; }
    juce::Colour colour(const juce::String& token) const;

private:
    juce::String id_;
    juce::String name_;
    std::map<std::string, juce::Colour> colours_;
};
}  // namespace daw::ui
