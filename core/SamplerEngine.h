#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

// Vozes do drum rack e do Sampler SFZ. Sem JUCE. noteOn, noteOff e render rodam na thread de áudio:
// não alocam, não travam e não soltam memória.
namespace daw::sampler {
struct Sample {
    std::vector<float> left, right;  // right vazio = mono
    double sampleRate = 44100.0;
};

struct Region {
    std::shared_ptr<const Sample> sample;
    int lowKey = 0, highKey = 127, rootKey = 60;
    int lowVelocity = 1, highVelocity = 127;
    float gain = 1.0f;  // linear
    float pan = 0.0f;   // -1 a 1
    double tune = 0.0;  // semitons
    std::size_t offset = 0, loopStart = 0, loopEnd = 0;  // em quadros; loop vale se loopEnd > loopStart
    bool loopUntilRelease = false;                        // sai do loop ao soltar a tecla
    bool oneShot = false;                                 // ignora a soltura (pads)
};

struct Instrument {
    std::vector<Region> regions;
};

struct Params {
    double attack = 0.0, decay = 0.0, sustain = 1.0, release = 0.0;  // segundos e nível 0..1
    double tune = 0.0;                                               // semitons
    float gain = 1.0f;
};

class Voices {
public:
    static constexpr int kMaxVoices = 64;

    void prepare(double sampleRate)
    {
        rate_ = sampleRate > 0.0 ? sampleRate : 44100.0;
        reset();
    }

    void reset()
    {
        for (auto& voice : voices_) {
            voice.sample = nullptr;
        }
        pedal_ = false;
    }

    void noteOn(const Instrument& instrument, int note, int velocity)
    {
        if (velocity <= 0) {
            noteOff(note);
            return;
        }
        // a mesma tecla tocada de novo apaga depressa a voz anterior (menos pads e pedal)
        for (auto& voice : voices_) {
            if (voice.sample != nullptr && voice.note == note && !voice.oneShot) {
                release(voice, true);
            }
        }
        for (const auto& region : instrument.regions) {
            if (region.sample == nullptr || region.sample->left.empty() || note < region.lowKey || note > region.highKey
                || velocity < region.lowVelocity || velocity > region.highVelocity) {
                continue;
            }
            auto& voice = freeVoice();
            voice = Voice{};
            voice.sample = region.sample.get();
            voice.note = note;
            voice.oneShot = region.oneShot;
            voice.position = static_cast<double>(std::min(region.offset, region.sample->left.size() - 1));
            voice.semitones = note - region.rootKey + region.tune;
            const float velocityGain = static_cast<float>(velocity) / 127.0f;
            const float angle = (std::clamp(region.pan, -1.0f, 1.0f) + 1.0f) * 0.25f * 3.14159265f;
            // pan de potência constante com o centro em ganho 1
            voice.left = region.gain * velocityGain * velocityGain * std::cos(angle) * 1.41421356f;
            voice.right = region.gain * velocityGain * velocityGain * std::sin(angle) * 1.41421356f;
            voice.loopStart = region.loopStart;
            voice.loopEnd = std::min(region.loopEnd, region.sample->left.size());
            voice.loopUntilRelease = region.loopUntilRelease;
            voice.age = ++clock_;
        }
    }

    void noteOff(int note)
    {
        for (auto& voice : voices_) {
            if (voice.sample == nullptr || voice.note != note || voice.oneShot || voice.stage == Stage::release) {
                continue;
            }
            voice.keyUp = true;
            if (!pedal_) {
                release(voice, false);
            }
        }
    }

    void pedal(bool down)
    {
        pedal_ = down;
        if (down) {
            return;
        }
        for (auto& voice : voices_) {
            if (voice.sample != nullptr && voice.keyUp) {
                release(voice, false);
            }
        }
    }

    // Notas soltas (all notes off): tudo entra na soltura.
    void allOff()
    {
        pedal_ = false;
        for (auto& voice : voices_) {
            if (voice.sample != nullptr) {
                release(voice, false);
            }
        }
    }

    // Antes de trocar de instrumento: cala as vozes cujo sample não está no novo (ele pode ser solto).
    void retain(const Instrument& next)
    {
        for (auto& voice : voices_) {
            if (voice.sample == nullptr) {
                continue;
            }
            const bool kept = std::any_of(next.regions.begin(), next.regions.end(),
                                          [&](const Region& r) { return r.sample.get() == voice.sample; });
            if (!kept) {
                voice.sample = nullptr;
            }
        }
    }

