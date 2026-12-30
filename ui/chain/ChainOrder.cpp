#include "ui/chain/ChainOrder.h"

namespace daw::ui::chainorder {
int dropIndex(const std::vector<int>& widths, int gap, int origin, int from, int centreX)
{
    const int count = static_cast<int>(widths.size());
    if (from < 0 || from >= count) {
        return -1;
    }
    // destino = quantas OUTRAS peças têm centro à esquerda do centro arrastado
    int target = 0;
    int x = origin;
    for (int i = 0; i < count; ++i) {
        const int centre = x + widths[i] / 2;
        x += widths[i] + gap;
        if (i != from && centre < centreX) {
            ++target;
        }
    }
    return target;
}
}  // namespace daw::ui::chainorder
