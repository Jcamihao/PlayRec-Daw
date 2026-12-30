#pragma once

#include "ui/instrument/InstrumentView.h"

#include <memory>

namespace daw::ui {
// A tela certa (Drum rack ou Sampler SFZ) para o instrumento; nulo se ele não existe.
std::unique_ptr<InstrumentView> makeInstrumentView(Backend& backend, Id instrument, bool window);
}  // namespace daw::ui
