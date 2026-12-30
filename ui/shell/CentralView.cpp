#include "ui/shell/CentralView.h"

#include "ui/theme/Fonts.h"
#include "ui/theme/ThemeStore.h"

namespace daw::ui {
CentralView::CentralView(Backend& backend) : timeline_(backend), session_(backend)
{
    addChildComponent(timeline_);
    addChildComponent(session_);
}

void CentralView::setView(const juce::String& viewName, bool projectOpen)
{
    viewName_ = viewName;
    projectOpen_ = projectOpen;
    const bool showTimeline = projectOpen && viewName == "Timeline";
    const bool showSession = projectOpen && viewName == "Session";
    timeline_.setVisible(showTimeline);
    session_.setVisible(showSession);
    if (showTimeline) {
        timeline_.refresh();
    }
    if (showSession) {
        session_.refresh();
    }
    repaint();
}

void CentralView::resized()
{
    timeline_.setBounds(getLocalBounds());
    session_.setBounds(getLocalBounds());
}

void CentralView::paint(juce::Graphics& g)
{
    g.fillAll(token("fundo"));
    if (timeline_.isVisible() || session_.isVisible()) {
        return;
    }
    const auto area = getLocalBounds();
    g.setColour(token("texto-apoio"));
    g.setFont(fonts::text(16.0f, 600));
    g.drawText(viewName_, area.withTrimmedBottom(area.getHeight() / 2).toFloat(), juce::Justification::centredBottom, false);
    if (!projectOpen_) {
        g.setColour(token("texto-desabilitado"));
        g.setFont(fonts::text(13.0f, 400));
        g.drawText("Crie um projeto (Ctrl+N) ou abra um existente (Ctrl+O)",
                   area.withTrimmedTop(area.getHeight() / 2).toFloat(), juce::Justification::centredTop, false);
    }
}
}  // namespace daw::ui
