#pragma once

#include "core/AudioExport.h"
#include "core/ports/IExporter.h"
#include "ui/widgets/KeyButton.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace daw {
class Backend;
}

namespace daw::ui {
// Janela "Exportar áudio" (design Exportar / FolhaExportar): ajustes, andamento e pronto.
class ExportWindow : public juce::Component, private juce::Timer {
public:
    static constexpr int kWidth = 620;

    struct Track {
        Id id;
        int number;  // o da timeline (grupos não contam)
        juce::String name;
    };

    // O que a janela precisa do projeto, lido ao abrir.
    struct Data {
        juce::String projectName;
        std::vector<Track> tracks;
        std::set<Id> marked;
        double endBeats = 0.0;
        double loopFrom = 0.0;
        double loopTo = 0.0;
        double tempo = 120.0;
        int sampleRate = 48000;
        juce::File folder;  // pasta padrão (Exportações do projeto)
        exporting::Settings settings;
    };
    static Data read(Backend& backend, const juce::String& projectName, const std::set<Id>& marked);

    // exporter nulo: só o desenho (snapshot).
    ExportWindow(Data data, IExporter* exporter);
    ~ExportWindow() override;

    std::function<void()> onClose;

    void fit(int maxHeight);  // altura do conteúdo, limitada à tela (o meio rola)
    void escape();            // Esc: fecha a lista, cancela a exportação ou fecha a janela
    void abort();             // cancela a exportação em andamento (projeto vai mudar ou fechar)

    // Estados do snapshot (mockups Exp*).
    enum class Preview { setup, originList, mp3, cd, choose, exists, tracks, running, done, failed };
    void applyPreview(Preview preview);

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    enum class Stage { setup, running, done };

    class Segmented;
    class Select;
    class Options;
    class Body;

    void timerCallback() override;
    void refresh();   // leva os ajustes para os controles e rearruma
    void changed();   // um ajuste mudou: some o erro anterior
    void openList(Select& select);
    void closeList();
    void chooseFolder();
    void startExport();
    void cancelExport();
    void finished(const ExportProgress& progress);

    double fromBeats() const;
    double toBeats() const;
    double seconds() const;
    exporting::Encoding encoding() const;
    juce::File folder() const;
    juce::String name() const;
    std::vector<ExportItem> items() const;
    int existing() const;
    juce::String status() const;
    bool ready() const;

    Data data_;
    exporting::Settings s_;
    IExporter* exporter_;
    Stage stage_ = Stage::setup;
    juce::String error_;
    std::optional<int> forcedExisting_;  // snapshot
    std::vector<ExportItem> running_;
    ExportProgress progress_;
    juce::uint32 startedAt_ = 0;

    std::unique_ptr<Body> body_;
    juce::Viewport viewport_;
    std::unique_ptr<juce::Component> catcher_;
    std::unique_ptr<Options> list_;
    std::unique_ptr<juce::FileChooser> chooser_;
    IconButton close_;
    KeyButton cancel_, export_, stop_, again_, reveal_, finish_;
};
}  // namespace daw::ui
