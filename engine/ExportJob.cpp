// Exportação em passos (IExporter): cada arquivo é renderizado pelo Tracktion num WAV de 32 bits temporário,
// analisado (pico, cauda) e gravado no formato pedido num arquivo provisório da pasta de destino. Só quando
// todos ficam prontos os provisórios tomam o lugar dos definitivos: cancelar ou falhar não toca em nada.
#include "engine/TracktionExporter.h"

#include "core/ProjectLayout.h"
#include "engine/Mp3Writer.h"
#include "engine/Slots.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <set>

namespace daw {
namespace {
constexpr double kSliceMs = 30.0;
constexpr int kChunk = 16384;
const juce::Identifier settingsProperty{"dawExport"};

std::filesystem::path toFsPath(const juce::File& file)
{
    const auto utf8 = file.getFullPathName().toStdString();
    return std::filesystem::path{std::u8string{utf8.begin(), utf8.end()}};
}

// Substituir nunca alcança um áudio do próprio projeto (nem de um clipe apagado, ainda no desfazer).
bool isProjectAudio(tracktion::Edit& edit, const juce::File& projectFile, const juce::File& file)
{
    const auto root = projectFile.getParentDirectory();
    for (const char* name : {layout::kRecordings, layout::kAudio, layout::kSamples, layout::kModels, "stems"}) {
        if (file.isAChildOf(root.getChildFile(juce::String::fromUTF8(name)))) {
            return true;
        }
    }
    bool used = false;
    const auto check = [&used, &file](tracktion::Clip& clip) {
        if (auto* audio = dynamic_cast<tracktion::AudioClipBase*>(&clip)) {
            used = used || audio->getOriginalFile() == file;
        }
    };
    for (auto* track : tracktion::getAudioTracks(edit)) {
        for (auto* clip : track->getClips()) {
            check(*clip);
        }
        forEachSlotClip(*track, [&check](tracktion::Clip& clip, int) { check(clip); });
    }
    return used;
}

// "Uma por faixa": mute e solo não contam. Devolve tudo ao fim (escritas fora do desfazer).
class ScopedAudibleTracks {
public:
    explicit ScopedAudibleTracks(tracktion::Edit& edit)
    {
        for (auto* track : tracktion::getAllTracks(edit)) {
            if (track->isMuted(false) || track->isSolo(false)) {
                saved_.push_back({track, track->isMuted(false), track->isSolo(false)});
                track->setMute(false);
                track->setSolo(false);
            }
        }
    }

    ~ScopedAudibleTracks()
    {
        for (const auto& state : saved_) {
            state.track->setMute(state.mute);
            state.track->setSolo(state.solo);
        }
    }

private:
    struct State {
        tracktion::Track* track;
        bool mute;
        bool solo;
    };
    std::vector<State> saved_;
};

tracktion::Track::Array slotTracksOf(tracktion::Edit& edit)
{
    tracktion::Track::Array tracks;
    for (auto* track : tracktion::getAudioTracks(edit)) {
        if (track->playSlotClips.get()) {
            tracks.add(track);
        }
    }
    return tracks;
}
}  // namespace

class TracktionExporter::Job {
public:
    Job(EngineContext& context, tracktion::Edit& edit, ExportRequest request)
        : context_(context), edit_(edit), request_(std::move(request)), slotTracks_(slotTracksOf(edit)),
          renderStatus_(edit, true), slotsDisabled_(edit, slotTracks_)
    {
    }

    ~Job()
    {
        closeFiles();
        for (const auto& file : staged_) {
            file.deleteFile();
        }
        tracktion::Renderer::turnOffAllPlugins(edit_);
    }

