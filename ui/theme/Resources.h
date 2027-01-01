#pragma once

#include <utility>

namespace daw::ui {
// Recurso embutido no binário pelo nome do arquivo original (ex.: "tema-espaco.json").
// Devolve {nullptr, 0} se o arquivo não foi embutido.
std::pair<const char*, int> resource(const char* fileName);
}  // namespace daw::ui
