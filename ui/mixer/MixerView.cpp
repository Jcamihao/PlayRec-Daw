#include "ui/mixer/MixerView.h"

#include "ui/theme/ThemeStore.h"

#include <algorithm>

namespace daw::ui {
namespace {
constexpr float kEdge = 8.0f;
constexpr float kMasterGap = 4.0f;
constexpr int kScrollBar = 8;
}  // namespace

MixerView::MixerView(Backend& backend) : strips_(backend), master_(backend)
{
    viewport_.setViewedComponent(&strips_, false);
    viewport_.setScrollBarsShown(false, true);
    viewport_.setScrollBarThickness(kScrollBar);
    addAndMakeVisible(viewport_);
    addAndMakeVisible(master_);
}

MixerView::~MixerView()
{
    viewport_.setViewedComponent(nullptr, false);
}

void MixerView::setModel(const MixerModel& model)
{
    viewport_.getHorizontalScrollBar().setColour(juce::ScrollBar::thumbColourId, token("controle-ativo"));
    strips_.setChannels(model.channels);
    master_.setChannel(model.master);
    if (model.channels.size() != channels_) {
        channels_ = model.channels.size();
        layoutStrips();
    }
}

void MixerView::setTall(bool tall)
{
    if (tall != tall_) {
        tall_ = tall;
        master_.setTall(tall);
        layoutStrips();
    }
}

void MixerView::setHandlers(std::function<void(const daw::Status&)> onStatus, std::function<void()> onChanged,
                            std::function<void(Id)> onToggleGroup, std::function<void(TrackKind)> onAddTrack)
{
    for (mixer::MixerSurface* surface : {static_cast<mixer::MixerSurface*>(&strips_),
                                         static_cast<mixer::MixerSurface*>(&master_)}) {
        surface->onStatus = onStatus;
        surface->onChanged = onChanged;
        surface->onToggleGroup = onToggleGroup;
        surface->onAddTrack = onAddTrack;
    }
}

void MixerView::paint(juce::Graphics& g)
{
    g.fillAll(token("superficie"));
}

void MixerView::resized()
{
    layoutStrips();
}

// Mesma conta do flex do mockup: cada canal parte da largura mínima e divide a sobra; sem sobra, rola.
void MixerView::layoutStrips()
{
    const float width = static_cast<float>(getWidth());
    const float height = static_cast<float>(getHeight());
    if (width <= 0.0f || height <= 0.0f) {
        return;
    }
    // tela cheia: os canais começam 8 px para dentro (dentro do próprio componente) e o master é mais estreito
    const float masterW = tall_ ? mixer::kTallMasterW : mixer::kMasterW;
    const float masterX = width - kEdge - masterW;
    const float areaX = tall_ ? 0.0f : kEdge;
    const float areaW = std::max(0.0f, masterX - kMasterGap - areaX);
    const float bodyH = std::max(0.0f, height - kEdge);
    const float count = static_cast<float>(channels_);
    const float minW = tall_ ? mixer::kTallStripMinW : mixer::kStripMinW;
    const float pad = tall_ ? mixer::kStripPad : 0.0f;

    float stripW = minW;
    float contentW = areaW;
    if (channels_ > 0) {
        const float natural = pad + count * minW + (count - 1.0f) * mixer::kStripGap;
        if (natural < areaW) {
            stripW += (areaW - natural) / count;
            if (tall_) {
                stripW = std::min(stripW, mixer::kTallStripMaxW);
            }
        } else {
            contentW = natural;
        }
    }

    viewport_.setBounds(juce::roundToInt(areaX), 0, juce::roundToInt(areaW), juce::roundToInt(height));
    strips_.setGeometry(stripW, tall_);
    strips_.setSize(juce::roundToInt(contentW), juce::roundToInt(bodyH));
    master_.setBounds(juce::roundToInt(masterX), 0, juce::roundToInt(masterW), juce::roundToInt(bodyH));
}
}  // namespace daw::ui
