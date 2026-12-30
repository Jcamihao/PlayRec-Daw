#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace daw {
// Ícones de faixa e de grupo (design FolhaMusica): catálogo fixo. O projeto guarda só o id;
// o desenho fica em ui/timeline/TrackIconArt.h. Nome exibido com acentos; id ASCII, minúsculo.
struct TrackIcon {
    std::string_view id;
    std::string_view name;
    std::string_view category;
};

inline constexpr TrackIcon kTrackIcons[] = {
    {"piano", "Piano", "Teclas"},
    {"teclado", "Teclado", "Teclas"},
    {"sintetizador", "Sintetizador", "Teclas"},
    {"orgao", "Órgão", "Teclas"},
    {"sanfona", "Sanfona", "Teclas"},
    {"trompete", "Trompete", "Metais"},
    {"trombone", "Trombone", "Metais"},
    {"trompa", "Trompa", "Metais"},
    {"tuba", "Tuba", "Metais"},
    {"corneta", "Corneta", "Metais"},
    {"naipe-de-metais", "Naipe de metais", "Metais"},
    {"violao", "Violão", "Cordas"},
    {"guitarra", "Guitarra", "Cordas"},
    {"baixo", "Baixo", "Cordas"},
    {"cavaquinho", "Cavaquinho", "Cordas"},
    {"banjo", "Banjo", "Cordas"},
    {"violino", "Violino", "Cordas"},
    {"violoncelo", "Violoncelo", "Cordas"},
    {"harpa", "Harpa", "Cordas"},
    {"flauta", "Flauta", "Sopros de madeira"},
    {"flauta-doce", "Flauta doce", "Sopros de madeira"},
    {"clarinete", "Clarinete", "Sopros de madeira"},
    {"oboe", "Oboé", "Sopros de madeira"},
    {"saxofone", "Saxofone", "Sopros de madeira"},
    {"fagote", "Fagote", "Sopros de madeira"},
    {"gaita", "Gaita", "Sopros de madeira"},
    {"flauta-de-pa", "Flauta de Pã", "Sopros de madeira"},
    {"bateria", "Bateria", "Bateria"},
    {"bumbo", "Bumbo", "Bateria"},
    {"caixa", "Caixa", "Bateria"},
    {"tom", "Tom", "Bateria"},
    {"surdo", "Surdo", "Bateria"},
    {"chimbal", "Chimbal", "Bateria"},
    {"prato-de-ataque", "Prato de ataque", "Bateria"},
    {"prato-de-conducao", "Prato de condução", "Bateria"},
    {"baquetas", "Baquetas", "Bateria"},
    {"vassourinhas", "Vassourinhas", "Bateria"},
    {"pedal-do-bumbo", "Pedal do bumbo", "Bateria"},
    {"banco", "Banco", "Bateria"},
    {"pandeiro", "Pandeiro", "Percussão"},
    {"conga", "Conga", "Percussão"},
    {"bongo", "Bongô", "Percussão"},
    {"cajon", "Cajón", "Percussão"},
    {"cowbell", "Cowbell", "Percussão"},
    {"agogo", "Agogô", "Percussão"},
    {"triangulo", "Triângulo", "Percussão"},
    {"chocalho", "Chocalho", "Percussão"},
    {"palma", "Palma", "Percussão"},
    {"xilofone", "Xilofone", "Percussão"},
    {"microfone-de-mao", "Microfone de mão", "Voz e estúdio"},
    {"microfone-de-estudio", "Microfone de estúdio", "Voz e estúdio"},
    {"coro", "Coro", "Voz e estúdio"},
    {"fone-de-ouvido", "Fone de ouvido", "Voz e estúdio"},
    {"caixa-de-som", "Caixa de som", "Voz e estúdio"},
    {"amplificador", "Amplificador", "Voz e estúdio"},
    {"pedal-de-efeito", "Pedal de efeito", "Voz e estúdio"},
    {"cabo-p10", "Cabo P10", "Voz e estúdio"},
    {"mixer", "Mixer", "Voz e estúdio"},
    {"botao-giratorio", "Botão giratório", "Voz e estúdio"},
    {"ganho", "Ganho", "Voz e estúdio"},
    {"audio", "Áudio", "Produção e notação"},
    {"midi", "MIDI", "Produção e notação"},
    {"bateria-eletronica", "Bateria eletrônica", "Produção e notação"},
    {"pads", "Pads", "Produção e notação"},
    {"vinil", "Vinil", "Produção e notação"},
    {"fita", "Fita", "Produção e notação"},
    {"metronomo", "Metrônomo", "Produção e notação"},
    {"diapasao", "Diapasão", "Produção e notação"},
    {"nota", "Nota", "Produção e notação"},
    {"colcheias", "Colcheias", "Produção e notação"},
    {"clave-de-sol", "Clave de sol", "Produção e notação"},
    {"clave-de-fa", "Clave de fá", "Produção e notação"},
    {"subida", "Subida", "Produção e notação"},
    {"impacto", "Impacto", "Produção e notação"},
    {"ambiente", "Ambiente", "Produção e notação"},
    {"voz-sintetizada", "Voz sintetizada", "Produção e notação"},
};

namespace detail {
// Compara ASCII sem diferenciar maiúsculas; acentos precisam bater como estão.
inline bool sameIgnoringCase(std::string_view a, std::string_view b)
{
    if (a.size() != b.size()) {
        return false;
    }
    for (std::size_t i = 0; i < a.size(); ++i) {
        const auto x = static_cast<unsigned char>(a[i]);
        const auto y = static_cast<unsigned char>(b[i]);
        const auto lowerX = (x >= 'A' && x <= 'Z') ? static_cast<unsigned char>(x + 32) : x;
        const auto lowerY = (y >= 'A' && y <= 'Z') ? static_cast<unsigned char>(y + 32) : y;
        if (lowerX != lowerY) {
            return false;
        }
    }
    return true;
}
}  // namespace detail

// Acha pelo id ("violao") ou pelo nome ("Violão"); nullptr se o catálogo não tem.
inline const TrackIcon* findTrackIcon(std::string_view key)
{
    for (const auto& icon : kTrackIcons) {
        if (icon.id == key || detail::sameIgnoringCase(icon.name, key)) {
            return &icon;
        }
    }
    return nullptr;
}
}  // namespace daw
