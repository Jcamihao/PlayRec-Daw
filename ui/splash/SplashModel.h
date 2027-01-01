#pragma once

#include <string>

// Regras da tela de inicialização (mockup FolhaAbertura). Sem JUCE.
namespace daw::ui::splash {
enum class Stage { audio, midi, plugins, project };

inline std::string stageText(Stage stage, const std::string& projectName)
{
    switch (stage) {
    case Stage::audio: return "Abrindo o áudio...";
    case Stage::midi: return "Ligando as portas MIDI...";
    case Stage::plugins: return "Lendo os plugins...";
    case Stage::project: break;
    }
    return projectName.empty() ? "Preparando um projeto vazio..." : "Abrindo " + projectName + "...";
}

inline const char* noAudioWarning = "Interface de áudio não encontrada, abrindo sem som";

// Fica 1 s para não piscar; com aviso, 2,5 s. Uma pergunta na tela encerra na hora.
inline bool shouldClose(int elapsedMs, bool windowReady, bool warning, bool asking)
{
    return asking || (windowReady && elapsedMs >= (warning ? 2500 : 1000));
}
}  // namespace daw::ui::splash
