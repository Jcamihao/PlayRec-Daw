#pragma once

#include "core/Status.h"
#include <tracktion_engine/tracktion_engine.h>

#include <filesystem>
#include <string>

// Interno ao engine/: não incluir de app/.
namespace daw {
inline Status success()
{
    return Status{std::monostate{}};
}

inline juce::String toJuceString(const std::string& utf8)
{
    return juce::String::fromUTF8(utf8.data(), static_cast<int>(utf8.size()));
}

inline std::string toUtf8(const juce::String& text)
{
    return text.toStdString();
}

inline juce::File toJuceFile(const std::filesystem::path& path)
{
    const auto utf8 = std::filesystem::absolute(path).u8string();
    return juce::File{juce::String::fromUTF8(utf8.data(), static_cast<int>(utf8.size()))};
}
}  // namespace daw
