// g++ -std=c++20 -Wall -Wextra -Werror -I. tests/sampler_engine_test.cpp
#include "core/Instrument.h"
#include "core/SamplerEngine.h"

#include <cassert>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <new>

static bool gForbidAlloc = false;
void* operator new(std::size_t size)
{
    if (gForbidAlloc) {
        std::abort();  // o processamento não pode alocar
    }
    if (void* p = std::malloc(size)) {
        return p;
    }
    throw std::bad_alloc{};
}
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }

using namespace daw::sampler;

static Region region(int key, std::size_t frames)
{
    auto sample = std::make_shared<Sample>();
    sample->left.assign(frames, 0.5f);
    sample->sampleRate = 1000.0;
    Region r;
    r.sample = sample;
    r.lowKey = r.highKey = r.rootKey = key;
    return r;
}

static float run(Voices& voices, const Params& params, int frames)
{
    float left[256] = {}, right[256] = {};
    assert(frames <= 256);
    gForbidAlloc = true;
    voices.render(params, left, right, frames);
    gForbidAlloc = false;
    return left[frames - 1];
}

int main()
{
    Instrument kit;
    kit.regions.push_back(region(36, 100));
    Voices voices;
    voices.prepare(1000.0);
    const Params flat;

    gForbidAlloc = true;
    voices.noteOn(kit, 37, 127);  // tecla sem região
    voices.noteOn(kit, 36, 127);
    gForbidAlloc = false;
    assert(voices.active() == 1);
    assert((voices.sounding()[0] >> 36) & 1u);
    assert(std::abs(run(voices, flat, 50) - 0.5f) < 1e-4f);  // ganho 1 no centro
    run(voices, flat, 100);
    assert(voices.active() == 0);  // acabou o sample

    // uma oitava acima toca em metade do tempo
    kit.regions[0].rootKey = 24;
    voices.noteOn(kit, 36, 127);
    run(voices, flat, 60);
    assert(voices.active() == 0);
    kit.regions[0].rootKey = 36;

    // força: ganho com o quadrado da velocidade
    voices.noteOn(kit, 36, 64);
    assert(std::abs(run(voices, flat, 10) - 0.5f * (64.0f / 127.0f) * (64.0f / 127.0f)) < 1e-4f);
    voices.reset();

    // pan todo à esquerda
    kit.regions[0].pan = -1.0f;
    voices.noteOn(kit, 36, 127);
    float left[8] = {}, right[8] = {};
    voices.render(flat, left, right, 8);
    assert(left[7] > 0.7f && std::abs(right[7]) < 1e-6f);
    voices.reset();
    kit.regions[0].pan = 0.0f;

    // envelope: ataque sobe, sustenta no nível, soltura apaga
    Instrument pad;
    pad.regions.push_back(region(60, 100));
    pad.regions[0].loopStart = 0;
    pad.regions[0].loopEnd = 100;
    Params env;
    env.attack = 0.1;   // 100 amostras
    env.decay = 0.05;
    env.sustain = 0.5;
    env.release = 0.05;
    voices.noteOn(pad, 60, 127);
    assert(std::abs(run(voices, env, 50) - 0.25f) < 0.01f);
    run(voices, env, 250);
    assert(std::abs(run(voices, env, 10) - 0.25f) < 0.01f);  // sustenta 50% de 0,5
    voices.pedal(true);
    voices.noteOff(60);
    run(voices, env, 200);
    assert(voices.active() == 1);  // o pedal segura
    voices.pedal(false);
    assert(voices.sounding()[0] == 0);  // soltando não conta como nota acesa
    run(voices, env, 100);
    assert(voices.active() == 0);

    // pad (one shot) ignora a soltura
    pad.regions[0].loopEnd = 0;
    pad.regions[0].oneShot = true;
    voices.noteOn(pad, 60, 127);
    voices.noteOff(60);
    run(voices, flat, 20);
    assert(voices.active() == 1);

    // trocar de instrumento cala as vozes de samples que saem
    voices.retain(pad);
    assert(voices.active() == 1);
    voices.retain(kit);
    assert(voices.active() == 0);

    // mais notas que vozes: rouba a mais antiga, sem estourar
    for (int i = 0; i < Voices::kMaxVoices + 10; ++i) {
        voices.noteOn(pad, 60, 100);
    }
    assert(voices.active() == Voices::kMaxVoices);

    assert(daw::findControl(daw::kPadControls, "tune") != nullptr);
    assert(daw::findControl(daw::kSfzControls, "nada") == nullptr);
    std::cout << "sampler_engine: ok\n";
}
