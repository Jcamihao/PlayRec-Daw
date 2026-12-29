#include "ui/dialogs/Dialogs.h"

#include "engine/Backend.h"
#include "ui/theme/Fonts.h"
#include "ui/theme/ThemeStore.h"
#include "ui/widgets/Text.h"

namespace daw::ui {
namespace {
constexpr int kPad = 24;

void paintPanel(juce::Graphics& g, juce::Component& panel)
{
    auto bounds = panel.getLocalBounds().toFloat();
    g.setColour(token("superficie-2"));
    g.fillRoundedRectangle(bounds, 6.0f);
    g.setColour(token("borda"));
    g.drawRoundedRectangle(bounds.reduced(0.5f), 6.0f, 1.0f);
}

KeyButton::Part textPart(const juce::String& text)
{
    return KeyButton::Part::ofText(text);
}
}  // namespace

// ---------- Salvar alterações ----------

UnsavedDialog::UnsavedDialog(const juce::String& projectName)
    : projectName_(projectName), discard_(juce::String::fromUTF8("Não salvar")), cancel_("Cancelar"), save_("Salvar")
{
    setSize(460, 186);
    for (auto* button : {&discard_, &cancel_, &save_}) {
        button->setTextPx(13.0f);
        button->setPadding(16);
        addAndMakeVisible(*button);
    }
    discard_.setParts({textPart(juce::String::fromUTF8("Não salvar"))});
    cancel_.setParts({textPart("Cancelar")});
    save_.setParts({textPart("Salvar")});
    save_.setRole(KeyButton::Role::solid);
    discard_.onClick = [this] { if (onDiscard) onDiscard(); };
    cancel_.onClick = [this] { if (onCancel) onCancel(); };
    save_.onClick = [this] { if (onSave) onSave(); };
}

void UnsavedDialog::paint(juce::Graphics& g)
{
    paintPanel(g, *this);
    g.setColour(token("texto"));
    g.setFont(fonts::text(20.0f, 700));
    g.drawText(juce::String::fromUTF8("Salvar as alterações?"), juce::Rectangle<int>{kPad, kPad, getWidth() - 2 * kPad, 26}.toFloat(),
               juce::Justification::centredLeft, false);
    const auto name = projectName_.isEmpty() ? juce::String{"O projeto"} : projectName_;
    drawWrapped(g, name + juce::String::fromUTF8(" tem mudanças que ainda não foram salvas. Sem salvar, elas se perdem."),
                fonts::text(14.0f, 400), token("texto-apoio"),
                juce::Rectangle<float>{24.0f, 66.0f, static_cast<float>(getWidth() - 2 * kPad), 44.0f}, 1.5f);
}

void UnsavedDialog::resized()
{
    const int y = getHeight() - kPad - 36;
    discard_.setBounds(kPad, y, discard_.preferredWidth(), 36);
    save_.setBounds(getWidth() - kPad - save_.preferredWidth(), y, save_.preferredWidth(), 36);
    cancel_.setBounds(save_.getX() - 8 - cancel_.preferredWidth(), y, cancel_.preferredWidth(), 36);
}

// ---------- Exportando WAV ----------

ExportDialog::ExportDialog(const juce::String& fileName) : fileName_(fileName), cancel_("Cancelar")
{
    setSize(460, 216);
    cancel_.setTextPx(13.0f);
    cancel_.setPadding(16);
    cancel_.setParts({textPart("Cancelar")});
    cancel_.setRole(KeyButton::Role::disabled);
    addAndMakeVisible(cancel_);
}

void ExportDialog::paint(juce::Graphics& g)
{
    paintPanel(g, *this);
    g.setColour(token("texto"));
    g.setFont(fonts::text(20.0f, 700));
    g.drawText("Exportando WAV", juce::Rectangle<float>{24.0f, 24.0f, 412.0f, 26.0f}, juce::Justification::centredLeft, false);
    g.setColour(token("campo"));
    g.fillRoundedRectangle(juce::Rectangle<float>{24.0f, 66.0f, 412.0f, 8.0f}, 2.0f);
    g.setColour(token("texto-apoio"));
    g.setFont(fonts::text(13.0f, 400));
    g.drawText(fileName_, juce::Rectangle<float>{24.0f, 86.0f, 412.0f, 18.0f}, juce::Justification::centredLeft, false);
    drawWrapped(g, juce::String::fromUTF8("O motor não informa o progresso. A janela pode ficar parada até a exportação terminar."),
                fonts::text(12.0f, 400), token("texto-desabilitado"),
                juce::Rectangle<float>{24.0f, 110.0f, 412.0f, 34.0f}, 1.35f);
}

void ExportDialog::resized()
{
    cancel_.setBounds(getWidth() - kPad - cancel_.preferredWidth(), getHeight() - kPad - 36, cancel_.preferredWidth(), 36);
}

// ---------- Áudio e MIDI ----------

class DevicesDialog::ComboField : public juce::Button {
public:
    ComboField() : juce::Button("Dispositivo") { setWantsKeyboardFocus(false); }
    void setText(const juce::String& text, bool placeholder) { text_ = text; placeholder_ = placeholder; repaint(); }
    void paintButton(juce::Graphics& g, bool, bool) override
    {
        const auto bounds = getLocalBounds().toFloat();
        g.setColour(token("campo"));
        g.fillRoundedRectangle(bounds, 4.0f);
        g.setColour(placeholder_ ? token("texto-apoio") : token("texto"));
        g.setFont(fonts::text(13.0f, 500));
        g.drawText(text_, bounds.reduced(12.0f, 0.0f).withTrimmedRight(18.0f), juce::Justification::centredLeft, true);
        drawIcon(g, Icon::chevron, {bounds.getRight() - 22.0f, bounds.getCentreY() - 5.0f, 10.0f, 10.0f}, token("texto-apoio"));
    }

private:
    juce::String text_;
    bool placeholder_ = true;
};

class DevicesDialog::MidiToggle : public juce::Button {
public:
    explicit MidiToggle(const juce::String& name) : juce::Button(name), name_(name) { setWantsKeyboardFocus(false); }
    void setOn(bool on) { on_ = on; repaint(); }
    void paintButton(juce::Graphics& g, bool isMouseOver, bool) override
    {
        const auto bounds = getLocalBounds().toFloat();
        g.setColour(token("superficie"));
        g.fillRoundedRectangle(bounds, 4.0f);
        if (isMouseOver) {
            g.setColour(token("controle-hover"));
            g.fillRoundedRectangle(bounds, 4.0f);
        }
        const juce::Rectangle<float> box{12.0f, bounds.getCentreY() - 9.0f, 18.0f, 18.0f};
        g.setColour(on_ ? token("destaque") : token("campo"));
        g.fillRoundedRectangle(box, 2.0f);
        if (on_) {
            drawIcon(g, Icon::check, box.reduced(3.0f), token("destaque-texto"));
        }
        g.setColour(token("texto"));
        g.setFont(fonts::text(13.0f, 500));
        g.drawText(name_, bounds.withTrimmedLeft(40.0f), juce::Justification::centredLeft, false);
    }

private:
    juce::String name_;
    bool on_ = false;
};

DevicesDialog::DevicesDialog(Backend& backend, std::function<void(const daw::Status&)> onStatus)
    : backend_(backend), onStatus_(std::move(onStatus))
{
    build();
}

void DevicesDialog::build()
{
    outputs_.clear();
    inputs_.clear();
    midis_.clear();
    if (const auto devices = backend_.devices().list(); devices.ok()) {
        for (const auto& device : devices.value()) {
            const auto name = juce::String{device.name.c_str()};
            if (device.midi) {
                midis_.add(name);
            } else if (device.input) {
                inputs_.add(name);
            } else {
                outputs_.add(name);
            }
        }
    }

    close_ = std::make_unique<IconButton>(Icon::close, "Fechar");
    close_->onClick = [this] { if (onDone) onDone(); };
    addAndMakeVisible(*close_);

    outputCombo_ = std::make_unique<ComboField>();
    outputCombo_->setText(outputChoice_.isEmpty() ? juce::String::fromUTF8("Escolha uma saída") : outputChoice_, outputChoice_.isEmpty());
    outputCombo_->onClick = [this] { chooseOutput(); };
    addAndMakeVisible(*outputCombo_);

    inputCombo_ = std::make_unique<ComboField>();
    inputCombo_->setText(inputChoice_.isEmpty() ? "Escolha uma entrada" : inputChoice_, inputChoice_.isEmpty());
    inputCombo_->onClick = [this] { chooseInput(); };
    addAndMakeVisible(*inputCombo_);

    for (const auto& name : midis_) {
        auto toggle = std::make_unique<MidiToggle>(name);
        toggle->setOn(midiOn_.count(name) > 0);
        toggle->onClick = [this, name] { toggleMidi(name); };
        addAndMakeVisible(*toggle);
        midiToggles_.push_back(std::move(toggle));
    }

    done_ = std::make_unique<KeyButton>("Concluir");
    done_->setTextPx(13.0f);
    done_->setPadding(16);
    done_->setParts({textPart("Concluir")});
    done_->setRole(KeyButton::Role::solid);
    done_->onClick = [this] { if (onDone) onDone(); };
    addAndMakeVisible(*done_);

    // Altura pela soma das linhas: rótulo 16 + 6, campo 36, espaços de 16.
    const int midiRows = static_cast<int>(midiToggles_.size());
    const int height = kPad + 26 + 16 + (16 + 6 + 36) + 16 + (16 + 6 + 36) + 16 + (16 + 6) +
                       midiRows * 42 + 16 + 36 + kPad;
    setSize(560, height);
}

void DevicesDialog::chooseOutput()
{
    juce::PopupMenu menu;
    for (int i = 0; i < outputs_.size(); ++i) {
        menu.addItem(i + 1, outputs_[i]);
    }
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(outputCombo_.get()),
                       [safe = juce::Component::SafePointer<DevicesDialog>{this}](int result) {
                           if (safe != nullptr && result > 0 && result <= safe->outputs_.size()) {
                               const auto name = safe->outputs_[result - 1];
                               const auto status = safe->backend_.devices().selectOutput(name.toStdString());
                               if (status.ok()) {
                                   safe->outputChoice_ = name;
                                   safe->outputCombo_->setText(name, false);
                               }
                               if (safe->onStatus_) {
                                   safe->onStatus_(status);
                               }
                           }
                       });
}

