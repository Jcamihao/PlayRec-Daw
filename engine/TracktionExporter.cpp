#include "engine/TracktionExporter.h"

#include "engine/EngineContext.h"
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

// Com um arquivo ausente o render do Tracktion pode esperar por ele para sempre.
Status checkAudioFilesExist(tracktion::Edit& edit)
{
    juce::String missing;
    const auto check = [&missing](tracktion::Clip& clip) {
        if (auto* audio = dynamic_cast<tracktion::AudioClipBase*>(&clip)) {
            if (!audio->getOriginalFile().existsAsFile()) {
                missing = audio->getName();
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
    return success();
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

Status render(EngineContext& context, tracktion::Edit& edit, const juce::File& file)
{
    const tracktion::Edit::ScopedRenderStatus renderStatus(edit, true);
    auto slotTracks = tracksPlayingSlots(edit);
    const tracktion::Renderer::ScopedClipSlotDisabler slotsDisabled(edit, slotTracks);

    context.takeWarning();
    // Roda na thread do loop de mensagens, via DawUIBehaviour::runTaskWithProgressBar.
    const auto rendered = tracktion::Renderer::renderToFile("exportar", timelineParameters(edit, file));
    if (rendered.existsAsFile()) {
        return success();
    }
    file.deleteFile();
    const auto warning = context.takeWarning();
    return Error{warning.empty() ? "não foi possível exportar (há áudio na timeline?)" : warning};
}
}  // namespace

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
        const auto sources = checkAudioFilesExist(edit);
        if (!sources.ok()) {
            return sources;
        }
        if (edit.getLength() <= tracktion::TimeDuration{}) {
            return Error{"a timeline está vazia"};
        }
        return render(context_, edit, file);
    });
}
}  // namespace daw
