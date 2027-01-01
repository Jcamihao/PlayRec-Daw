#include "engine/Mp3Writer.h"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <cstring>

#pragma comment(lib, "mfplat.lib")
#pragma comment(lib, "mfreadwrite.lib")
#pragma comment(lib, "mfuuid.lib")
#pragma comment(lib, "ole32.lib")

namespace daw {
namespace {
template <class T>
struct Com {
    T* p = nullptr;
    ~Com()
    {
        if (p != nullptr) {
            p->Release();
        }
    }
    T* operator->() const { return p; }
};

bool describe(IMFMediaType* type, const GUID& subtype, int sampleRate, int channels, int bytesPerSecond)
{
    return SUCCEEDED(type->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio)) && SUCCEEDED(type->SetGUID(MF_MT_SUBTYPE, subtype))
        && SUCCEEDED(type->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, static_cast<UINT32>(sampleRate)))
        && SUCCEEDED(type->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS, static_cast<UINT32>(channels)))
        && SUCCEEDED(type->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND, static_cast<UINT32>(bytesPerSecond)));
}
}  // namespace

struct Mp3Writer::Impl {
    bool com = false;
    bool started = false;
    IMFSinkWriter* sink = nullptr;
    DWORD stream = 0;
    int sampleRate = 0;
    int channels = 0;
    LONGLONG frames = 0;

    ~Impl()
    {
        if (sink != nullptr) {
            sink->Release();  // fecha o arquivo
        }
        if (started) {
            MFShutdown();
        }
        if (com) {
            CoUninitialize();
        }
    }

    bool open(const std::filesystem::path& file, int kbps)
    {
        com = SUCCEEDED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED));  // já iniciado em outro modo: serve
        started = SUCCEEDED(MFStartup(MF_VERSION, MFSTARTUP_LITE));
        Com<IMFAttributes> attributes;
        if (!started || FAILED(MFCreateAttributes(&attributes.p, 1))
            || FAILED(attributes->SetGUID(MF_TRANSCODE_CONTAINERTYPE, MFTranscodeContainerType_MP3))
            || FAILED(MFCreateSinkWriterFromURL(file.c_str(), nullptr, attributes.p, &sink))) {
            return false;
        }
        Com<IMFMediaType> out, in;
        const int block = channels * 2;
        return SUCCEEDED(MFCreateMediaType(&out.p)) && describe(out.p, MFAudioFormat_MP3, sampleRate, channels, kbps * 125)
            && SUCCEEDED(sink->AddStream(out.p, &stream)) && SUCCEEDED(MFCreateMediaType(&in.p))
            && describe(in.p, MFAudioFormat_PCM, sampleRate, channels, sampleRate * block)
            && SUCCEEDED(in->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, 16))
            && SUCCEEDED(in->SetUINT32(MF_MT_AUDIO_BLOCK_ALIGNMENT, static_cast<UINT32>(block)))
            && SUCCEEDED(sink->SetInputMediaType(stream, in.p, nullptr)) && SUCCEEDED(sink->BeginWriting());
    }
};

std::unique_ptr<Mp3Writer> Mp3Writer::open(const std::filesystem::path& file, int sampleRate, int channels, int kbps)
{
    auto impl = std::make_unique<Impl>();
    impl->sampleRate = sampleRate;
    impl->channels = channels;
    if (!impl->open(file, kbps)) {
        return nullptr;
    }
    return std::unique_ptr<Mp3Writer>(new Mp3Writer(std::move(impl)));
}

bool Mp3Writer::write(const std::int16_t* interleaved, int frames)
{
    const auto bytes = static_cast<DWORD>(frames * impl_->channels * 2);
    Com<IMFMediaBuffer> buffer;
    Com<IMFSample> sample;
    BYTE* data = nullptr;
    if (FAILED(MFCreateMemoryBuffer(bytes, &buffer.p)) || FAILED(buffer->Lock(&data, nullptr, nullptr))) {
        return false;
    }
    std::memcpy(data, interleaved, bytes);
    buffer->Unlock();
    const auto time = [this](LONGLONG at) { return at * 10000000 / impl_->sampleRate; };  // unidades de 100 ns
    const auto start = time(impl_->frames);
    impl_->frames += frames;
    return SUCCEEDED(buffer->SetCurrentLength(bytes)) && SUCCEEDED(MFCreateSample(&sample.p))
        && SUCCEEDED(sample->AddBuffer(buffer.p)) && SUCCEEDED(sample->SetSampleTime(start))
        && SUCCEEDED(sample->SetSampleDuration(time(impl_->frames) - start))
        && SUCCEEDED(impl_->sink->WriteSample(impl_->stream, sample.p));
}

bool Mp3Writer::finish()
{
    return SUCCEEDED(impl_->sink->Finalize());
}
#else
namespace daw {
struct Mp3Writer::Impl {};

std::unique_ptr<Mp3Writer> Mp3Writer::open(const std::filesystem::path&, int, int, int)
{
    return nullptr;
}

bool Mp3Writer::write(const std::int16_t*, int)
{
    return false;
}

bool Mp3Writer::finish()
{
    return false;
}
#endif

Mp3Writer::Mp3Writer(std::unique_ptr<Impl> impl) : impl_(std::move(impl)) {}

Mp3Writer::~Mp3Writer() = default;
}  // namespace daw
