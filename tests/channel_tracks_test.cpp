// g++ -std=c++20 -Wall -Wextra -Werror -I. tests/channel_tracks_test.cpp
#include "core/ChannelTracks.h"

#include <cstdio>

using namespace daw;

namespace {
int failures = 0;
void check(bool ok, const char* what)
{
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    failures += ok ? 0 : 1;
}

TrackInfo track(const char* input, TrackKind kind = TrackKind::audio)
{
    TrackInfo info{1, "t", kind, *GainDb::from(0.0), *Pan::from(0.0), false, false, false, {}, {}, {}, MonitorMode::off, {}};
    if (input != nullptr) {
        info.input = input;
    }
    return info;
}
}  // namespace

int main()
{
    std::vector<std::string> names;
    for (int i = 1; i <= 32; ++i) {
        names.push_back("X-USB " + std::to_string(i));
    }
    const auto channels = inputChannelsOf(names);
    Preferences prefs;

    const auto all = tracksForChannels(channels, {}, prefs);
    check(all.size() == 32, "32 canais: 32 faixas, sem as dos pares");
    check(all[31].input == "Entrada 32" && all[31].name == "X-USB 32", "ultimo canal com o nome do driver");
    check(tracksForChannels(inputChannelsOf(std::vector<std::string>(64)), {}, prefs).size() == 64, "64 canais, nada cortado");

    setInputName(prefs, "Entrada 1", "Bumbo");
    setInputHidden(prefs, "Entrada 2", true);
    const auto some = tracksForChannels(
        channels, {track("Entrada 3"), track("Entrada 5+6"), track("X-USB 7"), track(nullptr),
                   track("Entrada 8", TrackKind::midi)},
        prefs);
    check(some.size() == 27, "fora: escondida, 3, par 5+6 e 7");
    check(some[0].name == "Bumbo" && some[0].input == "Entrada 1", "nome das Opcoes");
    check(some[1].input == "Entrada 4" && some[2].input == "Entrada 8", "pula as usadas; faixa MIDI nao conta");
    check(tracksForChannels(inputChannelsOf({""}), {}, Preferences{})[0].name == "Entrada 1", "driver sem nome");
    check(tracksForChannels({}, {}, prefs).empty(), "sem canais");
    return failures == 0 ? 0 : 1;
}
