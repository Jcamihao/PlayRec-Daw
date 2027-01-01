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
// Script padrão: sobe poucos níveis a partir do executável (build/.../Release -> raiz do repositório).
// Não procura na pasta atual nem até a raiz do disco: rodaria um script plantado por terceiros.
juce::File findScript()
{
    auto folder = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
    for (int level = 0; level < 5; ++level, folder = folder.getParentDirectory()) {
        const auto candidate = folder.getChildFile("tools/stems/separar_stems.py");
        if (candidate.existsAsFile()) {
            return candidate;
        }
    }
    return {};
}
// Python instalado junto do app (stems/python). Sem ele (desenvolvimento): o do PATH.
juce::String findPython()
{
    const auto own = juce::File::getSpecialLocation(juce::File::currentExecutableFile)
                         .getSiblingFile("stems/python/python.exe");
    return own.existsAsFile() ? own.getFullPathName() : juce::String{"python"};
}
}  // namespace

TracktionStems::TracktionStems(EngineContext& context) : context_(context)
{
    context_.addListener(*this);
}

TracktionStems::~TracktionStems()
{
    context_.removeListener(*this);
    alive_.reset();  // finish() que ainda estiver na fila não roda mais
    std::unique_ptr<StemRunner> runner;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        runner = std::move(runner_);
    }
    runner.reset();  // cancela e espera a thread
    if (status_.state == StemState::running && outDir_.isDirectory()) {
        outDir_.deleteRecursively();  // o app fechou no meio: não deixa pasta pela metade no projeto
    }
}

void TracktionStems::projectChanged()
{
    std::lock_guard<std::mutex> lock(mutex_);
    if (status_.state == StemState::running && runner_ != nullptr && generation_ != context_.generation()) {
        generation_ = 0;  // cancela uma vez só (a segunda chamada mataria o processo)
        runner_->cancel();
    }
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
        return script_.empty() ? findScript()
                               : juce::File::getCurrentWorkingDirectory().getChildFile(juce::String::fromUTF8(script_.c_str()));
    }();
    if (!script.existsAsFile()) {
        return Error{"script de separação não encontrado; use: stems config script=<pasta do repositório>\\tools\\stems\\separar_stems.py"};
    }

    juce::File input;
    juce::File folder;
    std::string source;
    const auto prepared = context_.withEdit([this, clipId, &input, &folder, &source](tracktion::Edit& edit) -> Status {
        auto* wave = dynamic_cast<tracktion::WaveAudioClip*>(findClip(edit, clipId));
        if (wave == nullptr) {
            return Error{"clipe de áudio não encontrado"};
        }
        if (wave->getClipSlot() != nullptr) {
            return Error{"separe a partir de um clipe da timeline, não de um slot da Session"};
        }
        if (wave->isLooping() || wave->getAutoTempo() || wave->getIsReversed() || wave->getSpeedRatio() != 1.0
            || wave->getPitchChange() != 0.0f) {
            return Error{"clipe com loop, esticado, transposto ou invertido ainda não pode ser separado"};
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
    generation_ = context_.generation();
    outDir_ = folder;
    status_ = StemStatus{};
    status_.state = StemState::running;
    status_.clip = clipId;
    status_.message = "separando stems";
    std::weak_ptr<int> alive = alive_;
    StemRunRequest request{python_.empty() ? findPython() : juce::String::fromUTF8(python_.c_str()), script.getFullPathName(), input, folder, options};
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
    status_.message = "cancelando...";
    return success();
}

StemStatus TracktionStems::status() const
{
    std::lock_guard<std::mutex> lock(mutex_);
    return status_;
}

bool TracktionStems::followProject()
{
    const auto base = projectFolder(context_);
    juce::File folder;
    std::string source;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        folder = outDir_;
        source = source_;
    }
    if (!base) {
        return false;
    }
    const auto root = base->getChildFile("stems");
    if (folder.getParentDirectory() == root) {
        return true;
    }
    if (!root.createDirectory()) {
        return false;
    }
    const auto target = uniqueFolder(root, safeFolderName(toJuceString(source)));
    // Em outro disco não dá para mover: copia e apaga.
    if (!folder.moveFileTo(target)) {
        if (!folder.copyDirectoryTo(target)) {
            return false;
        }
        folder.deleteRecursively();
    }
    std::lock_guard<std::mutex> lock(mutex_);
    outDir_ = target;
    return true;
}

void TracktionStems::finish(StemRunResult result)
{
    StemStatus next;
    unsigned long long generation = 0;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        next = status_;
        generation = generation_;
    }
    next.state = StemState::failed;
    if (result.cancelled || generation != context_.generation()) {
        next.state = StemState::cancelled;
        next.message = "separação cancelada";
    } else if (!result.ok) {
        next.message = result.message;
    } else {
        // Criar faixas durante a gravação mexeria no grafo de reprodução: espera o stop.
        const auto idle = context_.withEdit([](tracktion::Edit& edit) { return checkNotRecording(edit); });
        if (!idle.ok()) {
            {
                std::lock_guard<std::mutex> lock(mutex_);
                status_.message = "stems prontos; pare a gravação para criar as faixas";
            }
            std::weak_ptr<int> alive = alive_;
            juce::Timer::callAfterDelay(500, [this, alive, result] {
                if (!alive.expired()) {
                    finish(result);
                }
            });
            return;
        }
        StemOptions options;
        std::string source;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            options = options_;
            source = source_;
        }
        const auto group = followProject() ? apply(next.clip, options, source, result.paths)
                                           : Result<Id>{Error{"não foi possível mover os stems para a pasta do projeto"}};
        if (group.ok()) {
            next.state = StemState::done;
            next.group = group.value();
            next.message = "stems prontos";
        } else {
            next.message = group.error().message;
        }
    }
    juce::File folder;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        folder = outDir_;
    }
    if (next.state != StemState::done) {
        if (folder.isDirectory()) {
            folder.deleteRecursively();  // separação incompleta não fica no projeto
        }
    } else {
        folder.getChildFile("_entrada.wav").deleteFile();
        folder.getChildFile("cancelar").deleteFile();
    }
    std::lock_guard<std::mutex> lock(mutex_);
    status_ = next;
}

