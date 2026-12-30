#include "ui/mixer/BottomPanel.h"

#include "engine/Backend.h"
#include "ui/theme/Fonts.h"
#include "ui/theme/ThemeStore.h"
#include "ui/timeline/TimelineDraw.h"
#include "ui/timeline/TimelineView.h"

namespace daw::ui {
using draw::drawText;

namespace {
constexpr float kTabY = 5.0f;
constexpr float kTabH = 28.0f;
constexpr float kArrowW = 28.0f;
constexpr float kDotD = 7.0f;
}  // namespace

BottomPanel::BottomPanel(Backend& backend, TimelineView& timeline)
    : backend_(backend), timeline_(timeline), mixer_(backend)
{
    addAndMakeVisible(mixer_);
    mixer_.setHandlers(
        [this](const daw::Status& status) {
            if (onStatus) {
                onStatus(status);
            }
        },
        [this] {
            if (onChanged) {
                onChanged();
            }
        },
        [this](Id group) {
            timeline_.toggleGroupCollapsed(group);
            if (onChanged) {
                onChanged();
            }
        },
        [this](TrackKind kind) {
            if (onAddTrack) {
                onAddTrack(kind);
            }
        });
}

void BottomPanel::refresh(bool hasInput)
{
    hasInput_ = hasInput;
    deviceName_ = juce::String::fromUTF8(backend_.devices().status().input.c_str());
    if (open_) {
        mixer_.setModel(readMixer(backend_, hasInput, [this](Id group) { return timeline_.groupShut(group); },
                                  timeline_.selectedRow()));
    }
    repaint();
}

void BottomPanel::setOpen(bool open)
{
    const bool opened = open && !open_;
    open_ = open;
    mixer_.setVisible(open);
    if (opened) {
        refresh(hasInput_);
    }
}

void BottomPanel::setTall(bool tall)
{
    mixer_.setTall(tall);
}

void BottomPanel::paint(juce::Graphics& g)
{
    const auto area = getLocalBounds().toFloat();
    g.fillAll(token("superficie"));
    g.setColour(token("borda"));
    g.fillRect(0.0f, 0.0f, area.getWidth(), 1.0f);

    // abas: Mixer ativa; as outras desabilitadas até a fase 6
    const auto tabFont = fonts::text(13.0f, 600);
    float x = 8.0f;
    const float mixerW = tabFont.getStringWidthFloat(juce::String{"Mixer"}) + 24.0f;
    mixerTab_ = {x, kTabY, mixerW, kTabH};
    if (tabLit_) {
        g.setColour(token("controle-ativo"));
        g.fillRoundedRectangle(mixerTab_, 3.0f);
    }
    drawText(g, "Mixer", {x, kTabY, mixerW, kTabH}, tabFont, token("texto"), juce::Justification::centred);
    x += mixerW + 4.0f;
    for (const char* name : {"Piano roll", "Plugins"}) {
        const float tabW = tabFont.getStringWidthFloat(juce::String{name}) + 24.0f;
        drawText(g, name, {x, kTabY, tabW, kTabH}, tabFont, token("texto-desabilitado"), juce::Justification::centred);
        x += tabW + 4.0f;
    }

    // à direita: placa em uso (abre Áudio e MIDI) e o botão de recolher
    arrowArea_ = {area.getRight() - 8.0f - kArrowW, kTabY, kArrowW, kTabH};
    const bool connected = deviceName_.isNotEmpty();
    const juce::String label = connected ? deviceName_ : juce::String::fromUTF8("Sem entrada de áudio");
    const auto deviceFont = fonts::text(12.0f, 500);
    const float deviceW = 10.0f + kDotD + 7.0f + deviceFont.getStringWidthFloat(label) + 10.0f;
    deviceArea_ = {arrowArea_.getX() - 4.0f - deviceW, kTabY, deviceW, kTabH};
    g.setColour(token(connected ? "ok" : "aviso"));
    g.fillEllipse(deviceArea_.getX() + 10.0f, deviceArea_.getCentreY() - kDotD / 2.0f, kDotD, kDotD);
    drawText(g, label, {deviceArea_.getX() + 10.0f + kDotD + 7.0f, kTabY, deviceW - 24.0f - kDotD, kTabH}, deviceFont,
             token(connected ? "texto-apoio" : "texto"), juce::Justification::centredLeft);

    const float cx = arrowArea_.getCentreX();
    const float cy = arrowArea_.getCentreY();
    juce::Path chevron;
    if (open_) {
        chevron.startNewSubPath(cx - 3.5f, cy - 2.0f);
        chevron.lineTo(cx, cy + 1.5f);
        chevron.lineTo(cx + 3.5f, cy - 2.0f);
    } else {
        chevron.startNewSubPath(cx - 3.5f, cy + 1.5f);
        chevron.lineTo(cx, cy - 2.0f);
        chevron.lineTo(cx + 3.5f, cy + 1.5f);
    }
    g.setColour(token("texto-apoio"));
    g.strokePath(chevron, juce::PathStrokeType{1.7f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded});
}

void BottomPanel::resized()
{
    mixer_.setBounds(0, kTabsHeight, getWidth(), getHeight() - kTabsHeight);
}

void BottomPanel::mouseDown(const juce::MouseEvent& e)
{
    if (arrowArea_.contains(e.position)) {
        if (onToggle) {
            onToggle();
        }
    } else if (mixerTab_.contains(e.position)) {
        if (onFull) {
            onFull();
        }
    } else if (deviceArea_.contains(e.position)) {
        if (onDevices) {
            onDevices();
        }
    }
}
}  // namespace daw::ui
