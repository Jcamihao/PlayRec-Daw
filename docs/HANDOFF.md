# Handoff

Última atualização: 2026-12-29

## Ponto de retomada imediato

A fase 1 das telas está na `develop` (merge 3039f99, build Release verde em 2026-12-29): app `build\PlayRecDAW_artefacts\Release\PlayRecDAW.exe` no clone `C:\Users\johnm\dev\myDAW`. Console: `build\Release\daw_console.exe`. Compilar com VS Build Tools 2022. Submódulos com o Git do Windows (`git -c core.longpaths=true submodule update --init --depth 1`). Projetos de teste só em `C:\Users\johnm\dev\daw-test`.

Item 1 do `docs/PROMPT-CONTINUAR.md` está pronto e na `develop` (branch `feat/entrada-e-nivel`): **entrada por faixa** (`track in <id> <porta|padrao>`; porta é um canal da entrada escolhida em `in` — ex.: "Input channel 1" — e o erro lista as disponíveis; salvo em `dawInput`, com undo) e **nível/pico** (porta `ILevels`; `level ls`, `level reset <id|master>`; conferido no Windows: master -6,8 dB com clique tocando, pico retido, reset ok; `rec` gravou WAV de verdade com `track in` aplicado). Detalhe do motor: medidor só se mexe com o transporte rodando; medidor de grupo ainda não (motor não mede submix). Próximo: **item 2, `feat/telas-timeline`** — timeline e lista de faixas idênticas aos mockups (Faixas, Grupo*, Cor*, SeletorCor), conferidas por `--snapshot` contra o mockup renderizado.

Fluxo que fechou o loop nesta máquina (WSL + Windows do dono): código no repo WSL e push; no Windows `git pull --ff-only \\wsl.localhost\Ubuntu\home\caminhao\coding\myDAW <branch>` (o git do Windows não tem chave SSH; host keys do GitHub gravados em `C:\Users\johnm\.ssh\known_hosts` com fingerprint conferido); build com `C:\Users\johnm\build-feat.bat` chamado por `cmd.exe`; console exercitado por PowerShell via stdin/stdout (padrão `smoke2.ps1`; nunca chamar `ReadLineAsync` com tarefa anterior pendurada).

Não verificado: escala do Windows 125-200%, troca de monitor, redimensionar ao vivo, mouse e teclado reais, ícone no Explorer; o dono ainda não conferiu o app. Lista de plugins do navegador desligada (o scan trava a tela).

## Requisitos do dono para as telas (2026-12-29)

- Telas idênticas ao design (`docs/design/mockups/`).
- Nome PlayRec DAW; ícone do `FolhaLogo` no tema padrão `espaco`; título em Archivo.
- Navegador aberto por padrão, Ctrl+B recolhe; responsivo em qualquer resolução; abre com projeto vazio.
- Ctrl+T faixa de áudio, Ctrl+Shift+T faixa MIDI.
- Cabeçalho de faixa: entrada, mudo, solo, armar, volume, pan, alvo de automação (linha só com alvo selecionado).
- Todo medidor: dB do fader, nível e pico retido (clique zera).
- Animações no navegador e nas faixas.
- Automação, medidores e animações ainda não estão no design: não inventar.

## 1. Projeto

DAW pessoal (nome provisório "daw"), para uso próprio, sem pagar Ableton. A fase 1 é o backend completo, operado por console. As telas vêm depois, na linha visual do Ableton e do OpenDaw. O objetivo final inclui um gerador de faixas estilo Suno.

## 2. Repositório

Código local em `/home/caminhao/coding/myDAW` (WSL) e `C:\Users\johnm\dev\myDAW` (build no Windows). Remoto privado `origin` = `git@github.com:Jcamihao/myDAW.git` (criado pelo dono em 2026-12-29). Branches: `master`, `develop` e a de trabalho.

### Branch de trabalho