// Tudo numa transação de undo: grupo, faixas, clipes e mute da original. Falhou no meio: desfaz.
Result<Id> TracktionStems::apply(Id clipId, const StemOptions& options, const std::string& source,
                                 const std::map<std::string, std::string>& paths)
{
    juce::File folder;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        folder = outDir_;
    }
    return context_.withEdit([this, clipId, &options, &source, &paths, &folder](tracktion::Edit& edit) -> Result<Id> {
        auto* wave = dynamic_cast<tracktion::WaveAudioClip*>(findClip(edit, clipId));
        auto* original = wave != nullptr ? dynamic_cast<tracktion::AudioTrack*>(wave->getClipTrack()) : nullptr;
        if (original == nullptr) {
            return Error{"o clipe sumiu durante a separação; nada foi alterado"};
        }
        for (const auto& stem : options.keep) {
            // Só arquivos da própria pasta da separação, não o caminho que o processo informar.
            if (paths.count(stem) == 0 || !folder.getChildFile(juce::String{stem} + ".wav").existsAsFile()) {
                return Error{"o separador não entregou " + stem};
            }
        }
        const auto position = wave->getPosition();
        context_.beginChange(edit);
        auto* undo = &edit.getUndoManager();
        const auto rollback = [undo](std::string message) {
            undo->undoCurrentTransactionOnly();
            return Error{std::move(message)};
        };
        auto group = edit.insertNewFolderTrack(tracktion::TrackInsertPoint(*original, false), nullptr, true);
        if (group == nullptr) {
            return rollback("não foi possível criar o grupo");
        }
        group->setName(toJuceString(stemGroupName(source)));
        int index = 0;
        for (const auto& stem : options.keep) {
            auto track = edit.insertNewAudioTrack(tracktion::TrackInsertPoint::getEndOfTracks(edit), nullptr);
            if (track == nullptr) {
                return rollback("não foi possível criar a faixa do stem " + stem);
            }
            track->setName(toJuceString(stemTrackName(source, stem)));
            track->getClipSlotList();
            ensureMonitorPlugin(edit, *track, undo);
            placeTrack(edit, *track, group.get(), index++);
            const auto file = folder.getChildFile(juce::String{stem} + ".wav");
            const auto clip = track->insertWaveClip(toJuceString(stem), file, position, false);
            if (clip == nullptr) {
                return rollback("não foi possível criar o clipe do stem " + stem);
            }
            // Os stems soam como o clipe de origem: mesmo ganho, pan e fades.
            clip->setGainDB(wave->getGainDB());
            clip->setPan(wave->getPan());
            clip->setFadeIn(wave->getFadeIn());
            clip->setFadeOut(wave->getFadeOut());
        }
        if (options.muteOriginal) {
            original->state.setProperty(juce::Identifier{"mute"}, true, undo);
        }
        return Id{group->itemID.getRawID()};
    });
}
}  // namespace daw
