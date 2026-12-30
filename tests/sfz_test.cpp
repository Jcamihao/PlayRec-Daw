// g++ -std=c++20 -Wall -Wextra -Werror -I. tests/sfz_test.cpp
#include "core/Sfz.h"

#include <cassert>
#include <iostream>

int main()
{
    using namespace daw::sfz;
    assert(noteNumber("c4") == 60 && noteNumber("C#4") == 61 && noteNumber("eb2") == 39);
    assert(noteNumber("b3") == 59 && noteNumber("c-1") == 0 && noteNumber("72") == 72);
    assert(noteNumber("x") == -1 && noteNumber("c") == -1 && noteNumber("200") == -1);

    const auto document = parse(
        "// piano\r\n"
        "<control> default_path=Amostras\\\r\n"
        "<global> ampeg_release=0.4 volume=-3\r\n"
        "<group> lovel=1 hivel=63 /* fraco */\r\n"
        "<region> sample=Piano C4 fraco.wav key=c4 tune=50 transpose=1\r\n"
        "<region>sample=d4.wav lokey=62 hikey=64 pitch_keycenter=62 volume=2\r\n"
        "<group> lovel=64\r\n"
        "<region> sample=c4 forte.wav key=60 loop_mode=loop_continuous loop_start=10 loop_end=99\r\n"
        "<region> sample=solta.wav trigger=release\r\n"
        "<region> sample=*sine\r\n");
    assert(document.error.empty());
    assert(document.regions.size() == 3);
    const auto& first = document.regions[0];
    assert(first.sample == "Amostras/Piano C4 fraco.wav");
    assert(first.lowKey == 60 && first.highKey == 60 && first.rootKey == 60);
    assert(first.highVelocity == 63 && first.volume == -3.0 && first.tune == 1.5);
    assert(first.release && *first.release == 0.4 && !first.attack);
    assert(document.regions[1].lowKey == 62 && document.regions[1].highKey == 64 && document.regions[1].volume == 2.0);
    const auto& loud = document.regions[2];
    assert(loud.lowVelocity == 64 && loud.highVelocity == 127 && loud.loopMode == "loop_continuous");
    assert(loud.loopStart == 10 && loud.loopEnd == 99);

    assert(!parse("isto nao e um sfz").error.empty());
    assert(!parse("<region> volume=1").error.empty());
    std::cout << "sfz: ok\n";
}
