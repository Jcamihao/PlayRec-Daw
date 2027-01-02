#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace daw::ui {
// Menu do mockup (painel de 262 px, itens de 34 px com atalho à direita).
class MenuPanel : public juce::Component {
public:
    struct Item {
        juce::String label;
        juce::String note;
        bool enabled = true;
        bool keepOpen = false;  // abre outra camada (cor): o menu fica aberto
        std::function<void()> action;
    };

    MenuPanel(std::vector<Item> items, float width = 262.0f);
    // Mais alto que maxHeight (32 canais de entrada): encolhe e passa a rolar, em vez de sair cortado.
    void fit(int maxHeight);
    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override;
    void paint(juce::Graphics& g) override;
    void mouseMove(const juce::MouseEvent& e) override;
    void mouseExit(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;

    std::function<void()> onDone;  // fecha o menu (chamado de forma assíncrona)

private:
    int itemAt(juce::Point<float> at) const;
    std::vector<Item> items_;
    int hover_ = -1;
    float width_;
    float scroll_ = 0.0f;  // pixels rolados
};

// Seletor do mockup (300 px): paleta do tema (paleta-1 a paleta-24), recentes, cor livre
// (quadrado de saturação/brilho, faixa de matiz e hex) e, nos clipes, voltar à cor da faixa.
// Faixas e grupos ganham a aba "Ícone" na mesma janela: grade por categoria, busca, recentes e "Sem ícone".
// Layout da aba Ícone, em coordenadas do painel (300 px). Lista e rodapé já com a rolagem aplicada.
struct PickCell {
    std::string id;
    juce::Rectangle<float> area;
};
struct PickHead {
    juce::String text;
    float y;
};
struct PickLayout {
    std::vector<PickCell> recents;
    std::vector<PickCell> cells;
    std::vector<PickHead> heads;
    juce::Rectangle<float> list;
    juce::Rectangle<float> none;
    juce::Rectangle<float> preview;
    juce::Rectangle<float> search;
    juce::Rectangle<float> clear;
    juce::Rectangle<float> emptyButton;
    float total = 0.0f;
    float scroll = 0.0f;
    bool recentsShown = true;
    bool empty = false;
};

class ColourPicker : public juce::Component {
public:
    ColourPicker(juce::String title, std::optional<juce::Colour> current, bool clip,
                 std::function<void(std::optional<juce::Colour>)> onPick);
    void paint(juce::Graphics& g) override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override;

    // Liga a aba "Ícone". subject: nome da faixa ou do grupo (título "Ícone de ...").
    void enableIcons(juce::String subject, std::optional<std::string> current,
                     std::function<void(std::optional<std::string>)> onPickIcon, bool startOnIcon);

    static constexpr int kWidth = 300;
    std::function<void()> onDone;

private:
    float dy() const;  // deslocamento da página de cor quando há abas
    void applyFree();
    void setFromHex(const juce::String& text);
    void pick(std::optional<juce::Colour> colour);
    void pickIcon(std::optional<std::string> icon);
    void setIconPage(bool on);
    void refreshIcons();
    void onSearchChanged();
    float initialScroll() const;
    PickLayout iconLayout() const;
    void paintTabs(juce::Graphics& g) const;
    void paintIcons(juce::Graphics& g) const;
    juce::Colour free() const;
    juce::Rectangle<float> swatch(int index) const;
    juce::Rectangle<float> recentSwatch(int index) const;
    juce::Rectangle<float> saturation() const;
    juce::Rectangle<float> hue() const;
    juce::Rectangle<float> applyButton() const;
    juce::Rectangle<float> backButton() const;
    juce::Rectangle<float> closeButton() const;
    juce::Rectangle<float> tab(int index) const;

    juce::String title_;
    std::optional<juce::Colour> current_;
    bool clip_;
    std::function<void(std::optional<juce::Colour>)> onPick_;
    float hue_ = 0.5f;
    float sat_ = 0.7f;
    float val_ = 0.8f;
    int drag_ = 0;  // 1 = quadrado, 2 = matiz
    std::unique_ptr<juce::TextEditor> hex_;

    bool iconsOn_ = false;
    bool onIcon_ = false;
    juce::String subject_;
    std::optional<std::string> icon_;
    std::function<void(std::optional<std::string>)> onPickIcon_;
    std::unique_ptr<juce::TextEditor> search_;
    float scroll_ = 0.0f;  // rolagem da lista de ícones, em pixels
};
}  // namespace daw::ui
