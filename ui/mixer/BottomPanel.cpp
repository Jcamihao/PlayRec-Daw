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
    : backend_(backend), timeline_(timeline), mixer_(backend), chain_(backend, timeline)
{
    addAndMakeVisible(mixer_);
    addChildComponent(chain_);
    chain_.onStatus = [this](const daw::Status& status) {
        if (onStatus) {
            onStatus(status);
        }
    };
    chain_.onChanged = [this] {
        if (onChanged) {
            onChanged();
        }
    };
    chain_.onOpen = [this](Id effect) {
        if (onOpenEffect) {
            onOpenEffect(effect);
        }
    };
    chain_.onInstrumentMenu = [this](Id track, juce::Component& source, juce::Point<int> at) {
        if (onInstrumentMenu) {
            onInstrumentMenu(track, source, at);
        }
    };
    chain_.onAddMenu = [this](Id track, juce::Component& source) {
        if (onAddEffect) {
            onAddEffect(track, source, source.getLocalBounds().withHeight(0));
        }
    };
    mixer_.setInstrumentHandler([this](Id track, juce::Component& source, juce::Rectangle<int> area) {
        if (onInstrumentMenu) {
            onInstrumentMenu(track, source, area.getBottomLeft().translated(0, 3));
        }
    });
    mixer_.setEffectHandlers(
        [this](Id effect) {
            if (onOpenEffect) {
                onOpenEffect(effect);
            }
        },
        [this](Id track, juce::Component& source, juce::Rectangle<int> area) {
            if (onAddEffect) {
                onAddEffect(track, source, area);
            }
        },
        [this](Id track, juce::Component& source, juce::Rectangle<int> area) {
            if (onShowEffects) {
                onShowEffects(track, source, area);
            }
        });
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
    if (open_ && plugins_) {
        chain_.refresh();
    }
    if (open_) {
        auto model = readMixer(backend_, hasInput, [this](Id group) { return timeline_.groupShut(group); },
                               timeline_.selectedRow());
        fillInstruments(model);
        mixer_.setModel(model);
    }
    repaint();
}

void BottomPanel::fillInstruments(MixerModel& model) const
{
    for (auto& channel : model.channels) {
        if (!channel.midi) {
            continue;
        }
        const auto current = backend_.instruments().current(channel.id);
        const auto name = juce::String::fromUTF8(current.name.c_str());
        const auto* load = controller_ != nullptr ? controller_->loadOn(channel.id) : nullptr;
        channel.instrument = load != nullptr ? juce::String::fromUTF8(load->failed ? "N\xc3\xa3o abriu" : "Carregando\xe2\x80\xa6") +
                                                   (load->failed ? kMissing : "")
                             : current.missing ? name + kMissing
                                               : name;
        if (current.source == InstrumentSource::vst) {
            // o VST do instrumento não se repete entre os plugins
            const auto plugins = backend_.plugins().list(channel.id);
            for (std::size_t i = 0; plugins.ok() && i < plugins.value().size() && i < channel.plugins.size(); ++i) {
                if (plugins.value()[i].id == current.id) {
                    channel.plugins.erase(channel.plugins.begin() + static_cast<std::ptrdiff_t>(i));
                    break;
                }
            }
        }
    }
}

void BottomPanel::setOpen(bool open)
{
    const bool opened = open && !open_;
    open_ = open;
    mixer_.setVisible(open && !plugins_);
    chain_.setVisible(open && plugins_);
    if (opened) {
        refresh(hasInput_);
    }
}

void BottomPanel::setTall(bool tall)
{
    tall_ = tall;
    mixer_.setTall(tall);
}

std::optional<Id> BottomPanel::trackAt(juce::Point<int> at) const
{
    if (!mixer_.isVisible() || !mixer_.getBounds().contains(at)) {
        return std::nullopt;
    }
    return mixer_.trackAt(at - mixer_.getPosition());
}

void BottomPanel::showPlugins(bool plugins)
{
    plugins_ = plugins;
    mixer_.setVisible(open_ && !plugins);
    chain_.setVisible(open_ && plugins);
    if (open_) {
        refresh(hasInput_);
    }
    repaint();
}

void BottomPanel::paint(juce::Graphics& g)
{
    const auto area = getLocalBounds().toFloat();
    g.fillAll(token("superficie"));
    g.setColour(token("borda"));
    g.fillRect(0.0f, 0.0f, area.getWidth(), 1.0f);

    // abas: Mixer e Plugins; Piano roll desabilitada até a fase 6
    const auto tabFont = fonts::text(13.0f, 600);
    float x = 8.0f;
    const float mixerW = tabFont.getStringWidthFloat(juce::String{"Mixer"}) + 24.0f;
    mixerTab_ = {x, kTabY, mixerW, kTabH};
    const float rollW = tabFont.getStringWidthFloat(juce::String{"Piano roll"}) + 24.0f;
    const float pluginsW = tabFont.getStringWidthFloat(juce::String{"Plugins"}) + 24.0f;
    pluginsTab_ = {x + mixerW + rollW + 8.0f, kTabY, pluginsW, kTabH};
    if (tabLit_) {
        g.setColour(token("controle-ativo"));
        g.fillRoundedRectangle(plugins_ ? pluginsTab_ : mixerTab_, 3.0f);
    }
    drawText(g, "Mixer", mixerTab_, tabFont, token("texto"), juce::Justification::centred);
    drawText(g, "Piano roll", {x + mixerW + 4.0f, kTabY, rollW, kTabH}, tabFont, token("texto-desabilitado"),
             juce::Justification::centred);
    drawText(g, "Plugins", pluginsTab_, tabFont, token("texto"), juce::Justification::centred);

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
    chain_.setBounds(mixer_.getBounds());
}

void BottomPanel::mouseDown(const juce::MouseEvent& e)
{
    if (arrowArea_.contains(e.position)) {
        if (onToggle) {
            onToggle();
        }
    } else if (mixerTab_.contains(e.position)) {
        if (plugins_) {
            showPlugins(false);
        } else if (onFull) {
            onFull();
        }
    } else if (pluginsTab_.contains(e.position)) {
        if (tall_ && onFull) {
            onFull();  // sai da tela cheia do mixer
        }
        showPlugins(true);
        if (!open_ && onToggle) {
            onToggle();
        }
    } else if (deviceArea_.contains(e.position)) {
        if (onDevices) {
            onDevices();
        }
    }
}
}  // namespace daw::ui
