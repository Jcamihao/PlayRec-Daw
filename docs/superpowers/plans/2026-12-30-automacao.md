# Plano — automação (feat/automacao)

Base: `feat/layout`. Tela IDÊNTICA ao design (`Auto*.dc.html`, `Faixas.dc.html`, `FolhaFaixa.dc.html`), com as mudanças já pedidas pelo dono (pistas de 80 px, contorno, larguras redimensionáveis).

## Comportamento (dono)
- O cabeçalho da faixa escolhe o alvo: dispositivo (Mixer ou um plugin) e parâmetro. A linha de automação **só aparece com um parâmetro selecionado**; "Sem automação" esconde.
- Na linha: criar, arrastar e apagar pontos; trechos retos. Indicador de parâmetro automatizado como no design.
- A automação toca: volume, pan e parâmetros de plugin seguem a linha na reprodução e no export. Salva no projeto, com desfazer (um arrasto = um passo).
- Gravar automação mexendo nos controles fica fora (o dono desenha na timeline).

## Partes
1. core: porta de automação (listar alvos, listar pontos, criar, mover, apagar), tipos puros.
2. engine: curvas de automação do Tracktion (ler os headers antes).
3. console: comandos `auto ...` e README.
4. ui/timeline: seletores do cabeçalho e linha na pista; medidas e estados dos mockups; valores dos faders seguem a automação durante o play.
5. `--snapshot` com as cenas Auto*, 4 temas, janela mínima.

## Pronto quando
Build verde; export com automação de volume conferido por amostra; salvar/reabrir; desfazer; PNGs comparados com o mockup; HANDOFF atualizado.
