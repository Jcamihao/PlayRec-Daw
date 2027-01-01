# Roadmap do backend

Fonte única da ordem de trabalho do backend. Cada fase vira uma branch `feat/` própria, com plano detalhado escrito antes de começar. "Motor" indica base que o Tracktion provavelmente já traz; conferir nos headers antes de planejar, pois nada disso foi testado.

| Fase | Entrega | Observação | Estado |
|---|---|---|---|
| 1 | Cores de faixa e clipe; grupos de faixas | Motor: FolderTrack | feita (2026-12-29) |
| 2 | Takes e comping | Motor: takes próprios (CompManager não usado) | feita (2026-12-29) |
| 3 | Efeitos básicos: EQ, compressor, reverb, delay | Motor: efeitos internos | motor e telas feitos na branch `feat/telas-completas`; falta teste do dono |
| 4 | Sampler e drum rack | Motor: sampler interno | feita (2026-12-30, sem console Windows) |
| 5 | Ferramentas MIDI: quantizar, transpor, humanizar | | feita (2026-12-30, sem console Windows) |
| 6 | Capture MIDI | Motor: gravação retroativa | pulada: Tracktion desta versão não tem CaptureManager; falta gravar MIDI ao vivo |
| 7 | Itens da barra superior: tap tempo, fórmula de compasso, teclado do computador como MIDI, taxa de amostragem e CPU | inclui medidores de nível para o mixer | pendente |
| 8 | Navegador: pastas, busca, pré-escuta, favoritos | depois das fases 3 e 4, para listar o que é interno | pendente |
| 9 | Warping na timeline | hoje só o áudio em slot segue o andamento | pendente |
| 10 | Controlador MIDI mapeável | depende de o dono ter um controlador | pendente |
| 11 | Trava de escala no piano roll | | feita: backend (2026-12-30); a trava visual é da tela |
| 12 | Step sequencer | Motor: StepClip | feita (2026-12-30, sem console Windows) |
| 13 | Separação de stems: clipe vira grupo com uma faixa por stem | Stem-Machine: `python/separate.py`, `python/roformer.py`, como processo separado | feita em feat/stems (2026-12-30); demucs não rodou aqui |
| 14 | BPM e batidas do áudio importado | Stem-Machine: `python/beats.py`; ajuda a fase 9 | cancelada (2026-12-30): Stem-Machine não entra no DAW |
| 15 | Acordes e seções como marcadores na timeline | Stem-Machine: `python/chords.py`, `python/sections.py` | cancelada (2026-12-30): Stem-Machine não entra no DAW |
| 16 | Detecção de tom | Stem-Machine: `src/shared/key.ts`, reescrito em C++; alimenta a fase 11 | cancelada (2026-12-30): Stem-Machine não entra no DAW |
| 17 | Palco: setlist e preparação da próxima música | ideia do Stem-Machine | suspensa (2026-12-30): o dono quer reformular |
| 18 | Palco: pad contínuo, PAN L/R (click no retorno, música no PA) e metrônomo sem projeto | ideia do Stem-Machine | suspensa (2026-12-30): o dono quer reformular |
| 19 | Palco: controle remoto pelo celular na rede local, com PIN | ideia do Stem-Machine | suspensa (2026-12-30): o dono quer reformular |
| 20 | Download de áudio do YouTube | ideia do Stem-Machine; só conteúdo com permissão | pendente |

