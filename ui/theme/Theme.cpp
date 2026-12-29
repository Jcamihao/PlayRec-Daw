#include "ui/theme/Theme.h"

#include "ui/theme/Resources.h"

namespace daw::ui {
namespace {
juce::Colour parseArgb(const juce::String& hex)
{
    return juce::Colour{static_cast<juce::uint32>(hex.getHexValue64())};
}
}  // namespace

Theme Theme::load(const juce::String& id)
{
    Theme theme;
    theme.id_ = id;
    const auto [data, size] = resource(("tema-" + id + ".json").toRawUTF8());
    if (data == nullptr) {
        return theme;
    }
    const auto json = juce::JSON::parse(juce::String::createStringFromData(data, size));
    theme.name_ = json["nome"].toString();
    if (const auto* colours = json["cores"].getDynamicObject()) {
        for (const auto& property : colours->getProperties()) {
            theme.colours_[property.name.toString().toStdString()] = parseArgb(property.value.toString());
        }
    }
    return theme;
}

juce::Colour Theme::colour(const juce::String& token) const
{
    const auto found = colours_.find(token.toStdString());
    return found != colours_.end() ? found->second : juce::Colours::magenta;
}
}  // namespace daw::ui
