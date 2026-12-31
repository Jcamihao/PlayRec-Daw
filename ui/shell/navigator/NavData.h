#pragma once

#include "core/Effect.h"
#include "core/InstrumentChoice.h"
#include "core/Library.h"
#include "ui/shell/navigator/NavDraw.h"

#include <juce_core/juce_core.h>

#include <filesystem>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace daw {
class Backend;
}

namespace daw::ui::nav {
enum Category { all = 0, plugins, instruments, effects, timbres, samples, clips, projects, place, collection };

struct Row {
    enum class Kind { folder, sample, instrument, effect, plugin, clip, project, group };
    Kind kind = Kind::sample;
    juce::String name;
    juce::String meta;
    juce::String detail;  // texto do cartão do rodapé
    std::string key;      // favoritos e marcadores; pasta: o caminho
    Glyph icon{glyph::sample};
    int depth = 0;
    bool expandable = false;
    bool open = false;
    library::Mark mark;
    InstrumentChoice choice;           // instrument
    std::optional<EffectKind> effect;  // efeito nativo
    std::string identifier;            // plugin VST
    juce::File file;                   // sample e project
};

// O que o navegador está mostrando.
struct View {
    int category = samples;
    int place = 0;         // category == place
    int colour = 0;        // category == collection: 0 = favoritos
    bool byMaker = false;  // Plugins VST: agrupar por fabricante
    std::string query;
    std::set<std::string> tags;    // samples
    std::set<std::string> closed;  // pastas e grupos fechados
};

struct Place {
    juce::String name;
    juce::File folder;
};

// Junta o que cada categoria lista, a partir das portas e das pastas de áudio.
class Data {
public:
    Data();
    void connect(Backend& backend) { backend_ = &backend; }
    Backend* backend() const { return backend_; }

    std::vector<Row> rows(const View& view);
    int count() const { return count_; }  // itens do último rows(), sem as pastas
    const std::vector<Place>& places() const { return places_; }
    void addPlace(const juce::File& folder);
    void removePlace(int index);
    library::Mark mark(const std::string& key) const;
    void setMark(const std::string& key, library::Mark value);
    void forgetScan() { folders_.clear(); }
    std::vector<std::filesystem::path> userFolders() const;  // Lugares que o usuário adicionou
    std::vector<std::string> vst2Folders() const;            // desses, os que só têm .dll

private:
    const library::Folder& scan(const juce::File& folder);
    library::Folder samplesRoot();  // o conteúdo da biblioteca e das pastas adicionadas
    void save() const;
    void sampleRows(const View& view, const library::Folder& root, std::vector<Row>& out);
    Row sampleRow(const library::Line& line) const;
    std::vector<Row> instrumentRows() const;
    std::vector<Row> effectRows() const;
    std::vector<Row> pluginRows(const View& view) const;
    std::vector<Row> clipRows() const;
    std::vector<Row> pluginFileRows(const juce::File& folder, const std::string& query) const;
    std::vector<Row> projectRows() const;

    Backend* backend_ = nullptr;
    juce::File settingsFile_;
    library::Settings settings_;
    std::vector<Place> places_;
    std::map<juce::String, library::Folder> folders_;  // pastas já lidas
    int count_ = 0;
};
}  // namespace daw::ui::nav
