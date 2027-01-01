#pragma once

#include <string_view>

namespace daw::ui {
// Desenho dos ícones de faixa (design FolhaMusica): conteúdo do <svg> viewBox 0 0 24 24,
// traço 1.6, cor = currentColor. Os ids são os de core/TrackIcon.h.
struct TrackIconArt {
    std::string_view id;
    std::string_view body;
};

inline constexpr TrackIconArt kTrackIconArt[] = {
    {"piano", R"ICON(<path d="M3 20V9.500C3 6 5 4 8 4c4.500 0 4 4 6.500 6S21 11 21 15v5zM3 15.500h18M7.500 15.500V20M12 15.500V20M16.500 15.500V20"></path>)ICON"},
    {"teclado", R"ICON(<path d="M2 6h20v12H2zM7 13v5M12 13v5M17 13v5"></path><path d="M5.700 6h2.600v7H5.700zM10.700 6h2.600v7h-2.600zM15.700 6h2.600v7h-2.600z" fill="currentColor" stroke="none"></path>)ICON"},
    {"sintetizador", R"ICON(<path d="M2 4.500h20v15H2zM2 12h20M7 12v7.500M12 12v7.500M17 12v7.500"></path><path d="M4.5 8.3a1.3 1.3 0 1 0 2.6 0a1.3 1.3 0 1 0 -2.6 0zM8.7 8.3a1.3 1.3 0 1 0 2.6 0a1.3 1.3 0 1 0 -2.6 0zM13.500 6.800h6v3h-6z" fill="currentColor" stroke="none"></path>)ICON"},
    {"orgao", R"ICON(<path d="M3 15V9.500a1.600 1.600 0 0 1 3.200 0V15M7.600 15V5.500a1.600 1.600 0 0 1 3.200 0V15M13.200 15V5.500a1.600 1.600 0 0 1 3.200 0V15M17.800 15V9.500a1.600 1.600 0 0 1 3.200 0V15M2 15h20v6H2zM7 18v3M12 18v3M17 18v3"></path><path d="M3.900 12h1.400v1.300H3.900zM8.500 12h1.400v1.300H8.500zM14.100 12h1.400v1.300h-1.400zM18.700 12h1.400v1.300h-1.400z" fill="currentColor" stroke="none"></path>)ICON"},
    {"sanfona", R"ICON(<path d="M2.500 5h5v14h-5zM16.500 5h5v14h-5zM7.500 7.500l1.800-1.500 1.800 1.500L12.900 6l1.800 1.500L16.500 6M7.500 16.500 9.300 18l1.800-1.500 1.800 1.500 1.800-1.500 1.800 1.500M10.500 8v8M13.500 8v8"></path><path d="M18.1 8.5a0.9 0.9 0 1 0 1.8 0a0.9 0.9 0 1 0 -1.8 0zM18.1 12a0.9 0.9 0 1 0 1.8 0a0.9 0.9 0 1 0 -1.8 0zM18.1 15.5a0.9 0.9 0 1 0 1.8 0a0.9 0.9 0 1 0 -1.8 0z" fill="currentColor" stroke="none"></path>)ICON"},
    {"trompete", R"ICON(<path d="M2.500 10H15c3 0 5.300-1.500 6.500-4.500v11.500c-1.200-3-3.500-4.500-6.500-4.500H5.500M2.500 8v4M7.500 12.500v2a2.500 2.500 0 0 0 2.500 2.500h3a2.500 2.500 0 0 0 2.500-2.500v-2M8.500 10V6M11 10V6M13.500 10V6M7.700 5.500h1.600M10.200 5.500h1.600M12.700 5.500h1.600"></path>)ICON"},
    {"trombone", R"ICON(<path d="M8 8.500h7c3 0 5.300-1.200 6.500-4v10c-1.200-2.800-3.500-4-6.500-4H8a1 1 0 0 1 0-2zM10.500 10.500v6.500M7 17h13.500a1.500 1.500 0 0 1 0 3.300H3M3 18.300v4M7 17V8.700"></path>)ICON"},
    {"trompa", R"ICON(<path d="M3.5 10.5a6 6 0 1 0 12 0a6 6 0 1 0 -12 0zM6.7 10.5a2.8 2.8 0 1 0 5.6 0a2.8 2.8 0 1 0 -5.6 0zM13.500 15c1.800 1.500 2.200 4 .8 6.500l7.200-7.200c-2.500 1.400-5 1-6.500-.8M6 5.600 2.500 2.500M1.500 3.800 3.800 1.500"></path>)ICON"},
    {"tuba", R"ICON(<path d="M4.500 2.500h11M6 2.500c2 2 2.500 4.500 2.500 7.500v6.500a5 5 0 0 0 10 0V11a2 2 0 0 0-4 0v5.500M14 2.500c-1.500 2-2 4-2 7M18.500 12.500h3M21.500 10.800v3.400"></path>)ICON"},
    {"corneta", R"ICON(<path d="M2.500 11H13c4 0 7-2 8.500-5.500v13C20 15 17 13 13 13H8a2.500 2.500 0 0 0 0 5h4.500a2.500 2.500 0 0 0 2.500-2.500V13M2.500 9v4"></path>)ICON"},
    {"naipe-de-metais", R"ICON(<path d="M2.500 8h7c2 0 3.500-1 4.500-3v7.500c-1-2-2.500-3-4.500-3h-7M2.500 6.500v4.500M9 16.500h6c2 0 3.700-1 5-3.200v8.700c-1.300-2.200-3-3.200-5-3.200H9zM9 14.800v5.700M5 8V5.500M7.500 8V5.500"></path>)ICON"},
    {"violao", R"ICON(<g transform="rotate(45 12 12)"><path d="M12 10.500c-1.900 0-3.300 1-3.300 2.600 0 1 .5 1.400.5 2.100 0 .9-1.700 1.600-1.700 3.700 0 2.200 1.900 3.600 4.500 3.600s4.500-1.400 4.500-3.600c0-2.100-1.700-2.800-1.700-3.700 0-.7.5-1.100.5-2.100 0-1.600-1.400-2.600-3.300-2.600zM12 10.500V4M10.7 16.8a1.3 1.3 0 1 0 2.6 0a1.3 1.3 0 1 0 -2.6 0z"></path><path d="M10.300 1h3.400v3.200h-3.400z" fill="currentColor" stroke="none"></path></g>)ICON"},
    {"guitarra", R"ICON(<g transform="rotate(45 12 12)"><path d="M10.700 12 7.600 9.500c-.8 2.500 1 3.600.7 5.300-.3 1.400-1.500 2-1.500 4 0 2.300 2.300 3.700 5.200 3.700s5.200-1.400 5.200-3.700c0-2-1.200-2.600-1.500-4-.3-1.700 1.500-2.800.7-5.300L13.300 12zM12 12V4M10 15.800h4M10 18.800h4"></path><path d="M10.800 4.200V.8l3.700 1.400v2z" fill="currentColor" stroke="none"></path></g>)ICON"},
    {"baixo", R"ICON(<g transform="rotate(45 12 12)"><path d="M13.500 12.500l2.300-1.500c.7 2-.7 3-.5 4.400.2 1.300 1.500 1.600 1.500 3.400 0 2.300-2.100 3.700-4.800 3.700s-4.900-1.400-4.900-3.700c0-2 1.500-2.500 1.500-4.300 0-2-1.500-3.800-.6-6.300l2.500 4.300zM12 12.500V4M10 17h4M9 1.500h1.500M9 3.300h1.500M13.500 1.500H15M13.500 3.300H15"></path><path d="M10.500.5h3v3.700h-3z" fill="currentColor" stroke="none"></path></g>)ICON"},
    {"cavaquinho", R"ICON(<g transform="rotate(45 12 12)"><path d="M12 8.500c-2 0-3.500 1.100-3.500 2.900 0 1.100.6 1.500.6 2.300 0 1-1.900 1.700-1.900 4 0 2.400 2 3.800 4.800 3.800s4.800-1.400 4.800-3.800c0-2.300-1.900-3-1.900-4 0-.8.6-1.200.6-2.300 0-1.800-1.500-2.900-3.500-2.900zM12 8.500V5.500M9.800 19h4.400M10.7 15a1.3 1.3 0 1 0 2.6 0a1.3 1.3 0 1 0 -2.6 0z"></path><path d="M10.200 2h3.600v3.600h-3.600z" fill="currentColor" stroke="none"></path></g>)ICON"},
    {"banjo", R"ICON(<g transform="rotate(45 12 12)"><path d="M6.5 16.5a5.5 5.5 0 1 0 11.0 0a5.5 5.5 0 1 0 -11.0 0zM12 11V4M9.500 18.500h5"></path><path d="M10.400 1h3.200v3.200h-3.200z" fill="currentColor" stroke="none"></path></g>)ICON"},
    {"violino", R"ICON(<g transform="rotate(45 12 12)"><path d="M12 9c-2 0-3.400 1-3.400 2.600 0 1.100 1 1.400 1 2.400s-2 1.400-2 4c0 2.600 1.900 4 4.400 4s4.400-1.400 4.400-4c0-2.600-2-3-2-4s1-1.300 1-2.400C15.400 10 14 9 12 9zM12 14V3.500c0-1.700 2-1.700 2-.3M10.300 16v2.500M13.700 16v2.500M20 1.500v19"></path></g>)ICON"},
    {"violoncelo", R"ICON(<path d="M12 7.500c-2.500 0-4.200 1.200-4.200 3 0 1.400 1.200 1.600 1.200 2.700s-2.300 1.500-2.300 4.300c0 2.500 2.200 3.700 5.300 3.700s5.300-1.200 5.300-3.700c0-2.800-2.300-3.200-2.300-4.300s1.200-1.300 1.200-2.700c0-1.800-1.700-3-4.200-3zM12 12V2.500c0-1.500 2-1.500 2-.2M10 15.500v2.700M14 15.500v2.700M12 21.200V23.500"></path>)ICON"},
    {"harpa", R"ICON(<path d="M5 21V3.500c4.500-1.500 6 3 8.500 3.500 2 .4 3.500-1 5.500-2 .8 7-4 14-11.500 16zM8.500 6v13M11.800 8v9M15 8.500v5.500"></path>)ICON"},
    {"flauta", R"ICON(<g transform="rotate(-40 12 12)"><path d="M1 10.500h22v3H1zM4 10.500V9h3.500v1.500"></path><path d="M10.2 12a0.8 0.8 0 1 0 1.6 0a0.8 0.8 0 1 0 -1.6 0zM12.899999999999999 12a0.8 0.8 0 1 0 1.6 0a0.8 0.8 0 1 0 -1.6 0zM15.599999999999998 12a0.8 0.8 0 1 0 1.6 0a0.8 0.8 0 1 0 -1.6 0zM18.3 12a0.8 0.8 0 1 0 1.6 0a0.8 0.8 0 1 0 -1.6 0z" fill="currentColor" stroke="none"></path></g>)ICON"},
    {"flauta-doce", R"ICON(<g transform="rotate(45 12 12)"><path d="M10.300 1.500h3.400l.6 5.500-.6 15h-3.400L9.700 7zM9.700 7h4.600"></path><path d="M11 4h2v1.500h-2zM11.2 10a0.8 0.8 0 1 0 1.6 0a0.8 0.8 0 1 0 -1.6 0zM11.2 12.8a0.8 0.8 0 1 0 1.6 0a0.8 0.8 0 1 0 -1.6 0zM11.2 15.6a0.8 0.8 0 1 0 1.6 0a0.8 0.8 0 1 0 -1.6 0zM11.2 18.4a0.8 0.8 0 1 0 1.6 0a0.8 0.8 0 1 0 -1.6 0z" fill="currentColor" stroke="none"></path></g>)ICON"},
    {"clarinete", R"ICON(<g transform="rotate(45 12 12)"><path d="M10.700 5h2.600v12l2.200 5h-7l2.200-5zM10.700 9.500h2.600M10.700 14h2.600M15.500 8v3.500M15.500 13v2.500"></path><path d="M10.700 5l1.300-4 1.300 4z" fill="currentColor" stroke="none"></path></g>)ICON"},
    {"oboe", R"ICON(<g transform="rotate(45 12 12)"><path d="M12 1v4M10.600 5h2.800v13c0 1.500 1.800 2 1.800 4H8.800c0-2 1.800-2.500 1.800-4zM15.700 8.500h1M15.700 12h1M15.700 15.500h1"></path><path d="M11.2 8.5a0.8 0.8 0 1 0 1.6 0a0.8 0.8 0 1 0 -1.6 0zM11.2 12a0.8 0.8 0 1 0 1.6 0a0.8 0.8 0 1 0 -1.6 0zM11.2 15.5a0.8 0.8 0 1 0 1.6 0a0.8 0.8 0 1 0 -1.6 0z" fill="currentColor" stroke="none"></path></g>)ICON"},
    {"saxofone", R"ICON(<path d="M3.500 6.500 7 4.200c2-1.300 3.900-.2 3.900 2V15a2.600 2.600 0 0 0 5.200 0v-2.500L14.500 10H22l-1.700 2.500V15a6.700 6.700 0 0 1-13.400 0V8"></path><path d="M8.0 10a0.9 0.9 0 1 0 1.8 0a0.9 0.9 0 1 0 -1.8 0zM8.0 13a0.9 0.9 0 1 0 1.8 0a0.9 0.9 0 1 0 -1.8 0zM8.9 16.2a0.9 0.9 0 1 0 1.8 0a0.9 0.9 0 1 0 -1.8 0z" fill="currentColor" stroke="none"></path>)ICON"},
    {"fagote", R"ICON(<path d="M6 22.500V4.500h4v18zM10 7.500h2.500v15H6M12.500 11.500c3.500 0 2.500-5 6-5h1.500"></path><path d="M20 5h2.500v3H20z" fill="currentColor" stroke="none"></path>)ICON"},
    {"gaita", R"ICON(<path d="M2 7.500h20v9H2zM2 12h20M6 12v4.500M10 12v4.500M14 12v4.500M18 12v4.500"></path>)ICON"},
    {"flauta-de-pa", R"ICON(<path d="M3 4h3v16H3zM6 4h3v13.500H6zM9 4h3v11H9zM12 4h3v8.500h-3zM15 4h3v6h-3zM18 4h3v4h-3z"></path>)ICON"},
    {"bateria", R"ICON(<path d="M6.5 15.5a5.5 5.5 0 1 0 11.0 0a5.5 5.5 0 1 0 -11.0 0zM6 7h5v3.500H6zM13 7h5v3.500h-5zM1.500 5.500h5M17.500 5.500h5M3.500 5.500V21M20.500 5.500V21"></path><path d="M10.6 15.5a1.4 1.4 0 1 0 2.8 0a1.4 1.4 0 1 0 -2.8 0z" fill="currentColor" stroke="none"></path>)ICON"},
    {"bumbo", R"ICON(<path d="M3.5 11.5a8.5 8.5 0 1 0 17.0 0a8.5 8.5 0 1 0 -17.0 0zM5.500 18 3.500 22M18.500 18l2 4"></path><path d="M9.4 11.5a2.6 2.6 0 1 0 5.2 0a2.6 2.6 0 1 0 -5.2 0z" fill="currentColor" stroke="none"></path>)ICON"},
    {"caixa", R"ICON(<path d="M3 8a9 3 0 1 0 18 0a9 3 0 1 0 -18 0zM3 8v7c0 1.700 4 3 9 3s9-1.300 9-3V8M7 10.800v6.400M12 11.200V18M17 10.800v6.400"></path>)ICON"},
    {"tom", R"ICON(<path d="M4.5 6a7.5 2.5 0 1 0 15.0 0a7.5 2.5 0 1 0 -15.0 0zM4.500 6v9.500C4.500 17 7.900 18 12 18s7.500-1 7.500-2.500V6M8 11.500v2.500M16 11.500v2.500M12 18v4"></path>)ICON"},
    {"surdo", R"ICON(<path d="M4 5a8 2.6 0 1 0 16 0a8 2.6 0 1 0 -16 0zM4 5v12.500c0 1.400 3.600 2.500 8 2.500s8-1.100 8-2.500V5M4 13 2.500 22M20 13l1.500 9M12 10.500v5"></path>)ICON"},
    {"chimbal", R"ICON(<path d="M2 9.500c5-3 15-3 20 0zM2 12.500c5 3 15 3 20 0zM12 2.500v4.700M12 14.800V21.500M8 21.500h8"></path>)ICON"},
    {"prato-de-ataque", R"ICON(<path d="M12 11.500V19M7 22.500 12 19l5 3.500M4 2.500 5.300 4.500M9.500 1l.5 2.300"></path><path d="M2.300 12.300c5.500-5 13-7.700 19.700-7.200-5 4.700-13 7.700-19.700 7.200z" fill="currentColor" stroke="none"></path>)ICON"},
    {"prato-de-conducao", R"ICON(<path d="M2 8.5a10 2.6 0 1 0 20 0a10 2.6 0 1 0 -20 0zM12 11v8M7 22.500 12 19l5 3.500M9.500 6.300c.5-2 4.500-2 5 0"></path>)ICON"},
    {"baquetas", R"ICON(<path d="M3.500 20.500 18 6M20.500 20.500 6 6"></path><path d="M17.2 5a1.8 1.8 0 1 0 3.6 0a1.8 1.8 0 1 0 -3.6 0zM3.2 5a1.8 1.8 0 1 0 3.6 0a1.8 1.8 0 1 0 -3.6 0z" fill="currentColor" stroke="none"></path>)ICON"},
    {"vassourinhas", R"ICON(<path d="M5 21.500l5.500-8.500M10.500 13 9 3M10.500 13l3-10.500M10.500 13l6.800-8.500M10.500 13 20.500 8"></path>)ICON"},
    {"pedal-do-bumbo", R"ICON(<path d="M2.500 21h19M4.500 21l10.500-5M17.500 21V8.500M17.500 10l-8-4.500"></path><path d="M5.199999999999999 4.8a2.6 2.6 0 1 0 5.2 0a2.6 2.6 0 1 0 -5.2 0z" fill="currentColor" stroke="none"></path>)ICON"},
    {"banco", R"ICON(<path d="M4.5 6a7.5 2.8 0 1 0 15.0 0a7.5 2.8 0 1 0 -15.0 0zM4.500 6v2c0 1.500 3.400 2.800 7.500 2.800s7.500-1.300 7.500-2.800V6M12 10.800V17M6 22l6-5 6 5"></path>)ICON"},
    {"pandeiro", R"ICON(<path d="M4.2 12a7.8 7.8 0 1 0 15.6 0a7.8 7.8 0 1 0 -15.6 0z"></path><path d="M10.1 4.2a1.9 1.9 0 1 0 3.8 0a1.9 1.9 0 1 0 -3.8 0zM17.5 9.6a1.9 1.9 0 1 0 3.8 0a1.9 1.9 0 1 0 -3.8 0zM14.700000000000001 18.3a1.9 1.9 0 1 0 3.8 0a1.9 1.9 0 1 0 -3.8 0zM5.5 18.3a1.9 1.9 0 1 0 3.8 0a1.9 1.9 0 1 0 -3.8 0zM2.6999999999999997 9.6a1.9 1.9 0 1 0 3.8 0a1.9 1.9 0 1 0 -3.8 0z" fill="currentColor" stroke="none"></path>)ICON"},
    {"conga", R"ICON(<path d="M6.5 4.5a5.5 1.9 0 1 0 11.0 0a5.5 1.9 0 1 0 -11.0 0zM6.500 4.500c-1.800 6-.8 11.500 2 17h7c2.800-5.500 3.800-11 2-17M5.700 10.500h12.600"></path>)ICON"},
    {"bongo", R"ICON(<path d="M2.3 8a4.7 1.8 0 1 0 9.4 0a4.7 1.8 0 1 0 -9.4 0zM2.300 8l1.200 8.500c1.800 1.500 5.200 1.500 7 0L11.700 8M13.899999999999999 8a3.8 1.5 0 1 0 7.6 0a3.8 1.5 0 1 0 -7.6 0zM13.900 8l1 7c1.500 1.200 4.100 1.200 5.600 0l1-7M11 12.500h3.300"></path>)ICON"},
    {"cajon", R"ICON(<path d="M5 2.500h14v19H5zM5 6h14"></path><path d="M9.2 13a2.8 2.8 0 1 0 5.6 0a2.8 2.8 0 1 0 -5.6 0z" fill="currentColor" stroke="none"></path>)ICON"},
    {"cowbell", R"ICON(<path d="M8 7h8l3.500 13h-15zM10 7V3.500h4V7"></path>)ICON"},
    {"agogo", R"ICON(<path d="M3 3.500h5l1.500 7h-8zM14.500 5.500h5.500l1.500 8h-8.500zM5.500 10.500v4.500c0 6 11.700 6 11.700 0v-1.500"></path>)ICON"},
    {"triangulo", R"ICON(<path d="M17 20H3.500L11.500 5l4.500 8M21 9.500v10M11.500 5V2"></path>)ICON"},
    {"chocalho", R"ICON(<path d="M2.2 8a5.8 5.8 0 1 0 11.6 0a5.8 5.8 0 1 0 -11.6 0zM12.200 12.200 20.500 20.500M18.500 21.500l3-3"></path><path d="M5.3999999999999995 6.8a0.9 0.9 0 1 0 1.8 0a0.9 0.9 0 1 0 -1.8 0zM8.6 6.3a0.9 0.9 0 1 0 1.8 0a0.9 0.9 0 1 0 -1.8 0zM7.1 9.8a0.9 0.9 0 1 0 1.8 0a0.9 0.9 0 1 0 -1.8 0z" fill="currentColor" stroke="none"></path>)ICON"},
    {"palma", R"ICON(<path d="M8 13V6.300a1.300 1.300 0 0 1 2.600 0V11.500M10.600 11V4.800a1.300 1.300 0 0 1 2.600 0V11.500M13.200 11V6.300a1.300 1.300 0 0 1 2.600 0V14c0 4.500-1.800 7.500-5.200 7.500-2.800 0-4-1.600-5.900-5.700-.6-1.400 1.200-2.400 2.100-1.200L8 16M18.500 5 20 3M19.300 8.800 21.800 8M19.300 12.500l2.200.8"></path>)ICON"},
    {"xilofone", R"ICON(<path d="M2.500 4h3.300v16H2.500zM8 5.700h3.300v12.600H8zM13.500 7.500h3.300v9h-3.300z M20.500 21.500 20.500 9.500"></path><path d="M18.5 7.8a2 2 0 1 0 4 0a2 2 0 1 0 -4 0z" fill="currentColor" stroke="none"></path>)ICON"},
    {"microfone-de-mao", R"ICON(<path d="M10.2 8.5a5.3 5.3 0 1 0 10.6 0a5.3 5.3 0 1 0 -10.6 0zM11.500 12 3 20.500 4 21.500 12.500 13.200M11.800 4.700l7.500 7.500"></path>)ICON"},
    {"microfone-de-estudio", R"ICON(<path d="M12 2.500a4 4 0 0 0-4 4v4.500a4 4 0 0 0 8 0V6.500a4 4 0 0 0-4-4zM8 8h8M4.500 11a7.500 7.500 0 0 0 15 0M12 18.500v3.500M8 22h8"></path>)ICON"},
    {"coro", R"ICON(<path d="M9.2 7a2.8 2.8 0 1 0 5.6 0a2.8 2.8 0 1 0 -5.6 0zM2.8 9.5a2.2 2.2 0 1 0 4.4 0a2.2 2.2 0 1 0 -4.4 0zM16.8 9.5a2.2 2.2 0 1 0 4.4 0a2.2 2.2 0 1 0 -4.4 0zM6.500 20.500c0-5 2-7.500 5.500-7.500s5.500 2.500 5.500 7.500zM1.500 19c0-3.500 1.200-5 3.500-5M22.500 19c0-3.500-1.200-5-3.500-5"></path>)ICON"},
    {"fone-de-ouvido", R"ICON(<path d="M4 15v-3a8 8 0 0 1 16 0v3"></path><path d="M2.500 13.500h4v7h-4zM17.500 13.500h4v7h-4z" fill="currentColor" stroke="none"></path>)ICON"},
    {"caixa-de-som", R"ICON(<path d="M5 2h14v20H5zM8 14.5a4 4 0 1 0 8 0a4 4 0 1 0 -8 0z"></path><path d="M10.7 14.5a1.3 1.3 0 1 0 2.6 0a1.3 1.3 0 1 0 -2.6 0zM10.3 6.3a1.7 1.7 0 1 0 3.4 0a1.7 1.7 0 1 0 -3.4 0z" fill="currentColor" stroke="none"></path>)ICON"},
    {"amplificador", R"ICON(<path d="M2.500 4.500h19v15h-19zM2.500 9.500h19M6 13h12M6 16h12M5 19.500v2M19 19.500v2"></path><path d="M5 7a1 1 0 1 0 2 0a1 1 0 1 0 -2 0zM8.5 7a1 1 0 1 0 2 0a1 1 0 1 0 -2 0zM12 7a1 1 0 1 0 2 0a1 1 0 1 0 -2 0z" fill="currentColor" stroke="none"></path>)ICON"},
    {"pedal-de-efeito", R"ICON(<path d="M5.500 2h13v20h-13zM5.500 11.500h13M9.7 16.7a2.3 2.3 0 1 0 4.6 0a2.3 2.3 0 1 0 -4.6 0z"></path><path d="M7.800000000000001 6.3a1.5 1.5 0 1 0 3.0 0a1.5 1.5 0 1 0 -3.0 0zM13.2 6.3a1.5 1.5 0 1 0 3.0 0a1.5 1.5 0 1 0 -3.0 0z" fill="currentColor" stroke="none"></path>)ICON"},
    {"cabo-p10", R"ICON(<path d="M10.500 7.500h6.500v6h-6.500zM10.500 8.800H4.500L2 10.500l2.500 1.700h6M7.500 8.800v3.400M17 10.500h1.500c4 0 4 7 0 7H9.500c-2.500 0-2.500 4 0 4H21"></path>)ICON"},
    {"mixer", R"ICON(<path d="M5 3v18M12 3v18M19 3v18"></path><path d="M2.500 14h5v3.500h-5zM9.500 6.500h5V10h-5zM16.500 11h5v3.500h-5z" fill="currentColor" stroke="none"></path>)ICON"},
    {"botao-giratorio", R"ICON(<path d="M5 13a7 7 0 1 0 14 0a7 7 0 1 0 -14 0zM12 13 16 8.500M4 4.500 5 5.800M12 1.500v1.700M20 4.500l-1 1.300"></path>)ICON"},
    {"ganho", R"ICON(<path d="M3 20 21 4v16z"></path>)ICON"},
    {"audio", R"ICON(<path d="M3 11v2M7.500 7.500v9M12 3.500v17M16.500 7.500v9M21 11v2"></path>)ICON"},
    {"midi", R"ICON(<path d="M3 5h8M13 5h8M7 12h12M3 19h6M13 19h6"></path>)ICON"},
    {"bateria-eletronica", R"ICON(<path d="M2 4.500h20v15H2zM5.500 15.500h2M9.500 15.500h2M13.500 15.500h2M17.500 15.500h1.500"></path><path d="M5 8h2.500v3H5zM9 8h2.500v3H9zM13 8h2.500v3H13zM17 8h2v3h-2z" fill="currentColor" stroke="none"></path>)ICON"},
    {"pads", R"ICON(<path d="M3 3h18v18H3z"></path><path d="M5.800 5.800h3.400v3.400H5.800zM10.300 10.300h3.400v3.400h-3.400zM14.800 5.800h3.400v3.400h-3.400zM5.800 14.800h3.400v3.400H5.800zM14.800 14.800h3.400v3.400h-3.400z" fill="currentColor" stroke="none"></path>)ICON"},
    {"vinil", R"ICON(<path d="M2.5 12a9.5 9.5 0 1 0 19.0 0a9.5 9.5 0 1 0 -19.0 0zM12 6a6 6 0 0 1 6 6M12 18a6 6 0 0 1-6-6"></path><path d="M9.4 12a2.6 2.6 0 1 0 5.2 0a2.6 2.6 0 1 0 -5.2 0z" fill="currentColor" stroke="none"></path>)ICON"},
    {"fita", R"ICON(<path d="M2 5h20v14H2zM6.500 19l1.500-3.500h8l1.500 3.500M9.500 10.500h5M5.5 10.5a2 2 0 1 0 4 0a2 2 0 1 0 -4 0zM14.5 10.5a2 2 0 1 0 4 0a2 2 0 1 0 -4 0z"></path>)ICON"},
    {"metronomo", R"ICON(<path d="M9 3h6l4 18H5zM6.300 15.500h11.400M12 15.500 18.500 5.500"></path>)ICON"},
    {"diapasao", R"ICON(<path d="M8 2v8a4 4 0 0 0 8 0V2M12 14v8"></path>)ICON"},
    {"nota", R"ICON(<path d="M10 18V3c1 3.500 6.500 3.500 6.500 8.500"></path><path d="M4.3 18a3 2.5 0 1 0 6 0a3 2.5 0 1 0 -6 0z" fill="currentColor" stroke="none"></path>)ICON"},
    {"colcheias", R"ICON(<path d="M9 18V5l11-2.500V16M9 9l11-2.500"></path><path d="M3.5 18a2.8 2.3 0 1 0 5.6 0a2.8 2.3 0 1 0 -5.6 0zM14.5 16a2.8 2.3 0 1 0 5.6 0a2.8 2.3 0 1 0 -5.6 0z" fill="currentColor" stroke="none"></path>)ICON"},
    {"clave-de-sol", R"ICON(<path d="M13.500 18.500 10.800 6c-.5-2.700.8-4.500 2-4.500 1.700 2.500.7 5.300-1.800 7.700-3 2.800-4.500 4.300-4.500 6.800a5 5 0 0 0 10 .3c0-2.300-1.700-3.800-3.700-3.800-2 0-3.400 1.500-3.400 3.300 0 1.200.7 2.200 1.800 2.500M13.500 18.500c.6 3-1 4-2.300 4-1.200 0-2-.7-2-1.700"></path>)ICON"},
    {"clave-de-fa", R"ICON(<path d="M5 9c0-3 2.200-5 5.200-5 3.300 0 5.300 2.300 5.300 5.700 0 5-4.500 8.800-10.500 10.800"></path><path d="M4.9 9.2a1.8 1.8 0 1 0 3.6 0a1.8 1.8 0 1 0 -3.6 0zM18.2 7a1.3 1.3 0 1 0 2.6 0a1.3 1.3 0 1 0 -2.6 0zM18.2 12a1.3 1.3 0 1 0 2.6 0a1.3 1.3 0 1 0 -2.6 0z" fill="currentColor" stroke="none"></path>)ICON"},
    {"subida", R"ICON(<path d="M3 20c9 0 14-6 17.500-15M20.500 5l-4.800 1.500M20.500 5l1.300 4.800M3 14c3 0 5-1 7-3"></path>)ICON"},
    {"impacto", R"ICON(<path d="M12 2.500 14 9l6.500-2.500L16 12l5 4-6.500-.5L12 22l-2.200-6.500L3 16.500 7.800 12 3 6.500 10 9z"></path>)ICON"},
    {"ambiente", R"ICON(<path d="M7 15.500a4.200 4.200 0 0 1-.3-8.400A5.700 5.700 0 0 1 17.600 8.500a3.500 3.500 0 0 1-.3 7zM8 19l-1 2.500M12.500 19l-1 2.500M17 19l-1 2.500"></path>)ICON"},
    {"voz-sintetizada", R"ICON(<path d="M4 8h16v12H4zM12 8V4M1.500 12.500v3M22.500 12.500v3M9 16.800h6"></path><path d="M10.5 3a1.5 1.5 0 1 0 3.0 0a1.5 1.5 0 1 0 -3.0 0zM7.0 12.5a1.5 1.5 0 1 0 3.0 0a1.5 1.5 0 1 0 -3.0 0zM14.0 12.5a1.5 1.5 0 1 0 3.0 0a1.5 1.5 0 1 0 -3.0 0z" fill="currentColor" stroke="none"></path>)ICON"},
};

// Conteúdo do ícone pelo id; vazio se o id não existe.
inline std::string_view trackIconBody(std::string_view id)
{
    for (const auto& art : kTrackIconArt) {
        if (art.id == id) {
            return art.body;
        }
    }
    return {};
}
}  // namespace daw::ui
