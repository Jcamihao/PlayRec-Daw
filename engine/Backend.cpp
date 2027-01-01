#include "engine/Backend.h"

#include "engine/EngineContext.h"
#include "engine/TracktionEffects.h"
#include "engine/TracktionAudioSetup.h"
#include "engine/TracktionAutomation.h"
#include "engine/TracktionClipboard.h"
#include "engine/TracktionClips.h"
#include "engine/TracktionDevices.h"
#include "engine/TracktionExporter.h"
#include "engine/TracktionGroups.h"
#include "engine/TracktionHistory.h"
#include "engine/TracktionInstruments.h"
#include "engine/TracktionLevels.h"
#include "engine/TracktionMixer.h"
#include "engine/TracktionNotes.h"
#include "engine/TracktionPlugins.h"
#include "engine/TracktionPreview.h"
#include "engine/TracktionProject.h"
#include "engine/TracktionSamplers.h"
#include "engine/TracktionStems.h"
#include "engine/TracktionSession.h"
#include "engine/TracktionStepClips.h"
#include "engine/TracktionTakes.h"
#include "engine/TracktionTimbres.h"
#include "engine/TracktionTracks.h"
#include "engine/TracktionTransport.h"
#include "engine/TracktionWaveforms.h"

namespace daw {
struct Backend::Impl {
    explicit Impl(bool openAudio) : context{openAudio} {}
    EventLoop eventLoop;  // primeiro: inicializa o JUCE antes do motor
    EngineContext context;
    TracktionProject project{context};
    TracktionTransport transport{context};
    TracktionHistory history{context};
    TracktionDevices devices{context};
    TracktionAudioSetup audioSetup{context};
    TracktionTracks tracks{context};
    TracktionGroups groups{context};
    TracktionMixer mixer{context};
    TracktionLevels levels{context};
    TracktionClips clips{context};
    TracktionClipboard clipboard{context};
    TracktionNotes notes{context};
    TracktionStepClips stepClips{context};
    TracktionSamplers samplers{context};
    TracktionInstruments instruments{context};
    TracktionStems stems{context};
    TracktionPlugins plugins{context};
    TracktionPreview preview{context};
    TracktionSession session{context};
    TracktionExporter exporter{context};
    TracktionTakes takes{context};
    TracktionAutomation automation{context};
    TracktionEffects effects{context};
    TracktionTimbres timbres{context};
    TracktionWaveforms waveforms{context};
};

Backend::Backend(bool openAudio) : impl_(std::make_unique<Impl>(openAudio)) {}

Backend::~Backend() = default;

EventLoop& Backend::eventLoop() { return impl_->eventLoop; }
IProject& Backend::project() { return impl_->project; }
ITransport& Backend::transport() { return impl_->transport; }
IHistory& Backend::history() { return impl_->history; }
IDevices& Backend::devices() { return impl_->devices; }
ITracks& Backend::tracks() { return impl_->tracks; }
IMixer& Backend::mixer() { return impl_->mixer; }
ILevels& Backend::levels() { return impl_->levels; }
IClips& Backend::clips() { return impl_->clips; }
IClipboard& Backend::clipboard() { return impl_->clipboard; }
IGroups& Backend::groups() { return impl_->groups; }
INotes& Backend::notes() { return impl_->notes; }
IStepClips& Backend::stepClips() { return impl_->stepClips; }
ISampler& Backend::samplers() { return impl_->samplers; }
IInstruments& Backend::instruments() { return impl_->instruments; }
IStems& Backend::stems() { return impl_->stems; }
IPlugins& Backend::plugins() { return impl_->plugins; }
IPreview& Backend::preview() { return impl_->preview; }
ISession& Backend::session() { return impl_->session; }
IExporter& Backend::exporter() { return impl_->exporter; }
ITakes& Backend::takes() { return impl_->takes; }
IAutomation& Backend::automation() { return impl_->automation; }
IEffects& Backend::effects() { return impl_->effects; }
IAudioSetup& Backend::audioSetup() { return impl_->audioSetup; }
ITimbres& Backend::timbres() { return impl_->timbres; }
IWaveforms& Backend::waveforms() { return impl_->waveforms; }
}  // namespace daw
