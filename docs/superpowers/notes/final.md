# Integração final: notas

Branch `feat/telas-completas`. Estado, verificação, limites e roteiro de teste: bloco "Integração das telas" em `docs/HANDOFF.md`.

## Conflitos que pediram decisão

- Carga do `ui/fx`: `feat/timbres` trazia uma versão antiga da janela do amp; ficou a de `feat/amp-nam` (com `FxGlue`).
- Áudio desligado: `--sem-audio` (instrumentos) e `DAW_NO_AUDIO=1` (timbres) valem os dois.
- Navegador: duas implementações do campo de busca; ficou uma.
- Menu da faixa: o menu novo de edição (`EditRules.h`) ganhou as ações Instrumento e Timbre.

## Diferenças do design que sobraram

Ver as notas de cada bloco (`amp.md`, `sampler.md`, `timbres.md`, `timeline.md`). Da integração: o menu da faixa tem Instrumento e Timbre além do desenho de edição; em 1024x600 ele cobre o mixer enquanto aberto.
