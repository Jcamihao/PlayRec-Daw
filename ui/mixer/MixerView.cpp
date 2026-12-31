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
}

void MixerView::resized()
{
    layoutStrips();
}

// Canais de largura fixa, sem esticar. Painel inferior: 140 px e a altura do painel.
// Tela cheia: 120 px e até 560 px de altura, do topo. Sem espaço, rola na horizontal.
void MixerView::layoutStrips()
{
    const float width = static_cast<float>(getWidth());
    const float height = static_cast<float>(getHeight());
    if (width <= 0.0f || height <= 0.0f) {
        return;
    }
    const float stripW = tall_ ? mixer::kTallStripW : mixer::kBottomStripW;
    const float masterW = tall_ ? mixer::kTallMasterW : mixer::kMasterW;
    const float bodyH = tall_ ? std::min(height, mixer::kTallMaxH) : height;
    const float masterX = width - kEdge - masterW;
    const float areaX = tall_ ? 0.0f : kEdge;
    const float areaW = std::max(0.0f, masterX - kMasterGap - areaX);
    const float pad = tall_ ? mixer::kStripPad : 0.0f;
    const float count = static_cast<float>(channels_);
    const float natural = channels_ > 0 ? pad + count * stripW + (count - 1.0f) * mixer::kStripGap : areaW;

    viewport_.setBounds(juce::roundToInt(areaX), 0, juce::roundToInt(areaW), juce::roundToInt(bodyH));
    strips_.setGeometry(stripW, tall_);
    strips_.setSize(juce::roundToInt(natural), juce::roundToInt(bodyH));
    master_.setBounds(juce::roundToInt(masterX), 0, juce::roundToInt(masterW), juce::roundToInt(bodyH));
}
}  // namespace daw::ui
