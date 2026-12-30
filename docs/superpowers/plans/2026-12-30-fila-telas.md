# Fila de telas: prompts 1 a 6

Pedido do dono em 2026-12-30: aplicar no app todas as telas do design até o prompt 6 (`docs/design/PROMPTS-DESIGN.md`). Um agente por vez, esforço medium. O Sonnet faz o molde e os contratos pequenos, o Haiku desenvolve cada fatia e o Sonnet revisa. Nada vai para `develop` sem aprovação do dono.

| Ordem | Bloco | Prompt | Design (mockups) | Motor | Estado |
|---|---|---|---|---|---|
| 1 | Efeitos nativos, EQ gráfico, IR, drive, ordem na cadeia | 1, 2, 3A | Ef*, Eqg*, Gab*, Ovd*, Ordem* | pronto, com ajustes | em andamento (`feat/telas-efeitos`, contratos S01 a S22, D1 a D3) |
| 2 | Revisão Sonnet do bloco 1 (sem entregar exe ainda) | | | | pendente |
| 3 | Ícone de faixa conforme o desenho novo | 3B | Ico*, FolhaIcoFaixa, SeletorCor | pronto | pendente |
| 4 | Edição na timeline e folha de atalhos | 3 | Ed*, FolhaEdicao, FolhaAtalhos | pronto, conferir avisos | pendente |
| 5 | Amp NAM, gate e pedais | 5 | Amp*, CadeiaGuitarra, FolhaAmp | falta: carregar modelos NAM (biblioteca NeuralAmpModelerCore, MIT) e gate | pendente |
| 6 | Timbres prontos | 4 | Timbre*, NavTb*, NavTimbres, FolhaTimbres | falta: salvar e aplicar cadeia | pendente |
| 8 | Escolha de instrumento da faixa (chegou no design em 2026-12-30) | | Ins*, MenuInstrumento, FolhaEscolha | conferir o que o motor já faz | pendente |
| 7 | Sampler e drum rack | 6 | Drum*, Smp*, SamplerSfz, FolhaDrum, FolhaSampler | existe sampler e sequenciador básicos; falta SFZ | pendente |

Amp vem antes de timbres porque os timbres de guitarra usam o amp.

Cada bloco depois do 1 começa com o Sonnet lendo o design e escrevendo `.superpowers/sdd/<bloco>/contrato.md`.

**Entrega (pedido do dono, 2026-12-30):** o exe só vai para o dono quando todos os blocos estiverem prontos; não pedir teste no meio. Cada bloco é revisado pelo Sonnet antes do seguinte. Como nada entra em `develop` sem o teste dele, os blocos se empilham na mesma linha: cada branch nova sai da anterior (começando em `feat/telas-efeitos`).

## Ponto de parada (2026-12-30, limite de uso atingido)

Feito e enviado, sem merge em `develop` e sem teste de mouse ou som:
- `feat/telas-efeitos`: telas dos efeitos (S01 a S11, S14 a S18, S20, S21). Faltam revisão e S12, S13, S19, S22, S04b, D1 a D3 (o agente Sonnet foi parado no meio; conferir `git status` e `git log` da worktree `myDAW-efeitos`).
- `feat/amp-nam`: motor, peça e lista de modelos (A1). A2 espera extrair a cola do `FxView` (aprovado), depois de juntar os efeitos.
- `feat/telas-timeline`: ícones e edição na timeline; 5 fatias em `.superpowers/sdd/timeline-edicao/contrato.md`.
- `feat/timbres`: motor; telas T1 a T7 no contrato (agente da T1/T2 parado no meio).

Falta: sampler e drum rack, escolha de instrumento, telas de carregamento, juntar as branches, revisar e entregar o exe.
