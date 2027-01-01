#include "ui/widgets/Icons.h"

#include <string>

namespace daw::ui {
namespace {
struct IconSpec {
    int viewBox;
    float stroke;
    const char* body;  // "{C}" vira a cor do ícone
};

IconSpec specOf(Icon icon)
{
    switch (icon) {
        case Icon::nav: return {16, 1.6f, R"(<path d="M1.5 2.5h13v11h-13z"/><path d="M2 3h4.5v10H2z" fill="{C}" stroke="none"/>)"};
        case Icon::bottomPanel: return {16, 1.6f, R"(<path d="M1.5 2.5h13v11h-13z"/><path d="M2 9h12v4H2z" fill="{C}" stroke="none"/>)"};
        case Icon::sidePanel: return {16, 1.6f, R"(<path d="M1.5 2.5h13v11h-13z"/><path d="M9.5 3H14v10H9.5z" fill="{C}" stroke="none"/>)"};
        case Icon::metronome: return {16, 1.5f, R"(<path d="M5.5 2h4l2.5 12H3zM3.8 10.5h7.5M7.5 10.5 13 4"/>)"};
        case Icon::follow: return {16, 1.6f, R"(<path d="M4 2v12M7.5 8H14M11.3 5.3 14 8l-2.7 2.7"/><path d="M1.5 1.5h5L4 4.8z" fill="{C}" stroke="none"/>)"};
        case Icon::play: return {16, 1.6f, R"(<path d="M3 1.8v12.4a.8.8 0 0 0 1.2.7l10-6.2a.8.8 0 0 0 0-1.4l-10-6.2a.8.8 0 0 0-1.2.7z" fill="{C}" stroke="none"/>)"};
        case Icon::stop: return {14, 1.6f, R"(<rect x="1" y="1" width="12" height="12" rx="2" fill="{C}" stroke="none"/>)"};
        case Icon::rec: return {16, 1.6f, R"(<circle cx="8" cy="8" r="6" fill="{C}" stroke="none"/>)"};
        case Icon::loop: return {16, 1.6f, R"(<path d="M11 1.5 13.5 4 11 6.5M13.5 4H5a3 3 0 0 0-3 3v1M5 14.5 2.5 12 5 9.5M2.5 12H11a3 3 0 0 0 3-3V8"/>)"};
        case Icon::pen: return {14, 1.5f, R"(<path d="M2 12l.7-3L9.5 2.2l2.3 2.3L5 11.3z"/>)"};
        case Icon::keyboard: return {16, 1.6f, R"(<path d="M1.5 4h13v8.5h-13zM4.5 6.8v.01M7 6.8v.01M9.5 6.8v.01M12 6.8v.01M5 9.8h6"/>)"};
        case Icon::session: return {16, 0.0f, R"(<path d="M2.3 2.5h2.4v4H2.3zM2.3 9.5h2.4v4H2.3zM6.8 2.5h2.4v4H6.8zM6.8 9.5h2.4v4H6.8zM11.3 2.5h2.4v4h-2.4zM11.3 9.5h2.4v4h-2.4z" fill="{C}" stroke="none"/>)"};
        case Icon::nudgeBack: return {16, 1.6f, R"(<path d="M12 3 7 8l5 5M4 3v10"/>)"};
        case Icon::nudgeForward: return {16, 1.6f, R"(<path d="M4 3l5 5-5 5M12 3v10"/>)"};
        case Icon::scale: return {16, 1.6f, R"(<path d="M6.2 2.5v11M9.8 2.5v11M3 6h10M3 10h10"/>)"};
        case Icon::plus: return {16, 1.6f, R"(<path d="M8 3.5v9M3.5 8h9"/>)"};
        case Icon::automation: return {16, 1.6f, R"(<path d="M4.8 9.8 11 6.2"/><path d="M1.5 11a2 2 0 1 0 4 0a2 2 0 1 0-4 0M10.5 5a2 2 0 1 0 4 0a2 2 0 1 0-4 0" fill="{C}" stroke="none"/>)"};
        case Icon::backToAuto: return {16, 1.6f, R"(<path d="M13.5 8h-10M7 4.5 3.5 8 7 11.5"/>)"};
        case Icon::capture: return {16, 1.6f, R"(<path d="M2.5 5.5v-3h3M10.5 2.5h3v3M13.5 10.5v3h-3M5.5 13.5h-3v-3"/><path d="M6.3 8a1.7 1.7 0 1 0 3.4 0a1.7 1.7 0 1 0-3.4 0" fill="{C}" stroke="none"/>)"};
        case Icon::sessionRec: return {16, 1.6f, R"(<path d="M3.5 8a4.5 4.5 0 1 0 9 0a4.5 4.5 0 1 0-9 0"/>)"};
        case Icon::punchIn: return {16, 1.6f, R"(<path d="M2 11.5h5v-7h7"/>)"};
        case Icon::punchOut: return {16, 1.6f, R"(<path d="M2 4.5h7v7h5"/>)"};
        case Icon::timeline: return {16, 1.6f, R"(<path d="M2 3.5h7M6 8h8M3 12.5h5"/>)"};
        case Icon::chevron: return {10, 1.6f, R"(<path d="M2 3.5 5 6.5 8 3.5"/>)"};
        case Icon::check: return {12, 2.0f, R"(<path d="m2.5 6.3 2.5 2.5 4.7-5.3"/>)"};
        case Icon::warning: return {14, 1.6f, R"(<path d="M7 1.5 13 12.3H1zM7 5.6v3M7 10.5v.01"/>)"};
        case Icon::error: return {16, 1.7f, R"(<path d="M8 1.5a6.5 6.5 0 1 0 0 13 6.5 6.5 0 0 0 0-13zM8 4.8v4M8 11.3v.01"/>)"};
        case Icon::close: return {10, 1.6f, R"(<path d="M2 2 8 8M8 2 2 8"/>)"};
        case Icon::minimise: return {10, 1.3f, R"(<path d="M1 5h8"/>)"};
        case Icon::maximise: return {10, 1.3f, R"(<path d="M1.5 1.5h7v7h-7z"/>)"};
        case Icon::search: return {16, 1.8f, R"(<path d="M7 2.5a4.5 4.5 0 1 0 0 9 4.5 4.5 0 0 0 0-9zM10.5 10.5 14 14"/>)"};
        case Icon::collapse: return {16, 2.2f, R"(<path d="M8 3 3 8l5 5M13.5 3l-5 5 5 5"/>)"};
        case Icon::expand: return {16, 2.2f, R"(<path d="M8 3l5 5-5 5M2.5 3l5 5-5 5"/>)"};
        case Icon::star: return {16, 1.0f, R"(<path d="M8 1.5 10 6l4.8.5-3.6 3.2 1 4.8L8 12l-4.2 2.5 1-4.8L1.2 6.5 6 6z" fill="{C}" stroke="none"/>)"};
        case Icon::all: return {24, 1.7f, R"(<path d="M3.5 3.5h7v7h-7zM13.5 3.5h7v7h-7zM3.5 13.5h7v7h-7zM13.5 13.5h7v7h-7z"/>)"};
        case Icon::plug: return {24, 1.7f, R"(<path d="M9 2.500V8M15 2.500V8M5.500 8h13v4a6.500 6.500 0 0 1-13 0zM12 18.500V22"/>)"};
        case Icon::instrument: return {24, 1.7f, R"(<path d="M2 6h20v12H2zM7 13v5M12 13v5M17 13v5"/><path d="M5.700 6h2.600v7H5.700zM10.700 6h2.600v7h-2.600zM15.700 6h2.600v7h-2.600z" fill="{C}" stroke="none"/>)"};
        case Icon::effect: return {24, 1.7f, R"(<path d="M2 12h4.500l3-7.500 4.500 15 3-7.500H22"/>)"};
        case Icon::timbre: return {24, 1.7f, R"(<path d="M1.5 8h5v8h-5zM9.5 8h5v8h-5zM17.5 8h5v8h-5zM6.5 12h3M14.5 12h3"/>)"};
        case Icon::starLine: return {16, 1.0f, R"(<path d="M8 1.5 10 6l4.8.5-3.6 3.2 1 4.8L8 12l-4.2 2.5 1-4.8L1.2 6.5 6 6z"/>)"};
        case Icon::sample: return {24, 1.7f, R"(<path d="M3 11v2M7.500 7.500v9M12 3.500v17M16.500 7.500v9M21 11v2"/>)"};
        case Icon::clip: return {24, 1.7f, R"(<path d="M3 5.500h18v13H3zM7 10h4.500M12.500 14h4.500"/>)"};
        case Icon::file: return {24, 1.7f, R"(<path d="M5 2.500h9.500L19.500 7.500v14H5zM14 2.500V8h5.500"/>)"};
    }
    return {16, 1.6f, ""};
}
}  // namespace

void drawIcon(juce::Graphics& g, Icon icon, juce::Rectangle<float> area, juce::Colour colour)
{
    const auto spec = specOf(icon);
    std::string body{spec.body};
    const auto hex = "#" + colour.toDisplayString(false).toStdString();  // sem "#" o preenchimento sai preto
    for (auto at = body.find("{C}"); at != std::string::npos; at = body.find("{C}", at)) {
        body.replace(at, 3, hex);
    }
    const auto size = std::to_string(spec.viewBox);
    const auto stroke = juce::String{spec.stroke, 2}.toStdString();
    const std::string svg = "<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 " + size + " " + size +
                            "\" width=\"" + size + "\" height=\"" + size + "\" fill=\"none\" stroke=\"" + hex +
                            "\" stroke-width=\"" + stroke + "\" stroke-linecap=\"round\" stroke-linejoin=\"round\">" +
                            // moldura invisível: o desenho escala pelo viewBox, como no SVG do design, e não pelo traço
                            "<path d=\"M0 0H" + size + "V" + size + "H0Z\" fill=\"#000000\" fill-opacity=\"0\" stroke=\"none\"/>" + body + "</svg>";
    const auto xml = juce::XmlDocument::parse(juce::String{svg});
    if (xml == nullptr) {
        return;
    }
    if (const auto drawable = juce::Drawable::createFromSVG(*xml)) {
        drawable->drawWithin(g, area, juce::RectanglePlacement::centred, 1.0f);
    }
}
}  // namespace daw::ui
