#include "engine/TracktionProject.h"

#include "core/ProjectLayout.h"
#include "engine/EngineContext.h"
#include "engine/FolderIcon.h"
#include "engine/NoteIds.h"
#include "engine/ProjectFiles.h"
#include "engine/Slots.h"

#include <utility>

namespace daw {
namespace {
// Grava o XML do projeto de uma vez (arquivo temporário): falhando, o que estava no disco continua.
Status writeXml(const juce::ValueTree& state, const juce::File& file)
{
    const auto xml = state.createXml();
    juce::TemporaryFile temporary(file);
    if (xml == nullptr || !xml->writeTo(temporary.getFile()) || !temporary.overwriteTargetFileWithTemporary()) {
        return Error{"não foi possível salvar o projeto"};
    }
    return success();
}
}  // namespace

// Grava o projeto em `file`. Projeto com pasta própria copia antes para ela tudo o que usa de fora; o projeto
// aberto só passa a apontar para as cópias depois de o arquivo estar gravado.
Status TracktionProject::write(tracktion::Edit& edit, const juce::File& file, bool structured)
{
    const auto root = file.getParentDirectory();
    const auto previous = context_.file().getParentDirectory();
    edit.flushState();
    absolutizeReferences(edit.state, previous);
    auto state = edit.state.createCopy();
    Collected collected;
    if (structured) {
        setStructured(state);
        juce::Array<juce::File> preserve;
        for (const auto& old : {context_.draft(), context_.retiredDraft()}) {
            if (old != juce::File{}) {
                preserve.add(old);
            }
        }
        if (isStructured(edit.state) && previous != root) {
            preserve.add(previous);
        }
        const auto copied = collectFiles(state, root, preserve, context_.draft(), collected);
        if (!copied.ok()) {
            collected.rollback();
            return copied;
        }
        applyMoved(state, collected);
    }
    relativizeReferences(state, root, structured);
    const auto saved = writeXml(state, file);
    if (!saved.ok()) {
        collected.rollback();
        return saved;
    }
    // Sem undo: o histórico guarda caminhos absolutos, que continuam valendo.
    applyMoved(edit.state, collected);
    if (structured) {
        setStructured(edit.state);
    }
    for (const auto& path : collected.missing) {
        warnings_.push_back(toUtf8(path));
    }
    edit.editFileRetriever = [file] { return file; };
    return success();
}

// Depois de gravar: os avisos de mudança das trocas de caminho são assíncronos, entregar antes de zerar.
void TracktionProject::markSaved(tracktion::Edit& edit)
{
    edit.getUndoManager().dispatchPendingMessages();
    edit.resetChangedStatus();
    context_.markSaved();
    context_.notifyListeners();
}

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
    setStructured(edit->state);
    edit->flushState();
    const auto saved = writeXml(edit->state, file);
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
    warnings_.clear();
    const auto picked = toJuceFile(path);
    if (!picked.getParentDirectory().isDirectory()) {
        return Error{"a pasta do projeto não existe"};
    }
    const auto file = toJuceFile(layout::projectFileFor(path));
    return context_.withEdit([this, &picked, &file, overwrite](tracktion::Edit& edit) -> Status {
        const auto idle = checkNotRecording(edit);
        if (!idle.ok()) {
            return idle;
        }
        // O diálogo só confirma a substituição do arquivo que a pessoa escolheu.
        if (file.exists() && file != context_.file() && !(overwrite && file == picked)) {
            return Error{"o arquivo já existe: " + toUtf8(file.getFullPathName())};
        }
        const auto folder = file.getParentDirectory();
        const bool newFolder = !folder.exists();
        if (!folder.createDirectory().wasOk()) {
            return Error{"não foi possível criar a pasta do projeto"};
        }
        const auto saved = write(edit, file, true);
        if (!saved.ok()) {
            if (newFolder) {
                folder.deleteFile();  // só se vazia
            }
            return saved;
        }
        if (context_.draft() != juce::File{}) {
            context_.retireDraft();
        }
        context_.setFile(file);
        edit.restartPlayback();
        markSaved(edit);
        markProjectFolder(folder);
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
    edit->flushState();
    const auto saved = writeXml(edit->state, file);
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
    // Os caminhos viram absolutos antes de o Edit nascer: os plugins carregam os arquivos já na construção.
    auto state = tracktion::loadEditFromFile(context_.engine(), file, tracktion::ProjectItemID{});
    std::unique_ptr<tracktion::Edit> edit;
    if (state.isValid()) {
        absolutizeReferences(state, file.getParentDirectory());
        auto id = tracktion::ProjectItemID::fromProperty(state, tracktion::IDs::projectID);
        if (!id.isValid()) {
            id = tracktion::ProjectItemID::createNewID(0);
        }
        edit = tracktion::Edit::createEdit({context_.engine(), state, id, tracktion::Edit::forEditing, nullptr,
                                            tracktion::Edit::getDefaultNumUndoLevels(), [file] { return file; }, {}});
    }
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
    warnings_.clear();
    if (isUntitled()) {
        return Error{"projeto sem título: salve com um nome (salvar como)"};
    }
    return context_.withEdit([this](tracktion::Edit& edit) -> Status {
        const auto idle = checkNotRecording(edit);
        if (!idle.ok()) {
            return idle;
        }
        const auto saved = write(edit, context_.file(), isStructured(edit.state));
        if (saved.ok()) {
            markSaved(edit);
            if (isStructured(edit.state)) {
                markProjectFolder(context_.file().getParentDirectory());
            }
        }
        return saved;
    });
}

Status TracktionProject::saveCopy(const std::filesystem::path& path)
{
    const auto file = toJuceFile(path);
    return context_.withEdit([this, &file](tracktion::Edit& edit) -> Status {
        const auto idle = checkNotRecording(edit);
        if (!idle.ok()) {
            return idle;
        }
        if (file == context_.file() || file.exists()) {
            return Error{"a cópia não pode substituir um arquivo"};
        }
        if (!file.getParentDirectory().createDirectory().wasOk()) {
            return Error{"não foi possível criar a pasta das cópias"};
        }
        edit.flushState();
        auto state = edit.state.createCopy();
        absolutizeReferences(state, context_.file().getParentDirectory());
        setFlat(state);  // aberta, a cópia não recolhe arquivos para a pasta das cópias
        return writeXml(state, file);
    });
}

std::vector<std::string> TracktionProject::takeSaveWarnings()
{
    return std::exchange(warnings_, {});
}

Result<std::filesystem::path> TracktionProject::exportFolder() const
{
    return context_.withEdit([this](tracktion::Edit& edit) -> Result<std::filesystem::path> {
        if (isUntitled() || !isStructured(edit.state)) {
            return Error{"o projeto ainda não tem pasta própria"};
        }
        const auto folder = projectSubfolder(context_.file().getParentDirectory(), layout::kExports);
        const auto utf8 = folder.getFullPathName().toStdString();
        return std::filesystem::path{std::u8string{utf8.begin(), utf8.end()}};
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
