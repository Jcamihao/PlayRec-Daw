#include "ui/options/PreferencesStore.h"

#include "ui/theme/ThemeStore.h"

#if JUCE_WINDOWS
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

namespace daw::ui {
bool windowsReducesAnimations()
{
#if JUCE_WINDOWS
    BOOL enabled = TRUE;
    return SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &enabled, 0) != 0 && enabled == FALSE;
#else
    return false;
#endif
}

PreferencesStore& PreferencesStore::instance()
{
    static PreferencesStore store;
    return store;
}

PreferencesStore::PreferencesStore()
    : current_(loadPreferences([](const char* key) -> std::optional<std::string> {
          const auto& settings = ThemeStore::instance().settings();
          if (!settings.containsKey(key)) {
              return std::nullopt;
          }
          return settings.getValue(key).toStdString();
      }))
{
}

void PreferencesStore::update(const std::function<void(Preferences&)>& change)
{
    change(current_);
    auto& settings = ThemeStore::instance().settings();
    savePreferences(current_, [&settings](const char* key, const std::string& value) {
        settings.setValue(key, juce::String::fromUTF8(value.c_str()));
    });
    settings.saveIfNeeded();
    sendChangeMessage();
}
}  // namespace daw::ui
