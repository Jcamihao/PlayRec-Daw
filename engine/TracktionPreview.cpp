#include "engine/TracktionPreview.h"

#include <algorithm>
#include <cmath>

namespace daw {
namespace {
constexpr int kReadAhead = 32768;

juce::File toFile(const std::filesystem::path& path)
{
    const auto utf8 = path.u8string();
    return juce::File{juce::String::fromUTF8(reinterpret_cast<const char*>(utf8.c_str()))};
}

std::unique_ptr<juce::AudioFormatReader> readerFor(const std::filesystem::path& file)
{
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    return std::unique_ptr<juce::AudioFormatReader>{formats.createReaderFor(toFile(file))};
}
}  // namespace

struct TracktionPreview::Player {
    explicit Player(juce::AudioDeviceManager& devices) : devices_(devices)
    {
        thread.startThread();
        source.setSource(&transport);
        devices_.addAudioCallback(&source);
    }

    ~Player()
    {
        devices_.removeAudioCallback(&source);
        source.setSource(nullptr);
        transport.setSource(nullptr);
    }

    juce::AudioDeviceManager& devices_;
    juce::TimeSliceThread thread{"pre-escuta"};
    std::unique_ptr<juce::AudioFormatReaderSource> file;
    juce::AudioTransportSource transport;
    juce::AudioSourcePlayer source;
};

TracktionPreview::TracktionPreview(EngineContext& context) : context_(context) {}

TracktionPreview::~TracktionPreview() = default;

Result<SampleInfo> TracktionPreview::inspect(const std::filesystem::path& file, int bins)
{
    const auto reader = readerFor(file);
    if (reader == nullptr || reader->sampleRate <= 0.0) {
        return Error{"não é um arquivo de áudio que o app lê"};
    }
    SampleInfo info;
    info.seconds = static_cast<double>(reader->lengthInSamples) / reader->sampleRate;
    const auto step = bins > 0 ? std::max<juce::int64>(1, reader->lengthInSamples / bins) : 0;
    for (int i = 0; i < bins && step > 0; ++i) {
        juce::Range<float> range[2];
        reader->readMaxLevels(i * step, step, range, static_cast<int>(std::min(2u, reader->numChannels)));
        const float peak = std::max({-range[0].getStart(), range[0].getEnd(), -range[1].getStart(), range[1].getEnd()});
        info.peaks.push_back(std::clamp(peak, 0.0f, 1.0f));
    }
    return info;
}

Status TracktionPreview::play(const std::filesystem::path& file)
{
    auto reader = readerFor(file);
    if (reader == nullptr) {
        return Error{"não é um arquivo de áudio que o app lê"};
    }
    if (player_ == nullptr) {
        player_ = std::make_unique<Player>(context_.engine().getDeviceManager().deviceManager);
    }
    const double rate = reader->sampleRate;
    const int channels = static_cast<int>(reader->numChannels);
    player_->transport.stop();
    player_->transport.setSource(nullptr);
    player_->file = std::make_unique<juce::AudioFormatReaderSource>(reader.release(), true);
    player_->transport.setSource(player_->file.get(), kReadAhead, &player_->thread, rate, std::max(1, channels));
    player_->transport.setGain(static_cast<float>(std::pow(10.0, gainDb_ / 20.0)));
    player_->transport.start();
    return success();
}

void TracktionPreview::stop()
{
    if (player_ != nullptr) {
        player_->transport.stop();
    }
}

bool TracktionPreview::playing() const
{
    return player_ != nullptr && player_->transport.isPlaying();
}

double TracktionPreview::progress() const
{
    if (player_ == nullptr || player_->transport.getLengthInSeconds() <= 0.0) {
        return 0.0;
    }
    return std::clamp(player_->transport.getCurrentPosition() / player_->transport.getLengthInSeconds(), 0.0, 1.0);
}

void TracktionPreview::setGainDb(double db)
{
    gainDb_ = std::clamp(db, -60.0, 6.0);
    if (player_ != nullptr) {
        player_->transport.setGain(static_cast<float>(std::pow(10.0, gainDb_ / 20.0)));
    }
}

double TracktionPreview::gainDb() const
{
    return gainDb_;
}
}  // namespace daw
