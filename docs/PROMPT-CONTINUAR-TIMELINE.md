# Prompt de continuação — fase 2: timeline e lista de faixas (`feat/telas-timeline`)

Você vai continuar o PlayRec DAW na fase 2 (tela de timeline). Leia antes de qualquer coisa: `docs/PROMPT-CONTINUAR.md` (regras gerais), `docs/HANDOFF.md` (estado do ambiente e requisitos do dono) e `docs/superpowers/plans/2026-12-29-telas-timeline.md` (seu plano de trabalho).

## Onde o outro agente parou (2026-12-29)

- Item 1 (`feat/entrada-e-nivel`) está FECHADO: merge `be7c1b3` na `develop`, push feito, branches apagadas.
- Branch `feat/telas-timeline` criada da `develop` e no remoto com 1 commit: só o plano (`eb21d9f`). **Nenhum código da timeline foi escrito.** O subagente de dev foi cancelado antes de começar.
- O dono quer: implementação fiel ao design, depois pare e mostre a ele.

## Ferramentas que já estão prontas no repo (use-as)

- `docs/design/mockups/shim.html` + `tools/mockserve/server.py`: mini-runtime que renderiza os mockups REAIS executando o script do próprio design (a classe `Component extends DCLogic` com `renderVals()`, `sc-for`/`sc-if`/`{{expr}}`/`dc-import`/`helmet`). Não invente cenário falso — os dados vêm do `FAIXAS`/`CORES` que estão dentro dos `.dc.html`.
  - Rodar: `python3 tools/mockserve/server.py` (porta 8731, escuta em 0.0.0.0).
  - Renderizar do Windows (Chrome headless já configurado lá):
    `C:\Users\johnm\shot-shim.bat <nome> <W> <H> "http://<IP-do-WSL>:8731/shim.html?board=Main;estado=normal;painel=aberto"`
    (parâmetros separados por `;`, nunca `&`, por causa do cmd). Caem em `C:\Users\johnm\mockout\<nome>.png`.
  - `C:\Users\johnm\shot-mockup.bat <board> <nome> <W> <H>` renderiza um `.dc.html` direto (sem shim) — só serve para páginas que não usam `{{ }}`; as principais (Faixas/Main) PRECISAM do shim.
  - Atenção: o render final via shim ainda NÃO foi validado visualmente (probe não rodou até o fim). Se vier quebrado, **conserte o shim**, nunca o `.dc.html`.
- Loop de trabalho: escreva no repo WSL (`/home/caminhao/coding/myDAW`), no Windows `git pull --ff-only \\wsl.localhost\Ubuntu\home\caminhao\coding\myDAW`, build com `cmd.exe /c C:\Users\johnm\build-feat.bat`, app/snapshot exercitados via PowerShell (padrão em `C:\Users\johnm\smoke2.ps1`; nunca dois `ReadLineAsync` pendentes).

## Decisões de design JÁ verificadas no código do design (não re-pergunte, aplique)

1. **Menus** (grupo/seleção/take/project): `nav` com `background: var(--superficie-2)` + borda 1px `var(--controle-ativo)`; item normal é transparente; item ativo/hover = `background: var(--controle-ativo)` com a classe `tecla` (que só adiciona sombra); altura do item 32px. Prova: `Faixas.dc.html:72-74`. O `v('controle')` do `renderVals` é o botão redondo gatilho do menu, não o fundo do item.
2. **Fader de volume**: trilha 4px `--campo`; marcador central 1px `--texto-desabilitado` aos 70,8%; polegar 12×18px **sólido** `var(--fader)` com raio 1px e linha vertical interna 2px `var(--gravacao)`; SEM contorno. A esfera 26px `fill: --controle-ativo; stroke: --campo 2px` é o knob de PAN (SVG), não o volume. Prova: `Faixas.dc.html:66-67`.
3. **Anel de seleção de clipe**: borda 2px `var(--selecao)` + sombra interna `inset 0 0 0 2px var(--selecao-interna)` (estado `sel` do clipe em `Faixas.dc.html:282`). Faixa selecionada: `headBg: var(--controle)` + anel `inset 0 0 0 2px var(--selecao)` (`Faixas.dc.html:267`). `--selecao` NÃO é `--destaque`: use `--selecao`; se o token não estiver no `ui/theme`, porte-o do `tokens.css`.
4. **Barra de submix do grupo recolhido**: cor do PALETA DE FAIXA do tema na variante fio — grupo com cor 8 → `var(--faixa-8)` (mapeamento igual ao das faixas: `Colour` → `--faixa-N`; o design usa `CORES.Harmonia → 8`). Barrinhas dos membros mantêm a própria cor. Anel `--selecao` só com o grupo SELECIONADO (nunca em hover). Prova: `Faixas.dc.html:262-264`.
5. **Contrato do backend**: `IClips::move(clip, track, at)` recebe **posição absoluta de início em batidas** (não delta) — `engine/TracktionClips.cpp:78-106` faz `setStart(toTime(at))`. Drag: pixels → batidas pela escala da régua. Mover entre faixas do mesmo tipo é suportado; soltar fora de uma pista = ignorar.

## O que fazer (ordem)

1. Implemente o plano (regra do dono: implementação grande → subagente dev `haiku` com brief = este arquivo + o plano; revisão por subagente `sonnet`; você confere tudo por amostragem).
2. Cada `.cpp` verificado com `g++ -fsyntax-only` no WSL (comando no plano do item 1 / HANDOFF).
3. Windows: pull, build (`build-feat.bat`), smoke sem regressão, `PlayRecDAW.exe --snapshot <pasta>` com os shots novos do plano.
4. Renderize os mockups pelo shim nos MESMOS estados dos shots e compare PNG × PNG: `Main` (timeline) e estados de grupo em 1920×1080 e 1280×720 no tema `espaco`, depois `realeza`, `marinho`, `royal` (1920). Diferença de dados é aceitável; de estilo, não.
5. Atualize `docs/HANDOFF.md` (estado, branch, números verdes), commit com caminhos explícitos, `merge --no-ff` na `develop`, push, apague a branch. **Pare e mostre ao dono** — não comece a fase 3.

## Nunca

- Nunca editar `*.dc.html`/`tokens.css` (design é leitura; `shim.html` é ferramenta e pode ser corrigido).
- Commit direto em `develop`/`master`, amend, reset, force-push, push sem rodar teste/lint/build, nada de segredo no commit.