    // Valida o pedido e cria os provisórios. Nada do que existe é tocado.
    Status prepare()
    {
        auto& e = request_.encoding;
        e = exporting::sanitised(e);
        if (request_.items.empty()) {
            return Error{"nada para exportar"};
        }
        if (edit_.getLength() <= tracktion::TimeDuration{}) {
            return Error{"a timeline está vazia"};
        }
        from_ = edit_.tempoSequence.toTime(tracktion::BeatPosition::fromBeats(request_.fromBeat));
        to_ = request_.toBeat ? edit_.tempoSequence.toTime(tracktion::BeatPosition::fromBeats(*request_.toBeat))
                              : tracktion::TimePosition{} + edit_.getLength();
        if (request_.fromBeat < 0.0 || to_ <= from_) {
            return Error{"o fim precisa vir depois do início"};
        }
        std::set<juce::String> names;
        const auto extension = juce::String{exporting::extension(e.format)};
        for (const auto& item : request_.items) {
            const auto file = toJuceFile(item.file);
            if (!file.hasFileExtension(extension)) {
                return Error{"o arquivo precisa terminar em " + extension.toStdString()};
            }
            if (item.track && findTrack(*item.track) == nullptr) {
                return Error{"faixa não encontrada"};
            }
            if (!names.insert(file.getFullPathName().toLowerCase()).second) {
                return Error{"dois arquivos com o mesmo nome"};
            }
            if (!file.getParentDirectory().isDirectory()) {
                return Error{"a pasta de destino não existe"};
            }
            if (file.isDirectory()) {
                return Error{"há uma pasta com o nome do arquivo"};
            }
            if (file.exists()) {
                if (!request_.overwrite) {
                    return Error{"o arquivo já existe; escolha outro nome"};
                }
                if (isProjectAudio(edit_, context_.file(), file)) {
                    return Error{"esse arquivo é um áudio do projeto; escolha outro nome ou pasta"};
                }
            }
        }
        const auto seconds = (to_ - from_).inSeconds() + tailSeconds();
        const auto needed = static_cast<juce::int64>(
            exporting::estimatedMegabytes(e, seconds, static_cast<int>(request_.items.size())) * 1e6);
        const auto free = toJuceFile(request_.items.front().file).getParentDirectory().getBytesFreeOnVolume();
        if (free > 0 && free < needed) {
            return Error{"não há espaço no disco para exportar"};
        }
        for (const auto& item : request_.items) {
            const auto file = toJuceFile(item.file);
            const auto part = file.getSiblingFile(file.getFileNameWithoutExtension() + ".parcial" + extension)
                                  .getNonexistentSibling();
            if (!part.create().wasOk()) {
                return Error{"não foi possível gravar na pasta (protegida ou sem permissão)"};
            }
            staged_.push_back(part);
        }
        return success();
    }

    ExportProgress step()
    {
        const auto until = juce::Time::getMillisecondCounterHiRes() + kSliceMs;
        Status status = success();
        while (status.ok() && item_ < request_.items.size() && juce::Time::getMillisecondCounterHiRes() < until) {
            switch (phase_) {
                case Phase::render: status = render(); break;
                case Phase::analyse: status = analyse(); break;
                case Phase::write: status = write(); break;
            }
        }
        if (status.ok() && item_ == request_.items.size()) {
            status = commit();
            if (status.ok()) {
                return {ExportProgress::State::done, 1.0, static_cast<int>(item_) - 1, bytes_, overPoints_, {}};
            }
        }
        if (!status.ok()) {
            return {ExportProgress::State::failed, 0.0, static_cast<int>(item_), 0, 0, status.error().message};
        }
        return {ExportProgress::State::running, fraction(), static_cast<int>(item_), 0, 0, {}};
    }

private:
    enum class Phase { render, analyse, write };

    double tailSeconds() const { return request_.tail ? exporting::kTailLimitSeconds : 0.0; }

    double fraction() const
    {
        double part = 0.0;
        if (phase_ == Phase::render) {
            part = 0.85 * progress_.load();
        } else if (total_ > 0) {
            const double done = static_cast<double>(position_) / static_cast<double>(total_);
            part = phase_ == Phase::analyse ? 0.85 + 0.05 * done : 0.9 + 0.1 * done;
        }
        return (static_cast<double>(item_) + std::clamp(part, 0.0, 1.0)) / static_cast<double>(request_.items.size());
    }

    tracktion::Track* findTrack(Id id) const
    {
        for (auto* track : tracktion::getAudioTracks(edit_)) {
            if (track->itemID.getRawID() == id) {
                return track;
            }
        }
        return nullptr;
    }

    // Com cauda, os clipes que começam depois do trecho ficam de fora: só os efeitos continuam.
    juce::Array<tracktion::Clip*> clipsBeforeEnd() const
    {
        juce::Array<tracktion::Clip*> clips;
        bool left = false;
        for (auto* track : tracktion::getAudioTracks(edit_)) {
            for (auto* clip : track->getClips()) {
                if (clip->getPosition().getStart() < to_) {
                    clips.add(clip);
                } else {
                    left = true;
                }
            }
        }
        if (!left) {
            clips.clear();  // vazio = todos
        }
        return clips;
    }

