#include "ui/mixer/MixerMaster.h"

#include "core/GainDb.h"
#include "engine/Backend.h"
#include "ui/theme/Fonts.h"
#include "ui/theme/ThemeStore.h"
#include "ui/timeline/TimelineDraw.h"

namespace daw::ui::mixer {
using draw::drawText;

MixerMaster::MixerMaster(Backend& backend) : MixerSurface(backend) {}

void MixerMaster::setChannel(ChannelModel master)
{
    master_ = std::move(master);
    repaint();
}

void MixerMaster::setLevel(const LevelInfo& level)
{
    if (master_.levelDb && (*master_.levelDb != level.level.value() || master_.peakDb != level.peak.value())) {
        master_.levelDb = level.level.value();
        master_.peakDb = level.peak.value();
        repaint();
    }
}

void MixerMaster::setTall(bool tall)
{
    tall_ = tall;
    repaint();
}

void MixerMaster::setEffectBoxHeight(float height)
{
    fxH_ = height;
    repaint();
}

void MixerMaster::paint(juce::Graphics& g)
{
    hits_.clear();
    if (tall_) {
        paintTall(g);
        return;
    }
    // painel de baixo (mockup Mixer): 110 px; pico e volume à esquerda, medidor e régua à direita
    auto area = getLocalBounds().toFloat();
    juce::Path path;
    path.addRoundedRectangle(area, 4.0f);
    g.setColour(token("controle"));
    g.fillPath(path);
    g.saveState();
    g.reduceClipRegion(path);

    const auto head = area.removeFromTop(kHeaderH);
    g.setColour(token("texto"));
    g.fillRect(head);
    drawText(g, "Master", head.withTrimmedLeft(10.0f), fonts::text(12.0f, 700), token("texto-inverso"),
             juce::Justification::centredLeft);

    auto body = area.reduced(8.0f, 5.0f);
    auto scale = body.removeFromRight(29.0f);
    body.removeFromRight(3.0f);
    const auto meter = body.removeFromRight(21.0f);
    body.removeFromRight(6.0f);
    drawRulerMeter(g, meter, 10.0f, master_.levelDb, master_.peakDb);
    drawRulerFader(g, scale, master_.gainDb, master_.id, hits_);
    const auto peak = body.removeFromTop(20.0f);
    drawPeakValue(g, peak, master_.peakDb, 99.0f);
    hits_.push_back({peak, MixAct::peak, master_.id, 0.0});
    body.removeFromTop(3.0f);
    drawVolume(g, body.removeFromTop(20.0f), master_.gainDb, 15.0f, true);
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
