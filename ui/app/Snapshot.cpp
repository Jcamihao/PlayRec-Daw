#include "ui/app/Snapshot.h"

#include "engine/Backend.h"
#include "ui/shell/FitView.h"
#include "ui/theme/ThemeStore.h"

#include <filesystem>
#include <iostream>
#include <vector>

namespace daw::ui {
namespace {
struct Shot {
    juce::String theme;
    int width;
    int height;
    Preview preview;
    juce::String name;
    int navigator = -1;  // -1: o padrão do tamanho; 0 recolhido; 1 aberto
};

std::filesystem::path toPath(const juce::File& file)
{
    const auto utf8 = file.getFullPathName().toStdString();
    return std::filesystem::path{std::u8string{utf8.begin(), utf8.end()}};
}

std::vector<Shot> shotList()
{
    const std::vector<juce::String> themes{"espaco", "realeza", "marinho", "royal"};
    const std::vector<std::pair<int, int>> sizes{{1920, 1080}, {1280, 720}};
    std::vector<Shot> shots;
    for (const auto& theme : themes) {
        for (const auto& [width, height] : sizes) {
            shots.push_back({theme, width, height, Preview::none,
                             "tema-" + theme + "-" + juce::String{width} + "x" + juce::String{height}});
        }
    }
    const std::vector<std::pair<Preview, juce::String>> dialogs{
        {Preview::menu, "menu-projeto"}, {Preview::unsaved, "nao-salvo"}, {Preview::devices, "audio-midi"},
        {Preview::theme, "seletor-tema"}, {Preview::exporting, "exportando"}, {Preview::error, "erro"},
        {Preview::noInput, "sem-entrada"}};
    for (const auto& [preview, name] : dialogs) {
        shots.push_back({"espaco", 1920, 1080, preview, "dialogo-" + name});
    }
    // Resoluções e escalas do Windows (tamanhos lógicos: 1920x1080 a 125/150/200% = 1536x864, 1280x720, 960x540).
    const std::vector<std::pair<int, int>> screens{{960, 540}, {1024, 600}, {1280, 720}, {1366, 768}, {1536, 864},
        {1600, 900}, {1920, 1080}, {2560, 1440}, {2560, 1080}, {3840, 2160}};
    for (const auto& [width, height] : screens) {
        const auto size = juce::String{width} + "x" + juce::String{height};
        shots.push_back({"espaco", width, height, Preview::none, "tela-" + size + "-aberto", 1});
        shots.push_back({"espaco", width, height, Preview::none, "tela-" + size + "-recolhido", 0});
        shots.push_back({"espaco", width, height, Preview::none, "tela-" + size + "-padrao"});
    }
    shots.push_back({"espaco", 960, 540, Preview::devices, "tela-960x540-audio-midi"});
    return shots;
}
}  // namespace

int runSnapshot(const juce::File& outputDir)
{
    if (!outputDir.createDirectory().wasOk()) {
        std::cerr << juce::String::fromUTF8("snapshot: não consegui criar a pasta ") << outputDir.getFullPathName() << std::endl;
        return 1;
    }
    Backend backend;
    const auto project = outputDir.getChildFile(juce::String::fromUTF8("Estrada à noite.tracktionedit"));
    const auto opened = project.existsAsFile() ? backend.project().open(toPath(project))
                                              : backend.project().create(toPath(project));
    if (!opened.ok()) {
        std::cerr << "snapshot: " << opened.error().message << std::endl;
        return 1;
    }

    int written = 0;
    for (const auto& shot : shotList()) {
        ThemeStore::instance().select(shot.theme, false);
        FitView fit(backend);
        fit.setBounds(0, 0, shot.width, shot.height);
        fit.setVisible(true);
        if (shot.navigator >= 0) {
            fit.view().setNavigatorOpen(shot.navigator == 1);
        }
        fit.view().applyPreview(shot.preview);
        const auto image = fit.createComponentSnapshot(fit.getLocalBounds(), false);
        const auto file = outputDir.getChildFile(shot.name + ".png");
        juce::FileOutputStream stream{file};
        if (stream.openedOk()) {
            stream.setPosition(0);
            stream.truncate();
            juce::PNGImageFormat png;
            if (png.writeImageToStream(image, stream)) {
                ++written;
            }
        }
    }
    std::cout << "snapshot: " << written << " imagens em " << outputDir.getFullPathName() << std::endl;
    ThemeStore::instance().select("espaco", false);
    return written > 0 ? 0 : 1;
}
}  // namespace daw::ui