- Branch atual: `feat/telas-timeline` (tipo: feat; base: `develop`; criada em 2026-12-29, já enviada ao remoto `origin`)
- Estado: só tem o commit do plano (`eb21d9f`); nenhum código da timeline escrito ainda
- Próximo merge previsto: ao fim da fase 2, em `develop` com `--no-ff`

## 3. Stack

C++20, CMake 3.22 ou superior, Tracktion Engine v3.2.0, JUCE no commit 19edd538429c93d277bf95b55aaa7e3eb545f951, SoundTouch, MSVC (Visual Studio 2022), Windows com WASAPI. Dependências como submódulos Git em `third_party/`.

Camadas: `core/` (tipos e portas, C++ puro) ← `engine/` (Tracktion) ← `app/` (console e composição). O `Edit` do Tracktion é a única fonte da verdade.

## 4. Como rodar

No Windows:

```bat
git submodule update --init
cmake -B build
cmake --build build --config Release
```

Depois rodar `daw_console`. Os comandos estão no `README.md` (`help` lista no console).

### Armadilhas de ambiente

- Não usar `--recursive` nos submódulos: o JUCE dentro do Tracktion usa SSH e não é necessário.
- Os submódulos foram adicionados com `--depth 1`.
- A máquina WSL é fraca e não tem CMake. Lá só se confere com `g++ -fsyntax-only`, um processo por vez, com `nice -n 19 ionice -c3 taskset -c 0,1`:
  `g++ -std=c++20 -fsyntax-only -I. -Ithird_party/tracktion_engine/modules -Ithird_party/JUCE/modules -DJUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1 -DJUCE_WEB_BROWSER=0 -DJUCE_USE_CURL=0 -DJUCE_PLUGINHOST_VST3=1 -DTRACKTION_ENABLE_TIMESTRETCH_SOUNDTOUCH=1 <arquivo.cpp>`
- Placa do dono: Behringer UMC2. Monitorar pelo botão Direct Monitor da própria placa (não há monitoração por software).

### Roteiro de conferência no Windows ("Pronto quando" do design)

Trocar `<id>`, `<clipe>` e `<plugin>` pelos valores que o console mostrar.

1. Compilar sem erro (os três comandos acima).
2. Dispositivos: `devices`, `out <nome>`, `in <nome>` (UMC2), `midiin <nome>`.
3. Projeto: `new "C:\musica teste\não.tracktionedit"` (caminho com espaço e acento).
4. Gravar áudio: `track add audio voz`, `track arm <id> on`, `rec`, `stop`, `clip ls`, `seek 0`, `play`. Conferir o som e o arquivo gravado na pasta do projeto.
5. MIDI em VST3: `track add midi synth`, `plugin scan`, `plugin load <id> <plugin>`, `plugin show <plugin id>`, `clip midi <id> 0 4`, `note add <clipe> 60 0 1`, `play`. Repetir com `track arm <id> on` e o teclado ao vivo.
6. Mixer: `gain`, `pan`, `mute`, `solo`, `master`, ouvindo cada um.
7. Session view: `scene count 2`, `slot midi <id> 0 4`, `slot import <faixa de áudio> 0 <arquivo>`, `launch scene 0`, `quantize beat`, `launch clip`, `stop track <id>`, `stop all`, `stop`.
8. Desfazer e refazer: `undo` e `redo` depois de criar faixa, nota e clipe de slot.
9. Persistência: `save`, `close`, `open <arquivo>`, conferir `track ls`, `clip ls`, `plugin ls <id>` e o som.
10. Exportar: `stop`, `export "C:\musica teste\saída.wav"`. Ouvir o WAV (timeline, VST3, mixer e master; sem slots). Repetir o mesmo comando deve dar erro. Depois do export, `play` deve continuar soando.
11. Erros: comando sem projeto, `rec` sem faixa armada, id inexistente. Nenhum pode derrubar o programa.

## 5. Planos

- Design: `docs/superpowers/specs/2026-12-28-daw-base-design.md`
- Plano do backend (8 tarefas): `docs/superpowers/plans/2026-12-28-daw-backend.md`

