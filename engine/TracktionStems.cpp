#include "engine/TracktionStems.h"

#include "engine/Clips.h"
#include "engine/Colours.h"
#include "engine/Conversions.h"
#include "engine/EngineContext.h"
#include "engine/TracktionMonitor.h"
#include "engine/Tracks.h"

#include <juce_audio_formats/juce_audio_formats.h>

#include <algorithm>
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

// Estéreo em silêncio: pico abaixo de -60 dB no arquivo inteiro.
bool isSilent(const juce::File& file)
{
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    const std::unique_ptr<juce::AudioFormatReader> reader{formats.createReaderFor(file)};
    if (reader == nullptr) {
        return false;
    }
    float leftLow = 0.0f, leftHigh = 0.0f, rightLow = 0.0f, rightHigh = 0.0f;
    reader->readMaxLevels(0, reader->lengthInSamples, leftLow, leftHigh, rightLow, rightHigh);
    return std::max({-leftLow, leftHigh, -rightLow, rightHigh}) < 0.001f;
}

// Arquivo de cada checkpoint (tools/stems/separate.py, roformer.py).
juce::String checkpointOf(StemModel model)
{
    return model == StemModel::htdemucs6 ? "5c90dfd2-34c22ccb.th" : "955717e8-8726e21a.th";
}

// Peso de cada parte do Detalhar, em stems/modelos/detalhe (baixar_modelos.py --detalhe). Vazio = não é parte.
juce::String detailWeightOf(StemModel model)
{
    switch (model) {
    case StemModel::drumSplit: return "drumsep.ckpt";
    case StemModel::vocalsSplit: return "voz.ckpt";
    case StemModel::guitarSplit: return "guitarra.ckpt";
    case StemModel::roformerHybrid:
    case StemModel::htdemucs4:
    case StemModel::htdemucs6:
    case StemModel::fission: break;
    }
    return {};
}
}  // namespace

TracktionStems::TracktionStems(EngineContext& context) : context_(context)
{
    context_.addListener(*this);
}

