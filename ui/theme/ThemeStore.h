#pragma once

#include "ui/theme/Theme.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <vector>

namespace daw::ui {
// Temas carregados e o escolhido. Trocar avisa os ouvintes (repintura ao vivo) e grava a escolha.
class ThemeStore : public juce::ChangeBroadcaster {
public:
    static ThemeStore& instance();

    int count() const { return static_cast<int>(themes_.size()); }
    const Theme& theme(int index) const { return themes_[static_cast<size_t>(index)]; }
    const Theme& current() const { return themes_[static_cast<size_t>(currentIndex_)]; }
    static juce::String description(const juce::String& id);

    // Troca o tema; persist = false só para a prévia (snapshot) não mudar a escolha do usuário.
    void select(const juce::String& id, bool persist);
    void loadSaved();  // aplica o tema gravado (ou o padrão Espaço)

    // Animações da interface (estilo.json animacao.ligada). Gravado nas preferências; padrão ligado.
    bool animationsEnabled() const;  // a escolha e, se pedido, o que o Windows permite
    bool animationsChosen() const;
    void setAnimationsEnabled(bool enabled);

    // Larguras de painel (navegador, cabeçalho da timeline). setLayoutWidth só guarda na memória; saveSettings grava.
    int layoutWidth(const juce::String& key, int fallback) const;
    void setLayoutWidth(const juce::String& key, int width);
    void saveSettings();
    // O arquivo de configurações é um só: as preferências (ui/options) usam este.
    juce::PropertiesFile& settings() { return settings_; }

private:
    ThemeStore();

    std::vector<Theme> themes_;
    int currentIndex_ = 0;
    juce::PropertiesFile settings_;
};

// Cor do token no tema atual. Nenhuma cor literal em ui/: tudo passa por aqui.
juce::Colour token(const juce::String& name);
}  // namespace daw::ui
