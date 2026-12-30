#pragma once

#include "ui/session/SessionView.h"
#include "ui/timeline/TimelineView.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace daw {
class Backend;
}

namespace daw::ui {
// Área central: a timeline ou a Session conforme a vista e há projeto; senão, o nome da vista.
class CentralView : public juce::Component {
public:
    explicit CentralView(Backend& backend);

    void setView(const juce::String& viewName, bool projectOpen);
    TimelineView& timeline() { return timeline_; }
    SessionView& session() { return session_; }
    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    TimelineView timeline_;
    SessionView session_;
    juce::String viewName_;
    bool projectOpen_ = false;
};
}  // namespace daw::ui