TracktionStems::~TracktionStems()
{
    stopTimer();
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
        status_ = StemStatus{};
        status_.clip = clipId;
        status_.options = options;
    }
    if (const auto info = inspect(clipId); info.ok()) {
        if (!juce::File{toJuceString(info.value().file)}.existsAsFile()) {
            return fail(StemFailure::audio, "arquivo de áudio do clipe não encontrado");
        }
        const double needed = stemNeededMb(options.model, info.value().seconds);
        if (info.value().freeMb > 0.0 && info.value().freeMb < needed) {
            return fail(StemFailure::disk, "As faixas precisam de " + stemSizeText(needed) + ", e há " +
                                               stemSizeText(info.value().freeMb) + " livres no disco do projeto.");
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
    const auto prepared = context_.withEdit([this, clipId, &options, &input, &folder, &source](tracktion::Edit& edit) -> Status {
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
        source = !options.name.empty() ? options.name : toUtf8(trackName.isEmpty() ? juce::String{"faixa"} : trackName);
        const auto root = base->getChildFile("stems");
        if (!root.createDirectory()) {
            return Error{"não foi possível criar a pasta stems no projeto"};
        }
        folder = uniqueFolder(root, safeFolderName(toJuceString(source)));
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
    status_.options = options;
    status_.message = "separando stems";
    eta_ = StemEta{};
    startedAt_ = juce::Time::getMillisecondCounter();
    std::weak_ptr<int> alive = alive_;
    StemRunRequest request{python_.empty() ? findPython() : juce::String::fromUTF8(python_.c_str()), script.getFullPathName(), input, folder, options};
    runner_ = std::make_unique<StemRunner>(
        std::move(request),
        [this, alive](double fraction, std::string message, std::string saved) {
            if (!alive.expired()) {
                updateProgress(fraction, message, saved);
            }
        },
        [this, alive](StemRunResult result) {
            if (!alive.expired()) {
                finish(std::move(result));
            }
        });
    runner_->start();
    startTimer(500);
    return success();
}

Status TracktionStems::fail(StemFailure failure, std::string message)
{
    std::lock_guard<std::mutex> lock(mutex_);
    status_.state = StemState::failed;
    status_.failure = failure;
    status_.message = message;
    return Error{std::move(message)};
}

void TracktionStems::timerCallback()
{
    juce::File folder;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (status_.state != StemState::running) {
            stopTimer();
            return;
        }
        folder = outDir_;
    }
    const bool recording = !context_.withEdit([](tracktion::Edit& edit) { return checkNotRecording(edit); }).ok();
    const auto flag = folder.getChildFile("pausa");
    if (recording && !flag.existsAsFile()) {
        flag.create();
    } else if (!recording && flag.existsAsFile()) {
        flag.deleteFile();
    }
    std::lock_guard<std::mutex> lock(mutex_);
    status_.paused = recording;
    if (recording) {
        eta_ = StemEta{};  // a pausa não conta na velocidade
    }
}

void TracktionStems::dismiss()
{
    std::lock_guard<std::mutex> lock(mutex_);
    if (status_.state != StemState::running) {
        status_ = StemStatus{};
    }
}

Result<StemSource> TracktionStems::inspect(Id clipId) const
{
    return context_.withEdit([this, clipId](tracktion::Edit& edit) -> Result<StemSource> {
        auto* wave = dynamic_cast<tracktion::WaveAudioClip*>(findClip(edit, clipId));
        if (wave == nullptr) {
            return Error{"clipe de áudio não encontrado"};
        }
        const auto file = wave->getCurrentSourceFile();
        StemSource source;
        source.name = toUtf8(wave->getName());
        source.file = toUtf8(file.getFullPathName());
        source.seconds = wave->getPosition().getLength().inSeconds();
        juce::AudioFormatManager formats;
        formats.registerBasicFormats();
        const std::unique_ptr<juce::AudioFormatReader> reader{formats.createReaderFor(file)};
        if (reader != nullptr && reader->sampleRate > 0) {
            source.seconds = static_cast<double>(reader->lengthInSamples) / reader->sampleRate;
            source.sampleRate = static_cast<int>(reader->sampleRate);
            source.channels = static_cast<int>(reader->numChannels);
        }
        if (const auto base = projectFolder(context_)) {
            source.freeMb = static_cast<double>(base->getBytesFreeOnVolume()) / 1.0e6;
        }
        return source;
    });
}

bool TracktionStems::installed(StemModel model) const
{
    const auto app = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
    if (detailWeightOf(model).isNotEmpty()) {  // Detalhar: o peso da parte e o detalhar.py (junto do separador)
        std::lock_guard<std::mutex> lock(mutex_);
        const auto weight = app.getChildFile("stems/modelos/detalhe").getChildFile(detailWeightOf(model));
        const auto configured = script_.empty()
                                    ? juce::File{}
                                    : juce::File::getCurrentWorkingDirectory()
                                          .getChildFile(juce::String::fromUTF8(script_.c_str()))
                                          .getSiblingFile("detalhar.py");
        return weight.existsAsFile()
               && (app.getChildFile("tools/stems/detalhar.py").existsAsFile() || configured.existsAsFile());
    }
    if (model == StemModel::fission) {  // só pelo instalador: o pacote e os dois pesos
        const auto weights = app.getChildFile("stems/modelos/fission");
        return app.getChildFile("stems/python/Lib/site-packages/stem_fission/pipeline.py").existsAsFile()
               && weights.getChildFile("stem-fission-v1-Small-encoder-da2aaa09.pt").existsAsFile()
               && weights.getChildFile("stem-fission-v1-Small-separator-967e9642.pt").existsAsFile();
    }
    // Instalado junto do app, ou já baixado pelo demucs no perfil (desenvolvimento).
    const auto name = checkpointOf(model);
    return app.getChildFile("stems/modelos/torch/hub/checkpoints").getChildFile(name).existsAsFile()
           || juce::File::getSpecialLocation(juce::File::userHomeDirectory)
                  .getChildFile(".cache/torch/hub/checkpoints")
                  .getChildFile(name)
                  .existsAsFile();
}

void TracktionStems::updateProgress(double fraction, const std::string& message, const std::string& saved)
{
    std::lock_guard<std::mutex> lock(mutex_);
    if (status_.state != StemState::running) {
        return;
    }
    status_.progress = fraction;
    if (!message.empty()) {
        status_.message = message;
    }
    if (!saved.empty()) {
        status_.saved.push_back(saved);
        status_.stage = StemStage::creating;
    } else if (fraction > 0.0 && status_.stage == StemStage::preparing) {
        status_.stage = StemStage::separating;
    }
    eta_.add((juce::Time::getMillisecondCounter() - startedAt_) / 1000.0, fraction);
    status_.remaining = fraction > 0.0 ? eta_.remaining() : std::nullopt;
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
        std::vector<std::string> created;
        std::vector<std::string> silent;
        auto group = Result<Id>{Error{"não foi possível mover os stems para a pasta do projeto"}};
        if (followProject()) {
            const auto files = prepareFiles(options, source, result.paths, created, silent);
            group = files.ok() ? apply(next.clip, options, source, created) : Result<Id>{files.error()};
        }
        if (group.ok()) {
            next.state = StemState::done;
            next.group = group.value();
            next.message = "stems prontos";
            next.created = created;
            next.silent = silent;
        } else {
            next.message = group.error().message;
        }
    }
    if (next.state == StemState::failed) {
        next.failure = stemFailureOf(next.message);
    }
    next.paused = false;
    next.remaining.reset();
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
        folder.getChildFile("pausa").deleteFile();
        folder.getChildFile("_entrada.wav").deleteFile();
        folder.getChildFile("cancelar").deleteFile();
    }
    std::lock_guard<std::mutex> lock(mutex_);
    status_ = next;
}

