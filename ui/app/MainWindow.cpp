#include "ui/app/MainWindow.h"

#include "ui/theme/ThemeStore.h"

#include <algorithm>

namespace daw::ui {
namespace {
constexpr int kDefaultWidth = 1920;
constexpr int kDefaultHeight = 1080;
constexpr int kMinWidth = 1280;
constexpr int kMinHeight = 720;
}  // namespace

MainWindow::MainWindow(Backend& backend)
    : DocumentWindow("PlayRec DAW", token("fundo"), 0, true)
{
    setUsingNativeTitleBar(false);
    setTitleBarHeight(0);
    setResizable(true, true);
    setResizeLimits(kMinWidth, kMinHeight, 7680, 4320);

    auto* view = new MainView(backend);
    view_ = view;
    view->onQuitAllowed = [] { juce::JUCEApplicationBase::quit(); };
    setContentOwned(view, true);

    if (const auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()) {
        const auto area = display->userArea;
        setBounds(area.withSizeKeepingCentre(std::min(kDefaultWidth, area.getWidth()), std::min(kDefaultHeight, area.getHeight())));
    } else {
        setSize(kDefaultWidth, kDefaultHeight);
    }
    view->start();
}

void MainWindow::closeButtonPressed()
{
    requestQuit();
}

void MainWindow::requestQuit()
{
    if (view_ != nullptr) {
        view_->requestQuit();
    }
}
}  // namespace daw::ui