    // Soma as vozes em left e right (right pode ser nulo).
    void render(const Params& params, float* left, float* right, int frames)
    {
        const double attackStep = 1.0 / std::max(1.0, params.attack * rate_);
        const double decayCoef = coefficient(params.decay);
        const double releaseCoef = coefficient(params.release);
        for (auto& voice : voices_) {
            if (voice.sample == nullptr) {
                continue;
            }
            const auto& sample = *voice.sample;
            const std::size_t size = sample.left.size();
            const bool stereo = sample.right.size() == size;
            const double step = std::pow(2.0, (voice.semitones + params.tune) / 12.0) * sample.sampleRate / rate_;
            const double coef = voice.fast ? coefficient(0.005) : releaseCoef;
            for (int i = 0; i < frames; ++i) {
                const bool looping = voice.loopEnd > voice.loopStart
                                     && !(voice.loopUntilRelease && voice.stage == Stage::release);
                if (looping && voice.position >= static_cast<double>(voice.loopEnd)) {
                    voice.position -= static_cast<double>(voice.loopEnd - voice.loopStart);
                }
                const auto index = static_cast<std::size_t>(voice.position);
                if (index >= size) {
                    voice.sample = nullptr;
                    break;
                }
                switch (voice.stage) {
                    case Stage::attack:
                        voice.level += attackStep;
                        if (voice.level >= 1.0) {
                            voice.level = 1.0;
                            voice.stage = Stage::decay;
                        }
                        break;
                    case Stage::decay: voice.level = params.sustain + (voice.level - params.sustain) * decayCoef; break;
                    case Stage::release: voice.level *= coef; break;
                }
                if (voice.stage == Stage::release && voice.level < 0.001) {
                    voice.sample = nullptr;
                    break;
                }
                const auto next = index + 1 < size ? index + 1 : index;
                const float t = static_cast<float>(voice.position - static_cast<double>(index));
                const float amp = static_cast<float>(voice.level) * params.gain;
                const float l = sample.left[index] + (sample.left[next] - sample.left[index]) * t;
                const float r = stereo ? sample.right[index] + (sample.right[next] - sample.right[index]) * t : l;
                if (right != nullptr) {
                    left[i] += l * amp * voice.left;
                    right[i] += r * amp * voice.right;
                } else {
                    left[i] += 0.5f * (l * voice.left + r * voice.right) * amp;
                }
                voice.position += step;
            }
        }
    }

    // Bit por nota que está soando (mask[0] = notas 0..63).
    std::array<std::uint64_t, 2> sounding() const
    {
        std::array<std::uint64_t, 2> mask{};
        for (const auto& voice : voices_) {
            if (voice.sample != nullptr && voice.stage != Stage::release) {
                mask[static_cast<std::size_t>(voice.note / 64)] |= std::uint64_t{1} << (voice.note % 64);
            }
        }
        return mask;
    }

    int active() const
    {
        return static_cast<int>(std::count_if(voices_.begin(), voices_.end(), [](const Voice& v) { return v.sample != nullptr; }));
    }

private:
    enum class Stage { attack, decay, release };
    struct Voice {
        const Sample* sample = nullptr;
        Stage stage = Stage::attack;
        double position = 0.0, semitones = 0.0, level = 0.0;
        float left = 0.0f, right = 0.0f;
        std::size_t loopStart = 0, loopEnd = 0;
        bool loopUntilRelease = false, oneShot = false, keyUp = false, fast = false;
        int note = 0;
        std::uint64_t age = 0;
    };

    // Fator por amostra que leva o nível a -60 dB em "seconds".
    double coefficient(double seconds) const { return std::exp(std::log(0.001) / std::max(1.0, seconds * rate_)); }

    static void release(Voice& voice, bool fast)
    {
        voice.stage = Stage::release;
        voice.fast = voice.fast || fast;
    }

    Voice& freeVoice()
    {
        Voice* oldest = &voices_[0];
        for (auto& voice : voices_) {
            if (voice.sample == nullptr) {
                return voice;
            }
            if (voice.age < oldest->age) {
                oldest = &voice;
            }
        }
        return *oldest;
    }

    std::array<Voice, kMaxVoices> voices_{};
    double rate_ = 44100.0;
    std::uint64_t clock_ = 0;
    bool pedal_ = false;
};
}  // namespace daw::sampler
