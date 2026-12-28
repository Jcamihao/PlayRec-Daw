#pragma once

#include "core/ports/IDevices.h"
#include "core/ports/IHistory.h"
#include "core/ports/IMixer.h"
#include "core/ports/IProject.h"
#include "core/ports/ITracks.h"
#include "core/ports/ITransport.h"
#include "engine/EventLoop.h"
#include <memory>

namespace daw {
// Fábrica do motor: monta os adaptadores e entrega as portas do core.
class Backend {
public:
    Backend();
    ~Backend();

    EventLoop& eventLoop();
    IProject& project();
    ITransport& transport();
    IHistory& history();
    IDevices& devices();
    ITracks& tracks();
    IMixer& mixer();

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
}  // namespace daw