void DevicesDialog::chooseInput()
{
    juce::PopupMenu menu;
    for (int i = 0; i < inputs_.size(); ++i) {
        menu.addItem(i + 1, inputs_[i]);
    }
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(inputCombo_.get()),
                       [safe = juce::Component::SafePointer<DevicesDialog>{this}](int result) {
                           if (safe != nullptr && result > 0 && result <= safe->inputs_.size()) {
                               const auto name = safe->inputs_[result - 1];
                               const auto status = safe->backend_.devices().selectInput(name.toStdString());
                               if (status.ok()) {
                                   safe->inputChoice_ = name;
                                   safe->inputCombo_->setText(name, false);
                               }
                               if (safe->onStatus_) {
                                   safe->onStatus_(status);
                               }
                           }
                       });
}

void DevicesDialog::toggleMidi(const juce::String& name)
{
    // O motor só liga entradas MIDI: uma vez ligada, a entrada fica ligada até fechar o projeto.
    if (midiOn_.count(name) > 0) {
        return;
    }
    const auto status = backend_.devices().enableMidiInput(name.toStdString());
    if (status.ok()) {
        midiOn_.insert(name);
        for (auto& toggle : midiToggles_) {
            if (toggle->getName() == name) {
                toggle->setOn(true);
            }
        }
    }
    if (onStatus_) {
        onStatus_(status);
    }
}

