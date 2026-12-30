#include "ui/instrument/InstrumentViews.h"

#include "engine/Backend.h"
#include "ui/drum/DrumView.h"
#include "ui/sampler/SamplerView.h"

namespace daw::ui {
std::unique_ptr<InstrumentView> makeInstrumentView(Backend& backend, Id instrument, bool window)
{
    const auto info = backend.instruments().info(instrument);
    if (!info.ok()) {
        return nullptr;
    }
    if (info.value().kind == InstrumentKind::sfz) {
        return std::make_unique<SamplerView>(backend, instrument, window);
    }
    return std::make_unique<DrumView>(backend, instrument, window);
}
}  // namespace daw::ui
