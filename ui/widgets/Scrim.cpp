#include "ui/widgets/Scrim.h"

#include "ui/theme/ThemeStore.h"

namespace daw::ui {
void Scrim::paint(juce::Graphics& g)
{
    g.fillAll(token("veu"));
}
}  // namespace daw::ui
