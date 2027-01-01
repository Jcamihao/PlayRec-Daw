#include "engine/FolderIcon.h"

#if JUCE_WINDOWS
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shlobj.h>
#endif

namespace daw {
void markProjectFolder(const juce::File& folder)
{
#if JUCE_WINDOWS
    const auto app = juce::File::getSpecialLocation(juce::File::currentExecutableFile);
    if (!app.getFileName().startsWithIgnoreCase("PlayRecDAW")) {
        return;  // console e testes não marcam pastas
    }
    const auto ini = folder.getChildFile("desktop.ini");
    const auto path = ini.getFullPathName();
    if (ini.existsAsFile() && !ini.loadFileAsString().containsIgnoreCase("PlayRecDAW")) {
        return;  // a pessoa já personalizou esta pasta
    }
    SetFileAttributesW(path.toWideCharPointer(), FILE_ATTRIBUTE_NORMAL);
    const auto text = "[.ShellClassInfo]\r\nIconResource=" + app.getFullPathName() + ",0\r\n";
    if (!ini.replaceWithText(text, true, true)) {  // UTF-16: o caminho pode ter acento
        return;
    }
    SetFileAttributesW(path.toWideCharPointer(), FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM);
    folder.setReadOnly(true);  // numa pasta, só avisa o Explorer para ler o desktop.ini
    SHChangeNotify(SHCNE_UPDATEDIR, SHCNF_PATHW, folder.getFullPathName().toWideCharPointer(), nullptr);
#else
    juce::ignoreUnused(folder);
#endif
}
}  // namespace daw
