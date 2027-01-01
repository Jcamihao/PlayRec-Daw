#include "ui/app/MainWindow.h"

#include "ui/shell/FitView.h"
#include "ui/theme/ThemeStore.h"

#include <algorithm>

namespace daw::ui {
namespace {
constexpr int kDefaultWidth = 1920;
constexpr int kDefaultHeight = 1080;
// Abaixo de 1280x720 a tela encolhe por igual (FitView); este é o piso da janela.
constexpr int kMinWidth = 960;
constexpr int kMinHeight = 540;
}  // namespace

MainWindow::MainWindow(Backend& backend)
    : DocumentWindow("PlayRec DAW", token("fundo"), 0, true)
{
    setUsingNativeTitleBar(false);
    setTitleBarHeight(0);
    setResizable(true, false);  // redimensiona pela borda, sem o canto riscado

    auto* fit = new FitView(backend);
    view_ = &fit->view();
    view_->onQuitAllowed = [] { juce::JUCEApplicationBase::quit(); };
    setContentOwned(fit, false);

    if (const auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()) {
        const auto area = display->userArea;  // lógica: já descontada a escala do Windows e a barra de tarefas
        setResizeLimits(std::min(kMinWidth, area.getWidth()), std::min(kMinHeight, area.getHeight()), 7680, 4320);
        setBounds(area.withSizeKeepingCentre(std::min(kDefaultWidth, area.getWidth()), std::min(kDefaultHeight, area.getHeight())));
    } else {
        setResizeLimits(kMinWidth, kMinHeight, 7680, 4320);
        setSize(kDefaultWidth, kDefaultHeight);
    }
    view_->start();
}

void MainWindow::checkForUpdates()
{
    view_->checkForUpdates(false);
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
