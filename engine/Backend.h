#pragma once

#include "core/ports/IAudioSetup.h"
#include "core/ports/IAutomation.h"
#include "core/ports/IClipboard.h"
#include "core/ports/IClips.h"
#include "core/ports/IDevices.h"
#include "core/ports/IEffects.h"
#include "core/ports/IExporter.h"
#include "core/ports/IGroups.h"
#include "core/ports/IHistory.h"
#include "core/ports/ILevels.h"
#include "core/ports/IMixer.h"
#include "core/ports/INotes.h"
#include "core/ports/IPlugins.h"
#include "core/ports/IPreview.h"
#include "core/ports/IProject.h"
#include "core/ports/ISampler.h"
#include "core/ports/IInstruments.h"
#include "core/ports/IStems.h"
#include "core/ports/ISession.h"
#include "core/ports/IStepClips.h"
#include "core/ports/ITakes.h"
#include "core/ports/ITracks.h"
#include "core/ports/ITimbres.h"
#include "core/ports/ITransport.h"
#include "core/ports/IWaveforms.h"
#include "engine/EventLoop.h"
#include <memory>

namespace daw {
// Fábrica do motor: monta os adaptadores e entrega as portas do core.
class Backend {
public:
    explicit Backend(bool openAudio = true);  // false: nenhum dispositivo de áudio (snapshot e testes)
    ~Backend();

    EventLoop& eventLoop();
    IProject& project();
    ITransport& transport();
    IHistory& history();
    IDevices& devices();
    ITracks& tracks();
    IMixer& mixer();
    ILevels& levels();
    IClips& clips();
    IClipboard& clipboard();
    IGroups& groups();
    INotes& notes();
    IStepClips& stepClips();
    ISampler& samplers();
    IInstruments& instruments();
    IStems& stems();
    IPlugins& plugins();
    IPreview& preview();  // pré-escuta do navegador
    ISession& session();
    IExporter& exporter();
    ITakes& takes();
    IAutomation& automation();
    IEffects& effects();
    IAudioSetup& audioSetup();
    ITimbres& timbres();
    IWaveforms& waveforms();  // forma de onda real dos clipes de áudio

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
}  // namespace daw
