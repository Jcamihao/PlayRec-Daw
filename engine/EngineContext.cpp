#include "engine/EngineContext.h"

#include "engine/BandEqPlugin.h"
#include "engine/CabinetPlugin.h"
#include "engine/NamAmpPlugin.h"
#include "engine/DawCompressorPlugin.h"
#include "engine/DawDelayPlugin.h"
#include "engine/DawReverbPlugin.h"
#include "engine/DrivePlugin.h"
#include "engine/GatePlugin.h"
#include "engine/InstrumentPlugin.h"
#include "engine/PluginWindow.h"
#include "engine/TracktionMonitor.h"

#include <algorithm>
#include <utility>

namespace daw {
namespace {
// Guarda os avisos do motor em vez de abrir diálogos; a única janela é a de plugin.
class DawUIBehaviour : public tracktion::UIBehaviour {
public:
    explicit DawUIBehaviour(std::string& warning) : warning_(warning) {}

    std::unique_ptr<juce::Component> createPluginWindow(tracktion::PluginWindowState& state) override
    {
        return makePluginWindow(state);
    }

    void showWarningAlert(const juce::String&, const juce::String& message) override { keep(message); }
    void showWarningMessage(const juce::String& message) override { keep(message); }
    // O render do Tracktion entrega a tarefa aqui; sem tela, roda até o fim na própria thread.
    void runTaskWithProgressBar(tracktion::ThreadPoolJobWithProgress& task) override
    {
        while (task.runJob() == juce::ThreadPoolJob::jobNeedsRunningAgain) {
        }
    }

    bool showOkCancelAlertBox(const juce::String&, const juce::String& message,
                              const juce::String&, const juce::String&) override
    {
        keep(message);
        return false;
    }

private:
    void keep(const juce::String& message) { warning_ = toUtf8(message); }

    std::string& warning_;
};

class DawEngineBehaviour : public tracktion::EngineBehaviour {
public:
    explicit DawEngineBehaviour(bool openAudio) : openAudio_(openAudio) {}
    bool canScanPluginsOutOfProcess() override { return true; }

    // Testes sem dispositivo: --sem-audio (openAudio falso) ou DAW_NO_AUDIO=1 não abrem entrada nem saída de áudio.
    bool autoInitialiseDeviceManager() override
    {
        return openAudio_ && juce::SystemStats::getEnvironmentVariable("DAW_NO_AUDIO", {}) != "1";
    }

private:
    bool openAudio_;
};
}  // namespace

EngineContext::EngineContext(bool openAudio)
    : engine_("DAW", std::make_unique<DawUIBehaviour>(warning_), std::make_unique<DawEngineBehaviour>(openAudio))
{
    registerMonitorType(engine_.getPluginManager());
    registerBandEqTypes(engine_.getPluginManager());
    engine_.getPluginManager().createBuiltInType<DawReverbPlugin>();
    engine_.getPluginManager().createBuiltInType<DawCompressorPlugin>();
    engine_.getPluginManager().createBuiltInType<DawDelayPlugin>();
    engine_.getPluginManager().createBuiltInType<CabinetPlugin>();
    engine_.getPluginManager().createBuiltInType<DrivePlugin>();
    engine_.getPluginManager().createBuiltInType<NamAmpPlugin>();
    engine_.getPluginManager().createBuiltInType<GatePlugin>();
    engine_.getPluginManager().createBuiltInType<InstrumentPlugin>();
}

EngineContext::~EngineContext()
{
    closeEdit();
}

void EngineContext::replaceEdit(std::unique_ptr<tracktion::Edit> edit)
{
    if (beforeClose) {
        beforeClose();
    }
    closeEdit();
    ++generation_;
    changed_ = false;
    edit_ = std::move(edit);
    if (edit_ != nullptr) {
        // Tracktion cria estas listas sob demanda, com undo: criar antes para um undo nunca soltá-las.
        edit_->getSceneList();
        for (auto* track : tracktion::getAudioTracks(*edit_)) {
            track->getClipSlotList();
        }
        // Antes de limpar o histórico: o monitor pode alocar o contexto, que cria estado com undo.
        syncMonitors(*edit_);
        edit_->getUndoManager().clearUndoHistory();
        edit_->getUndoManager().addChangeListener(this);
    }
    notifyListeners();
}

void EngineContext::beginChange(tracktion::Edit& edit)
{
    ++changeSerial_;
    edit.getUndoManager().beginNewTransaction();
    markChanged();
}

bool EngineContext::hasUnsavedChanges() const
{
    if (edit_ == nullptr) {
        return false;
    }
    edit_->getUndoManager().dispatchPendingMessages();
    // Gravando, os clipes ainda não estão no Edit: há o que perder mesmo que nada mais mudou.
    return changed_ || edit_->getTransport().isRecording() || edit_->hasChangedSinceSaved();
}

std::string EngineContext::takeWarning()
{
    return std::exchange(warning_, {});
}

void EngineContext::addListener(IChangeListener& listener)
{
    listeners_.push_back(&listener);
}

void EngineContext::removeListener(IChangeListener& listener)
{
    std::erase(listeners_, &listener);
}

void EngineContext::changeListenerCallback(juce::ChangeBroadcaster*)
{
    notifyListeners();
}

void EngineContext::retireDraft()
{
    retired_ = std::exchange(draft_, juce::File{});
}

// Nunca apaga áudio que não foi salvo: rascunho descartado com gravação fica em disco.
void EngineContext::cleanDrafts(bool hadChanges)
{
    if (retired_.isDirectory()) {
        retired_.deleteRecursively();
    }
    if (draft_.isDirectory() && (!hadChanges || draft_.findChildFiles(juce::File::findFiles, true, "*.wav").isEmpty())) {
        draft_.deleteRecursively();
    }
    retired_ = juce::File{};
    draft_ = juce::File{};
}

void EngineContext::closeEdit()
{
    if (edit_ == nullptr) {
        return;
    }
    const bool hadChanges = hasUnsavedChanges();
    edit_->getUndoManager().removeChangeListener(this);
    edit_->getTransport().stop(false, true);
    unbindMonitors(*edit_);
    edit_.reset();
    cleanDrafts(hadChanges);
}

void EngineContext::notifyListeners()
{
    if (edit_ != nullptr) {
        syncMonitors(*edit_);
    }
    for (auto* listener : listeners_) {
        listener->projectChanged();
    }
}
}  // namespace daw
