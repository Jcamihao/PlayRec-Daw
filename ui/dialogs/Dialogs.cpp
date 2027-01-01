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
    setSize(460, 186);  // depois dos textos: resized() mede os botões
}

void UnsavedDialog::paint(juce::Graphics& g)
{
    paintPanel(g, *this);
    g.setColour(token("texto"));
    g.setFont(fonts::title(20.0f));
    g.drawText(juce::String::fromUTF8("Salvar as alterações?"), juce::Rectangle<int>{kPad, kPad, getWidth() - 2 * kPad, 26}.toFloat(),
               juce::Justification::centredLeft, false);
    const auto name = projectName_.isEmpty() ? juce::String{"O projeto"} : projectName_;
    drawWrapped(g, name + juce::String::fromUTF8(" tem mudanças que ainda não foram salvas. Sem salvar, elas se perdem."),
                fonts::text(14.0f, 400), token("texto-apoio"),
                juce::Rectangle<float>{24.0f, 63.0f, static_cast<float>(getWidth() - 2 * kPad), 48.0f}, 1.5f);
}

void UnsavedDialog::resized()
{
    const int y = getHeight() - kPad - 36;
    discard_.setBounds(kPad, y, discard_.preferredWidth(), 36);
    save_.setBounds(getWidth() - kPad - save_.preferredWidth(), y, save_.preferredWidth(), 36);
    cancel_.setBounds(save_.getX() - 8 - cancel_.preferredWidth(), y, cancel_.preferredWidth(), 36);
}

// ---------- Trabalho longo (salvar) ----------

ExportDialog::ExportDialog(const juce::String& fileName, const juce::String& title)
    : fileName_(fileName), title_(title), cancel_("Cancelar")
{
    cancel_.setTextPx(13.0f);
    cancel_.setPadding(16);
    cancel_.setParts({textPart("Cancelar")});
    cancel_.setRole(KeyButton::Role::disabled);
    addAndMakeVisible(cancel_);
    setSize(460, 150);
}

void ExportDialog::paint(juce::Graphics& g)
{
    paintPanel(g, *this);
    g.setColour(token("texto"));
    g.setFont(fonts::title(20.0f));
    g.drawText(title_, juce::Rectangle<float>{24.0f, 24.0f, 412.0f, 26.0f}, juce::Justification::centredLeft, false);
    g.setColour(token("campo"));
    g.fillRoundedRectangle(juce::Rectangle<float>{24.0f, 66.0f, 412.0f, 8.0f}, 2.0f);
    g.setColour(token("texto-apoio"));
    g.setFont(fonts::text(13.0f, 400));
    g.drawText(fileName_, juce::Rectangle<float>{24.0f, 90.0f, 300.0f, 36.0f}, juce::Justification::centredLeft, true);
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
    midiToggles_.clear();
    if (const auto devices = backend_.devices().list(); devices.ok()) {
        for (const auto& device : devices.value()) {
            const auto name = juce::String::fromUTF8(device.name.c_str());
            if (device.midi) {
                midis_.add(name);
                if (device.enabled) {
                    midiOn_.insert(name);
                }
            } else if (device.input) {
                inputs_.add(name);
            } else {
                outputs_.add(name);
            }
        }
    }

    const auto current = backend_.devices().status();
    outputChoice_ = juce::String::fromUTF8(current.output.c_str());
    inputChoice_ = juce::String::fromUTF8(current.input.c_str());

    // No ASIO a placa é o próprio driver (ex.: ASIO4ALL v2): o nome dela entra no rótulo.
    driverChoice_.clear();
    if (const auto setup = backend_.audioSetup().current(); setup.ok()) {
        driverChoice_ = juce::String::fromUTF8(daw::driverLabel(setup.value().driver).c_str());
        if (setup.value().driver == daw::DriverKind::Asio) {
            driverChoice_ << " (" << juce::String::fromUTF8(setup.value().device.c_str()) << ")";
        }
    }
    driverCombo_ = std::make_unique<ComboField>();
    driverCombo_->setText(driverChoice_.isEmpty() ? juce::String{"Escolha um driver"} : driverChoice_, driverChoice_.isEmpty());
    driverCombo_->onClick = [this] { chooseDriver(); };
    addAndMakeVisible(*driverCombo_);

    panel_.reset();
    if (const auto setup = backend_.audioSetup().current(); setup.ok() && setup.value().hasControlPanel) {
        panel_ = std::make_unique<KeyButton>("Configurar driver");
        panel_->setTextPx(13.0f);
        panel_->setPadding(16);
        panel_->setParts({textPart("Configurar driver")});
        panel_->onClick = [this] {
            // Depois do clique: o painel pode rodar o laço de mensagens e build() recria este botão.
            juce::MessageManager::callAsync([safe = juce::Component::SafePointer<DevicesDialog>{this}] {
                if (safe != nullptr) {
                    safe->configureDriver();
                }
            });
        };
        addAndMakeVisible(*panel_);
    }

    channels_.clear();
    for (const auto& channel : backend_.devices().inputChannels()) {
        if (!channel.choice.stereo) {
            channels_.add(juce::String::fromUTF8(channel.label.c_str()));
        }
    }

    close_ = std::make_unique<KeyButton>("Fechar");
    close_->setParts({KeyButton::Part::ofIcon(Icon::close, 10.0f)});
    close_->setFixedWidth(28);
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
    const int height = 329 + midiRows * 42 + 10 + 36 + kPad + 1;
    setSize(560, height);
}

