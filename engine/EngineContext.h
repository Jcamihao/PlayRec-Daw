#pragma once

#include "core/Status.h"
#include "core/ports/IChangeListener.h"
#include "engine/Conversions.h"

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

// Dono do motor e do Edit atual, compartilhado pelos adaptadores.
class EngineContext : private juce::ChangeListener {
public:
    EngineContext();
    ~EngineContext() override;

    tracktion::Engine& engine() { return engine_; }

    // Executa a operação no Edit atual; sem projeto aberto devolve erro.
    template <class Operation>
    auto withEdit(Operation&& operation) const -> std::invoke_result_t<Operation, tracktion::Edit&>
    {
        if (edit_ == nullptr) {
            return Error{"nenhum projeto aberto"};
        }
        return operation(*edit_);
    }

    // Troca o Edit atual; nullptr fecha o projeto.
    void replaceEdit(std::unique_ptr<tracktion::Edit> edit);

    // Toda operação que altera o projeto chama um dos dois.
    void beginChange(tracktion::Edit& edit);  // nova transação de undo + markChanged
    void markChanged() { changed_ = true; }
    void markSaved() { changed_ = false; }
    bool hasUnsavedChanges() const;

    juce::File file() const { return file_; }
    void setFile(juce::File file) { file_ = std::move(file); }

    // Pasta de rascunho do projeto sem título (vazia se o projeto tem arquivo do usuário).
    juce::File draft() const { return draft_; }
    void setDraft(juce::File folder) { draft_ = std::move(folder); }
    // O rascunho já foi copiado para o projeto salvo: apaga quando o Edit fechar.
    void retireDraft();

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
    juce::File file_;  // arquivo do projeto aberto (vazio sem projeto)
    juce::File draft_;
    juce::File retired_;
    bool changed_ = false;  // o flag do Tracktion é zerado por timer logo após carregar
    std::vector<IChangeListener*> listeners_;
    tracktion::Engine engine_;
    std::unique_ptr<tracktion::Edit> edit_;  // depois de engine_: destruído antes
};
}  // namespace daw
