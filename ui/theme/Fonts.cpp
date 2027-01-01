#include "ui/theme/Fonts.h"

#include "ui/theme/Resources.h"

#include <map>
#include <string>

namespace daw::ui::fonts {
namespace {
juce::Typeface::Ptr typefaceFor(const char* fileName)
{
    static std::map<std::string, juce::Typeface::Ptr> cache;
    auto& slot = cache[fileName];
    if (slot == nullptr) {
        const auto [data, size] = resource(fileName);
        if (data != nullptr) {
            slot = juce::Typeface::createSystemTypefaceFor(data, static_cast<size_t>(size));
        }
    }
    return slot;
}

juce::Font make(juce::Typeface::Ptr typeface, float px)
{
    if (typeface == nullptr) {
        return juce::Font{juce::FontOptions{}.withPointHeight(px)};
    }
    return juce::Font{juce::FontOptions{typeface}.withPointHeight(px)};
}
}  // namespace

juce::Font text(float px, int weight)
{
    const char* file = weight >= 700 ? "IBMPlexSans-Bold.ttf"
                     : weight >= 600 ? "IBMPlexSans-SemiBold.ttf"
                     : weight >= 500 ? "IBMPlexSans-Medium.ttf"
                                     : "IBMPlexSans-Regular.ttf";
    return make(typefaceFor(file), px);
}

juce::Font number(float px, int weight)
{
    return text(px * 0.8f, weight);
}

juce::Font display(float px)
{
    return make(typefaceFor("Doto-Black.ttf"), px * 1.2f);
}

juce::Font title(float px)
{
    // Instância estática gerada de Archivo[wdth,wght] (wdth 120, wght 800): o JUCE não aplica eixos variáveis.
    return make(typefaceFor("Archivo-ExtraBold-W120.ttf"), px * 0.9f).withExtraKerningFactor(-0.02f);
}
}  // namespace daw::ui::fonts