DevicesDialog::~DevicesDialog() = default;

void DevicesDialog::paint(juce::Graphics& g)
{
    paintPanel(g, *this);
    g.setColour(token("texto"));
    g.setFont(fonts::text(20.0f, 700));
    g.drawText(juce::String::fromUTF8("Áudio e MIDI"), juce::Rectangle<float>{24.0f, 24.0f, 400.0f, 26.0f}, juce::Justification::centredLeft, false);
    g.setFont(fonts::text(12.0f, 400));
    g.setColour(token("texto-apoio"));
    int y = 24 + 26 + 16;
    g.drawText(juce::String::fromUTF8("Saída de áudio"), juce::Rectangle<int>{24, y, 300, 16}, juce::Justification::centredLeft, false);
    y += 16 + 6 + 36 + 16;
    g.drawText(juce::String::fromUTF8("Entrada de áudio"), juce::Rectangle<int>{24, y, 300, 16}, juce::Justification::centredLeft, false);
    y += 16 + 6 + 36 + 16;
    g.drawText("Entradas MIDI", juce::Rectangle<int>{24, y, 300, 16}, juce::Justification::centredLeft, false);
}

void DevicesDialog::resized()
{
    close_->setBounds(getWidth() - kPad - 28, kPad, 28, 28);
    int y = 24 + 26 + 16 + 16 + 6;
    outputCombo_->setBounds(kPad, y, getWidth() - 2 * kPad, 36);
    y += 36 + 16 + 16 + 6;
    inputCombo_->setBounds(kPad, y, getWidth() - 2 * kPad, 36);
    y += 36 + 16 + 16 + 6;
    for (auto& toggle : midiToggles_) {
        toggle->setBounds(kPad, y, getWidth() - 2 * kPad, 36);
        y += 42;
    }
    done_->setBounds(getWidth() - kPad - done_->preferredWidth(), getHeight() - kPad - 36, done_->preferredWidth(), 36);
}
}  // namespace daw::ui
