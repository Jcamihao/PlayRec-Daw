# Plano — telas fase 2: timeline e lista de faixas (feat/telas-timeline)

Item 2 do `docs/PROMPT-CONTINUAR.md`. REGRA: a tela deve ficar IDÊNTICA ao design de `docs/design/mockups/`, medida por medida (tamanhos, espaços, fontes, ícones, cores por token, estados). Fonte visual: `Faixas.dc.html` (tela cheia), `Grupo*.dc.html` (grupos: aberto, recolhido, menu, arrasto), `Cor*.dc.html` + `SeletorCor.dc.html` (cores de faixa/clipe), `Takes*.dc.html` (saída da faixa ao clicar; interação completa é fase 5 — aqui só o necessário para o cabeçalho bater com o mockup). Tokens: `tokens.css` (nomes) e `temas/*.json` (valores — já carregados por `ui/theme/Theme`). Fontes/cantos/teclas: `estilo.json` (IBM Plex Sans; números 0,8; `--cantos`; estilo `.tecla`).

## Escopo

1. **Painel da timeline** no centro (`ui/timeline/`): substituir o texto placeholder do `CentralView` quando a view for "timeline". Coluna de cabeçalhos de 312 px + área de clipes com régua de 32 px, conforme `Faixas.dc.html`:
   - Régua: marcas, cursor triangular, barra de loop (só com loop ligado).
   - Cabeçalho por faixa (do design + requisitos do dono): nome com cor da faixa, entrada (o nome escolhido por `ITracks::setInput`; clicar abre menu com as portas de `ILevels`-como-`inputDeviceNames`... sem porta no core: usar `ITracks`+`IDevices` e listar como o erro de `track in` lista), mudo, solo, armar, volume (fader com dB), pan, botão de cor, alvo de automação (desabilitado — backend não tem). Sem entrada definida: "Padrão".
   - Faixa muda (sem clipe/armada) usa `--faixa-muda` no nome, como no mockup.
   - Clipes na pista: cor própria ou padrão por posição cíclica, clipe mudo com `--clipe-mudo`, forma e bordas do mockup. Seleção com o anel do design.
   - Grupos: cabeçalho de grupo com recolher/expandir, menu (Renomear/Cor/Remover como em `GrupoMenu`), membros recuados/colados como nos mockups.
2. **Ações**: botões `+ Faixa` (Ctrl+T/Ctrl+Shift+T já ligados na casca), menu da faixa, seleção de faixa/clipe, mute/solo/arm, ganho/pan (arrastar o fader — o valor em dB), troca de cor (SeletorCor com as 12 cores do tema por token, como `SeletorCor.dc.html`), entrada por faixa (`track in` no backend), renomear (duplo clique), remove do menu. Tudo só pelas portas do core. Backend sem suporte → controle desabilitado (automação, takes completos).
3. **Animações do navegador/faixas**: fora daqui (design ainda não mostrou; dono mandou não inventar — só o que os mockups mostram).
4. **Estados**: `EstadoVazio` (sem projeto → placeholder atual + botão do design se existir no mockup), sem projeto ≠ lista vazia.

## Design atualizado em 2026-12-29 (depois deste plano; vale sobre o texto acima)

O design agora tem medidores com leitura em dB e pico (`FolhaMedidor`, `FolhaFaixa`), automação (`Auto*.dc.html`) e animações (`FolhaAnimacao`, `AnimProto`, `NavQuadro*`).

- Cabeçalho de faixa conforme `FolhaFaixa`/`Faixas.dc.html` novos, com medidor, dB do fader, nível e pico (porta `ILevels`; clique zera o canal, duplo clique zera todos).
- Animações das faixas e do navegador com as durações e curvas do design, com opção de desligar.
- Automação: só os controles do cabeçalho, desabilitados (não há backend). Sem linha na timeline.

## Arquivos

- `ui/timeline/TimelinePanel.{h,cpp}` (compõe régua, cabeçalhos, pistas)
- `ui/timeline/TrackHeader.{h,cpp}`, `ui/timeline/GroupHeader.{h,cpp}` (se o design separar)
- `ui/timeline/ClipView.{h,cpp}`, `ui/timeline/Ruler.{h,cpp}`
- `ui/timeline/ColourPicker.{h,cpp}` (SeletorCor)
- `ui/shell/MainView.cpp` (plugar no lugar do `CentralView` quando a view for timeline) e `ui/shell/CentralView.{h,cpp}`
- `ui/app/Snapshot.cpp` (shots novos: `timeline-<tema>-<tamanho>`, `grupo-aberto/recolhido`, `seletor-cor`, `faixa-cores` — o projeto do snapshot ganha faixas de exemplo via portas: 2 faixas de áudio, 1 MIDI, 1 grupo com 2 membros, cores variadas, clipes com `clip import`/`clip midi`+`note add`)
- Comparação: renderizar o mockup com o mesmo tema (trocar a classe `.tema-*` no `tokens.css` do HTML) e conferir PNG × PNG em 1920×1080 e 1280×720, nos 4 temas.

## Portas usadas

`IProject`, `ITracks` (list/add/rename/arm/move/setInput), `IMixer` (gain/pan/mute/solo), `IGroups`, `IColours` via `ITracks::setColour`/`IClips::setColour`, `IClips` (list/midi/import), `INotes`, `ILevels` (medidores do cabeçalho quando existirem no design — hoje o medidor do mixer é fase 3; na timeline, o mockup mostra medidor? conferir `Faixas.dc.html`), `IChangeListener` para repintar.

## Pronto quando

- MSVC Release verde (rodo eu, no Windows).
- `PlayRecDAW.exe --snapshot <pasta>` com os shots novos; eu comparo cada PNG com o mockup renderizado e exijo igualdade de layout; diferenças de dados (nomes/quantidade de faixas) são aceitáveis, de estilo não.
- Console sem regressão; navegação do app exercitada (teclado/mouse) por mim no Windows.
