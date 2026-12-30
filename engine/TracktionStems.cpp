#include "engine/TracktionStems.h"

#include "engine/Clips.h"
#include "engine/Conversions.h"
#include "engine/EngineContext.h"
#include "engine/TracktionMonitor.h"
#include "engine/Tracks.h"

#include <filesystem>

namespace daw {
namespace {
// Pasta do projeto (ou a de rascunho). Sem nenhuma: nullopt.
std::optional<juce::File> projectFolder(const EngineContext& context)
{
    if (context.file() != juce::File{}) {
        return context.file().getParentDirectory();
    }
    if (context.draft() != juce::File{}) {
        return context.draft();
    }
    return std::nullopt;
}

// Nome de pasta seguro: sem caracteres proibidos em nenhum sistema de arquivos.
juce::String safeFolderName(const juce::String& name)
{
    juce::String out;
    for (const auto c : name) {
        out += (c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|')
                   ? juce::String{"_"}
                   : juce::String::charToString(c);
    }
    return out.isEmpty() ? juce::String{"faixa"} : out;
}

juce::File uniqueFolder(const juce::File& root, const juce::String& base)
{
    for (int n = 1;; ++n) {
        const auto candidate = root.getChildFile(base + "-" + juce::String{n});
        if (!candidate.exists()) {
            return candidate;
        }
    }
}
}  // namespace

TracktionStems::TracktionStems(EngineContext& context) : context_(context) {}

TracktionStems::~TracktionStems()
{
    alive_.reset();  // finish() que ainda estiver na fila não roda mais
    std::unique_ptr<StemRunner> runner;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        runner = std::move(runner_);
    }
    runner.reset();  // cancela e espera a thread
}

Status TracktionStems::configure(const std::string& python, const std::string& script)
{
    std::lock_guard<std::mutex> lock(mutex_);
    if (!python.empty()) {
        python_ = python;
    }
    if (!script.empty()) {
        script_ = script;
    }
    return success();
}

Status TracktionStems::start(Id clipId, const StemOptions& requested)
{
    const auto checked = checkedOptions(requested);
    if (!checked.ok()) {
        return checked.error();
    }
    const auto options = checked.value();
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (status_.state == StemState::running) {
            return Error{"já há uma separação em andamento"};
        }
    }
    const auto script = [this] {
        std::lock_guard<std::mutex> lock(mutex_);
        return juce::File::getCurrentWorkingDirectory().getChildFile(juce::String::fromUTF8(script_.c_str()));
    }();
    if (!script.existsAsFile()) {
        return Error{"script de separação não encontrado: " + toUtf8(script.getFullPathName())};
    }

    juce::File input;
    juce::File folder;
    std::string source;
    const auto prepared = context_.withEdit([this, clipId, &input, &folder, &source](tracktion::Edit& edit) -> Status {
        auto* wave = dynamic_cast<tracktion::WaveAudioClip*>(findClip(edit, clipId));
        if (wave == nullptr) {
            return Error{"clipe de áudio não encontrado"};
        }
        input = wave->getCurrentSourceFile();
        if (!input.existsAsFile()) {
            return Error{"arquivo de áudio do clipe não encontrado"};
        }
        const auto base = projectFolder(context_);
        if (!base) {
            return Error{"salve o projeto antes de separar stems (a pasta dos stems fica nele)"};
        }
        const auto trackName = wave->getClipTrack() != nullptr ? wave->getClipTrack()->getName() : juce::String{};
        source = toUtf8(trackName.isEmpty() ? juce::String{"faixa"} : trackName);
        const auto root = base->getChildFile("stems");
        if (!root.createDirectory()) {
            return Error{"não foi possível criar a pasta stems no projeto"};
        }
        folder = uniqueFolder(root, safeFolderName(trackName));
        if (!folder.createDirectory()) {
            return Error{"não foi possível criar a pasta da separação"};
        }
        return success();
    });
    if (!prepared.ok()) {
        return prepared;
    }

