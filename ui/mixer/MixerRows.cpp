#include "ui/mixer/MixerRows.h"

#include "core/LevelInfo.h"
#include "core/TrackKind.h"
#include "engine/Backend.h"

#include <map>

namespace daw::ui {
MixerModel readMixer(Backend& backend, bool hasInput, const std::function<bool(Id)>& groupShut,
                     std::optional<Id> selected)
{
    MixerModel model;
    std::map<Id, LevelInfo> levels;
    for (const auto& level : backend.levels().levels()) {
        levels.insert_or_assign(level.track, level);
    }
    const auto tracks = backend.tracks().list();
    model.projectOpen = tracks.ok();
    if (tracks.ok()) {
        std::map<Id, int> childCount;
        std::map<Id, juce::StringArray> childNames;
        std::map<Id, bool> soloInside;  // grupo com faixa em solo
        std::map<Id, bool> soloGroup;
        bool anySolo = false;
        for (const auto& track : tracks.value()) {
            anySolo = anySolo || track.solo;
            if (track.kind == TrackKind::group) {
                soloGroup[track.id] = track.solo;
            }
            if (track.group) {
                ++childCount[*track.group];
                childNames[*track.group].add(juce::String::fromUTF8(track.name.c_str()));
                soloInside[*track.group] = soloInside[*track.group] || track.solo;
            }
        }
        int number = 0;
        for (const auto& track : tracks.value()) {
            ChannelModel channel;
            channel.id = track.id;
            channel.group = track.kind == TrackKind::group;
            channel.midi = track.kind == TrackKind::midi;
            channel.child = track.group.has_value();
            if (channel.child && groupShut(*track.group)) {
                continue;
            }
            channel.name = juce::String::fromUTF8(track.name.c_str());
            channel.icon = track.icon;
            channel.muted = track.mute;
            channel.solo = track.solo;
            channel.armed = track.armed;
            channel.monitor = track.monitor;
            channel.hasInput = hasInput;
            channel.input = track.input ? juce::String::fromUTF8(track.input->c_str()) : juce::String{};
            if (const auto selectedTarget = backend.automation().selected(track.id); selectedTarget.ok() && selectedTarget.value()) {
                if (const auto targets = backend.automation().targets(track.id); targets.ok()) {
                    for (const auto& info : targets.value()) {
                        if (info.target == *selectedTarget.value()) {
                            channel.automation = juce::String::fromUTF8(info.name.c_str());
                        }
                    }
                }
            }
            channel.selected = selected && *selected == track.id;
            channel.outOfSolo = anySolo && !track.solo && !(channel.group ? soloInside[track.id]
                                                                          : track.group && soloGroup[*track.group]);
            channel.canArm = !channel.group && (channel.midi || hasInput);
            channel.gainDb = track.gain.value();
            channel.pan = track.pan.value();
            if (const auto level = levels.find(track.id); level != levels.end()) {
                channel.levelDb = level->second.level.value();
                channel.peakDb = level->second.peak.value();
            }
            if (channel.group) {
                channel.tint = track.colour ? tintOfHex(track.colour->hex()) : tintOfToken("faixa", 8);
                channel.childCount = childCount[track.id];
                channel.childNames = childNames[track.id].joinIntoString(", ");
                channel.shut = groupShut(track.id);
            } else {
                channel.number = ++number;
                const int defaultIndex = (channel.number - 1) % 8 + 1;
                channel.tint = track.colour ? tintOfHex(track.colour->hex()) : tintOfToken("faixa", defaultIndex);
                if (const auto plugins = backend.plugins().list(track.id); plugins.ok()) {
                    for (const auto& plugin : plugins.value()) {
                        channel.plugins.push_back(juce::String::fromUTF8(plugin.name.c_str()));
                    }
                }
            }
            if (auto effects = backend.effects().list(track.id); effects.ok()) {
                channel.effects = effects.value();
            }
            model.channels.push_back(std::move(channel));
        }
    }

    model.master.id = backend.levels().masterId();
    model.master.name = "Master";
    if (const auto level = levels.find(model.master.id); level != levels.end()) {
        model.master.levelDb = level->second.level.value();
        model.master.peakDb = level->second.peak.value();
    }
    if (const auto gain = backend.mixer().masterGain(); gain.ok()) {
        model.master.gainDb = gain.value().value();
    }
    return model;
}
}  // namespace daw::ui
