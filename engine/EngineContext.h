#pragma once

#include "core/Status.h"
#include "core/ports/IChangeListener.h"
#include "engine/Conversions.h"

#include <functional>
#include <memory>
#include <string>
#include <type_traits>
#include <vector>

// Interno ao engine/: não incluir de app/.
namespace daw {
// Operações que perderiam os clipes em gravação (criados só no stop) chamam antes.
inline Status checkNotRecording(tracktion::Edit& edit)
{
    if (edit.getTransport().isRecording()) {
        return Error{"pare a gravação antes (stop)"};
    }
    return success();
}

// Atualiza o monitor de entrada das faixas (engine/TracktionMonitor.cpp).
void syncMonitors(tracktion::Edit& edit);
// Referências a arquivo sempre absolutas na memória (engine/ProjectFiles.h).
void absolutizeReferences(tracktion::Edit& edit);

// Dono do motor e do Edit atual, compartilhado pelos adaptadores.
class EngineContext : private juce::ChangeListener {
public:
    // openAudio = false: não inicializa nenhum dispositivo (snapshot e testes; o export continua funcionando).
    explicit EngineContext(bool openAudio = true);
    ~EngineContext() override;

    tracktion::Engine& engine() { return engine_; }

    // Executa a operação no Edit atual; sem projeto aberto devolve erro.
    template <class Operation>
    auto withEdit(Operation&& operation) const -> std::invoke_result_t<Operation, tracktion::Edit&>
    {
        if (edit_ == nullptr) {
            return Error{"nenhum projeto aberto"};
        }
        const auto serial = changeSerial_;
        auto result = operation(*edit_);
        // Toda mudança de projeto passa por beginChange; leituras (níveis, transporte) não custam nada aqui.
        if (edit_ != nullptr && changeSerial_ != serial) {
            absolutizeReferences(*edit_);  // o Tracktion insere clipes com caminho relativo
            syncMonitors(*edit_);
        }
        return result;
    }

    // Troca o Edit atual; nullptr fecha o projeto.
    void replaceEdit(std::unique_ptr<tracktion::Edit> edit);

    // Chamado antes de o Edit atual ser destruído: quem segura referências para ele solta aqui.
    std::function<void()> beforeClose;

    // Sobe a cada troca ou fechamento do projeto: trabalho em segundo plano confere se o Edit é o mesmo.
    unsigned long long generation() const { return generation_; }

    // Toda operação que altera o projeto chama um dos dois.
    void beginChange(tracktion::Edit& edit);  // nova transação de undo + markChanged
    void markChanged() { changed_ = true; }
    void markSaved() { changed_ = false; }
    bool hasUnsavedChanges() const;

    // Fade curto nas bordas do áudio novo (preferência do app).
    bool edgeFade() const { return edgeFade_; }
    void setEdgeFade(bool enabled) { edgeFade_ = enabled; }

    juce::File file() const { return file_; }
    void setFile(juce::File file) { file_ = std::move(file); }

    // Pasta de rascunho do projeto sem título (vazia se o projeto tem arquivo do usuário).
    juce::File draft() const { return draft_; }
    void setDraft(juce::File folder) { draft_ = std::move(folder); }
    // O rascunho já foi copiado para o projeto salvo: apaga quando o Edit fechar.
    void retireDraft();
    juce::File retiredDraft() const { return retired_; }

    // Último aviso do motor desde a chamada anterior (vazio se não houve).
    std::string takeWarning();

    void addListener(IChangeListener& listener);
    void removeListener(IChangeListener& listener);
    void notifyListeners();  // só para alteração fora do UndoManager

private:
    void changeListenerCallback(juce::ChangeBroadcaster*) override;
    void closeEdit();
    void cleanDrafts(bool hadChanges);

    std::string warning_;
    bool edgeFade_ = false;
    juce::File file_;  // arquivo do projeto aberto (vazio sem projeto)
    juce::File draft_;
    juce::File retired_;
    unsigned long long generation_ = 0;
    bool changed_ = false;  // o flag do Tracktion é zerado por timer logo após carregar
    unsigned long long changeSerial_ = 0;  // sobe a cada beginChange: withEdit só sincroniza o monitor se houve mudança
    std::vector<IChangeListener*> listeners_;
    tracktion::Engine engine_;
    std::unique_ptr<tracktion::Edit> edit_;  // depois de engine_: destruído antes
};
}  // namespace daw
