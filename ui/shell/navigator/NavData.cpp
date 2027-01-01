#include "ui/shell/navigator/NavData.h"

#include "core/PluginFolders.h"
#include "engine/Backend.h"
#include "ui/fx/FxView.h"
#include "ui/shell/ProjectsFolder.h"

#include <algorithm>

namespace daw::ui::nav {
namespace {
constexpr int kMaxFiles = 3000;  // ponytail: varredura síncrona com teto; thread própria se uma biblioteca grande travar
constexpr int kMaxDepth = 8;
const juce::String kAudio{"*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3"};

juce::String utf(const std::string& value)
{
    return juce::String::fromUTF8(value.c_str(), static_cast<int>(value.size()));
}

std::filesystem::path toPath(const juce::File& file)
{
    const auto utf8 = file.getFullPathName().toStdString();
    return std::filesystem::path{std::u8string{utf8.begin(), utf8.end()}};
}

juce::File fromPath(const std::filesystem::path& path)
{
    const auto utf8 = path.u8string();
    return juce::File{juce::String::fromUTF8(reinterpret_cast<const char*>(utf8.c_str()))};
}

juce::File folderFromEnv(const char* name, const juce::File& fallback)
{
    const auto value = juce::SystemStats::getEnvironmentVariable(name, {});
    return value.isEmpty() ? fallback : juce::File{value};
}

juce::File documents()
{
    return juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("PlayRec");
}

juce::File appData()
{
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("DAW");
}

bool matches(const juce::String& name, const std::string& query)
{
    return query.empty() || searchKey(name.toStdString()).find(searchKey(query)) != std::string::npos;
}

Glyph instrumentGlyph(const InstrumentChoice& choice)
{
    if (choice.source == InstrumentSource::drumRack) {
        return glyph::drum;
    }
    if (choice.source == InstrumentSource::sfz) {
        return glyph::piano;
    }
    return glyph::instrument;
}

Glyph effectGlyph(EffectKind kind)
{
    if (kind == EffectKind::amp) {
        return glyph::amp;
    }
    return kind == EffectKind::drive ? glyph::pedal : glyph::effect;
}

juce::String dateOf(juce::Time time)
{
    const auto now = juce::Time::getCurrentTime();
    if (time.getYear() == now.getYear() && time.getDayOfYear() == now.getDayOfYear()) {
        return "Hoje";
    }
    static const char* const months[] = {"jan", "fev", "mar", "abr", "mai", "jun", "jul", "ago", "set", "out", "nov", "dez"};
    return juce::String{time.getDayOfMonth()} + " " + months[time.getMonth()];
}

// Os .vst3 (arquivo ou pacote) da pasta e quantos .dll há nela. ponytail: relido a cada montagem da lista, com teto.
void findPlugins(const juce::File& folder, juce::Array<juce::File>& vst3, int& dll, int depth = 0)
{
    for (const auto& item : folder.findChildFiles(juce::File::findFilesAndDirectories | juce::File::ignoreHiddenFiles, false)) {
        if (vst3.size() + dll >= 500) {
            return;
        }
        if (item.hasFileExtension("vst3")) {
            vst3.add(item);  // o pacote é uma folha: não entra nele
        } else if (item.isDirectory()) {
            if (depth < 4) {
                findPlugins(item, vst3, dll, depth + 1);
            }
        } else if (item.hasFileExtension("dll")) {
            ++dll;
        }
    }
}

void byName(std::vector<Row>& rows)
{
    std::stable_sort(rows.begin(), rows.end(), [](const Row& a, const Row& b) {
        return searchKey(a.name.toStdString()) < searchKey(b.name.toStdString());
    });
}
}  // namespace

Data::Data()
{
    settingsFile_ = folderFromEnv("DAW_NAVIGATOR_DIR", appData()).getChildFile("navegador.txt");
    settings_ = library::read(settingsFile_.loadFileAsString().toStdString());
    const auto home = juce::File::getSpecialLocation(juce::File::userHomeDirectory);
    const auto libraryFolder = folderFromEnv("DAW_LIBRARY_DIR", documents().getChildFile("Samples"));
    const Place defaults[] = {{"Biblioteca", libraryFolder},
                              {juce::String::fromUTF8("Gravações"), appData().getChildFile("rascunhos")},
                              {"Downloads", home.getChildFile("Downloads")}};
    if (!settings_.places) {
        places_.assign(std::begin(defaults), std::end(defaults));
        return;
    }
    // Gravado: o nome de um lugar padrão vale pela pasta dele; o resto é o caminho.
    for (const auto& saved : *settings_.places) {
        const auto value = utf(saved);
        const auto found = std::find_if(std::begin(defaults), std::end(defaults), [&](const Place& p) { return p.name == value; });
        places_.push_back(found != std::end(defaults) ? *found : Place{juce::File{value}.getFileName(), juce::File{value}});
    }
}

void Data::save() const
{
    settingsFile_.getParentDirectory().createDirectory();
    settingsFile_.replaceWithText(utf(library::write(settings_)), false, false, "\n");
}

void Data::addPlace(const juce::File& folder)
{
    places_.push_back({folder.getFileName(), folder});
    if (!settings_.places) {
        settings_.places.emplace(std::vector<std::string>{"Biblioteca", "Gravações", "Downloads"});
    }
    settings_.places->push_back(folder.getFullPathName().toStdString());
    folders_.clear();
    save();
}

void Data::removePlace(int index)
{
    if (index < 0 || index >= static_cast<int>(places_.size())) {
        return;
    }
    if (!settings_.places) {
        settings_.places.emplace(std::vector<std::string>{"Biblioteca", "Gravações", "Downloads"});
    }
    places_.erase(places_.begin() + index);
    if (index < static_cast<int>(settings_.places->size())) {
        settings_.places->erase(settings_.places->begin() + index);
    }
    save();
}

std::vector<std::filesystem::path> Data::userFolders() const
{
    std::vector<std::filesystem::path> out;
    for (const auto& item : places_) {
        if (item.name != "Biblioteca" && item.name != juce::String::fromUTF8("Gravações") && item.name != "Downloads") {
            out.push_back(toPath(item.folder));
        }
    }
    return out;
}

std::vector<std::string> Data::vst2Folders() const
{
    std::vector<std::string> out;
    for (const auto& path : userFolders()) {
        const auto folder = fromPath(path);
        juce::Array<juce::File> vst3;
        int dll = 0;
        findPlugins(folder, vst3, dll);
        if (onlyVst2(vst3.size(), dll)) {
            out.push_back(folder.getFileName().toStdString());
        }
    }
    return out;
}

// Linhas dos plugins de uma pasta de Lugares: arrastáveis como as de Plugins VST (depois do scan).
std::vector<Row> Data::pluginFileRows(const juce::File& folder, const std::string& query) const
{
    juce::Array<juce::File> vst3;
    int dll = 0;
    findPlugins(folder, vst3, dll);
    vst3.sort();
    std::vector<Row> out;
    if (onlyVst2(vst3.size(), dll)) {
        Row row;
        row.kind = Row::Kind::group;
        row.name = juce::String::fromUTF8("Só .dll (VST2): não suportado");
        row.key = "vst2:" + folder.getFullPathName().toStdString();
        out.push_back(std::move(row));
        return out;
    }
    const auto known = backend_ != nullptr ? backend_->plugins().known() : std::vector<PluginDesc>{};
    for (const auto& file : vst3) {
        const auto name = file.getFileNameWithoutExtension();
        if (!matches(name, query)) {
            continue;
        }
        const auto found = std::find_if(known.begin(), known.end(), [&](const PluginDesc& plugin) {
            return juce::File{utf(plugin.file)} == file || name.equalsIgnoreCase(utf(plugin.name));
        });
        Row row;
        row.kind = Row::Kind::plugin;
        row.name = name;
        row.key = "vstfile:" + file.getFullPathName().toStdString();
        row.icon = glyph::effect;
        if (found == known.end()) {
            row.meta = juce::String::fromUTF8("Não escaneado");
            row.detail = juce::String::fromUTF8("Use Escanear plugins em Plugins VST.");
        } else {
            row.meta = "VST3";
            row.detail = found->instrument ? "Instrumento, VST3" : "Efeito, VST3";
            row.icon = found->instrument ? glyph::instrument : glyph::effect;
            row.identifier = found->identifier;
            row.choice = {found->instrument ? InstrumentSource::vst : InstrumentSource::none, found->identifier, found->name};
        }
        out.push_back(std::move(row));
    }
    return out;
}

library::Mark Data::mark(const std::string& key) const
{
    const auto found = settings_.marks.find(key);
    return found == settings_.marks.end() ? library::Mark{} : found->second;
}

void Data::setMark(const std::string& key, library::Mark value)
{
    settings_.marks[key] = value;
    save();
}

const library::Folder& Data::scan(const juce::File& folder)
{
    auto& cached = folders_[folder.getFullPathName()];
    if (!cached.path.empty()) {
        return cached;
    }
    int files = 0;
    const auto read = [&](const auto& self, const juce::File& from, library::Folder& into, int depth) -> void {
        into.name = from.getFileName().toStdString();
        into.path = from.getFullPathName().toStdString();
        auto subfolders = from.findChildFiles(juce::File::findDirectories | juce::File::ignoreHiddenFiles, false);
        subfolders.sort();
        for (const auto& sub : subfolders) {
            if (depth < kMaxDepth && files < kMaxFiles) {
                library::Folder child;
                self(self, sub, child, depth + 1);
                if (!child.folders.empty() || !child.files.empty()) {
                    into.folders.push_back(std::move(child));
                }
            }
        }
        auto found = from.findChildFiles(juce::File::findFiles | juce::File::ignoreHiddenFiles, false, kAudio);
        found.sort();
        for (const auto& file : found) {
            if (files >= kMaxFiles) {
                break;
            }
            const auto info = backend_ != nullptr ? backend_->preview().inspect(toPath(file), 0)
                                                  : Result<SampleInfo>{Error{"sem motor"}};
            if (info.ok()) {
                into.files.push_back({file.getFileNameWithoutExtension().toStdString(), file.getFullPathName().toStdString(),
                                      info.value().seconds});
                ++files;
            }
        }
    };
    if (folder.isDirectory()) {
        read(read, folder, cached, 0);
    }
    cached.path = folder.getFullPathName().toStdString();
    return cached;
}

library::Folder Data::samplesRoot()
{
    library::Folder root;
    for (std::size_t i = 0; i < places_.size(); ++i) {
        const auto name = places_[i].name;
        if (name == juce::String::fromUTF8("Gravações") || name == "Downloads") {
            continue;  // só pelo lugar: não misturam com a biblioteca
        }
        const auto& folder = scan(places_[i].folder);
        if (name == "Biblioteca") {
            root.folders.insert(root.folders.end(), folder.folders.begin(), folder.folders.end());
            root.files.insert(root.files.end(), folder.files.begin(), folder.files.end());
        } else if (!folder.folders.empty() || !folder.files.empty()) {
            root.folders.push_back(folder);
        }
    }
    return root;
}

Row Data::sampleRow(const library::Line& line) const
{
    Row row;
    row.kind = line.folder ? Row::Kind::folder : Row::Kind::sample;
    row.name = utf(line.name);
    row.meta = line.folder ? juce::String{} : juce::String{library::clock(line.seconds)};
    row.key = line.path;
    row.icon = line.folder ? glyph::folder : glyph::sample;
    row.depth = line.depth;
    row.expandable = line.folder;
    row.open = line.open;
    row.file = juce::File{utf(line.path)};
    row.mark = mark(line.path);
    return row;
}

void Data::sampleRows(const View& view, const library::Folder& root, std::vector<Row>& out)
{
    library::Keep keep;
    if (!view.query.empty() || !view.tags.empty()) {
        keep = [&view](const library::File& file, const std::string& relative) {
            if (!matches(utf(file.name), view.query)) {
                return false;
            }
            return std::all_of(view.tags.begin(), view.tags.end(),
                               [&](const auto& tag) { return library::matchesTag(tag, relative, file.seconds); });
        };
    }
    for (const auto& line : library::lines(root, view.closed, keep)) {
        out.push_back(sampleRow(line));
    }
    // A contagem é a de todos os arquivos, mesmo dentro de pasta fechada.
    count_ = 0;
    for (const auto& line : library::lines(root, {}, keep)) {
        count_ += line.folder ? 0 : 1;
    }
}

std::vector<Row> Data::instrumentRows() const
{
    std::vector<Row> out;
    const auto known = backend_ != nullptr ? backend_->plugins().known() : std::vector<PluginDesc>{};
    for (const auto& group : instrumentGroups(known, {})) {
        for (const auto& item : group.items) {
            Row row;
            row.kind = Row::Kind::instrument;
            row.name = utf(item.name);
            row.meta = item.source == InstrumentSource::vst ? "VST3" : "Nativo";
            row.detail = item.source == InstrumentSource::vst ? juce::String{"Instrumento, VST3"}
                                                              : juce::String{"Do PlayRec, instrumento"};
            row.key = "inst:" + item.name;
            row.icon = instrumentGlyph(item);
            row.choice = item;
            row.mark = mark(row.key);
            out.push_back(std::move(row));
        }
    }
    return out;
}

std::vector<Row> Data::effectRows() const
{
    std::vector<Row> out;
    for (const auto& spec : fx::fxSpecs()) {
        Row row;
        row.kind = Row::Kind::effect;
        row.name = juce::String::fromUTF8(spec.title);
        row.meta = "Nativo";
        row.detail = "Do PlayRec, efeito";
        row.key = "fx:" + effectKindName(spec.kind);
        row.icon = effectGlyph(spec.kind);
        row.effect = spec.kind;
        row.mark = mark(row.key);
        out.push_back(std::move(row));
    }
    if (backend_ != nullptr) {
        for (const auto& plugin : backend_->plugins().known()) {
            if (plugin.instrument) {
                continue;
            }
            Row row;
            row.kind = Row::Kind::plugin;
            row.name = utf(plugin.name);
            row.meta = "VST3";
            row.detail = plugin.manufacturer.empty() ? juce::String{"Efeito, VST3"}
                                                     : utf(plugin.manufacturer) + ", efeito, VST3";
            row.key = "vst:" + plugin.name;
            row.icon = glyph::effect;
            row.identifier = plugin.identifier;
            row.mark = mark(row.key);
            out.push_back(std::move(row));
        }
    }
    return out;
}

// Grupos por tipo ou por fabricante, cada um com os plugins dentro.
std::vector<Row> Data::pluginRows(const View& view) const
{
    std::map<std::string, std::vector<Row>> groups;
    const auto known = backend_ != nullptr ? backend_->plugins().known() : std::vector<PluginDesc>{};
    for (const auto& plugin : known) {
        Row row;
        row.kind = Row::Kind::plugin;
        row.name = utf(plugin.name);
        if (!matches(row.name, view.query)) {
            continue;
        }
        const auto type = plugin.instrument ? std::string{"Instrumentos"} : library::effectGroup(plugin.category);
        const auto maker = plugin.manufacturer.empty() ? std::string{"Outros"} : plugin.manufacturer;
        row.key = (plugin.instrument ? "inst:" : "vst:") + plugin.name;
        row.detail = utf(maker) + (plugin.instrument ? ", instrumento, VST3" : ", efeito, VST3");
        row.icon = plugin.instrument ? glyph::instrument : glyph::effect;
        row.identifier = plugin.identifier;
        row.choice = {plugin.instrument ? InstrumentSource::vst : InstrumentSource::none, plugin.identifier, plugin.name};
        row.depth = 1;
        row.mark = mark(row.key);
        groups[view.byMaker ? maker : type].push_back(std::move(row));
    }
    std::vector<Row> out;
    for (auto& [title, items] : groups) {
        Row group;
        group.kind = Row::Kind::group;
        group.name = utf(title);
        group.meta = juce::String{static_cast<int>(items.size())};
        group.key = "grupo:" + title;
        group.expandable = true;
        group.open = view.closed.count(group.key) == 0 || !view.query.empty();
        const bool open = group.open;
        out.push_back(std::move(group));
        if (open) {
            byName(items);
            out.insert(out.end(), items.begin(), items.end());
        }
    }
    return out;
}

std::vector<Row> Data::clipRows() const
{
    std::vector<Row> out;
    if (backend_ == nullptr) {
        return out;
    }
    const auto clipList = backend_->clips().list();
    const auto trackList = backend_->tracks().list();
    if (!clipList.ok() || !trackList.ok()) {
        return out;
    }
    const auto project = backend_->project().path();
    const auto projectName = !backend_->project().isUntitled() && project.ok()
        ? fromPath(project.value()).getFileNameWithoutExtension()
        : juce::String::fromUTF8("Sem título");
    for (const auto& clip : clipList.value()) {
        const bool midi = std::any_of(trackList.value().begin(), trackList.value().end(), [&](const TrackInfo& t) {
            return t.id == clip.track && t.kind == TrackKind::midi;
        });
        Row row;
        row.kind = Row::Kind::clip;
        row.name = utf(clip.name);
        row.meta = juce::String{juce::jmax(1, juce::roundToInt(clip.length.value / 4.0))} + " comp.";
        row.detail = juce::String::fromUTF8(midi ? "MIDI" : "Áudio") + ", do projeto " + projectName;
        row.key = "clip:" + clip.name;
        row.icon = midi ? glyph::clip : glyph::sample;
        row.mark = mark(row.key);
        out.push_back(std::move(row));
    }
    return out;
}

// Os projetos (.prc e .tracktionedit) ao lado do projeto aberto, na pasta de projetos e nas pastas padrão anteriores.
std::vector<Row> Data::projectRows() const
{
    juce::Array<juce::File> folders{projectsFolder()};
    folders.addIfNotAlreadyThere(defaultProjectsFolder());
    folders.addIfNotAlreadyThere(legacyProjectsFolder());
    if (backend_ != nullptr && !backend_->project().isUntitled()) {
        if (const auto path = backend_->project().path(); path.ok()) {
            const auto file = fromPath(path.value());
            auto folder = file.getParentDirectory();
            if (folder.getFileName().equalsIgnoreCase(file.getFileNameWithoutExtension())) {
                folder = folder.getParentDirectory();  // <Nome>/<Nome>.prc: os irmãos ficam um nível acima
            }
            folders.addIfNotAlreadyThere(folder);
        }
    }
    juce::Array<juce::File> files;
    for (const auto& folder : folders) {
        // A própria pasta e um nível abaixo, onde cada projeto tem a sua.
        auto places = folder.findChildFiles(juce::File::findDirectories, false);
        places.insert(0, folder);
        for (const auto& place : places) {
            for (const auto& file : place.findChildFiles(juce::File::findFiles, false, "*.prc;*.tracktionedit")) {
                files.addIfNotAlreadyThere(file);
            }
        }
    }
    std::sort(files.begin(), files.end(), [](const juce::File& a, const juce::File& b) {
        return a.getLastModificationTime() > b.getLastModificationTime();
    });
    std::vector<Row> out;
    for (const auto& file : files) {
        Row row;
        row.kind = Row::Kind::project;
        row.name = file.getFileNameWithoutExtension();
        row.meta = dateOf(file.getLastModificationTime());
        row.detail = file.getParentDirectory().getFullPathName();
        row.key = file.getFullPathName().toStdString();
        row.icon = glyph::project;
        row.file = file;
        row.mark = mark(row.key);
        out.push_back(std::move(row));
    }
    return out;
}

std::vector<Row> Data::rows(const View& view)
{
    std::vector<Row> out;
    count_ = 0;
    const auto filtered = [&view](std::vector<Row> in) {
        in.erase(std::remove_if(in.begin(), in.end(), [&](const Row& row) { return !matches(row.name, view.query); }), in.end());
        return in;
    };
    switch (view.category) {
        case samples: sampleRows(view, samplesRoot(), out); return out;
        case place:
            if (view.place >= 0 && view.place < static_cast<int>(places_.size())) {
                const auto& folder = places_[static_cast<std::size_t>(view.place)].folder;
                sampleRows(view, scan(folder), out);
                const auto plugins = pluginFileRows(folder, view.query);
                out.insert(out.end(), plugins.begin(), plugins.end());
                count_ += static_cast<int>(std::count_if(plugins.begin(), plugins.end(),
                                                         [](const Row& r) { return r.kind == Row::Kind::plugin; }));
            }
            return out;
        case instruments:
            out = filtered(instrumentRows());
            byName(out);
            break;
        case effects:
            out = filtered(effectRows());
            byName(out);
            break;
        case plugins:
            out = pluginRows(view);
            count_ = static_cast<int>(std::count_if(out.begin(), out.end(), [](const Row& r) { return r.kind != Row::Kind::group; }));
            return out;
        case clips: out = filtered(clipRows()); break;
        case projects: out = filtered(projectRows()); break;
        case all:
        case collection: {
            for (auto&& list : {instrumentRows(), effectRows(), clipRows(), projectRows()}) {
                out.insert(out.end(), list.begin(), list.end());
            }
            for (const auto& line : library::lines(samplesRoot(), {})) {
                if (!line.folder) {
                    out.push_back(sampleRow(line));
                }
            }
            for (auto& row : out) {
                row.depth = 0;
                // nas listas misturadas a coluna da direita diz o tipo
                switch (row.kind) {
                    case Row::Kind::instrument: row.meta = "Instrumento"; break;
                    case Row::Kind::effect:
                    case Row::Kind::plugin: row.meta = "Efeito"; break;
                    case Row::Kind::clip: row.meta = "Clipe"; break;
                    case Row::Kind::project: row.meta = "Projeto"; break;
                    default: row.meta = "Sample"; break;
                }
            }
            out = filtered(std::move(out));
            if (view.category == collection) {
                out.erase(std::remove_if(out.begin(), out.end(),
                                         [&](const Row& row) {
                                             return view.colour == 0 ? !row.mark.favourite : row.mark.colour != view.colour;
                                         }),
                          out.end());
            }
            byName(out);
            break;
        }
        default: break;
    }
    count_ = static_cast<int>(out.size());
    return out;
}
}  // namespace daw::ui::nav
