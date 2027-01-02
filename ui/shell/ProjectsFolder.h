#pragma once

#include "ui/options/PreferencesStore.h"

#include <juce_core/juce_core.h>

namespace daw::ui {
inline juce::File defaultProjectsFolder()
{
    return juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("PlayRec DAW");
}

// Onde ficavam os projetos antes do instalador: o navegador continua listando.
inline juce::File legacyProjectsFolder()
{
    return juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("PlayRec");
}

// A escolhida nas Opções; sem ela, a do instalador (pasta-projetos.txt ao lado do executável) ou
// Documentos/PlayRec DAW.
inline juce::File projectsFolder()
{
    if (const auto own = juce::String::fromUTF8(preferences().projectsFolder.c_str());
        juce::File::isAbsolutePath(own)) {
        return juce::File{own};
    }
    const auto file = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getSiblingFile("pasta-projetos.txt");
    const auto chosen = file.loadFileAsString().trim();  // o JUCE descarta o BOM
    return juce::File::isAbsolutePath(chosen) ? juce::File{chosen} : defaultProjectsFolder();
}

// Pasta "Biblioteca" do navegador: a das Opções ou Documentos/PlayRec/Samples (DAW_LIBRARY_DIR nos testes).
inline juce::File libraryFolder()
{
    for (const auto& text : {juce::SystemStats::getEnvironmentVariable("DAW_LIBRARY_DIR", {}),
                             juce::String::fromUTF8(preferences().libraryFolder.c_str())}) {
        if (juce::File::isAbsolutePath(text)) {
            return juce::File{text};
        }
    }
    return legacyProjectsFolder().getChildFile("Samples");
}
}  // namespace daw::ui
