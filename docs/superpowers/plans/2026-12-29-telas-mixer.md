# Plano — telas fase 3: mixer (feat/telas-mixer)

Regra: tela IDÊNTICA ao design de `docs/design/mockups/`. Fontes: `Mixer*.dc.html`, `MixerTela.dc.html`, `Canais.dc.html`, `FolhaMixer.dc.html`, `FolhaMedidor.dc.html`, `Abas.dc.html`, painel inferior de `Main.dc.html`.

## Escopo
- Painel inferior com abas (Mixer ativo; Piano roll e Plugins desabilitados até a fase 6), botões da barra de transporte que abrem e fecham o painel, e a tela de mixer inteira.
- Canal: cor, número e nome, lista de plugins (só nomes, pela porta existente; sem travar a UI), fader em dB, pan, mudo, solo, armar, medidor com nível e pico (porta `ILevels`; clique zera o canal, duplo clique zera todos). Canal master. Grupos como no design (grupo não tem medidor no motor: mostrar sem leitura).
- Mesmos valores que os cabeçalhos da timeline; um arrasto = um passo de desfazer; reaproveitar o desenho de medidor/fader de `ui/timeline/` movendo para `ui/widgets/`.
- O que não tem backend fica desabilitado; o que o design não mostra não se inventa.
- Trocar o rótulo "Sem ent." por "Padrão" (decisão do dono, 2026-12-29).
- Cenas novas no `--snapshot`: mixer por tema e tamanho, grupo aberto e recolhido, solo, vazio, tela cheia.
- Código em `ui/mixer/`.

## Pronto quando
Build verde, PNGs comparados com o mockup renderizado pelo shim (`tools/mockserve/`), app exercitado, console sem regressão, HANDOFF atualizado.
