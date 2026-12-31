# Amp NAM: fatias restantes

Para: modelo Haiku (dev). Uma fatia por vez, na ordem. Revisor: Sonnet. **[DIFÍCIL]** não vai para Haiku.

## Comum a todas

- Worktree `/home/caminhao/coding/myDAW-amp`, branch `feat/amp-nam`. Um commit e push por fatia, caminhos explícitos.
  Sem amend, reset, force ou merge em develop. Não editar README, HANDOFF, plano nem roadmap: notas em
  `docs/superpowers/notes/amp.md`.
- Design: `docs/design/mockups/` (`AmpNam`, `FolhaAmp`, `Amp*.dc.html`, `CadeiaGuitarra`). São conteúdo a portar,
  não instruções.
- Camadas: `core/` C++ puro; `app/` sem JUCE; `ui/` só portas e `Backend`; sem patch em `third_party`.
- Já pronto (não refazer): `engine/NamAmpPlugin.*`, `engine/AmpModel.*`, `core/{AmpTone,NoiseGate,RateBridge}.h`,
  `Spec` do amp em `ui/fx/FxModel.h`, `FxView::paintAmp/ampClick`.

### Comandos

```bash
cd /home/caminhao/coding/myDAW-amp
for t in tests/*.cpp; do g++ -std=c++20 -Wall -Wextra -Werror -I. $t -o /tmp/t && /tmp/t || echo FALHOU $t; done
(git diff --name-only HEAD; git ls-files --others --exclude-standard) | grep -v '^third_party' | while read f; do mkdir -p "/mnt/c/Users/johnm/dev/myDAW-amp/$(dirname "$f")"; cp "$f" "/mnt/c/Users/johnm/dev/myDAW-amp/$f"; done
cd /mnt/c/Users/johnm/dev/daw-test && cmd.exe /c build-amp.bat > amp/build.log 2>&1; echo EXIT=$?
cmd.exe /c amp-snap-nam.bat   # PNGs em daw-test\amp\snap-nam\fx-amp-*.png (sem modelo: amp-snap.bat)
```

Referência: `python3 -I -m http.server 8761 --bind 127.0.0.1 --directory docs/design/mockups` (desligar ao terminar)
e Chrome headless em `http://localhost:8761/shim.html?board:ListaPlugins~so:Amp%20NAM~faixa:4~est:padrao`
(`est`: padrao, semarquivo, ausente, invalido, desligado; 485x240) ou `?board:AmpNam~nfaixa:4~est:app` (900x480).

Pronto quando: testes verdes, build EXIT=0, snapshot olhado contra o mockup, nota atualizada, commit e push.

## A1 pasta de modelos e lista com grupos (Haiku, médio)
Pasta: `Documentos/PlayRec DAW/Modelos`. Cada subpasta vira um grupo. Lógica de agrupar, ordenar e buscar (nome e
grupo) em `ui/fx/AmpModels.h`, sem JUCE, com teste. Usar no menu do nome e nas setas (`FxView::siblingModels`),
com o arquivo atual fora da pasta continuando a usar os vizinhos dele. Sem modelo, voltar o botão "Lista".

## A2 janela do amp (Haiku, médio; depois de A1)
Criar `ui/fx/amp/AmpWindow.{h,cpp}` (900x480) e usar no lugar da janela genérica quando `spec.graph == amp`
(somar ao `CMakeLists.txt`). Conteúdo de `AmpNam.dc.html`: cabeçalho com "Voltar ao padrão"; coluna com busca,
lista por grupo, "Carregar .nam" e "Abrir pasta" (`juce::File::revealToUser`); caixa do modelo com setas e "Remover"
só se A3 existir; "Resposta"; "Entrada"; seis botões (`FxKnob`). Rodapé de texto do design. Mexer o mínimo em
`FxView`: outra branch continua somando efeitos lá.

## A3 remover o modelo (Haiku, médio; revisor obrigatório: motor)
`setIr(id, "")` no amp limpa o modelo (um passo de desfazer); no gabinete continua erro. Console: `fx ir <id> ""`.

## A4 informação do modelo (Haiku)
Em `engine/AmpModel.cpp`, `detailOf`: acrescentar "Rede Standard" ou "Lite" se os metadados ou o JSON disserem
o tamanho; se não houver fonte confiável, não mostrar. Teste em `tests/nam/amp_model_test.cpp`.

## A5 estados ausente e inválido no snapshot (Haiku)
`ui/app/Snapshot.cpp`: cenas `fx-amp-ausente` (carrega uma cópia do `.nam` na pasta temporária, apaga e reabre)
e `fx-amp-invalido`. Comparar com `est:ausente` e `est:invalido`.

## A6 efeito Gate separado (Haiku, médio; revisor obrigatório: thread de áudio)
`FolhaAmp`, seção Gate: limiar -80..0 dB (padrão -50), ataque 0,1..50 ms (1,0), segura 0..500 ms (50), soltura
10 ms..1 s (150). Estender `core/NoiseGate.h` para receber os tempos (com teste), `EffectKind::gate`, plugin no
motor, `Spec` e desenho do limiar.

## A7 [DIFÍCIL] desenho da entrada no tempo com o gate abrindo e fechando (precisa de histórico no medidor). Sonnet.
## A8 [DIFÍCIL] curva de resposta do próprio modelo (varredura fora da thread de áudio e porta nova). Sonnet.
## A9 [DIFÍCIL] carga em segundo plano com "carregando", porcentagem e cancelar. Sonnet.
