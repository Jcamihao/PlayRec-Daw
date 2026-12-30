#include "ui/mixer/MixerMaster.h"

#include "core/GainDb.h"
#include "engine/Backend.h"
#include "ui/theme/Fonts.h"
#include "ui/theme/ThemeStore.h"
#include "ui/timeline/TimelineDraw.h"

namespace daw::ui::mixer {
using draw::drawText;

namespace {
constexpr float kPad = 10.0f;
constexpr float kScaleW = 28.0f;
constexpr float kMeterColW = 12.0f;
const std::vector<int> kScaleMaster{6, 0, -6, -12, -24, -100};
}  // namespace

MixerMaster::MixerMaster(Backend& backend) : MixerSurface(backend) {}

void MixerMaster::setChannel(ChannelModel master)
{
    master_ = std::move(master);
    repaint();
}

void MixerMaster::setTall(bool tall)
{
    tall_ = tall;
    repaint();
}

void MixerMaster::paint(juce::Graphics& g)
{
    hits_.clear();
    if (tall_) {
        paintTall(g);
        return;
    }
    const auto area = getLocalBounds().toFloat();
    g.setColour(token("controle"));
    g.fillRoundedRectangle(area, 4.0f);
    juce::Path card;
    card.addRoundedRectangle(area, 4.0f);
    g.saveState();
    g.reduceClipRegion(card);

    const auto head = area.withHeight(kHeaderH);
    g.setColour(token("texto"));
    g.fillRect(head);
    drawText(g, "Master", head.withTrimmedLeft(kPad), fonts::text(12.0f, 700), token("texto-inverso"),
             juce::Justification::centredLeft);

    const float left = area.getX() + kPad;
    const float right = area.getRight() - kPad;
    const float top = area.getY() + kHeaderH + 8.0f;
    const float bottom = area.getBottom() - 8.0f;
    const float width = right - left;

    const juce::Rectangle<float> peak{left, top, width, 20.0f};
    drawPeak(g, peak, master_.peakDb);
    hits_.push_back({peak, MixAct::peak, master_.id, 0.0});
    drawLevel(g, {left, top + 22.0f, width, 16.0f}, master_.levelDb);
    drawVisor(g, {left, bottom - 24.0f, width, 24.0f}, draw::dbLabel(master_.gainDb, true) + " dB");

    // escala, fader e medidor lado a lado (gap de 8 px), com o padding do design
    const float faderTop = top + 40.0f + 8.0f;
    const float faderBottom = bottom - 26.0f - 8.0f;
    const float meterW = 2.0f * kMeterColW + 2.0f;
    const juce::Rectangle<float> faderArea{left + kScaleW + 8.0f, faderTop, width - kScaleW - 16.0f - meterW, faderBottom - faderTop};
    drawScale(g, {left, faderTop, kScaleW, faderBottom - faderTop}, kScaleMaster);
    drawFader(g, faderArea, master_.gainDb, faderArea.getWidth(), false);
    hits_.push_back({faderArea.expanded(6.0f, 0.0f), MixAct::fader, master_.id, master_.gainDb});
    drawMeterPair(g, {right - meterW, faderTop, meterW, faderBottom - faderTop}, kMeterColW, master_.levelDb, master_.peakDb);
    g.restoreState();
}

void MixerMaster::onClick(const MixHit& hit)
{
    if (hit.act == MixAct::peak) {
        resetPeaks(hit.row);
    }
}

bool MixerMaster::setGain(const MixHit&, double db, bool continuing)
{
    const auto gain = GainDb::from(db);
    if (!gain) {
        return false;
    }
    const auto status = backend_.mixer().setMasterGain(*gain, continuing);
    report(status);
    return status.ok();
}

bool MixerMaster::setPan(const MixHit&, double, bool)
{
    return false;  // master não tem pan
}
}  // namespace daw::ui::mixer
