#include "engine/StemRunner.h"

#include "engine/Conversions.h"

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
    cancel();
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
    cancelRequested_ = true;
    if (request_.outDir.isDirectory()) {
        request_.outDir.getChildFile("cancelar").create();
    }
    std::lock_guard<std::mutex> lock(mutex_);
    if (child_ != nullptr) {
        child_->kill();
    }
}

void StemRunner::handleLine(const std::string& line, StemRunResult& result)
{
    const auto event = parseStemEvent(line);
    if (!event) {
        return;
    }
    switch (event->kind) {
    case StemEventKind::progress:
        if (progress_) {
            progress_(event->pct / 100.0, event->message);
        }
        break;
    case StemEventKind::stem:
        result.paths[event->name] = event->path;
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
}

void StemRunner::run()
{
    StemRunResult result;
    const auto& options = request_.options;
    juce::StringArray args;
    args.add(request_.python);
    args.add(request_.script);
    args.add("--input");
    args.add(request_.input.getFullPathName());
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

    {
        std::lock_guard<std::mutex> lock(mutex_);
        child_ = std::make_unique<juce::ChildProcess>();
    }
    const bool started = child_->start(args, juce::ChildProcess::wantStdOut | juce::ChildProcess::wantStdErr);
    if (!started) {
        result.message = "não foi possível iniciar o Python (" + toUtf8(request_.python) + ")";
    } else {
        std::string pending;
        char buffer[1024];
        for (;;) {
            const int bytes = child_->readProcessOutput(buffer, sizeof buffer);
            if (bytes <= 0) {
                break;
            }
            pending.append(buffer, static_cast<std::size_t>(bytes));
            for (auto at = pending.find('\n'); at != std::string::npos; at = pending.find('\n')) {
                handleLine(pending.substr(0, at), result);
                pending.erase(0, at + 1);
            }
        }
        child_->waitForProcessToFinish(-1);
        const auto code = child_->getExitCode();
        result.cancelled = cancelRequested_;
        if (!result.cancelled) {
            result.ok = code == 0 && result.paths.size() == options.keep.size();
            if (!result.ok && result.message.empty()) {
                result.message = "o separador terminou com código " + std::to_string(code);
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