- Decisão do dono (2026-12-29): o app terá troca de tema, com vários temas. As telas nascem com todas as cores vindas de tokens nomeados por função, sem cor fixa no código.

- Decisão do dono (2026-12-29): a lista lateral de faixas permite agrupar, desagrupar e recolher/expandir grupos. Feito no backend com `FolderTrack`. Isso revoga "sem grupos" no mixer.

- Pedido do dono (2026-12-29): takes e comping. Na `develop` desde 2026-12-29: takes próprios no estado da faixa (sem `CompManager`), comandos `take ls|use|rename|rm`, detalhes no README ("Takes e comp"). Revisado em 2026-12-29 (loop, parada fora do `stop`, mudança de tempo, grupos, duas faixas armadas, export conferido por amostra, takes MIDI injetados no XML). Falta: gravação MIDI real e desconexão de dispositivo durante a gravação (não testadas; ao desconectar, o motor pode descartar o que está sendo gravado).
- Pedido do dono (2026-12-29): o usuário escolhe a cor de cada faixa e de cada clipe gravado; a cor aparece na timeline, Session view, mixer e lista lateral. Falta no backend.

- Pedido do dono (2026-12-29): painel navegador na lateral para escolher plugins VST3, samples e afins, com busca, filtros e favoritos. O backend só tem `plugin scan`/`load` e importação de áudio.

- Pedido do dono (2026-12-29): barra superior nos moldes da do Ableton. Proposta, a confirmar com o dono: incluir tap tempo, fórmula de compasso, seguir o cursor, teclado do computador como MIDI, taxa de amostragem e CPU; deixar de fora Link, groove, escala, automação, punch, capture e mapeamento de teclas/MIDI.

- Ordem do backend: `docs/superpowers/plans/2026-12-29-backend-roadmap.md` (fonte única, aprovado incluir em 2026-12-29).

- Cores de faixa/clipe e grupos (submix, um nível) estão na `develop` desde 2026-12-29: comandos `group` e `color` no README. Não verificado: audição real, gravação MIDI, janela de plugin em grupo.

## 6. Onde parou

### Telas, fase 1 (branch `feat/telas-base`, 2026-12-29)

App `PlayRecDAW` (`build\PlayRecDAW_artefacts\Release\PlayRecDAW.exe`): casca, barra de transporte, temas, diálogos e navegador recolhível (Ctrl+B). Abre sempre com um projeto "Sem título"; o áudio gravado nele fica em `%APPDATA%\DAW\rascunhos` e é copiado ao salvar. Atalhos no `README.md`. `--snapshot <pasta>` gera os PNGs das telas.

Pendências e não verificado:

- Listas e busca do navegador são só visuais; a lista de plugins depende de tornar o scan assíncrono.
- Rascunho descartado que tenha áudio gravado fica em disco (nunca se apaga áudio). Falta o dono decidir se há limpeza.
- O primeiro "salvar como" zera o histórico de desfazer.
- Escala do Windows de 125% a 200% e troca de monitor só foram simuladas por tamanho lógico.
- Mouse e teclado reais não foram exercitados pela automação; contagem "Conta N", medidor de CPU e progresso de exportação não existem.

### Backend

Tarefas 1 a 8 escritas: esqueleto, contrato, projeto/transporte/histórico/dispositivos, faixas/mixer, clipes/notas/gravação, VST3, Session view e exportação WAV. Conferência feita só com `g++ -fsyntax-only` no WSL.

### NÃO verificado