| 21 | Canal de entrada por faixa (hoje todas gravam a mesma entrada) | antes da fase 2 das telas | pendente |
| 22 | Automação de volume, pan e parâmetros de plugin, desenhada na timeline | decidido pelo dono em 2026-12-29; cabeçalho da faixa escolhe o alvo; a linha só aparece com um alvo selecionado | parcial na branch `feat/telas-design-2` (2026-12-30): linha de automação na faixa, com alvo pelo botão Automação, criar, arrastar e apagar pontos (Delete); desfazer no backend. NÃO verificado: arrasto com mouse no app aberto, fader e pan seguindo a reprodução, e a linha no modo estreito |
| 23 | Gabinete IR: efeito que carrega um `.wav` de resposta ao impulso, com volume, corte de graves, corte de agudos e mistura | `juce::dsp::Convolution`; o mesmo motor serve a um reverb por convolução; incluir só IRs com licença de distribuição; depois da fase 3 | feito (motor e tela) na branch `feat/telas-completas`; falta teste do dono |
| 24 | Overdrive e distortion próprios, com oversampling e filtro de tom | `juce::dsp::WaveShaper` e `Oversampling`; depois da fase 3 | feito (motor e tela) na branch `feat/telas-completas`; falta teste do dono |
| 25 | Amplificador com Neural Amp Modeler | NeuralAmpModelerCore (licença MIT); usar com a fase 23; depende do monitor por faixa | feito na branch `feat/telas-completas`; falta teste do dono; som não verificado |
| 26 | Tocador de samples SFZ para piano e outros instrumentos | sfizz (conferir a licença antes de embutir); piano Salamander Grand (CC-BY, exige crédito); depois da fase 4 | feito com leitor SFZ próprio (sem sfizz) na branch `feat/telas-completas`; falta teste do dono; limites em `docs/superpowers/notes/sampler.md` |
| 27 | Timbres prontos: salvar uma cadeia inteira (instrumento, amp, IR, EQ, compressor, efeitos) com nome e aplicar com um clique; presets para violão, guitarra e piano | depende das fases 3, 23, 25 e 26; só incluir no app material com licença de distribuição | feito na branch `feat/telas-completas`; falta teste do dono; sem presets de fábrica |
| 28 | Baixa latência: ASIO, escolha do tamanho do buffer e modo de baixa latência do WASAPI, com a latência informada pelo dispositivo | o dono já tem ASIO4ALL; exige o SDK ASIO da Steinberg (conferir a licença antes de embutir); medido pelo dono em 2026-12-30: cerca de 10 ms no WASAPI | aprovado, começa quando um agente liberar |
| 29 | Ícone por faixa e por grupo, escolhido pelo usuário, desenhado no bloco de cor do cabeçalho | ícones em `docs/design/mockups/FolhaMusica.dc.html`; salvar no projeto, com desfazer e comando no console; depois do layout da timeline (etapa 1b do plano das telas) | feito na branch `feat/telas-design-2` (2026-12-30): ícone por faixa e por grupo, aba "Ícone" no seletor de cor, desfazer, `track icon <id> <nome>\|none`, salvo no projeto. Verificado: build Windows exit 0 e snapshot (`icone-faixa`, `icones-linhas`). NÃO verificado: escolha pelo mouse no app aberto, desfazer e o comando no console |
| 30 | Voz ao vivo: uma cadeia para cantar em tempo real com redutor de ruído, autotune, harmonizer (coro natural, preservando o formante, guiado pelo tom ou por acordes MIDI), reverb e presets ("Limpo", "Worship" e os criados pelo usuário) | referência: LOVA (visto pelo dono em 2026-12-30). Redutor de ruído candidato: RNNoise (BSD, conferir antes de embutir). Depende da baixa latência (28) e dos presets (27) | pendente |

### Voz ao vivo (item 30): o que o dono viu no LOVA (2026-12-30)

É uma tela só; a nossa deve ser melhor. Motor de áudio, entrada, saída, buffer e canal de entrada o app já tem.

- Controles: tipo de voz para o afinador (na imagem, "média"; presume-se grave, média ou aguda), tom da música, escala ligada ao tom, andamento (controle deslizante, 90 BPM na imagem), ganho de entrada e volume de saída (começam em 0 dB).
- Presets de um clique (um clique liga, outro desliga), somáveis: back vocal (soprano, contralto, tenor, baixo); harmonias (duas vozes acima); delay intenso com repetições longas; autotune natural (nota firme, voz natural), moderno (efeito marcado), robótico e trap (o mais pesado).
- Coral à parte (I AM CHOIR, amiaudio.io): o dono pediu em 2026-12-30 para esquecer por enquanto. O escopo do item 30 é o que está acima.

Animações (pedido do dono, 2026-12-29): abrir e fechar o navegador, e recolher/expandir, criar e remover faixas na timeline.

Medidores (pedido do dono, 2026-12-29): o fader mostra o valor em dB dele; abaixo do medidor aparecem o nível atual e o maior pico que o canal já atingiu (clicar zera o pico). Vale para todo medidor do app (mixer, cabeçalhos da timeline/arrangement e Session view). Exige leitura de nível no backend (fase 7), que passa a vir antes do mixer.

O cabeçalho de cada faixa tem (pedido do dono, 2026-12-29): alvo de automação (dispositivo e parâmetro), canal de entrada, ativar/mudo, solo, armar, volume e pan.

O produto serve para produção e para palco (decisão do dono, 2026-12-29). Na fase 10, o "aprender" MIDI segue a lógica de `src/shared/midi.ts` do Stem-Machine. O Stem-Machine fica em `/home/caminhao/coding/praxis./stem-machine` (fork sob licença MIT).

## Fora do escopo

Sintetizadores próprios, Max for Live, Ableton Link, Push, MPE, ARA 2, busca por som parecido, afinações alternativas e racks com macros.

## Sem decisão

Sends/retornos: propostos, aguardando o dono. Automação: aprovada (fase 22). O design de 2026-12-28 os deixa fora das telas.
