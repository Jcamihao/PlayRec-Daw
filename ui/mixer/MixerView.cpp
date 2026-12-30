#include "ui/mixer/MixerView.h"

#include "ui/theme/ThemeStore.h"

#include <algorithm>

namespace daw::ui {
namespace {
constexpr float kEdge = 8.0f;
constexpr float kMasterGap = 4.0f;
constexpr float kTallColMax = 100.0f;
constexpr float kTallColVw = 0.052f;  // clamp(78px, 5,2vw, 100px) do modo alto
}  // namespace

MixerView::MixerView(Backend& backend) : strips_(backend), master_(backend)
{
    viewport_.setViewedComponent(&strips_, false);
    viewport_.setScrollBarsShown(false, true);
    addAndMakeVisible(viewport_);
    addAndMakeVisible(master_);
}

MixerView::~MixerView()
{
    viewport_.setViewedComponent(nullptr, false);
}

void MixerView::setModel(const MixerModel& model)
{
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
        layoutStrips();
    }
}

void MixerView::setStatusHandler(std::function<void(const daw::Status&)> onStatus)
{
    strips_.onStatus = onStatus;
    master_.onStatus = std::move(onStatus);
}

void MixerView::paint(juce::Graphics& g)
{
    g.fillAll(token("superficie"));
}

void MixerView::resized()
{
    layoutStrips();
}

// Mesma conta do flex do mockup: cada canal parte de 178 px e divide a sobra; sem sobra, rola.
void MixerView::layoutStrips()
{
    const float width = static_cast<float>(getWidth());
    const float height = static_cast<float>(getHeight());
    if (width <= 0.0f || height <= 0.0f) {
        return;
    }
    const float masterX = width - kEdge - mixer::kMasterW;
    const float areaW = std::max(0.0f, masterX - kMasterGap - kEdge);
    const float bodyH = std::max(0.0f, height - kEdge);
    const float count = static_cast<float>(channels_);

    float stripW = mixer::kStripMinW;
    float contentW = areaW;
    if (channels_ > 0) {
        const float natural = count * mixer::kStripMinW + (count - 1.0f) * mixer::kStripGap;
        if (natural < areaW) {
            stripW += (areaW - natural) / count;
        } else {
            contentW = natural;
        }
    }
    const float colW = tall_ ? std::clamp(kTallColVw * width, mixer::kColW, kTallColMax) : mixer::kColW;

    viewport_.setBounds(juce::roundToInt(kEdge), 0, juce::roundToInt(areaW), juce::roundToInt(bodyH));
    strips_.setGeometry(stripW, colW, tall_);
    strips_.setSize(juce::roundToInt(contentW), juce::roundToInt(bodyH));
    master_.setBounds(juce::roundToInt(masterX), 0, juce::roundToInt(mixer::kMasterW), juce::roundToInt(bodyH));
}
}  // namespace daw::ui
