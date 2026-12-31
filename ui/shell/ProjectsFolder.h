#pragma once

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

// A escolhida no instalador (pasta-projetos.txt ao lado do executável) ou Documentos/PlayRec DAW.
inline juce::File projectsFolder()
{
    const auto file = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getSiblingFile("pasta-projetos.txt");
    const auto chosen = file.loadFileAsString().trim();  // o JUCE descarta o BOM
    return juce::File::isAbsolutePath(chosen) ? juce::File{chosen} : defaultProjectsFolder();
}
}  // namespace daw::ui
