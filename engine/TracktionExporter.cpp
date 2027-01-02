#include "engine/TracktionExporter.h"

#include "engine/EffectPlugins.h"
#include "engine/EngineContext.h"
#include "engine/InstrumentPlugin.h"
#include "engine/MixerParameters.h"
#include "engine/Slots.h"

namespace daw {
namespace {
constexpr int bitDepth = 24;

// Recusar arquivo existente garante que nenhum áudio do projeto (nem de um clipe apagado,
// ainda no undo) é sobrescrito.
Status checkDestination(const juce::File& file)
{
    if (!file.hasFileExtension("wav")) {
        return Error{"o arquivo precisa terminar em .wav"};
    }
    if (file.exists()) {
        return Error{"o arquivo já existe; escolha outro nome"};
    }
    if (!file.getParentDirectory().isDirectory()) {
        return Error{"a pasta de destino não existe"};
    }
    return success();
}

// O clipe pode tocar um proxy (cópia convertida ou esticada), gerado em segundo plano.
// Se o proxy não está pronto, pede a geração para a próxima tentativa passar.
bool preparePlaybackFile(tracktion::AudioClipBase& clip)
{
    auto& files = clip.edit.engine.getAudioFileManager();
    const auto playback = clip.getPlaybackFile();
    const bool generating = files.proxyGenerator.isProxyBeingGenerated(playback);
    if (!generating) {
        files.checkFileForChanges(playback);  // o cache pode lembrar um proxy que já sumiu
        if (playback.getFile().existsAsFile()) {
            return true;
        }
    }
    clip.beginRenderingNewProxyIfNeeded();
    return false;
}

// Só as faixas nos slots: regravar o valor nas outras marcaria o projeto como alterado.
tracktion::Track::Array tracksPlayingSlots(tracktion::Edit& edit)
{
    tracktion::Track::Array tracks;
    for (auto* track : tracktion::getAudioTracks(edit)) {
        if (track->playSlotClips.get()) {
            tracks.add(track);
        }
    }
    return tracks;
}

tracktion::Renderer::Parameters timelineParameters(tracktion::Edit& edit, const juce::File& file)
{
    auto& devices = edit.engine.getDeviceManager();
    tracktion::Renderer::Parameters parameters(edit);
    parameters.destFile = file;
    parameters.audioFormat = edit.engine.getAudioFileFormatManager().getWavFormat();
    parameters.bitDepth = bitDepth;
    parameters.sampleRateForAudio = devices.getSampleRate();
    parameters.blockSizeForAudio = devices.getBlockSize();
    parameters.time = {tracktion::TimePosition{}, edit.getLength()};
    parameters.tracksToDo = tracktion::toBitSet(tracktion::getAllTracks(edit));
    parameters.useMasterPlugins = true;  // inclui o volume master
    return parameters;
}

Status render(EngineContext& context, tracktion::Edit& edit, const juce::File& file,
              const tracktion::Renderer::Parameters& parameters, const juce::String& task)
{
    const tracktion::Edit::ScopedRenderStatus renderStatus(edit, true);
    auto slotTracks = tracksPlayingSlots(edit);
    const tracktion::Renderer::ScopedClipSlotDisabler slotsDisabled(edit, slotTracks);

    prepareRender(edit);
    context.takeWarning();
    // Roda na thread do loop de mensagens, via DawUIBehaviour::runTaskWithProgressBar.
    const auto rendered = tracktion::Renderer::renderToFile(task, parameters);
    if (rendered.existsAsFile()) {
        return success();
    }
    file.deleteFile();
    const auto warning = context.takeWarning();
    return Error{warning.empty() ? "não foi possível exportar (há áudio na timeline?)" : warning};
}
}  // namespace

// Com um arquivo ausente ou incompleto o render do Tracktion pode esperar por ele para sempre,
// travando a thread de mensagens (que é quem dispara a geração do proxy).
Status checkAudioFilesReady(tracktion::Edit& edit)
{
    juce::String missing;
    bool preparing = false;
    const auto check = [&missing, &preparing](tracktion::Clip& clip) {
        if (auto* audio = dynamic_cast<tracktion::AudioClipBase*>(&clip)) {
            if (!audio->getOriginalFile().existsAsFile()) {
                missing = audio->getName();
            } else if (!preparePlaybackFile(*audio)) {
                preparing = true;
            }
        }
    };
    for (auto* track : tracktion::getAudioTracks(edit)) {
        for (auto* clip : track->getClips()) {
            check(*clip);
        }
        // Os slots não soam no arquivo, mas os nós deles também são esperados pelo render.
        forEachSlotClip(*track, [&check](tracktion::Clip& clip, int) { check(clip); });
    }
    if (missing.isNotEmpty()) {
        return Error{"áudio ausente no clipe: " + toUtf8(missing)};
    }
    if (preparing) {
        return Error{"áudio ainda sendo preparado, tente de novo"};
    }
    return success();
}

void prepareRender(tracktion::Edit& edit)
{
    updateAutomationStreams(edit);  // uma mudança de andamento há pouco ainda não chegou ao cache
    syncCabinets(edit);             // IR trocado por undo ou projeto aberto entra antes do render
    for (auto* track : tracktion::getAllTracks(edit)) {
        for (auto* plugin : track->pluginList) {
            if (auto* instrument = dynamic_cast<InstrumentPlugin*>(plugin)) {
                instrument->waitLoaded();  // amostras ainda na thread de carga sairiam mudas no arquivo
            }
        }
    }
}

Status TracktionExporter::exportWav(const std::filesystem::path& path)
{
    return context_.withEdit([this, &path](tracktion::Edit& edit) -> Status {
        if (edit.getTransport().isPlaying()) {
            return Error{"pare o transporte antes de exportar (stop)"};
        }
        const auto file = toJuceFile(path);
        const auto destination = checkDestination(file);
        if (!destination.ok()) {
            return destination;
        }
        const auto sources = checkAudioFilesReady(edit);
        if (!sources.ok()) {
            return sources;
        }
        if (edit.getLength() <= tracktion::TimeDuration{}) {
            return Error{"a timeline está vazia"};
        }
        const auto rendered = render(context_, edit, file, timelineParameters(edit, file), "exportar");
        syncMonitors(edit);  // o render recria o contexto e, com ele, as instâncias de entrada
        return rendered;
    });
}
Status renderDryRange(EngineContext& context, tracktion::Edit& edit, tracktion::AudioTrack& track,
                      tracktion::TimeRange range, const juce::File& file)
{
    if (file.exists()) {
        return Error{"o arquivo já existe"};
    }
    const auto sources = checkAudioFilesReady(edit);
    if (!sources.ok()) {
        return sources;
    }
    auto parameters = timelineParameters(edit, file);
    parameters.time = range;
    // toBitSet marcaria todas as faixas: o bit é o índice da faixa na lista de todas as faixas do Edit
    juce::BigInteger only;
    only.setBit(tracktion::getAllTracks(edit).indexOf(&track));
    parameters.tracksToDo = only;
    // Sem plugins de clipe nem de faixa: o volume e o pan da faixa continuam valendo na reprodução do clipe novo.
    parameters.usePlugins = false;
    parameters.useMasterPlugins = false;
    return render(context, edit, file, parameters, "consolidar");
}
}  // namespace daw
