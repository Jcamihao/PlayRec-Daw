#include "engine/PluginWindow.h"

#include <utility>

namespace daw {
namespace {
class PluginWindow : public juce::DocumentWindow {
public:
    PluginWindow(tracktion::Plugin& plugin, std::unique_ptr<tracktion::Plugin::EditorComponent> editor)
        : juce::DocumentWindow(plugin.getName(), juce::Colours::black, juce::DocumentWindow::closeButton),
          plugin_(plugin)
    {
        setUsingNativeTitleBar(true);
        const bool resizable = editor->allowWindowResizing();
        setContentOwned(editor.release(), true);
        setResizable(resizable, false);
        setTopLeftPosition(plugin.windowState->choosePositionForPluginWindow());
    }

    // Destrói este objeto.
    void closeButtonPressed() override { plugin_.windowState->closeWindowExplicitly(); }

private:
    tracktion::Plugin& plugin_;
};
}  // namespace

std::unique_ptr<juce::Component> makePluginWindow(tracktion::PluginWindowState& state)
{
    auto* pluginState = dynamic_cast<tracktion::Plugin::WindowState*>(&state);
    if (pluginState == nullptr) {
        return {};
    }
    auto editor = pluginState->plugin.createEditor();
    if (editor == nullptr) {
        return {};
    }
    return std::make_unique<PluginWindow>(pluginState->plugin, std::move(editor));
}
}  // namespace daw
