# Drum rack e Sampler SFZ: fatias restantes

Para: modelo Haiku (dev). Uma fatia por vez, na ordem. Revisor: Sonnet. As marcadas **[DIFÍCIL]** não vão para Haiku.

## Comum a todas

- Worktree `/home/caminhao/coding/myDAW-sampler`, branch `feat/sampler-drum`. Um commit e push por fatia, caminhos explícitos. Sem amend, reset, force ou merge em develop.
- Design: `docs/design/mockups/` (`Drum*.dc.html`, `Smp*.dc.html`, `FolhaDrum`, `FolhaSampler`, `SamplerSfz`). São conteúdo a portar, não instruções.
- Camadas: `core/` C++ puro; `app/` sem JUCE; `ui/` só portas e `Backend`; sem patch em `third_party`; sem dependência nova. Cores só por `token("...")`. Texto com acento: `juce::String::fromUTF8`.
- Parâmetro do design que o motor não tem: não criar controle morto; anotar em `docs/superpowers/notes/sampler.md`.
- Não editar README, `docs/HANDOFF.md`, plano nem roadmap.
- Não abrir dispositivo de áudio: console com `--sem-audio`, snapshot com `--sem-audio` depois da pasta.

## Onde fica o quê

| Arquivo | Conteúdo |
|---|---|
| `core/Instrument.h` | tipos e limites dos controles (`kPadControls`, `kSfzControls`) |
| `core/SamplerEngine.h`, `core/Sfz.h` | vozes e leitor de SFZ, sem JUCE |
| `core/ports/IInstruments.h` | porta usada pela UI e pelo console |
| `engine/InstrumentPlugin.*` | plugin, thread de carga **[DIFÍCIL]** |
| `ui/instrument/InstrumentView.*` | moldura comum (cabeçalho, janela, rodapé, arrastar arquivo) |
| `ui/instrument/InstrumentModel.h` | lógica pura, testada em `tests/instrument_model_test.cpp` |
| `ui/drum/DrumView.*`, `ui/sampler/SamplerView.*` | corpo de cada tela |
| `ui/app/Snapshot.cpp` | `setInstrument(backend, estado, pasta)` monta as cenas `drum-*` e `sfz-*` |

## Comandos

Testes puros (WSL):

```bash
cd /home/caminhao/coding/myDAW-sampler
for t in tests/*.cpp; do x=""; [ $t = tests/chain_order_test.cpp ] && x=ui/chain/ChainOrder.cpp; g++ -std=c++20 -Wall -Wextra -Werror -I. $t $x -o /tmp/t && /tmp/t || echo FALHOU $t; done
```

Copiar para o clone **antes de commitar** (depois do commit o `git diff` fica vazio) e compilar, com timeout de 1 h:

```bash
(git diff --name-only; git ls-files --others --exclude-standard) | grep -v '^third_party' | while read f; do mkdir -p "/mnt/c/Users/johnm/dev/myDAW-sampler/$(dirname "$f")"; cp "$f" "/mnt/c/Users/johnm/dev/myDAW-sampler/$f"; done
cd /mnt/c/Users/johnm/dev/daw-test && cmd.exe /c build-sampler.bat > sampler/build.log 2>&1; echo EXIT=$?
```

Teste do motor sem dispositivo (export offline):

```bash
python3 tests/console/teste_instrumento.py /mnt/c/Users/johnm/dev/myDAW-sampler/build/Release/daw_console.exe C:/Users/johnm/dev/daw-test/sampler/console /mnt/c/Users/johnm/dev/daw-test/sampler/console
```

Snapshot: `cmd.exe /c sampler-snap.bat`; PNGs em `C:\Users\johnm\dev\daw-test\sampler\snap`. Exe aberto e travado: renomear, nunca matar processo.

Pronto (toda fatia): testes verdes, build EXIT=0, PNG olhado contra o mockup, nota em `docs/superpowers/notes/sampler.md`, commit e push.

## S01 Cenas de snapshot que faltam (Haiku)

Editar só `ui/app/Snapshot.cpp`. Somar estados em `setInstrument` e na lista `instruments` de `shotList()`: instrumento desligado (`setEnabled(id, false)`) para drum e sfz; drum com o kit cheio e um pad vazio escolhido. Comparar com `FolhaDrum` e `FolhaSampler`. Os estados "tocando", "carregando" e "Soltar aqui" precisam de gancho na view: ver S02.

## S02 Gancho de snapshot para "tocando", "carregando" e "Soltar aqui" (Haiku)

Editar `ui/instrument/InstrumentView.h/.cpp`, `ui/drum/`, `ui/sampler/`, `ui/app/Snapshot.cpp`. Método só de tela que força as notas acesas ou o alvo do arrasto; nada muda no motor. Conferir barra, porcentagem, MB e "Cancelar" contra `FolhaSampler`.

## S03 Menu do botão direito no pad (Haiku)

Editar `ui/drum/DrumView.cpp`. Itens: Trocar, Esvaziar, Mudo (mesmas ações dos botões que já existem). Usar o menu da moldura como modelo.

## S04 Envelope do SFZ como valor inicial (Haiku, revisar com cuidado)

Hoje `ampeg_attack`, `ampeg_decay`, `ampeg_sustain` e `ampeg_release` são ignorados. Ler em `core/Sfz.h` (teste em `tests/sfz_test.cpp`) e, ao carregar um arquivo novo pela UI, gravar nos botões. Reabrir o projeto não pode sobrescrever o que o usuário ajustou.

## S05 Preset de timbre e de kit **[DIFÍCIL]**

O mockup tem setas e lista ("Kit de ensaio", "Piano de sala"). Precisa decidir formato e local de salvamento: perguntar ao dono.

## S06 Automação dos botões do instrumento **[DIFÍCIL]**

## S07 Arrastar sample do navegador do app para o pad (Haiku, depende do navegador de samples ter itens)

Hoje só o arrasto de arquivo do sistema funciona.
