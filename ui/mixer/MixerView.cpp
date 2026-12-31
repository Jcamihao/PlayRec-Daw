#include "ui/mixer/MixerView.h"

#include "ui/mixer/MixerScale.h"
#include "ui/mixer/MixerTall.h"
#include "ui/theme/ThemeStore.h"

#include <algorithm>

namespace daw::ui {
namespace {
constexpr float kEdge = 8.0f;  // painel de baixo: padding 6 8
constexpr float kEdgeY = 6.0f;
constexpr float kMasterGap = 4.0f;
}  // namespace

MixerView::MixerView(Backend& backend) : strips_(backend), master_(backend)
{
    viewport_.setViewedComponent(&strips_, false);
    viewport_.setScrollBarsShown(false, false, false, true);  // sem barra, como no design: rola com a roda
    addAndMakeVisible(viewport_);
    addAndMakeVisible(master_);
}

MixerView::~MixerView()
{
    viewport_.setViewedComponent(nullptr, false);
}

void MixerView::setLevels(const std::vector<LevelInfo>& levels, Id master)
{
    strips_.setLevels(levels);
    for (const auto& level : levels) {
        if (level.track == master) {
            master_.setLevel(level);
        }
    }
}

void MixerView::setModel(const MixerModel& model)
{
    strips_.setChannels(model.channels);
    master_.setChannel(model.master);
    channels_ = model.channels.size();
    layoutStrips();
    repaint();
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

void MixerView::setEffectHandlers(std::function<void(Id)> onOpen,
                                  std::function<void(Id, juce::Component&, juce::Rectangle<int>)> onAdd,
                                  std::function<void(Id, juce::Component&, juce::Rectangle<int>)> onList)
{
    strips_.onOpenEffect = std::move(onOpen);
    strips_.onAddEffect = std::move(onAdd);
    strips_.onShowEffects = std::move(onList);
}

std::optional<Id> MixerView::trackAt(juce::Point<int> at) const
{
    if (!viewport_.getBounds().contains(at)) {
        return std::nullopt;
    }
    return strips_.trackAt(strips_.getLocalPoint(this, at));
}

void MixerView::paint(juce::Graphics& g)
{
    g.fillAll(token("superficie"));
    if (tall_) {
        const auto area = getLocalBounds().toFloat().reduced(0.0f, 1.0f);
        g.setColour(token("borda"));
        g.fillRect(0.0f, 0.0f, area.getWidth(), 1.0f);
        g.fillRect(0.0f, static_cast<float>(getHeight()) - 1.0f, area.getWidth(), 1.0f);
        g.fillRect(mixer::kLabelW - 1.0f, area.getY(), 1.0f, area.getHeight());
        mixer::drawTallLabels(g, area.withWidth(mixer::kLabelW - 1.0f), mixer::effectBoxHeight(strips_.longestChain()));
    }
}

void MixerView::resized()
{
    layoutStrips();
}

// Canais de largura fixa; sem espaço, rolam na horizontal. O master fica fixo à direita.
void MixerView::layoutStrips()
{
    if (getWidth() <= 0 || getHeight() <= 0) {
        return;
    }
    master_.setEffectBoxHeight(mixer::effectBoxHeight(strips_.longestChain()));
    const int stripW = juce::roundToInt(tall_ ? mixer::kTallStripW : mixer::kBottomStripW);
    const int gap = tall_ ? 0 : juce::roundToInt(mixer::kStripGap);
    const auto area = tall_ ? getLocalBounds().reduced(0, 1)
                            : getLocalBounds().reduced(juce::roundToInt(kEdge), juce::roundToInt(kEdgeY));
    auto rest = area;
    const auto master = rest.removeFromRight(juce::roundToInt(tall_ ? mixer::kTallMasterW : mixer::kMasterW));
    if (tall_) {
        rest.removeFromLeft(juce::roundToInt(mixer::kLabelW));
    } else {
        rest.removeFromRight(juce::roundToInt(kMasterGap));
    }
    const int count = static_cast<int>(channels_);
    const int natural = count > 0 ? count * stripW + (count - 1) * gap : rest.getWidth();

    viewport_.setBounds(rest);
    strips_.setGeometry(static_cast<float>(stripW), tall_);
    strips_.setSize(std::max(natural, rest.getWidth()), rest.getHeight());
    master_.setBounds(master);
}
}  // namespace daw::ui
