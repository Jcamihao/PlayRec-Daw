#include "engine/TracktionLevels.h"

#include "engine/Tracks.h"

#include <algorithm>

namespace daw {
namespace {
constexpr double kSilence = -100.0;
constexpr juce::uint32 kReadWindowMs = 20;  // menor que o tick dos medidores (33 ms)
constexpr double kFallDbPerSecond = 36.0;

double clampDb(double db)
{
    return std::clamp(db, -100.0, 6.0);
}

Id masterIdOf(tracktion::Edit& edit)
{
    auto* master = edit.getMasterTrack();
    return master != nullptr ? master->itemID.getRawID() : Id{0};
}
}  // namespace

TracktionLevels::Channel::~Channel()
{
    if (auto* measurer = this->measurer.get()) {
        measurer->removeClient(*client);
    }
}

void TracktionLevels::Channel::attach(tracktion::LevelMeasurer* target)
{
    if (measurer.get() == target && client != nullptr) {
        return;
    }
    if (auto* measurer = this->measurer.get()) {
        measurer->removeClient(*client);
    }
    client.reset();
    measurer = target;
    if (target != nullptr) {
        client = std::make_unique<tracktion::LevelMeasurer::Client>();
        target->addClient(*client);
    }
}

double TracktionLevels::Channel::levelDb() const
{
    const auto now = juce::Time::getMillisecondCounter();
    if (readAt == 0 || now - readAt >= kReadWindowMs) {
        const double fall = readAt == 0 ? 200.0 : kFallDbPerSecond * (now - readAt) / 1000.0;
        shownDb = std::max(read(), std::max(kSilence, shownDb - fall));
        cachedDb = shownDb;
        readAt = now;
    }
    return cachedDb;
}

double TracktionLevels::Channel::read() const
{
    if (client == nullptr) {
        return kSilence;
    }
    double level = kSilence;
    const int channels = std::min(client->getNumChannelsUsed(), 2);
    for (int channel = 0; channel < channels; ++channel) {
        level = std::max(level, static_cast<double>(client->getAndClearAudioLevel(channel).dB));
    }
    if (level <= -60.0) {  // faixa MIDI: sem áudio, vale a atividade MIDI
        level = std::max(level, static_cast<double>(client->getAndClearMidiLevel().dB));
    }
    return level;
}

TracktionLevels::Channel& TracktionLevels::channelFor(Id id) const
{
    auto [found, inserted] = channels_.try_emplace(id);
    return found->second;
}

LevelInfo TracktionLevels::makeInfo(Id id, double levelDb) const
{
    const auto stored = peaks_.find(id);
    const double peak = clampDb(stored != peaks_.end() ? std::max(stored->second, levelDb) : levelDb);
    peaks_[id] = peak;
    const auto clamp = [](double db) { return GainDb::from(clampDb(db)).value_or(*GainDb::from(kSilence)); };
    return LevelInfo{id, clamp(levelDb), clamp(peak)};
}

std::vector<LevelInfo> TracktionLevels::levels() const
{
    std::vector<LevelInfo> out;
    context_.withEdit([&](tracktion::Edit& edit) -> Status {
        std::vector<Id> alive;
        for (auto* track : tracktion::getAudioTracks(edit)) {
            const auto id = track->itemID.getRawID();
            alive.push_back(id);
            auto* plugin = track->getLevelMeterPlugin();
            auto& channel = channelFor(id);
            channel.attach(plugin != nullptr ? &plugin->measurer : nullptr);
            out.push_back(makeInfo(id, channel.levelDb()));
        }
        // Grupos são pastas em submix: o medidor fica na lista de plugins delas.
        for (auto* track : tracktion::getAllTracks(edit)) {
            if (!track->isFolderTrack()) {
                continue;
            }
            const auto id = track->itemID.getRawID();
            alive.push_back(id);
            auto* plugin = track->pluginList.findFirstPluginOfType<tracktion::LevelMeterPlugin>();
            auto& channel = channelFor(id);
            channel.attach(plugin != nullptr ? &plugin->measurer : nullptr);
            out.push_back(makeInfo(id, channel.levelDb()));
        }
        auto* playback = edit.getTransport().getCurrentPlaybackContext();
        const auto master = masterIdOf(edit);
        alive.push_back(master);
        auto& channel = channelFor(master);
        channel.attach(playback != nullptr ? &playback->masterLevels : nullptr);
        out.push_back(makeInfo(master, channel.levelDb()));

        for (auto it = channels_.begin(); it != channels_.end();) {  // faixas que saíram do projeto
            if (std::find(alive.begin(), alive.end(), it->first) == alive.end()) {
                peaks_.erase(it->first);
                it = channels_.erase(it);
            } else {
                ++it;
            }
        }
        return success();
    });
    return out;
}

Status TracktionLevels::resetPeak(Id track)
{
    return context_.withEdit([this, track](tracktion::Edit& edit) -> Status {
        if (track != masterIdOf(edit) && findAnyTrack(edit, track) == nullptr) {
            return Error{"faixa não encontrada"};
        }
        peaks_[track] = kSilence;
        return success();
    });
}

Id TracktionLevels::masterId() const
{
    Id id = 0;
    context_.withEdit([&](tracktion::Edit& edit) -> Status {
        id = masterIdOf(edit);
        return success();
    });
    return id;
}
}  // namespace daw