    std::unique_ptr<StemRunner> previous;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        previous = std::move(runner_);
    }
    previous.reset();  // thread anterior já terminou (a separação antes foi entregue ou cancelada)

    std::lock_guard<std::mutex> lock(mutex_);
    options_ = options;
    source_ = source;
    outDir_ = folder;
    status_ = StemStatus{};
    status_.state = StemState::running;
    status_.clip = clipId;
    status_.message = "separando stems";
    std::weak_ptr<int> alive = alive_;
    StemRunRequest request{juce::String::fromUTF8(python_.c_str()), script.getFullPathName(), input, folder, options};
    runner_ = std::make_unique<StemRunner>(
        std::move(request),
        [this, alive](double fraction, std::string message) {
            if (!alive.expired()) {
                updateProgress(fraction, message);
            }
        },
        [this, alive](StemRunResult result) {
            if (!alive.expired()) {
                finish(std::move(result));
            }
        });
    runner_->start();
    return success();
}

void TracktionStems::updateProgress(double fraction, const std::string& message)
{
    std::lock_guard<std::mutex> lock(mutex_);
    if (status_.state == StemState::running) {
        status_.progress = fraction;
        status_.message = message;
    }
}

Status TracktionStems::cancel()
{
    std::lock_guard<std::mutex> lock(mutex_);
    if (status_.state != StemState::running || runner_ == nullptr) {
        return Error{"nenhuma separação em andamento"};
    }
    runner_->cancel();
    return success();
}

StemStatus TracktionStems::status() const
{
    std::lock_guard<std::mutex> lock(mutex_);
    return status_;
}

void TracktionStems::finish(StemRunResult result)
{
    StemStatus next;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        next = status_;
    }
    next.state = StemState::failed;
    if (result.cancelled) {
        next.state = StemState::cancelled;
        next.message = "separação cancelada";
    } else if (!result.ok) {
        next.message = result.message;
    } else {
        StemOptions options;
        std::string source;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            options = options_;
            source = source_;
        }
        const auto group = apply(next.clip, options, source, result.paths);
        if (group.ok()) {
            next.state = StemState::done;
            next.group = group.value();
            next.message = "stems prontos";
        } else {
            next.message = group.error().message;
        }
    }
    if (next.state != StemState::done) {
        juce::File folder;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            folder = outDir_;
        }
        if (folder.isDirectory()) {
            folder.deleteRecursively();  // separação incompleta não fica no projeto
        }
    }
    std::lock_guard<std::mutex> lock(mutex_);
    status_ = next;
}

// Tudo numa transação de undo: grupo, faixas, clipes e mute da original.
Result<Id> TracktionStems::apply(Id clipId, const StemOptions& options, const std::string& source,
                                 const std::map<std::string, std::string>& paths)
{
    return context_.withEdit([this, clipId, &options, &source, &paths](tracktion::Edit& edit) -> Result<Id> {
        auto* wave = dynamic_cast<tracktion::WaveAudioClip*>(findClip(edit, clipId));
        auto* original = wave != nullptr ? dynamic_cast<tracktion::AudioTrack*>(wave->getClipTrack()) : nullptr;
        if (original == nullptr) {
            return Error{"o clipe sumiu durante a separação; nada foi alterado"};
        }
        for (const auto& stem : options.keep) {
            if (paths.count(stem) == 0) {
                return Error{"o separador não entregou " + stem};
            }
        }
        const auto position = wave->getPosition();
        context_.beginChange(edit);
        auto* undo = &edit.getUndoManager();
        auto group = edit.insertNewFolderTrack(tracktion::TrackInsertPoint(*original, false), nullptr, true);
        if (group == nullptr) {
            return Error{"não foi possível criar o grupo"};
        }
        group->setName(toJuceString(stemGroupName(source)));
        int index = 0;
        for (const auto& stem : options.keep) {
            auto track = edit.insertNewAudioTrack(tracktion::TrackInsertPoint::getEndOfTracks(edit), nullptr);
            if (track == nullptr) {
                return Error{"não foi possível criar a faixa do stem " + stem};
            }
            track->setName(toJuceString(stemTrackName(source, stem)));
            track->getClipSlotList();
            ensureMonitorPlugin(edit, *track, undo);
            placeTrack(edit, *track, group.get(), index++);
            const auto file = juce::File{juce::String::fromUTF8(paths.at(stem).c_str())};
            track->insertWaveClip(toJuceString(stem), file, position, false);
        }
        if (options.muteOriginal) {
            original->state.setProperty(juce::Identifier{"mute"}, true, undo);
        }
        return Id{group->itemID.getRawID()};
    });
}
}  // namespace daw