    Status startRender()
    {
        const auto& item = request_.items[item_];
        const auto& e = request_.encoding;
        float_ = juce::File::createTempFile(".wav");
        const auto blockSize = edit_.engine.getDeviceManager().getBlockSize();

        tracktion::Renderer::Parameters parameters(edit_);
        parameters.destFile = float_;
        parameters.audioFormat = edit_.engine.getAudioFileFormatManager().getWavFormat();
        parameters.bitDepth = 32;
        parameters.sampleRateForAudio = e.sampleRate;
        parameters.blockSizeForAudio = blockSize > 0 ? blockSize : 512;
        parameters.time = {from_, to_ + tracktion::TimeDuration::fromSeconds(tailSeconds())};
        parameters.canRenderInMono = false;
        parameters.checkNodesForAudio = false;
        if (request_.tail) {
            parameters.allowedClips = clipsBeforeEnd();
        }
        tracktion::TransportControl::stopAllTransports(edit_.engine, false, true);
        tracktion::Renderer::turnOffAllPlugins(edit_);
        if (item.track) {
            audible_ = std::make_unique<ScopedAudibleTracks>(edit_);
            juce::BigInteger only;
            only.setBit(tracktion::getAllTracks(edit_).indexOf(findTrack(*item.track)));
            parameters.tracksToDo = only;
            parameters.useMasterPlugins = false;  // sem o fader e os efeitos do Master
        } else {
            parameters.tracksToDo = tracktion::toBitSet(tracktion::getAllTracks(edit_));
            parameters.useMasterPlugins = true;
        }
        context_.takeWarning();
        progress_ = 0.0f;
        task_ = tracktion::render_utils::createRenderTask(parameters, "exportar", &progress_, nullptr);
        if (task_ == nullptr) {
            return Error{"não foi possível preparar a exportação"};
        }
        return success();
    }

    Status render()
    {
        if (task_ == nullptr) {
            return startRender();
        }
        if (task_->runJob() == juce::ThreadPoolJob::jobNeedsRunningAgain) {
            return success();
        }
        const auto message = task_->errorMessage;
        task_.reset();
        audible_.reset();
        tracktion::Renderer::turnOffAllPlugins(edit_);
        if (message.isNotEmpty()) {
            return Error{toUtf8(message)};
        }
        const auto rate = static_cast<double>(request_.encoding.sampleRate);
        nominal_ = std::llround((to_ - from_).inSeconds() * rate);
        const auto expected = std::llround(((to_ - from_).inSeconds() + tailSeconds()) * rate);
        reader_ = openFloat();
        const auto blockSize = juce::jmax(512, edit_.engine.getDeviceManager().getBlockSize());
        if (reader_ == nullptr || reader_->lengthInSamples < expected - blockSize) {
            return Error{"a exportação parou antes do fim (disco cheio?)"};
        }
        total_ = reader_->lengthInSamples;
        position_ = 0;
        scan_ = exporting::Scan{rate};
        phase_ = Phase::analyse;
        return success();
    }

    std::unique_ptr<juce::AudioFormatReader> openFloat() const
    {
        juce::WavAudioFormat wav;
        auto stream = float_.createInputStream();
        if (stream == nullptr) {
            return nullptr;
        }
        return std::unique_ptr<juce::AudioFormatReader>(wav.createReaderFor(stream.release(), true));
    }

    // Lê o próximo bloco do render, já em mono quando pedido.
    int readChunk()
    {
        const auto frames = static_cast<int>(std::min<juce::int64>(kChunk, total_ - position_));
        buffer_.setSize(2, frames, false, false, true);
        if (!reader_->read(&buffer_, 0, frames, position_, true, true)) {
            return 0;
        }
        if (request_.encoding.mono) {
            buffer_.addFrom(0, 0, buffer_, 1, 0, frames);
            buffer_.applyGain(0, 0, frames, 0.5f);
        }
        return frames;
    }

    Status analyse()
    {
        if (position_ < total_) {
            const int frames = readChunk();
            if (frames == 0) {
                return Error{"não foi possível ler o áudio renderizado"};
            }
            scan_.add(buffer_.getReadPointer(0), request_.encoding.mono ? nullptr : buffer_.getReadPointer(1), frames);
            position_ += frames;
            return success();
        }
        total_ = scan_.length(nominal_, total_, request_.tail);
        position_ = 0;
        phase_ = Phase::write;
        return openWriter();
    }