void DevicesDialog::configureDriver()
{
    juce::Component::SafePointer<DevicesDialog> safe{this};
    const auto status = backend_.audioSetup().showControlPanel();
    if (safe == nullptr) {
        return;
    }
    build();
    resized();
    repaint();
    if (onStatus_) {
        onStatus_(status);
    }
}

void DevicesDialog::chooseDriver()
{
    const auto drivers = backend_.audioSetup().drivers();
    if (!drivers.ok()) {
        return;
    }
    juce::PopupMenu menu;
    for (std::size_t i = 0; i < drivers.value().size(); ++i) {
        menu.addItem(static_cast<int>(i) + 1, juce::String::fromUTF8(daw::driverLabel(drivers.value()[i]).c_str()));
    }
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(driverCombo_.get()),
                       [safe = juce::Component::SafePointer<DevicesDialog>{this}, kinds = drivers.value()](int result) {
                           if (safe == nullptr || result <= 0 || result > static_cast<int>(kinds.size())) {
                               return;
                           }
                           const auto status = safe->backend_.audioSetup().selectDriver(kinds[static_cast<std::size_t>(result - 1)]);
                           // As listas de saída e entrada mudam com o driver, mesmo quando a troca falha.
                           safe->build();
                           safe->resized();
                           safe->repaint();
                           if (safe->onStatus_) {
                               safe->onStatus_(status);
                           }
                       });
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
                               const auto status = safe->backend_.devices().selectOutput(std::string{name.toRawUTF8()});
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
                               const auto status = safe->backend_.devices().selectInput(std::string{name.toRawUTF8()});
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
    const auto status = backend_.devices().enableMidiInput(std::string{name.toRawUTF8()});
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
    g.setFont(fonts::title(20.0f));
    g.drawText(juce::String::fromUTF8("Áudio e MIDI"), juce::Rectangle<float>{25.0f, 25.0f, 400.0f, 28.0f}, juce::Justification::centredLeft, false);
    g.setFont(fonts::text(12.0f, 400));
    g.setColour(token("texto-apoio"));
    g.drawText(juce::String::fromUTF8("Driver de áudio"), juce::Rectangle<int>{25, 69, 300, 15}, juce::Justification::centredLeft, false);
    g.drawText(juce::String::fromUTF8("Saída de áudio"), juce::Rectangle<int>{25, 142, 300, 15}, juce::Justification::centredLeft, false);
    g.drawText(juce::String::fromUTF8("Entrada de áudio"), juce::Rectangle<int>{25, 215, 300, 15}, juce::Justification::centredLeft, false);
    g.drawText("Entradas MIDI", juce::Rectangle<int>{25, 308, 300, 15}, juce::Justification::centredLeft, false);
    const auto channels = channels_.isEmpty() ? juce::String{"Nenhum canal de entrada"}
                                              : "Canais: " + channels_.joinIntoString(", ");
    g.drawFittedText(channels, juce::Rectangle<int>{25, 277, getWidth() - 50, 26}, juce::Justification::centredLeft, 2, 0.8f);
}

void DevicesDialog::resized()
{
    close_->setBounds(getWidth() - kPad - 1 - 28, kPad + 1, 28, 28);
    const int width = getWidth() - 2 * (kPad + 1);
    const int panelWidth = panel_ != nullptr ? panel_->preferredWidth() : 0;
    driverCombo_->setBounds(kPad + 1, 90, panel_ != nullptr ? width - panelWidth - 8 : width, 36);
    if (panel_ != nullptr) {
        panel_->setBounds(kPad + 1 + width - panelWidth, 90, panelWidth, 36);
    }
    outputCombo_->setBounds(kPad + 1, 163, width, 36);
    inputCombo_->setBounds(kPad + 1, 236, width, 36);
    int y = 329;
    for (auto& toggle : midiToggles_) {
        toggle->setBounds(kPad + 1, y, width, 36);
        y += 42;
    }
    done_->setBounds(getWidth() - kPad - done_->preferredWidth(), getHeight() - kPad - 36, done_->preferredWidth(), 36);
}
}  // namespace daw::ui
