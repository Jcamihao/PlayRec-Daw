# Plano — telas fase 4: Session view (feat/telas-session)

Base: `feat/telas-mixer` (ainda não mergeada: espera o teste do dono). Regra: tela IDÊNTICA ao design.
Fontes: `Session*.dc.html`, `FolhaSlot.dc.html`, `CorSession.dc.html`, `CorSlot.dc.html`, `TransSession*.dc.html`, `NavSlot.dc.html`, `NavRecolhidoSession.dc.html`.

## Escopo
- Botão Session/Timeline da barra troca a vista; a barra muda como em `TransSession`.
- Grade de faixas × cenas com todos os estados de slot do design (vazio, com clipe, tocando, na fila, gravando, parando), cena/lançar cena, parar faixa, parar tudo, quantização de lançamento, canais embaixo como no design (reusar `ui/mixer`/`ui/widgets`).
- Ações só pelas portas do core: criar clipe MIDI no slot, importar áudio no slot, lançar, parar, renomear, cor, remover, cenas.
- Sem backend = desabilitado; o que o design não mostra não se inventa.
- Código em `ui/session/`. Cenas novas no `--snapshot`, 4 temas, 1024x600 a 4K.

## Pronto quando
Build verde, PNGs comparados com o mockup (shim), app exercitado, console sem regressão, HANDOFF atualizado.
