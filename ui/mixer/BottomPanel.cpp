#include "ui/mixer/BottomPanel.h"

#include "engine/Backend.h"
#include "ui/theme/ThemeStore.h"
#include "ui/timeline/TimelineView.h"

namespace daw::ui {

BottomPanel::BottomPanel(Backend& backend, TimelineView& timeline)
    : backend_(backend), timeline_(timeline), mixer_(backend), chain_(backend, timeline), clip_(backend, timeline)
{
    addAndMakeVisible(mixer_);
    addChildComponent(chain_);
    addChildComponent(clip_);
    clip_.onStatus = [this](const daw::Status& status) {
        if (onStatus) {
            onStatus(status);
        }
    };
    clip_.onChanged = [this] {
        if (onChanged) {
            onChanged();
        }
    };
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
    if (open_ && plugins_) {
        chain_.refresh();
    }
    if (open_ && clipTab_) {
        clip_.refresh();
    }
    if (open_) {
        auto model = readMixer(backend_, hasInput, [this](Id group) { return timeline_.groupShut(group); },
                               timeline_.selectedRow());
        fillInstruments(model);
        if (demo_) {
            demo_(model);
        }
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
    }
}

void BottomPanel::setOpen(bool open)
{
    const bool opened = open && !open_;
    open_ = open;
    mixer_.setVisible(open && !plugins_ && !clipTab_);
    chain_.setVisible(open && plugins_);
    clip_.setVisible(open && clipTab_);
    if (opened) {
        refresh(hasInput_);
    }
}

void BottomPanel::setTall(bool tall)
{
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
    clipTab_ = false;
    mixer_.setVisible(open_ && !plugins);
    chain_.setVisible(open_ && plugins);
    clip_.setVisible(false);
    if (open_) {
        refresh(hasInput_);
    }
    repaint();
}

void BottomPanel::showClip()
{
    plugins_ = false;
    clipTab_ = true;
    mixer_.setVisible(false);
    chain_.setVisible(false);
    clip_.setVisible(open_);
    if (open_) {
        refresh(hasInput_);
    }
    repaint();
}

void BottomPanel::paint(juce::Graphics& g)
{
    g.fillAll(token("superficie"));
    g.setColour(token("borda"));
    g.fillRect(0, 0, getWidth(), 1);
}

void BottomPanel::resized()
{
    // tela cheia: o mixer desenha as próprias bordas; no painel, sobra o fio de cima
    mixer_.setBounds(getLocalBounds().withTrimmedTop(1));
    chain_.setBounds(mixer_.getBounds());
    clip_.setBounds(mixer_.getBounds());
}
}  // namespace daw::ui