- Verificado em 2026-12-29 (console, sem som): `help`, `devices`, `new`/`save`/`close`/`open` com espaço e acento no caminho, `track add`/`ls` (persistem), `scene count`, `plugin scan` (achou TONEX) e erros sem projeto, sem faixa armada e id inexistente.
- Conferido de ouvido pelo dono em 2026-12-29 (entrada e saída no fifine): gravar, tocar, mixer (`gain`, `pan`), `undo`, export WAV e `launch clip` de áudio em slot.
- MIDI e VST3 conferidos pelo dono em 2026-12-29: Surge XT 1.4.2 (instalado via `winget`, `SurgeSynth.SurgeXT`) carrega, toca notas de clipe MIDI e abre a janela.
- Não verificado: teclado MIDI ao vivo, `master`, `mute`, `solo`, `redo`, `launch scene`, `stop track`/`stop all` e quantização.
- O `.exe` aberto trava o link do build: feche a DAW antes de compilar.
- Fim da entrada (EOF; Ctrl+Z+Enter no Windows) sai sem salvar; só avisa em stderr. `quit!` mostra o mesmo aviso.
- Gravando, `save`, `undo` e `redo` recusam, e `new`, `open`, `close` e `quit` tratam o projeto como não salvo. Conferir no Windows.
- `click` e `countin` não têm undo.
- Gravação: `track arm` e `rec` ligam a entrada padrão (áudio) e todas as entradas MIDI ativas às faixas armadas. `midiin` e mudança na lista de dispositivos religam as faixas armadas. Conferir no Windows com a UMC2, inclusive MIDI ao vivo e o arquivo gravado na pasta do projeto.
- Várias faixas de áudio armadas gravam a mesma entrada (não há escolha de entrada por faixa). **Resolvido em 2026-12-29**: `track in` por faixa; conferido com gravação real no fifine. Não conferido: duas portas na UMC2 (ouvir cada canal), undo do `track in`, nível MIDI em faixa MIDI.
- Session view (tarefa 7) nunca rodou: lançamento, quantização, loop de slot, notas em slot, desfazer de cenas.
- Áudio em slot usa SoundTouch (LGPL, ligado no CMake) para seguir o andamento; qualidade e compilação no MSVC não conferidas.
- `stop` do transporte para os slots e devolve as faixas à timeline. `stop track|all` só para os clipes: a timeline da faixa fica muda até o `stop`.
- `launch scene` para as faixas com slot vazio (como no Ableton). Faixa lançada e gravada antes do `stop` grava num slot livre (comportamento do Tracktion).
- Quantização "beat" é calculada no motor; no arquivo aparece como `quarter` do Tracktion.
- `clip mv` e `clip split` recusam clipe de slot.
- Nota gravada ganha id no `stop` (e ao abrir o projeto). Se o motor parar a gravação sozinho, `note ls` mostra id 0 até um `stop`.
- Volume máximo +6 dB (limite do fader do Tracktion); `GainDb` mudou de +12 para +6.
- VST3 (tarefa 6): scan, carga e janela nunca rodaram. O scan usa processo filho (o próprio executável) com limite de 300 s por arquivo. Arquivos recém-bloqueados saem no log (stderr).
- Arquivo que trava ou cai no scan vai para a lista negra do JUCE e não é retentado; não há comando para limpar. O filho travado pode sobrar no Gerenciador de Tarefas.
- Carga roda dentro do app: plugin que cai ao carregar (ou ao reabrir o projeto) derruba o app. Plugin ausente aparece como "(ausente)" e mantém o estado salvo.
- O scan bloqueia o loop de mensagens até terminar.
- Submódulos adicionados com `--depth 1`; JUCE fixado em 19edd538429c93d277bf95b55aaa7e3eb545f951.
- Export (tarefa 8) nunca rodou. Sai em WAV 24 bits, na taxa do dispositivo de saída, do zero até o fim do último clipe da timeline, sem cauda de reverb/delay.
- Export recusa arquivo que já existe (assim nenhum áudio do projeto é sobrescrito) e exige o transporte parado.
- Export bloqueia o console até terminar. Falha de escrita no meio (disco cheio) pode deixar WAV cortado e responder `ok`.
- Export recusa o projeto se algum clipe de áudio (timeline ou slot) está com o arquivo ausente.
- Export responde "áudio ainda sendo preparado, tente de novo" se o proxy de um clipe (MP3, OGG, FLAC ou áudio esticado) não está pronto, e pede a geração. Conferir no Windows que a tentativa seguinte passa.
- Conferir se o export marca o projeto como "com alterações não salvas".