    Status openWriter()
    {
        const auto& e = request_.encoding;
        const auto& part = staged_[item_];
        const int channels = e.mono ? 1 : 2;
        gain_ = request_.normalise ? exporting::normaliseGain(scan_.peak()) : 1.0f;
        quantisers_.assign(2, exporting::Quantiser{e.bits, e.dither});
        part.deleteFile();
        if (e.format == exporting::Format::mp3) {
            mp3_ = Mp3Writer::open(toFsPath(part), e.sampleRate, channels, e.kbps);
            return mp3_ != nullptr ? success()
                                   : Status{Error{"o codificador MP3 do Windows não está disponível"}};
        }
        std::unique_ptr<juce::AudioFormat> format;
        if (e.format == exporting::Format::flac) {
            format = std::make_unique<juce::FlacAudioFormat>();
        } else {
            format = std::make_unique<juce::WavAudioFormat>();
        }
        auto stream = part.createOutputStream();
        if (stream == nullptr) {
            return Error{"não foi possível gravar na pasta (protegida ou sem permissão)"};
        }
        writer_.reset(format->createWriterFor(stream.get(), e.sampleRate, static_cast<unsigned int>(channels), e.bits,
                                              {}, e.format == exporting::Format::flac ? 5 : 0));
        if (writer_ == nullptr) {
            return Error{"formato não suportado"};
        }
        stream.release();  // agora é do gravador
        return success();
    }

    Status write()
    {
        const Error full{"não foi possível gravar o arquivo (disco cheio?)"};
        const auto& e = request_.encoding;
        const int channels = e.mono ? 1 : 2;
        if (position_ < total_) {
            const int frames = readChunk();
            if (frames == 0) {
                return Error{"não foi possível ler o áudio renderizado"};
            }
            buffer_.applyGain(0, frames, gain_);
            position_ += frames;
            if (e.bits == 32) {
                const float* data[] = {buffer_.getReadPointer(0), buffer_.getReadPointer(1)};
                return writer_->writeFromFloatArrays(data, channels, frames) ? success() : Status{full};
            }
            std::vector<int> left(static_cast<std::size_t>(frames)), right(static_cast<std::size_t>(frames));
            for (int channel = 0; channel < channels; ++channel) {
                auto& out = channel == 0 ? left : right;
                const float* in = buffer_.getReadPointer(channel);
                for (int i = 0; i < frames; ++i) {
                    out[static_cast<std::size_t>(i)] = quantisers_[static_cast<std::size_t>(channel)](in[i]);
                }
            }
            if (mp3_ != nullptr) {
                std::vector<std::int16_t> interleaved;
                interleaved.reserve(static_cast<std::size_t>(frames) * 2);
                for (std::size_t i = 0; i < left.size(); ++i) {
                    interleaved.push_back(static_cast<std::int16_t>(left[i] >> 16));
                    if (channels == 2) {
                        interleaved.push_back(static_cast<std::int16_t>(right[i] >> 16));
                    }
                }
                return mp3_->write(interleaved.data(), frames) ? success() : Status{full};
            }
            const int* data[] = {left.data(), channels == 2 ? right.data() : nullptr, nullptr};
            return writer_->write(data, frames) ? success() : Status{full};
        }

        // fecha e confere o provisório
        const auto& part = staged_[item_];
        if (mp3_ != nullptr) {
            const bool finished = mp3_->finish();
            mp3_.reset();
            if (!finished || part.getSize() == 0) {
                return full;
            }
        } else if (e.format == exporting::Format::wav) {
            const bool flushed = writer_->flush();
            writer_.reset();
            if (!flushed || part.getSize() < total_ * channels * (e.bits / 8)) {
                return full;
            }
        } else {
            writer_.reset();
            juce::FlacAudioFormat flac;
            auto stream = part.createInputStream();
            std::unique_ptr<juce::AudioFormatReader> check(
                stream != nullptr ? flac.createReaderFor(stream.release(), true) : nullptr);
            if (check == nullptr || check->lengthInSamples != total_) {
                return full;
            }
        }
        if (!request_.normalise && e.bits != 32) {
            overPoints_ += scan_.overPoints();
        }
        reader_.reset();
        float_.deleteFile();
        ++item_;
        phase_ = Phase::render;
        progress_ = 0.0f;
        return success();
    }

    Status commit()
    {
        for (std::size_t i = 0; i < request_.items.size(); ++i) {
            const auto target = toJuceFile(request_.items[i].file);
            const bool exists = target.exists();
            if (exists && !request_.overwrite) {
                return Error{"o arquivo já existe; escolha outro nome"};
            }
            // Substituir de uma vez: falhando (arquivo aberto noutro programa), o antigo continua inteiro.
            const bool moved = exists ? staged_[i].replaceFileIn(target) : staged_[i].moveFileTo(target);
            if (!moved) {
                return Error{"não foi possível gravar " + toUtf8(target.getFileName()) + " (aberto em outro programa?)"};
            }
            bytes_ += static_cast<std::uint64_t>(target.getSize());
        }
        return success();
    }

