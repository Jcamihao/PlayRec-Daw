#pragma once

#include "core/TrackKind.h"
#include "ui/session/SessionGrid.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>

namespace daw {
class Backend;
}

namespace daw::ui {
// Botão de texto do cabeçalho da Session (classe tecla com fundo superfície-2).
class SessionKey : public juce::Button {
public:
    SessionKey(juce::String label, const char* fill, const char* ink, float textPx = 12.0f);
    void paintButton(juce::Graphics& g, bool isMouseOver, bool isButtonDown) override;
    int preferredWidth() const;

private:
    juce::String label_;
    const char* fill_;
    const char* ink_;
    float textPx_;
};

// Session (mockup Session.dc.html): barra com + Faixa, + Cena e contagem; a grade rola na área abaixo.
// O conteúdo vem das portas. Sem faixas, aparece o convite do mockup "vazio".
class SessionView : public juce::Component {
public:
    // Snapshot: menus e seletor abertos sobre um slot (ver Snapshot.cpp).
    enum class Preview { none, midi, menu, colour };

    explicit SessionView(Backend& backend);
    ~SessionView() override;

    void refresh();  // relê as portas e repinta (a casca chama a 10 Hz)
    void addTrack(TrackKind kind);
    bool handleKey(const juce::KeyPress& key) { return grid_.handleKey(key); }
    // Snapshot: estados que só existem com o transporte rodando (tocando, na fila, parando).
    void setDemo(std::function<void(session::SessionModel&)> demo) { demo_ = std::move(demo); }
    void applyPreview(Preview preview, int trackIndex, int scene);
    SessionGrid& grid() { return grid_; }
    std::optional<Id> trackAt(juce::Point<int> at) const;  // coordenadas desta view

    std::function<void(const daw::Status&)> onStatus;

    void paint(juce::Graphics& g) override;
    void resized() override;
    void visibilityChanged() override;

private:
    // Área rolável: ao rolar, a grade repinta o cabeçalho, a faixa de canais e as cenas no lugar certo.
    class Scroll : public juce::Viewport {
    public:
        std::function<void()> onMoved;
        void visibleAreaChanged(const juce::Rectangle<int>& area) override
        {
            juce::Viewport::visibleAreaChanged(area);
            if (onMoved) {
                onMoved();
            }
        }
    };

    // Convite da faixa vazia (mockup EstadoVazio na Session): título, texto e duas teclas.
    class Empty : public juce::Component {
    public:
        Empty();
        void paint(juce::Graphics& g) override;
        void resized() override;
        std::function<void()> onAudio;
        std::function<void()> onMidi;

    private:
        SessionKey audio_;
        SessionKey midi_;
    };

    void addScene();
    void layoutContent();
    void report(const daw::Status& status);

    Backend& backend_;
    SessionGrid grid_;
    Scroll scroll_;
    Empty empty_;
    SessionKey addTrack_;
    SessionKey addScene_;
    int scenes_ = 0;
    bool projectOpen_ = false;
    bool wide_ = true;
    juce::String project_;       // projeto lido: trocou, o menu aberto não vale mais
    juce::String mutedTrack_;    // primeira faixa com a timeline muda (aviso da barra)
    std::function<void(session::SessionModel&)> demo_;
};
}  // namespace daw::ui
