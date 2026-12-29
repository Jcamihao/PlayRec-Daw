#include "engine/TracktionProject.h"

#include "engine/EngineContext.h"
#include "engine/NoteIds.h"
#include "engine/Slots.h"

#include <utility>

namespace daw {
namespace {
Status writeToDisk(tracktion::Edit& edit)
{
    if (!tracktion::EditFileOperations(edit).save(false, true, false)) {
        return Error{"não foi possível salvar o projeto"};
    }
    return success();
}
}  // namespace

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
