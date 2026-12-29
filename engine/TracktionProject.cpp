#include "engine/TracktionProject.h"

#include "engine/EngineContext.h"
#include "engine/NoteIds.h"
#include "engine/Slots.h"
#include "engine/Takes.h"

#include <utility>
#include <vector>

namespace daw {
namespace {
Status writeToDisk(tracktion::Edit& edit)
{
    if (!tracktion::EditFileOperations(edit).save(false, true, false)) {
        return Error{"não foi possível salvar o projeto"};
    }
    return success();
}

std::vector<tracktion::AudioClipBase*> audioClips(tracktion::Edit& edit)
{
    std::vector<tracktion::AudioClipBase*> clips;
    const auto keep = [&clips](tracktion::Clip* clip) {
        if (auto* audio = dynamic_cast<tracktion::AudioClipBase*>(clip)) {
            clips.push_back(audio);
        }
    };
    for (auto* track : tracktion::getAudioTracks(edit)) {
        for (auto* clip : track->getClips()) {
            keep(clip);
        }
        for (auto* slot : track->getClipSlotList().getClipSlots()) {
            keep(slot->getClip());
        }
    }
    return clips;
}

// Copia o áudio do rascunho para a pasta ao lado do projeto, sem nunca sobrescrever nem apagar.
Status copyMedia(const juce::File& draft, const juce::File& target, juce::StringPairArray& moved)
{
    for (const auto& source : draft.findChildFiles(juce::File::findFiles, true)) {
        if (source.hasFileExtension(".tracktionedit")) {
            continue;
        }
        auto copy = target.getChildFile(source.getRelativePathFrom(draft));
        if (copy.exists()) {
            copy = copy.getNonexistentSibling();
        }
        if (!copy.getParentDirectory().createDirectory().wasOk() || !source.copyFileTo(copy)) {
            return Error{"não foi possível copiar o áudio gravado"};
        }
        moved.set(source.getFullPathName(), copy.getFullPathName());
    }
    return success();
}
}  // namespace

Status TracktionProject::createUntitled()
{
    const auto root = context_.engine().getPropertyStorage().getAppPrefsFolder().getChildFile("rascunhos");
    const auto folder = root.getChildFile(juce::Time::getCurrentTime().formatted("%Y%m%d-%H%M%S")).getNonexistentSibling();
    if (!folder.createDirectory().wasOk()) {
        return Error{"não foi possível criar a pasta de rascunho"};
    }
    const auto file = folder.getChildFile(juce::String::fromUTF8("Sem título.tracktionedit"));
    auto edit = tracktion::createEmptyEdit(context_.engine(), file);
    if (edit == nullptr) {
        return Error{"não foi possível criar o projeto"};
    }
    const auto saved = writeToDisk(*edit);
    if (!saved.ok()) {
        return saved;
    }
    context_.replaceEdit(std::move(edit));
    context_.setFile(file);
    context_.setDraft(folder);
    return success();
}

Status TracktionProject::saveAs(const std::filesystem::path& path, bool overwrite)
{
    const auto file = toJuceFile(path);
    if (file.exists() && !overwrite) {
        return Error{"o arquivo já existe"};
    }
    if (!file.getParentDirectory().isDirectory()) {
        return Error{"a pasta do projeto não existe"};
    }
    return context_.withEdit([this, &file](tracktion::Edit& edit) -> Status {
        const auto idle = checkNotRecording(edit);
        if (!idle.ok()) {
            return idle;
        }
        juce::StringPairArray moved;
        if (context_.draft() != juce::File{}) {
            const auto media = file.getSiblingFile(file.getFileNameWithoutExtension() + juce::String::fromUTF8(" - áudio"));
            const auto copied = copyMedia(context_.draft(), media, moved);
            if (!copied.ok()) {
                return copied;
            }
        }
        // Os caminhos são relativos ao arquivo do projeto: resolver todos antes de trocar o arquivo.
        std::vector<std::pair<tracktion::AudioClipBase*, juce::File>> sources;
        for (auto* clip : audioClips(edit)) {
            sources.emplace_back(clip, clip->getSourceFileReference().getFile());
        }
        const auto previous = context_.file();
        const auto relocate = [&](const juce::File& projectFile, bool useCopies) {
            edit.editFileRetriever = [projectFile] { return projectFile; };
            for (const auto& [clip, source] : sources) {
                const auto copy = moved[source.getFullPathName()];
                clip->getSourceFileReference().setToDirectFileReference(
                    useCopies && copy.isNotEmpty() ? juce::File{copy} : source, true);
            }
        };
        // O arquivo precisa existir antes: o JUCE trata um destino inexistente como pasta e erra o caminho relativo.
        const bool created = !file.existsAsFile() && file.create().wasOk();
        relocate(file, true);
        const auto saved = writeToDisk(edit);
        if (!saved.ok()) {
            relocate(previous, false);
            if (created) {
                file.deleteFile();
            }
            return saved;
        }
        for (auto* track : tracktion::getAudioTracks(edit)) {
            for (auto take : track->state.getChildWithName(takesType)) {
                const auto copy = moved[take.getProperty(takeFileProperty).toString()];
                if (copy.isNotEmpty()) {
                    take.setProperty(takeFileProperty, copy, nullptr);
                }
            }
        }
        const auto rewritten = writeToDisk(edit);  // com os takes já apontando para as cópias
        if (!rewritten.ok()) {
            return rewritten;
        }
        if (file != previous) {
            edit.getUndoManager().clearUndoHistory();  // o histórico guarda caminhos da pasta antiga
            context_.retireDraft();
        }
        context_.setFile(file);
        edit.restartPlayback();
        // Os avisos de mudança das trocas acima são assíncronos: entregar antes de zerar o "alterado".
        edit.getUndoManager().dispatchPendingMessages();
        edit.resetChangedStatus();
        context_.markSaved();
        context_.notifyListeners();
        return success();
    });
}

bool TracktionProject::isUntitled() const
{
    return context_.draft() != juce::File{};
}

Status TracktionProject::create(const std::filesystem::path& path)
{
    const auto file = toJuceFile(path);
    if (file.exists()) {
        return Error{"o arquivo já existe; use open"};
    }
    if (!file.getParentDirectory().isDirectory()) {
        return Error{"a pasta do projeto não existe"};
    }
    auto edit = tracktion::createEmptyEdit(context_.engine(), file);
    if (edit == nullptr) {
        return Error{"não foi possível criar o projeto"};
    }
    const auto saved = writeToDisk(*edit);
    if (!saved.ok()) {
        return saved;
    }
    context_.replaceEdit(std::move(edit));
    context_.setFile(file);
    return success();
}

Status TracktionProject::open(const std::filesystem::path& path)
{
    const auto file = toJuceFile(path);
    if (!file.existsAsFile() || file.getSize() == 0) {
        return Error{"projeto não encontrado ou vazio"};
    }
    // loadEditFromFile aceita XML de outro tipo e um save o sobrescreveria.
    if (juce::parseXMLIfTagMatches(file, tracktion::IDs::EDIT.toString()) == nullptr) {
        return Error{"o arquivo não é um projeto"};
    }
    auto edit = tracktion::loadEditFromFile(context_.engine(), file);
    if (edit == nullptr) {
        return Error{"não foi possível abrir o projeto"};
    }
    assignMissingNoteIds(*edit);  // gravação salva sem passar pelo stop
    returnToTimeline(*edit);      // salvo tocando slots, abriria com a timeline muda
    context_.replaceEdit(std::move(edit));
    context_.setFile(file);
    return success();
}

Status TracktionProject::save()
{
    if (isUntitled()) {
        return Error{"projeto sem título: salve com um nome (salvar como)"};
    }
    return context_.withEdit([this](tracktion::Edit& edit) -> Status {
        const auto idle = checkNotRecording(edit);
        if (!idle.ok()) {
            return idle;
        }
        const auto saved = writeToDisk(edit);
        if (saved.ok()) {
            context_.markSaved();
        }
        return saved;
    });
}

Status TracktionProject::close()
{
    return context_.withEdit([this](tracktion::Edit&) {
        context_.replaceEdit(nullptr);
        context_.setFile(juce::File{});
        return success();
    });
}

Result<std::filesystem::path> TracktionProject::path() const
{
    return context_.withEdit([this](tracktion::Edit&) -> Result<std::filesystem::path> {
        const auto utf8 = context_.file().getFullPathName().toStdString();
        return std::filesystem::path{std::u8string{utf8.begin(), utf8.end()}};
    });
}

bool TracktionProject::hasUnsavedChanges() const
{
    return context_.hasUnsavedChanges();
}

void TracktionProject::addListener(IChangeListener& listener)
{
    context_.addListener(listener);
}

void TracktionProject::removeListener(IChangeListener& listener)
{
    context_.removeListener(listener);
}
}  // namespace daw
