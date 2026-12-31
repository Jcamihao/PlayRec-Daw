#include "ui/transport/CpuMeter.h"

#include "ui/theme/Fonts.h"
#include "ui/theme/ThemeStore.h"
#include "ui/widgets/Icons.h"

#include <algorithm>

namespace daw::ui {
namespace {
constexpr float kPad = 7.0f;  // 6 de padding + 1 de borda
constexpr float kGap = 5.0f;
constexpr float kValueWidth = 26.0f;
constexpr int kBarWidth = 48;
constexpr int kBarGap = 2;
constexpr int kHighLoad = 80;
}  // namespace

void CpuMeter::setLoad(double load)
{
    const int percent = juce::roundToInt(std::clamp(load, 0.0, 1.0) * 100.0);
    if (percent != percent_) {
        percent_ = percent;
        repaint();
    }
}

int CpuMeter::boxWidth() const
{
    const float label = wide_ ? fonts::text(12.0f, 400).getStringWidthFloat("CPU") + kGap : 0.0f;
    // + 2: sem folga o drawText corta o "%"
    const float value = std::max(kValueWidth, std::ceil(fonts::number(17.0f).getStringWidthFloat(juce::String{percent_} + "%")) + 2.0f);
    return juce::roundToInt(2.0f * kPad + label + value + kGap + 10.0f);
}

int CpuMeter::preferredWidth() const
{
    return boxWidth() + (wide_ ? kBarGap + kBarWidth : 0);
}

void CpuMeter::paint(juce::Graphics& g)
{
    const bool high = percent_ > kHighLoad;
    const auto box = getLocalBounds().toFloat().withWidth(static_cast<float>(boxWidth()));
    g.setColour(token("visor"));
    g.fillRoundedRectangle(box, 1.0f);
    g.setColour(token("campo"));
    g.drawRoundedRectangle(box.reduced(0.5f), 1.0f, 1.0f);

    auto area = box.reduced(kPad, 0.0f);
    if (wide_) {
        const auto font = fonts::text(12.0f, 400);
        g.setColour(token("texto-apoio"));
        g.setFont(font);
        g.drawText("CPU", area.removeFromLeft(font.getStringWidthFloat("CPU")), juce::Justification::centredLeft, false);
        area.removeFromLeft(kGap);
    }
    drawIcon(g, Icon::chevron, area.removeFromRight(10.0f).withSizeKeepingCentre(10.0f, 10.0f), token("texto-apoio"));
    area.removeFromRight(kGap);
    g.setColour(token(high ? "aviso" : "texto"));
    g.setFont(fonts::number(17.0f));
    g.drawText(juce::String{percent_} + "%", area, juce::Justification::centredRight, false);

    if (!wide_) {
        return;
    }
    auto meter = juce::Rectangle<float>{box.getRight() + kBarGap, 0.0f, kBarWidth, static_cast<float>(getHeight())};
    g.setColour(token("visor"));
    g.fillRoundedRectangle(meter, 1.0f);
    const auto track = meter.reduced(4.0f, 6.0f);
    g.setColour(token("medidor-fundo"));
    g.fillRect(track);
    // barra segmentada: 3 px acesos e 2 px de vão
    const float lit = track.getWidth() * static_cast<float>(percent_) / 100.0f;
    g.setColour(token(high ? "aviso" : "medidor"));
    for (float x = 0.0f; x < lit; x += 5.0f) {
        g.fillRect(track.getX() + x, track.getY(), std::min(3.0f, lit - x), track.getHeight());
    }
}
}  // namespace daw::ui
