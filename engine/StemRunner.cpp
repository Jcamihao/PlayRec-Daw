#include "engine/StemRunner.h"

#include "engine/Conversions.h"

#include <juce_audio_formats/juce_audio_formats.h>

namespace daw {
StemRunner::StemRunner(StemRunRequest request, Progress progress, Finished finished)
    : juce::Thread{"separação de stems"},
      request_(std::move(request)),
      progress_(std::move(progress)),
      finished_(std::move(finished))
{
}

StemRunner::~StemRunner()
{
    if (isThreadRunning()) {
        cancel();
        if (!waitForThreadToExit(5000)) {
            kill();
        }
    }
    join();
}

void StemRunner::start()
{
    startThread();
}

void StemRunner::join()
{
    waitForThreadToExit(-1);
}

void StemRunner::cancel()
{
    const bool again = cancelRequested_.exchange(true);
    if (request_.outDir.isDirectory()) {
        request_.outDir.getChildFile("cancelar").create();
    }
    if (again) {
        kill();
    }
}

void StemRunner::kill()
{
    std::lock_guard<std::mutex> lock(mutex_);
    if (child_ != nullptr) {
        child_->kill();
    }
}

juce::File StemRunner::asWave(const juce::File& input) const
{
    if (input.hasFileExtension("wav")) {
        return input;
    }
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    const std::unique_ptr<juce::AudioFormatReader> reader{formats.createReaderFor(input)};
    if (reader == nullptr) {
        return {};
    }
    const auto target = request_.outDir.getChildFile("_entrada.wav");
    auto stream = target.createOutputStream();
    if (stream == nullptr) {
        return {};
    }
    juce::WavAudioFormat wav;
    const std::unique_ptr<juce::AudioFormatWriter> writer{
        wav.createWriterFor(stream.get(), reader->sampleRate, reader->numChannels, 24, {}, 0)};
    if (writer == nullptr) {
        return {};
    }
    stream.release();  // o writer passa a ser o dono
    if (!writer->writeFromAudioReader(*reader, 0, reader->lengthInSamples)) {
        return {};
    }
    return target;
}

// false = linha fora do protocolo (aviso de biblioteca, erro do próprio Python).
bool StemRunner::handleLine(const std::string& line, StemRunResult& result)
{
    const auto event = parseStemEvent(line);
    if (!event) {
        return false;
    }
    switch (event->kind) {
    case StemEventKind::progress:
        fraction_ = event->pct / 100.0;
        if (progress_) {
            progress_(fraction_, event->message, {});
        }
        break;
    case StemEventKind::stem:
        result.paths[event->name] = event->path;
        if (progress_) {
            progress_(fraction_, {}, event->name);
        }
        break;
    case StemEventKind::error:
        result.message = event->message;
        break;
    case StemEventKind::cancelled:
        cancelRequested_ = true;
        break;
    case StemEventKind::done:
    case StemEventKind::unknown:
        break;
    }
    return true;
}

void StemRunner::run()
{
    StemRunResult result;
    const auto& options = request_.options;
    const auto input = asWave(request_.input);
    juce::StringArray args;
    args.add(request_.python);
    args.add(request_.script);
    args.add("--input");
    args.add(input.getFullPathName());
    args.add("--out");
    args.add(request_.outDir.getFullPathName());
    args.add("--model");
    args.add(juce::String::fromUTF8(stemModelName(options.model).c_str()));
    args.add("--stems");
    juce::String keep;
    for (const auto& stem : options.keep) {
        keep += (keep.isEmpty() ? "" : ",") + juce::String::fromUTF8(stem.c_str());
    }
    args.add(keep);
    args.add("--device");
    args.add(juce::String::fromUTF8(deviceFor(options.gpu).c_str()));

    bool started = false;
    if (input != juce::File{} && !cancelRequested_) {
        std::lock_guard<std::mutex> lock(mutex_);
        child_ = std::make_unique<juce::ChildProcess>();
        started = child_->start(args, juce::ChildProcess::wantStdOut | juce::ChildProcess::wantStdErr);
    }
    if (!started) {
        result.cancelled = cancelRequested_;
        result.message = input == juce::File{}
                             ? "não foi possível converter o áudio do clipe para WAV"
                             : "não foi possível iniciar o Python (" + toUtf8(request_.python)
                                   + "). Use \"Instalar ou reparar separação de stems\" no Menu Iniciar (console: stems config python=<python.exe>).";
    } else {
        std::string pending;
        std::string stray;  // última linha fora do protocolo: é o erro quando o Python nem roda o script
        // Um byte por vez: o read do JUCE só volta com o buffer cheio ou com o processo encerrado.
        char byte = 0;
        while (child_->readProcessOutput(&byte, 1) == 1) {
            if (byte != '\n') {
                pending += byte;
                continue;
            }
            if (!pending.empty() && pending.back() == '\r') {
                pending.pop_back();
            }
            if (!handleLine(pending, result) && !pending.empty()) {
                stray = pending.substr(0, 300);
            }
            pending.clear();
        }
        child_->waitForProcessToFinish(-1);
        const auto code = child_->getExitCode();
        result.cancelled = cancelRequested_;
        if (!result.cancelled) {
            result.ok = code == 0 && result.paths.size() == options.keep.size();
            if (!result.ok && result.message.empty()) {
                result.message = "o separador terminou com código " + std::to_string(code);
                if (!stray.empty() && juce::CharPointer_UTF8::isValidString(stray.data(), static_cast<int>(stray.size()))) {
                    result.message += ": " + stray;
                }
                if (code == 9009) {
                    result.message += " (o Python não está instalado; use \"Instalar ou reparar separação de stems\" no Menu Iniciar)";
                }
            }
        }
    }
    {
        std::lock_guard<std::mutex> lock(mutex_);
        child_.reset();
    }
    juce::MessageManager::callAsync([finished = finished_, result]() mutable {
        if (finished) {
            finished(std::move(result));
        }
    });
}
}  // namespace daw
