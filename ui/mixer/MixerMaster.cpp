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
    // painel inferior: mesma medida dos canais (140 px); sem plugins, pan, M, S nem R
    const auto area = getLocalBounds().toFloat();
    juce::Path path;
    path.addRoundedRectangle(area, 4.0f);
    g.setColour(token("controle"));
    g.fillPath(path);
    g.saveState();
    g.reduceClipRegion(path);

    const auto inner = area.reduced(4.0f, 6.0f);
    const auto head = inner.withHeight(22.0f);
    g.setColour(token("texto"));
    g.fillRect(head);
    drawText(g, "Master", head.reduced(6.0f, 0.0f), fonts::text(11.0f, 700), token("texto-inverso"), juce::Justification::centredLeft);

    const float rightX = inner.getX() + 32.0f;  // coluna centralizada, igual à dos canais
    const float rightW = 68.0f;
    const float iy = inner.getY();
    const juce::Rectangle<float> peak{rightX, iy + 28.0f, rightW, 18.0f};
    drawPeakMini(g, peak, master_.peakDb);
    hits_.push_back({peak, MixAct::peak, master_.id, 0.0});
    drawLevelMini(g, {rightX, iy + 50.0f, rightW, 18.0f}, master_.levelDb);
    const auto fader = drawFaderZone(g, {rightX, iy + 74.0f, rightW, 158.0f}, master_.gainDb, master_.levelDb, master_.peakDb);
    hits_.push_back({fader.expanded(6.0f, 0.0f), MixAct::fader, master_.id, master_.gainDb});
    drawCompactVisor(g, {rightX, iy + 242.0f, rightW, 24.0f}, draw::dbLabel(master_.gainDb, true));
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