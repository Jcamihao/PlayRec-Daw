#include "ui/transport/CpuMeter.h"

#include "ui/theme/Fonts.h"
#include "ui/theme/ThemeStore.h"

namespace daw::ui {
namespace {
const juce::String kEmptyValue{juce::String::fromUTF8("—")};
}  // namespace

int CpuMeter::preferredWidth(bool compact) const
{
    const auto label = fonts::text(12.0f, 600).getStringWidthFloat("CPU");
    const auto value = fonts::number(18.0f).getStringWidthFloat(kEmptyValue);
    const float bar = compact ? 0.0f : 46.0f;
    return static_cast<int>(6.0f + label + 6.0f + bar + value + 6.0f + 0.5f);
}

void CpuMeter::paint(juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat().reduced(6.0f, 0.0f);
    g.setColour(token("texto-apoio"));
    g.setFont(fonts::text(12.0f, 600));
    const auto labelWidth = g.getCurrentFont().getStringWidthFloat("CPU");
    g.drawText("CPU", area.removeFromLeft(labelWidth), juce::Justification::centredLeft, false);
    area.removeFromLeft(6.0f);
    if (!compact_) {
        auto bar = area.removeFromLeft(40.0f).withSizeKeepingCentre(40.0f, 8.0f);
        g.setColour(token("medidor-fundo"));
        g.fillRect(bar);
        area.removeFromLeft(6.0f);
    }
    g.setColour(token("texto-desabilitado"));
    g.setFont(fonts::number(18.0f));
    g.drawText(kEmptyValue, area, juce::Justification::centredRight, false);
}
}  // namespace daw::ui
