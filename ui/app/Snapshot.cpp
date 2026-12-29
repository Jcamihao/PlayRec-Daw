#include "ui/app/Snapshot.h"

#include "engine/Backend.h"
#include "ui/shell/MainView.h"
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
        MainView view(backend);
        view.setBounds(0, 0, shot.width, shot.height);
        view.setVisible(true);
        view.applyPreview(shot.preview);
        const auto image = view.createComponentSnapshot(view.getLocalBounds(), false);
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
