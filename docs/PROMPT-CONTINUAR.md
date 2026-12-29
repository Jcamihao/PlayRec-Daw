# Prompt para continuar a implementação

```text
Continue o projeto PlayRec DAW (C++20, Tracktion Engine + JUCE, Windows).
Repo: git@github.com:Jcamihao/myDAW.git, branch develop. Build: C:\Users\johnm\dev\myDAW.

Leia antes: docs/HANDOFF.md, docs/superpowers/plans/2026-12-29-telas.md, docs/superpowers/plans/2026-12-29-backend-roadmap.md, README.md.

REGRA PRINCIPAL: AS TELAS DEVEM SER IDÊNTICAS AO DESIGN (docs/design/mockups/).
- Porte medida por medida: tamanhos, espaços, fontes, ícones, cores e todos os estados.
- Cores só pelos tokens dos temas. Não simplifique nem "melhore".
- O que não está no design (automação, dB/pico, animações): pergunte, não invente.
- Tela só está pronta depois de gerar PlayRecDAW.exe --snapshot <pasta>, abrir cada imagem, comparar com o mockup renderizado e corrigir.

ORDEM (uma branch por item):
1. feat/entrada-e-nivel: canal de entrada por faixa; nível e pico por faixa e master.
2. feat/telas-timeline: timeline e lista de faixas (grupos, cores, entrada, mudo, solo, armar, volume, pan).
Depois pare e mostre.

ARQUITETURA: core/ <- engine/ <- app/ e ui/. ui/ usa só as portas do core. Uma pasta por tela. Leia o header em third_party/ antes de usar uma API.

GIT: feat/ ou fix/ a partir da develop; commits em português com caminhos explícitos; sem amend, reset ou push --force; pronto = merge --no-ff na develop, push e apagar a branch. master só a pedido. Nada de segredo, log ou build.

PRONTO = build sem erro, console sem regressão, app exercitado, imagens comparadas, HANDOFF atualizado. Diga o que verificou e o que não.
Responda em português, curto.
```