### Entrada por faixa e nível/pico (branch `feat/entrada-e-nivel`, 2026-12-29)

Item 1 do `PROMPT-CONTINUAR.md`. Plano: `docs/superpowers/plans/2026-12-29-entrada-e-nivel.md`. Core: `TrackInfo.input`, `ITracks::setInput`, `LevelInfo`, `ILevels`. Engine: `dawInput` no estado da faixa, roteamento por faixa em `RecordingInputs`, `TracktionLevels` (lê `LevelMeterPlugin` por faixa e `masterLevels` do contexto de reprodução; pico nosso, retido até reset). Console: `track in`, `track ls` mostra `entrada "..."`, `level ls`, `level reset`. Conferido no Windows (build verde + scripts): validações com lista de portas, `track ls`, `save`/`open` preservando, `rec` com WAV gravado, `level` se mexendo com `play`/`click`, `level reset`. Medidor de grupo (submix) ainda não sai no `level ls` nem na tela.

## 7. O que falta

1. Item 2 do `PROMPT-CONTINUAR.md`: `feat/telas-timeline` — timeline e lista de faixas idênticas aos mockups (grupos, cores, entrada, mudo, solo, armar, volume, pan), conferidas por `--snapshot` contra o mockup renderizado. Depois disso, o prompt manda **parar e mostrar** ao dono.
2. Testar o que falta do roteiro (ver "NÃO verificado"); pode ser junto com as telas.
3. Telas fases 3 a 7 (mixer, session view, takes, piano roll/plugins, navegador) e testes automatizados.
4. Gerador de IA (fase própria; ACE-Step como serviço local separado).

## 8. Desafios e riscos

- Sem testes e sem telas na fase 1: defeitos podem aparecer só na fase de telas.
- Carga de plugin roda dentro do app; um plugin ruim derruba o programa. Sem comando para limpar a lista negra do scan.
- Várias faixas de áudio armadas gravam a mesma entrada.
- `click`, `countin`, `track arm` e os destinos de entrada ficam fora do undo.
- Nome de faixa é cortado em 64 caracteres sem aviso.
- Fechar durante a gravação deixa o WAV gravado sem clipe no projeto.
- Licenças: JUCE (AGPLv3 ou comercial), Tracktion (GPLv3 ou comercial), SoundTouch (LGPL). Distribuir o programa exige abrir o código ou comprar licença.

## 9. Decisões abertas do dono

- Licença LGPL do SoundTouch: manter (ligado hoje, estático) ou tirar (clipes de áudio em slot deixam de seguir o andamento).
- Quais features de `docs/referencias/features.md` entram em fases futuras.

## 10. Regras e convenções

- Clean Architecture, Clean Code e SOLID. Nenhum código copiado do OpenDaw.
- `core/` não inclui JUCE nem Tracktion. Headers públicos de `engine/` também não; `app/` nunca inclui JUCE.
- Antes de usar uma API do Tracktion ou do JUCE, ler o header em `third_party/`.
- Toda escrita no projeto chama `EngineContext::beginChange` ou `markChanged`.
- Commits convencionais em português, caminhos explícitos, sem amend ou reset.

### Regras de git

- `master` é produção; `develop` é o ambiente de testes. Nenhuma recebe commit direto de feature ou correção.
- Toda tarefa abre `feat/<nome>` ou `fix/<nome>` a partir da `develop` atualizada.
- Terminou e conferiu: `git merge --no-ff` na `develop`, push e apagar a branch (local e remota).
- `develop` para `master` só a pedido explícito do dono, com tag `vX.Y.Z` anotada.
- Nunca `push --force`. Deploy só com pedido.

## 11. Onde estão os detalhes

- Comandos do console: `README.md`
- Design e plano: `docs/superpowers/`
- Prompt das telas: `docs/design/PROMPT-TELAS.md`
- Referências visuais e ideias: `docs/referencias/` (`LEIA.md`, `features.md`)
