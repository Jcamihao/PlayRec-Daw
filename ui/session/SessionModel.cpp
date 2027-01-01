#include "ui/session/SessionModel.h"
#include "ui/options/Behaviour.h"

#include "engine/Backend.h"
#include "ui/theme/ThemeStore.h"

#include <algorithm>

namespace daw::ui::session {
namespace {
constexpr int kDefaultTints = 8;  // paleta padrão: faixa-1 a faixa-8, clipe-1 a clipe-8
constexpr int kMinScenes = 8;
}  // namespace

const SlotClip* SessionModel::clipAt(Id track, int scene) const
{
    const auto found = clips.find({track, scene});
    return found == clips.end() ? nullptr : &found->second;
}

std::optional<LaunchState> SessionModel::launchAt(Id track, int scene) const
{
    const auto found = launches.find({track, scene});
    if (found == launches.end()) {
        return std::nullopt;
    }
    return found->second;
}

bool SessionModel::anyLaunchInScene(int scene) const
{
    for (const auto& [key, state] : launches) {
        if (key.second == scene && state == LaunchState::playing) {
            return true;
        }
    }
    return false;
}

std::optional<int> SessionModel::sceneOf(Id track) const
{
    for (const auto& [key, state] : launches) {
        if (key.first == track) {
            return key.second;
        }
    }
    return std::nullopt;
}

bool SessionModel::timelineMuted(Id track) const
{
    return inSession.count(track) > 0 && !sceneOf(track);
}

SessionModel readSession(Backend& backend, bool hasInput)
{
    SessionModel model;
    const auto mixer = readMixer(backend, hasInput, [](Id) { return false; }, std::nullopt);
    model.projectOpen = mixer.projectOpen;
    for (const auto& channel : mixer.channels) {
        if (!channel.group) {
            model.tracks.push_back(channel);
        }
    }
    model.master = mixer.master;
    if (!model.projectOpen) {
        return model;
    }
    if (const auto count = backend.session().sceneCount(); count.ok()) {
        model.engineScenes = count.value();
    }
    model.scenes = std::max(model.engineScenes, kMinScenes);
    if (const auto quantisation = backend.session().quantisation(); quantisation.ok()) {
        model.quantisation = quantisation.value();
    }
    if (const auto launches = backend.session().launches(); launches.ok()) {
        for (const auto& launch : launches.value()) {
            model.launches[{launch.track, launch.scene}] = launch.state;
        }
    }
    if (const auto inSession = backend.session().tracksInSession(); inSession.ok()) {
        model.inSession.insert(inSession.value().begin(), inSession.value().end());
    }

    // cor de cada faixa (a própria ou a padrão da posição) e de cada clipe (a própria, a da faixa ou a do tema)
    std::map<Id, std::optional<Colour>> trackColour;
    if (const auto tracks = backend.tracks().list(); tracks.ok()) {
        for (const auto& track : tracks.value()) {
            trackColour[track.id] = track.colour;
        }
    }
    std::map<Id, const ChannelModel*> trackOf;
    for (const auto& channel : model.tracks) {
        trackOf[channel.id] = &channel;
    }
    if (const auto clips = backend.clips().list(); clips.ok()) {
        for (const auto& clip : clips.value()) {
            if (!clip.scene) {
                continue;  // clipe da timeline
            }
            SlotClip slot;
            slot.id = clip.id;
            slot.name = juce::String::fromUTF8(clip.name.c_str());
            slot.ownColour = clip.colour.has_value();
            slot.colour = clip.colour;
            const auto own = trackColour.find(clip.track);
            const auto* channel = trackOf.count(clip.track) > 0 ? trackOf[clip.track] : nullptr;
            if (clip.colour) {
                slot.tint = tintOfHex(clip.colour->hex());
            } else if (own != trackColour.end() && own->second) {
                slot.tint = tintOfHex(own->second->hex());
            } else {
                const int number = channel != nullptr ? channel->number : 1;
                slot.tint = tintOfToken("clipe", clipColourIndex(clip.id, (number - 1) % kDefaultTints + 1));
            }
            model.clips[{clip.track, *clip.scene}] = std::move(slot);
        }
    }
    return model;
}
}  // namespace daw::ui::session
