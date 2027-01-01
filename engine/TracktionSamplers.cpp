#include "engine/TracktionSamplers.h"

#include "engine/Clips.h"
#include "engine/Conversions.h"
#include "engine/EngineContext.h"
#include "engine/MonitorPlugin.h"
#include "engine/Tracks.h"

namespace daw {
namespace {
tracktion::SamplerPlugin* findSampler(tracktion::Edit& edit, Id id)
{
    for (auto* track : tracktion::getAllTracks(edit)) {
        for (auto* plugin : track->pluginList) {
            if (plugin->itemID.getRawID() == id) {
                return dynamic_cast<tracktion::SamplerPlugin*>(plugin);
            }
        }
    }
    return nullptr;
}

// Depois do monitor de entrada (que fica no índice 0), antes dos efeitos.
int samplerInsertionIndex(tracktion::Track& track)
{
    int index = 0;
    for (auto* plugin : track.pluginList) {
        if (plugin->getPluginType() != juce::String{MonitorPlugin::xmlTypeName}) {
            break;
        }
        ++index;
    }
    return index;
}
}  // namespace

Result<Id> TracktionSamplers::add(Id trackId)
{
    return context_.withEdit([this, trackId](tracktion::Edit& edit) -> Result<Id> {
        const auto track = findTrackOfKind(edit, trackId, TrackKind::midi);
        if (!track.ok()) {
            return track.error();
        }
        auto* target = track.value();
        if (!target->pluginList.canInsertPlugin()) {
            return Error{"limite de plugins da faixa atingido"};
        }
        const auto created = edit.getPluginCache().createNewPlugin(tracktion::SamplerPlugin::xmlTypeName, {});
        if (created == nullptr || dynamic_cast<tracktion::SamplerPlugin*>(created.get()) == nullptr) {
            return Error{"não foi possível criar o sampler"};
        }
        context_.beginChange(edit);
        target->pluginList.insertPlugin(created, samplerInsertionIndex(*target), nullptr);
        if (target->pluginList.indexOf(created.get()) < 0) {
            return Error{"a faixa recusou o sampler"};
        }
        return Id{created->itemID.getRawID()};
    });
}

Status TracktionSamplers::addZone(Id samplerId, const std::filesystem::path& path, int low, int root, int high)
{
    return context_.withEdit([this, samplerId, &path, low, root, high](tracktion::Edit& edit) -> Status {
        auto* sampler = findSampler(edit, samplerId);
        if (sampler == nullptr) {
            return Error{"sampler não encontrado"};
        }
        if (!validZoneNotes(low, root, high)) {
            return Error{"notas da zona inválidas (0..127, baixa <= raiz <= alta)"};
        }
        if (sampler->getNumSounds() >= kMaxSamplerZones) {
            return Error{"o sampler já tem 64 zonas"};
        }
        const auto file = toJuceFile(path);
        const auto length = audioLength(edit.engine, file);
        if (!length.ok()) {
            return length.error();
        }
        context_.beginChange(edit);
        const auto failure = sampler->addSound(file.getFullPathName(), file.getFileNameWithoutExtension(), 0.0, 0.0, 0.0f);
        if (failure.isNotEmpty()) {
            return Error{toUtf8(failure)};
        }
        sampler->setSoundParams(sampler->getNumSounds() - 1, root, low, high);
        return success();
    });
}

Status TracktionSamplers::removeZone(Id samplerId, int zone)
{
    return context_.withEdit([this, samplerId, zone](tracktion::Edit& edit) -> Status {
        auto* sampler = findSampler(edit, samplerId);
        if (sampler == nullptr) {
            return Error{"sampler não encontrado"};
        }
        if (zone < 0 || zone >= sampler->getNumSounds()) {
            return Error{"zona inexistente"};
        }
        context_.beginChange(edit);
        sampler->removeSound(zone);
        return success();
    });
}

Result<std::vector<SamplerZone>> TracktionSamplers::zones(Id samplerId) const
{
    return context_.withEdit([samplerId](tracktion::Edit& edit) -> Result<std::vector<SamplerZone>> {
        auto* sampler = findSampler(edit, samplerId);
        if (sampler == nullptr) {
            return Error{"sampler não encontrado"};
        }
        std::vector<SamplerZone> zones;
        for (int i = 0; i < sampler->getNumSounds(); ++i) {
            const auto media = toUtf8(sampler->getSoundMedia(i));
            SamplerZone zone;
            zone.index = i;
            zone.file = std::filesystem::path{std::u8string(media.begin(), media.end())};
            zone.low = sampler->getMinKey(i);
            zone.root = sampler->getKeyNote(i);
            zone.high = sampler->getMaxKey(i);
            zones.push_back(zone);
        }
        return zones;
    });
}
}  // namespace daw