Status TracktionStems::prepareFiles(const StemOptions& options, const std::string& source,
                                    const std::map<std::string, std::string>& paths, std::vector<std::string>& created,
                                    std::vector<std::string>& silent)
{
    juce::File folder;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        folder = outDir_;
    }
    for (const auto& stem : options.keep) {
        // Só arquivos da própria pasta da separação, não o caminho que o processo informar.
        const auto raw = folder.getChildFile(toJuceString(stem + ".wav"));
        if (paths.count(stem) == 0 || !raw.existsAsFile()) {
            return Error{"o separador não entregou " + stem};
        }
        const bool quiet = isSilent(raw);
        if (quiet) {
            silent.push_back(stem);
        }
        if (quiet && options.skipSilent) {
            raw.deleteFile();  // criado por este job
            continue;
        }
        if (!raw.moveFileTo(folder.getChildFile(safeFolderName(toJuceString(stemFileName(source, stem))) + ".wav"))) {
            return Error{"não foi possível nomear o arquivo de " + stem};
        }
        created.push_back(stem);
    }
    if (created.empty()) {
        return Error{"o áudio está em silêncio: nenhuma faixa para criar"};
    }
    return success();
}

// Tudo numa transação de undo: grupo, faixas, clipes e mute da original. Falhou no meio: desfaz.
Result<Id> TracktionStems::apply(Id clipId, const StemOptions& options, const std::string& source,
                                 const std::vector<std::string>& stems)
{
    juce::File folder;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        folder = outDir_;
    }
    return context_.withEdit([this, clipId, &options, &source, &stems, &folder](tracktion::Edit& edit) -> Result<Id> {
        auto* wave = dynamic_cast<tracktion::WaveAudioClip*>(findClip(edit, clipId));
        auto* original = wave != nullptr ? dynamic_cast<tracktion::AudioTrack*>(wave->getClipTrack()) : nullptr;
        if (original == nullptr) {
            return Error{"o clipe sumiu durante a separação; nada foi alterado"};
        }
        const auto position = wave->getPosition();
        context_.beginChange(edit);
        auto* undo = &edit.getUndoManager();
        const auto rollback = [undo](std::string message) {
            undo->undoCurrentTransactionOnly();
            return Error{std::move(message)};
        };
        const auto look = [undo](tracktion::Track& track, const std::string& colour, std::string_view icon) {
            writeColour(track.state, Colour::from(colour), *undo);
            track.state.setProperty(juce::Identifier{"dawIcon"}, toJuceString(std::string{icon}), undo);
        };
        // Separar: grupo novo no fim. Detalhar: sem grupo novo; as faixas entram logo abaixo da original,
        // no grupo dela (se houver).
        const bool detail = detailWeightOf(options.model).isNotEmpty();
        juce::ReferenceCountedObjectPtr<tracktion::FolderTrack> group;
        tracktion::Track* parent = nullptr;
        if (detail) {
            parent = original->getParentTrack();
        } else {
            group = edit.insertNewFolderTrack(tracktion::TrackInsertPoint::getEndOfTracks(edit), nullptr, true);
            if (group == nullptr) {
                return rollback("não foi possível criar o grupo");
            }
            group->setName(toJuceString(stemGroupName(source)));
            writeColour(group->state, Colour::from(options.groupColour), *undo);
            parent = group.get();
        }
        int index = detail ? siblingsOf(edit, parent).indexOf(original) + 1 : 0;
        // Id que o resultado informa: o grupo; no Detalhar sem grupo, a primeira faixa criada.
        bool reportedSet = group != nullptr || (detail && parent != nullptr);
        auto reported = group != nullptr ? group->itemID
                                         : parent != nullptr ? parent->itemID : tracktion::EditItemID{};
        for (const auto& stem : stems) {
            auto track = edit.insertNewAudioTrack(tracktion::TrackInsertPoint::getEndOfTracks(edit), nullptr);
            if (track == nullptr) {
                return rollback("não foi possível criar a faixa do stem " + stem);
            }
            if (!reportedSet) {
                reported = track->itemID;
                reportedSet = true;
            }
            const auto info = stemLook(stem);
            track->setName(toJuceString(std::string{info.name}));
            const auto colour = options.colours.find(stem);
            look(*track, colour != options.colours.end() ? colour->second : std::string{}, info.icon);
            track->state.setProperty(juce::Identifier{"dawStem"}, toJuceString(stem), undo);
            track->getClipSlotList();
            ensureMonitorPlugin(edit, *track, undo);
            placeTrack(edit, *track, parent, index++);
            const auto name = stemFileName(source, stem);
            const auto file = folder.getChildFile(safeFolderName(toJuceString(name)) + ".wav");
            const auto clip = track->insertWaveClip(toJuceString(name), file, position, false);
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
        return Id{reported.getRawID()};
    });
}
}  // namespace daw
