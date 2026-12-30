#pragma once

namespace daw {
// Monitor de entrada da faixa. off: o que chega na entrada não é reproduzido.
// automatic: reproduz, exceto enquanto a reprodução passa por cima de um áudio da timeline nessa faixa.
// on: reproduz sempre, mesmo passando por cima de um áudio.
enum class MonitorMode { off, automatic, on };
}  // namespace daw
