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
    // painel inferior: mesmas medidas dos canais (120 px), sem plugins, pan, M, S nem R
    using namespace compact;
    const auto card = getLocalBounds().toFloat().reduced(0.0f, kCardInsetY);
    juce::Path path;
    path.addRoundedRectangle(card, 4.0f);
    g.setColour(token("controle"));
    g.fillPath(path);
    g.saveState();
    g.reduceClipRegion(path);

    const auto inner = card.reduced(kInset);
    const auto head = inner.withHeight(kHeadH);
    g.setColour(token("texto"));
    g.fillRect(head);
    drawText(g, "Master", head.reduced(6.0f, 0.0f), fonts::text(11.0f, 700), token("texto-inverso"), juce::Justification::centredLeft);

    const auto peak = drawCompactReadings(g, inner, master_.peakDb, master_.levelDb);
    hits_.push_back({peak, MixAct::peak, master_.id, 0.0});
    const auto fader = drawCompactFader(g, inner, master_.gainDb, master_.levelDb, master_.peakDb);
    hits_.push_back({fader.expanded(6.0f, 0.0f), MixAct::fader, master_.id, master_.gainDb});
    drawCompactVisor(g, {inner.getX(), inner.getY() + kPanY, inner.getWidth(), kRowH}, draw::dbLabel(master_.gainDb, true));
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
