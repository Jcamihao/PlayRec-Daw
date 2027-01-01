#pragma once

#include "ui/options/OptionsModel.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>
#include <vector>

namespace daw::ui {
// Janela Opções (design Opcoes.dc.html, 860x680): lista de seções à esquerda, conteúdo que rola à direita.
// Só desenha o que recebe e devolve o que o usuário fez; quem decide é o OptionsController.
class OptionsView : public juce::Component {
public:
    static constexpr int kWidth = 860;
    static constexpr int kHeight = 680;

    struct Content {
        std::string section;
        std::string warning;
        std::string warningButton;
        std::vector<options::Group> groups;
    };

    OptionsView();
    ~OptionsView() override;

    // Só reconstrói se algo mudou e não há lista aberta nem nome sendo digitado.
    void show(Content content);
    void openList(const std::string& rowId);  // só o snapshot

    std::function<void()> onClose;
    std::function<void()> onWarning;
    std::function<void(const std::string& section)> onSection;
    // arg: opção escolhida (choice, toggle), -1/+1 (number), 0 (botões e caixas). text: nome de entrada.
    std::function<void(const options::Row& row, int arg, const juce::String& text)> onAction;

    void paint(juce::Graphics& g) override;
    void resized() override;
    bool keyPressed(const juce::KeyPress& key) override;

    class Button;

private:
    class Body;
    class RowView;
    class List;

    void rebuild();
    void pick(const options::Row& row, juce::Component& anchor);
    void closeList();
    void act(const options::Row& row, int arg, const juce::String& text = {});

    Content content_;
    juce::String signature_;
    juce::Viewport viewport_;
    std::unique_ptr<Body> body_;
    std::vector<std::unique_ptr<Button>> nav_;
    std::unique_ptr<Button> close_;
    std::unique_ptr<List> list_;
};
}  // namespace daw::ui
