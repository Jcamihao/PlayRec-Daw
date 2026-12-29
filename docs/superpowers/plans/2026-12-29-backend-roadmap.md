# Roadmap do backend

Fonte única da ordem de trabalho do backend. Cada fase vira uma branch `feat/` própria, com plano detalhado escrito antes de começar. "Motor" indica base que o Tracktion provavelmente já traz; conferir nos headers antes de planejar, pois nada disso foi testado.

| Fase | Entrega | Observação | Estado |
|---|---|---|---|
| 1 | Cores de faixa e clipe; grupos de faixas | Motor: FolderTrack | em andamento (feat/cores-grupos) |
| 2 | Takes e comping | Motor: CompManager | pendente |
| 3 | Efeitos básicos: EQ, compressor, reverb, delay | Motor: efeitos internos | pendente |
| 4 | Sampler e drum rack | Motor: sampler interno | pendente |
| 5 | Ferramentas MIDI: quantizar, transpor, humanizar | | pendente |
| 6 | Capture MIDI | Motor: gravação retroativa | pendente |
| 7 | Itens da barra superior: tap tempo, fórmula de compasso, teclado do computador como MIDI, taxa de amostragem e CPU | inclui medidores de nível para o mixer | pendente |
| 8 | Navegador: pastas, busca, pré-escuta, favoritos | depois das fases 3 e 4, para listar o que é interno | pendente |
| 9 | Warping na timeline | hoje só o áudio em slot segue o andamento | pendente |
| 10 | Controlador MIDI mapeável | depende de o dono ter um controlador | pendente |
| 11 | Trava de escala no piano roll | | pendente |
| 12 | Step sequencer | Motor: StepClip | pendente |

## Fora do escopo

Sintetizadores próprios, Max for Live, Ableton Link, Push, MPE, ARA 2, busca por som parecido, afinações alternativas e racks com macros.

## Sem decisão

Automação e sends/retornos: propostos, aguardando o dono. O design de 2026-12-28 os deixa fora das telas.
