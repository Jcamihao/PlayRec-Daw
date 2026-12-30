#include "ui/stems/StemsDialog.h"

#include "engine/Backend.h"
#include "ui/theme/ThemeStore.h"

namespace daw::ui {
namespace {
constexpr int kPad = 14;
constexpr int kRow = 24;
constexpr int kBaseHeight = 300;

juce::String stemLabel(const std::string& stem)
{
    return juce::String::fromUTF8(stem.c_str());
}
}  // namespace

StemsDialog::StemsDialog(Backend& backend, Id clip)
    : backend_(backend), clip_(clip), mute_{"Mutar a faixa original"}, gpu_{"Usar GPU, se houver"},
      separate_{"Separar"}, cancel_{"Cancelar"}
{
    setSize(320, kBaseHeight);
    title_.setText("Separar Stems", juce::dontSendNotification);
    title_.setFont(juce::Font{16.0f, juce::Font::bold});
    addAndMakeVisible(title_);

    model_.addItem("roformer_hybrid (padrão): 4 stems", 1);
    model_.addItem("htdemucs_6s: 6 stems, com guitarra e piano", 2);
    model_.setSelectedId(1, juce::dontSendNotification);
    model_.onChange = [this] { modelChanged(); };
    addAndMakeVisible(model_);

    notice_.setFont(juce::Font{12.0f});
    addAndMakeVisible(notice_);
    mute_.setToggleState(true, juce::dontSendNotification);
    addAndMakeVisible(mute_);
    addAndMakeVisible(gpu_);
    error_.setColour(juce::Label::textColourId, token("destaque"));
    addAndMakeVisible(error_);
    addAndMakeVisible(separate_);
    addAndMakeVisible(cancel_);
    separate_.onClick = [this] { separate(); };
    cancel_.onClick = [this] {
        if (onDone) {
            onDone();
        }
    };
    modelChanged();
}

void StemsDialog::modelChanged()
{
    const bool six = model_.getSelectedId() == 2;
    const auto model = six ? StemModel::htdemucs6 : StemModel::roformerHybrid;
    stems_.clear();
    for (const auto& stem : stemsOf(model)) {
        auto* toggle = stems_.add(new juce::ToggleButton{stemLabel(stem)});
        toggle->setToggleState(true, juce::dontSendNotification);
        addAndMakeVisible(toggle);
    }
    notice_.setText(six
                        ? "htdemucs_6s: pesos com licença provavelmente só não comercial (ver docs/HANDOFF.md)."
                        : "Na primeira vez, o motor de voz baixa ~913 MB de pesos de terceiros (ver docs/HANDOFF.md).",
                    juce::dontSendNotification);
    setSize(getWidth(), kBaseHeight + kRow * stems_.size());
    resized();
    repaint();
}

void StemsDialog::separate()
{
    StemOptions options;
    options.model = model_.getSelectedId() == 2 ? StemModel::htdemucs6 : StemModel::roformerHybrid;
    for (auto* toggle : stems_) {
        if (toggle->getToggleState()) {
            options.keep.push_back(toggle->getButtonText().toStdString());
        }
    }
    if (options.keep.empty()) {  // lista vazia significaria "todos" no backend
        error_.setText("Marque pelo menos um stem.", juce::dontSendNotification);
        return;
    }
    options.muteOriginal = mute_.getToggleState();
    options.gpu = gpu_.getToggleState();
    const auto started = backend_.stems().start(clip_, options);
    if (!started.ok()) {
        error_.setText(juce::String::fromUTF8(started.error().message.c_str()), juce::dontSendNotification);
        return;
    }
    if (onDone) {
        onDone();
    }
}

void StemsDialog::paint(juce::Graphics& g)
{
    const auto box = getLocalBounds().toFloat();
    g.setColour(token("superficie-2"));
    g.fillRoundedRectangle(box, 5.0f);
    g.setColour(token("controle"));
    g.drawRoundedRectangle(box.reduced(0.5f), 5.0f, 1.0f);
}

void StemsDialog::resized()
{
    auto area = getLocalBounds().reduced(kPad);
    title_.setBounds(area.removeFromTop(26));
    model_.setBounds(area.removeFromTop(26));
    area.removeFromTop(8);
    for (auto* toggle : stems_) {
        toggle->setBounds(area.removeFromTop(kRow));
    }
    area.removeFromTop(6);
    mute_.setBounds(area.removeFromTop(kRow));
    gpu_.setBounds(area.removeFromTop(kRow));
    notice_.setBounds(area.removeFromTop(40));
    error_.setBounds(area.removeFromTop(36));
    auto buttons = area.removeFromBottom(30);
    cancel_.setBounds(buttons.removeFromRight(110));
    buttons.removeFromRight(8);
    separate_.setBounds(buttons.removeFromRight(110));
}
}  // namespace daw::ui
