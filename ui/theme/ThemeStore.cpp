#include "ui/theme/ThemeStore.h"

#include "ui/options/PreferencesStore.h"

namespace daw::ui {
namespace {
juce::PropertiesFile::Options settingsOptions()
{
    juce::PropertiesFile::Options options;
    options.applicationName = "PlayRec DAW";
    options.folderName = "PlayRec DAW";
    options.filenameSuffix = ".settings";
    options.osxLibrarySubFolder = "Application Support";
    options.storageFormat = juce::PropertiesFile::storeAsXML;
    return options;
}

const std::vector<juce::String>& themeIds()
{
    static const std::vector<juce::String> ids{"mercurio", "espaco", "realeza", "marinho", "royal"};
    return ids;
}
}  // namespace

ThemeStore& ThemeStore::instance()
{
    static ThemeStore store;
    return store;
}

ThemeStore::ThemeStore() : settings_(settingsOptions())
{
    for (const auto& id : themeIds()) {
        themes_.push_back(Theme::load(id));
    }
}

juce::String ThemeStore::description(const juce::String& id)
{
    if (id == "mercurio") return juce::String::fromUTF8("Cinza claro, preto e laranja");
    if (id == "espaco") return "Preto, branco e laranja";
    if (id == "realeza") return "Roxo, branco e ouro";
    if (id == "marinho") return "Azul, branco e pera neon";
    return "Preto, branco e azul";
}

bool ThemeStore::animationsEnabled() const
{
    return animationsChosen() && !(preferences().followWindows && windowsReducesAnimations());
}

bool ThemeStore::animationsChosen() const
{
    return settings_.getBoolValue("animacao", true);
}

void ThemeStore::setAnimationsEnabled(bool enabled)
{
    settings_.setValue("animacao", enabled);
    settings_.saveIfNeeded();
}

int ThemeStore::layoutWidth(const juce::String& key, int fallback) const
{
    return settings_.getIntValue(key, fallback);
}

void ThemeStore::setLayoutWidth(const juce::String& key, int width)
{
    settings_.setValue(key, width);
}

void ThemeStore::saveSettings()
{
    settings_.saveIfNeeded();
}

void ThemeStore::select(const juce::String& id, bool persist)
{
    for (size_t i = 0; i < themes_.size(); ++i) {
        if (themes_[i].id() == id && static_cast<int>(i) != currentIndex_) {
            currentIndex_ = static_cast<int>(i);
            if (persist) {
                settings_.setValue("tema", id);
                settings_.saveIfNeeded();
            }
            sendChangeMessage();
            return;
        }
    }
}

void ThemeStore::loadSaved()
{
    // O tema Prata virou Mercúrio (mesmas cores): quem o tinha salvo passa para o nome novo.
    if (settings_.getValue("tema") == "prata") {
        settings_.setValue("tema", "mercurio");
        settings_.saveIfNeeded();
    }
    select(settings_.getValue("tema", "mercurio"), false);
}

juce::Colour token(const juce::String& name)
{
    const auto& theme = ThemeStore::instance().current();
    const auto colour = theme.colour(name);
    // "Força da grade": as linhas de grade se aproximam do fundo.
    if (name.startsWith("grade") && preferences().gridStrength < 100) {
        return theme.colour("fundo").interpolatedWith(colour, static_cast<float>(preferences().gridStrength) / 100.0f);
    }
    return colour;
}
}  // namespace daw::ui