    void closeFiles()
    {
        task_.reset();
        audible_.reset();
        writer_.reset();
        mp3_.reset();
        reader_.reset();
        if (float_ != juce::File{}) {
            float_.deleteFile();
        }
    }

    EngineContext& context_;
    tracktion::Edit& edit_;
    ExportRequest request_;
    tracktion::Track::Array slotTracks_;
    const tracktion::Edit::ScopedRenderStatus renderStatus_;
    const tracktion::Renderer::ScopedClipSlotDisabler slotsDisabled_;
    std::unique_ptr<ScopedAudibleTracks> audible_;
    std::unique_ptr<tracktion::Renderer::RenderTask> task_;
    std::atomic<float> progress_{0.0f};

    tracktion::TimePosition from_, to_;
    std::vector<juce::File> staged_;
    std::size_t item_ = 0;
    Phase phase_ = Phase::render;
    juce::File float_;
    std::unique_ptr<juce::AudioFormatReader> reader_;
    std::unique_ptr<juce::AudioFormatWriter> writer_;
    std::unique_ptr<Mp3Writer> mp3_;
    juce::AudioBuffer<float> buffer_;
    std::vector<exporting::Quantiser> quantisers_;
    exporting::Scan scan_;
    juce::int64 nominal_ = 0;
    juce::int64 total_ = 0;
    juce::int64 position_ = 0;
    float gain_ = 1.0f;
    std::uint64_t bytes_ = 0;
    int overPoints_ = 0;
};

TracktionExporter::TracktionExporter(EngineContext& context) : context_(context)
{
    context_.beforeClose = [this] { cancel(); };
}

TracktionExporter::~TracktionExporter()
{
    cancel();
    context_.beforeClose = nullptr;
}

Status TracktionExporter::start(const ExportRequest& request)
{
    if (job_ != nullptr) {
        return Error{"já há uma exportação em andamento"};
    }
    return context_.withEdit([this, &request](tracktion::Edit& edit) -> Status {
        if (edit.getTransport().isPlaying() || edit.getTransport().isRecording()) {
            return Error{"pare o transporte antes de exportar (stop)"};
        }
        const auto sources = checkAudioFilesReady(edit);
        if (!sources.ok()) {
            return sources;
        }
        prepareRender(edit);
        auto job = std::make_unique<Job>(context_, edit, request);
        const auto prepared = job->prepare();
        if (!prepared.ok()) {
            job.reset();
            syncMonitors(edit);
            return prepared;
        }
        job_ = std::move(job);
        return success();
    });
}

ExportProgress TracktionExporter::step()
{
    if (job_ == nullptr) {
        return {};
    }
    const auto progress = job_->step();
    if (progress.state != ExportProgress::State::running) {
        cancel();  // solta o render e apaga o que sobrou
    }
    return progress;
}

void TracktionExporter::cancel()
{
    if (job_ == nullptr) {
        return;
    }
    job_.reset();
    context_.withEdit([](tracktion::Edit& edit) {
        syncMonitors(edit);  // o render recria o contexto e, com ele, as instâncias de entrada
        return success();
    });
}

Result<ExportSource> TracktionExporter::source() const
{
    return context_.withEdit([](tracktion::Edit& edit) -> Result<ExportSource> {
        const auto end = edit.tempoSequence.toBeats(tracktion::TimePosition{} + edit.getLength());
        const auto rate = juce::roundToInt(edit.engine.getDeviceManager().getSampleRate());
        return ExportSource{end.inBeats(), rate > 0 ? rate : 48000};
    });
}

std::string TracktionExporter::settings() const
{
    const auto text = context_.withEdit([](tracktion::Edit& edit) -> Result<std::string> {
        return toUtf8(edit.state[settingsProperty].toString());
    });
    return text.ok() ? text.value() : std::string{};
}

void TracktionExporter::setSettings(const std::string& text)
{
    context_.withEdit([this, &text](tracktion::Edit& edit) {
        const auto value = toJuceString(text);
        if (edit.state[settingsProperty].toString() != value) {
            edit.state.setProperty(settingsProperty, value, nullptr);  // ajuste de janela: fora do desfazer
            context_.markChanged();
        }
        return success();
    });
}
}  // namespace daw
