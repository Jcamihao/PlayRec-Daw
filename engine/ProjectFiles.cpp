#include "engine/ProjectFiles.h"

#include "core/ProjectLayout.h"
#include "core/Sfz.h"
#include "engine/EngineContext.h"
#include "engine/Takes.h"

#include <algorithm>

namespace daw {
namespace {
const juce::Identifier layoutProperty{"playrecLayout"};

enum class Use { audio, sample, sfz, model };

// Todas as propriedades do estado que apontam para arquivo. Plugins VST3 ficam de fora.
template <class Visit>
void forEachReference(juce::ValueTree node, Visit& visit)
{
    const auto look = [&node, &visit](const juce::Identifier& property, Use use) {
        const auto value = node.getProperty(property).toString();
        if (value.isNotEmpty() && !tracktion::ProjectItemID(value).isValid()) {
            visit(node, property, value, use);
        }
    };
    if (node.hasType(tracktion::IDs::AUDIOCLIP) || node.hasType(tracktion::IDs::TAKE)) {
        look(tracktion::IDs::source, Use::audio);
    } else if (node.hasType(tracktion::IDs::SOUND)) {
        look(tracktion::IDs::source, Use::sample);
    } else if (node.hasType(juce::Identifier{"INSTPAD"})) {
        look(juce::Identifier{"file"}, Use::sample);
    }
    look(takeFileProperty, Use::audio);
    look(juce::Identifier{"inst_sfz"}, Use::sfz);
    look(juce::Identifier{"ir_path"}, Use::model);
    look(juce::Identifier{"nam_path"}, Use::model);
    for (int i = 0; i < node.getNumChildren(); ++i) {
        forEachReference(node.getChild(i), visit);
    }
}

bool sameOrFree(const juce::File& source, const juce::File& target)
{
    return !target.exists() || (target.existsAsFile() && source.hasIdenticalContentTo(target));
}

juce::File numbered(const juce::File& file, int n)
{
    return n < 2 ? file
                 : file.getSiblingFile(file.getFileNameWithoutExtension() + " (" + juce::String{n} + ")"
                                       + file.getFileExtension());
}

Status failure(const juce::File& source)
{
    return Error{"não foi possível copiar \"" + toUtf8(source.getFullPathName())
                 + "\" para a pasta do projeto (disco cheio ou sem permissão?). Nada foi alterado."};
}

// target não existe ou já é igual a source. Copia por um arquivo parcial: nunca deixa meio arquivo no lugar.
Status copyTo(const juce::File& source, const juce::File& target, Collected& out)
{
    if (target.existsAsFile()) {
        return success();
    }
    std::vector<juce::File> folders;
    for (auto folder = target.getParentDirectory(); !folder.exists() && folder != folder.getParentDirectory();
         folder = folder.getParentDirectory()) {
        folders.push_back(folder);
    }
    if (!target.getParentDirectory().createDirectory().wasOk()) {
        return failure(source);
    }
    out.created.insert(out.created.end(), folders.rbegin(), folders.rend());
    const auto partial = target.getSiblingFile(target.getFileName() + ".parcial").getNonexistentSibling();
    if (!source.copyFileTo(partial) || partial.getSize() != source.getSize() || !partial.moveFileTo(target)) {
        partial.deleteFile();  // criado aqui
        return failure(source);
    }
    out.created.push_back(target);
    return success();
}

// Copia com sufixo se o nome já é de outro conteúdo; o mesmo arquivo não entra duas vezes.
Status copyOnce(const juce::File& source, const juce::File& wanted, Collected& out)
{
    int n = 1;
    while (!sameOrFree(source, numbered(wanted, n))) {
        ++n;
    }
    const auto target = numbered(wanted, n);
    const auto copied = copyTo(source, target, out);
    if (copied.ok()) {
        out.moved[source.getFullPathName()] = target.getFullPathName();
    }
    return copied;
}

juce::File preservedTarget(const juce::File& source, const juce::File& root, const juce::Array<juce::File>& preserve)
{
    for (const auto& old : preserve) {
        if (source.isAChildOf(old)) {
            return root.getChildFile(source.getRelativePathFrom(old));
        }
    }
    return {};
}

// O .sfz e as amostras dele vão juntos, mantendo os caminhos relativos: o texto do .sfz não muda.
Status copySfz(const juce::File& source, const juce::File& root, const juce::Array<juce::File>& preserve,
               Collected& out)
{
    std::vector<std::string> samples;
    if (source.getSize() <= 4 * 1024 * 1024) {
        for (const auto& region : sfz::parse(source.loadFileAsString().toStdString()).regions) {
            if (std::find(samples.begin(), samples.end(), region.sample) == samples.end()) {
                samples.push_back(region.sample);
            }
        }
    }
    std::vector<std::pair<juce::File, juce::String>> found;  // amostra e caminho relativo
    for (const auto& sample : samples) {
        const auto text = juce::String::fromUTF8(sample.c_str());
        const auto file = source.getParentDirectory().getChildFile(text);
        if (layout::isAbsoluteSample(sample)) {
            out.missing.addIfNotAlreadyThere(file.getFullPathName() + " (caminho absoluto dentro do .sfz)");
        } else if (!file.existsAsFile()) {
            out.missing.addIfNotAlreadyThere(file.getFullPathName());
        } else {
            found.emplace_back(file, text);
        }
    }
    const auto fits = [&](const juce::File& sfzTarget) {
        return sfzTarget.isAChildOf(root) && sameOrFree(source, sfzTarget)
               && std::all_of(found.begin(), found.end(), [&](const auto& sample) {
                      const auto target = sfzTarget.getParentDirectory().getChildFile(sample.second);
                      return target.isAChildOf(root) && sameOrFree(sample.first, target);
                  });
    };
    auto target = preservedTarget(source, root, preserve);
    if (target == juce::File{} || !fits(target)) {
        juce::StringArray above;  // pastas que os "../" das amostras precisam
        auto folder = source.getParentDirectory();
        for (int level = layout::levelsAbove(samples); level > 0; --level, folder = folder.getParentDirectory()) {
            above.insert(0, folder.getFileName().removeCharacters(":\\/"));
        }
        const auto samplesDir = projectSubfolder(root, layout::kSamples);
        for (int n = 1;; ++n) {
            auto bundle = numbered(samplesDir.getChildFile(source.getFileNameWithoutExtension()), n);
            for (const auto& name : above) {
                bundle = bundle.getChildFile(name.isEmpty() ? juce::String{"_"} : name);
            }
            target = bundle.getChildFile(source.getFileName());
            if (fits(target)) {
                break;
            }
            if (n > 1000) {
                return failure(source);
            }
        }
    }
    for (const auto& [file, relative] : found) {
        const auto copied = copyTo(file, target.getParentDirectory().getChildFile(relative), out);
        if (!copied.ok()) {
            return copied;
        }
    }
    const auto copied = copyTo(source, target, out);
    if (copied.ok()) {
        out.moved[source.getFullPathName()] = target.getFullPathName();
    }
    return copied;
}
}  // namespace

bool isStructured(const juce::ValueTree& state)
{
    return static_cast<int>(state.getProperty(layoutProperty, 0)) != 0;
}

void setStructured(juce::ValueTree state)
{
    state.setProperty(layoutProperty, 1, nullptr);
}

void setFlat(juce::ValueTree state)
{
    state.removeProperty(layoutProperty, nullptr);
}

juce::File projectSubfolder(const juce::File& root, const char* utf8Name)
{
    return root.getChildFile(juce::String::fromUTF8(utf8Name));
}

void absolutizeReferences(juce::ValueTree state, const juce::File& root)
{
    auto visit = [&root](juce::ValueTree& node, const juce::Identifier& property, const juce::String& value, Use) {
        if (!juce::File::isAbsolutePath(value)) {
            node.setProperty(property, root.getChildFile(value).getFullPathName(), nullptr);
        }
    };
    forEachReference(state, visit);
}

void absolutizeReferences(tracktion::Edit& edit)
{
    if (edit.editFileRetriever) {
        if (const auto file = edit.editFileRetriever(); file != juce::File{}) {
            absolutizeReferences(edit.state, file.getParentDirectory());
        }
    }
}

void relativizeReferences(juce::ValueTree state, const juce::File& root, bool outsideAbsolute)
{
    auto visit = [&](juce::ValueTree& node, const juce::Identifier& property, const juce::String& value, Use) {
        if (!juce::File::isAbsolutePath(value)) {
            return;
        }
        const juce::File file(value);
        if (!outsideAbsolute || file.isAChildOf(root)) {
            node.setProperty(property, file.getRelativePathFrom(root), nullptr);
        }
    };
    forEachReference(state, visit);
}

void Collected::rollback()
{
    for (auto item = created.rbegin(); item != created.rend(); ++item) {
        item->deleteFile();  // pasta só sai se estiver vazia
    }
    created.clear();
    moved.clear();
}

Status collectFiles(const juce::ValueTree& state, const juce::File& root, const juce::Array<juce::File>& preserve,
                    const juce::File& mirror, Collected& out, const juce::File& only)
{
    if (mirror.isDirectory()) {
        for (const auto& source : mirror.findChildFiles(juce::File::findFiles, true)) {
            // Separação de stems em andamento (_entrada.wav) se muda sozinha para o projeto quando terminar.
            if (source.hasFileExtension("tracktionedit;parcial")
                || source.getSiblingFile("_entrada.wav").existsAsFile()) {
                continue;
            }
            const auto copied = copyOnce(source, root.getChildFile(source.getRelativePathFrom(mirror)), out);
            if (!copied.ok()) {
                return copied;
            }
        }
    }
    Status result = success();
    auto visit = [&](juce::ValueTree&, const juce::Identifier&, const juce::String& value, Use use) {
        if (!result.ok() || !juce::File::isAbsolutePath(value) || out.moved.count(value) != 0) {
            return;
        }
        const juce::File source(value);
        if (source.isAChildOf(root) || (only != juce::File{} && !source.isAChildOf(only))) {
            return;
        }
        if (!source.existsAsFile()) {
            out.missing.addIfNotAlreadyThere(value);
        } else if (use == Use::sfz) {
            result = copySfz(source, root, preserve, out);
        } else {
            auto target = preservedTarget(source, root, preserve);
            if (target == juce::File{}) {
                const char* folder = use == Use::model    ? layout::kModels
                                     : use == Use::sample ? layout::kSamples
                                                          : layout::kAudio;
                target = projectSubfolder(root, folder).getChildFile(source.getFileName());
            }
            result = copyOnce(source, target, out);
        }
    };
    forEachReference(state, visit);
    return result;
}

void applyMoved(juce::ValueTree state, const Collected& collected)
{
    auto visit = [&collected](juce::ValueTree& node, const juce::Identifier& property, const juce::String& value, Use) {
        if (const auto found = collected.moved.find(value); found != collected.moved.end()) {
            node.setProperty(property, found->second, nullptr);
        }
    };
    forEachReference(state, visit);
}
}  // namespace daw
