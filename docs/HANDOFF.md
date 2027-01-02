# Handoff

## Versão 0.2.1 publicada: Opções > Modelos de IA (2027-01-01)

- Nova seção na janela Opções: estado do Python e de cada modelo, botão que abre o assistente `instalador\PlayRecStems.exe` (o mesmo do menu Iniciar) e os ajustes "Modo ao abrir" e "Onde processar".
- Não há desenho no design para essa seção; foi montada com as linhas das outras.
- Verificado: testes, build e snapshots `opcoes-*`. Não verificado: o clique no botão num app instalado e a instalação em si.
- `kSectionIcons` (OptionsView.cpp) precisa de um ícone por seção; há `static_assert`.

## Versão 0.2.0 (2027-01-01)

- Publicada a partir de `master` (tag `v0.2.0`, Release no GitHub com instalador e manifesto assinado).
- Todas as branches das seções abaixo já foram mergeadas em `develop` e `master` e apagadas. Os avisos "sem merge" nelas são históricos.
- Branch de trabalho: nenhuma. Próxima tarefa abre `feat/` ou `fix/` a partir de `develop`.
- Verificado antes de publicar: 46 testes puros; testes de console sem dispositivo de áudio (canais, exportar, instrumento, opções, projeto, timbres, midi, stems, edição com `--pausa 1`); build Release.
- **Não verificado:** cliques no app, som, instalador dos stems com o Stem Fission (torch 2.11), controlador MIDI físico, mesa com 32 canais.
- Pendências: teste do dono; cascata "Detalhar" (bateria com DrumSep aprovada no ouvido; voz e guitarra em avaliação; modelos com licença incerta, fora do app); desenho do modo de mapa; repositório público só de releases; timbre que quebra ao mover o projeto; certificado e licenças.

## Detalhar: cascata de separação (branch feat/detalhar)

### Branch de trabalho

- Branch atual: `feat/detalhar` (tipo feat, base `develop`). Commits locais (Python e C++), **não enviada ao remoto, sem merge em `develop`**: falta o build Windows (ver "Onde parou").
- Contrato da fase: `.superpowers/sdd/detalhar/contrato.md` (arquivo não commitado).

### O que faz

- Sobre uma faixa já separada, cria peças finas logo abaixo dela, no grupo dela se houver, silencia a original e tudo fica num só desfazer.
- Bateria (`drumsep`, MDX23C): kick, snare, toms, hihat, ride, crash.
- Voz (`vocals_split`, BS-RoFormer karaoke anvuew): lead (saída do modelo) e back (entrada menos lead).
- Guitarra (`guitar_split`, Mel-Band RoFormer listra92): solo (saída Lead) e base (entrada menos solo).
- Código: `tools/stems/detalhar.py` (chamado por `separar_stems.py`, protocolo igual ao do `fission.py`); modelos vendorizados em `tools/stems/vendor/models` (MDX23C de mdxnet-infer, MIT; BS-RoFormer do MSST, MIT). `core/StemJob.h` e `core/StemWindow.h` têm os modelos, nomes, peças, estimativa. Motor em `engine/TracktionStems.cpp` (`apply`, `installed`). Janela em `ui/stems/StemsWindow.cpp` (kind `guitar` novo).
- Pesos: `tools/stems/baixar_modelos.py --detalhe` grava `stems/modelos/detalhe/` (drumsep.ckpt, voz.ckpt, guitarra.ckpt) com SHA-256 fixado. O instalador (`instalar-stems.ps1`) passa a chamar com `--detalhe`. Nenhum peso no repositório.
- Licenças: DrumSep (licença desconhecida, só uso não comercial), voz anvuew (GPL-3.0), guitarra listra92 (OpenRAIL++). Registrado em `AVISOS-DE-TERCEIROS.txt` e `vendor/README.md`.

### Verificado

- SDR contra a referência da música de teste (Aleluia, GPU, comparação em 44,1 kHz ou na taxa da referência), limiar 25 dB: kick 56,0; snare 54,4; toms 55,3; hihat 31,1; ride 33,2; crash 44,8; lead 38,0; back 36,4; solo 36,2; base 39,2.
- O orquestrador `separar_stems.py` com os três modelos e pesos de teste (ponta a ponta, sem o app): código 0, peças certas.
- Testes Python `tests/stems/teste_separar_stems.py`: todos passam (com as três partes no separador falso).
- Testes C++ puros: 45 de 46 compilam e passam com `-Werror`. `channel_tracks_test` já falhava antes (`missing-field-initializers`), não foi mexido; sem `-Werror` passa.
- Download dos três pesos com as URLs e SHA-256 de `baixar_modelos.py`: tamanhos e hashes conferem.
- Ajuste no BS-RoFormer: `vendor/models/bs_roformer/attend.py` trocado pelo do MSST (o `bs_roformer.py` precisa de `rotate_queries_and_keys`). A guitarra mudou de 36,19 para 36,18 dB.

### Não verificado

- **Build Windows**: não feito. O checkout `C:\Users\johnm\dev\myDAW` está em `master` com todos os arquivos em CRLF (diferença só de fim de linha, com stash do dono). O `git switch` exigido para o build reescreveria esses arquivos, então não foi feito. Decisão do dono.
- Compilação de `engine/`, `ui/` e `app/` (precisa de JUCE e Tracktion, sem X11/ALSA no WSL).
- Console sem áudio (`DAW_NO_AUDIO=1`) com o separador falso, incluindo a seção 1b de `tests/console/teste_stems.py` (Detalhar: peças abaixo da origem, sem grupo, um desfazer).
- Snapshots (`stems-guitarra`, `stems-bateria`, `stems-voz`): não gerados.
- Escuta: DrumSep já aprovado no ouvido pelo dono; voz e guitarra ainda em avaliação.
- Referência: a pasta "2 - bateria em pecas" tem cabeçalho de 48 kHz, mas o conteúdo está em 44,1 kHz (o mdxnet-infer grava com a taxa errada). Por isso o SDR da bateria foi medido em 44,1 kHz.

### Onde parou / próximo passo

1. Decidir com o dono como fazer o build Windows (ex.: ele guarda o EOL do checkout, ou autorizo `git switch` em cima do stash).
2. Rodar `build-final.bat` com o bundle `feat/detalhar`, depois o teste de console (DAW_NO_AUDIO=1) e os snapshots.
3. Se tudo verde: merge `--no-ff` em `develop`, apagar a branch. Sem push de merge para `master` sem pedido.

## Janelas Separar Stems e Detalhar (2027-01-01)

### Branch de trabalho

- Branch: `feat/tela-stems` (tipo feat, base `develop`), enviada ao remoto, **sem merge em `develop`**: falta a conferência do agente principal e o teste do dono. Worktree `/home/caminhao/coding/myDAW-efeitos`. Sem tag nem release.

## Opções, fases 3 e 4 (2027-01-01, branch feat/opcoes-motor)

Branch de trabalho: `feat/opcoes-motor` (tipo feat, base `develop`), enviada ao remoto, **sem merge em `develop`**: falta o teste do dono. Inclui `feat/janela-opcoes` (que já traz a exportação e o tema Mercúrio) e `fix/duplicar-no-menu`.

- Funciona: grade "Acertar o MIDI ao gravar" (motor), "Seguir o andamento" (importação na timeline e botão no editor de clipe; SoundTouch que o Tracktion já compilava, sem dependência nova), quantização dos disparos em 2 e 4 compassos, "Ir para a próxima cena", mapa de teclas e MIDI com "Esperar passar pelo valor" (`core/Mapping.h`).
- **Não há desenho do modo de mapa** (o que acende, como mostrar e apagar mapas): os botões "Mapear" continuam "em breve". O app só lê `mapas.txt`, ao lado do arquivo de preferências, no formato do console (`map add cc:1:7 volume:1`, `map save <arquivo>`). Alvos: play, stop, record, metronome, loop, stopall, nextscene, scene:N, clip:F:C, stoptrack:F, volume:F, pan:F, mute:F, solo:F, arm:F (posição, 1 = primeira).
- A cena "escolhida" não aparece na tela (sem desenho); vale para o alvo `nextscene`.
- A quantização dos disparos continua salva no projeto, como antes, embora a janela a mostre em "Gravação e clipes".
- Com o áudio seguindo o andamento, o Tracktion prepara o arquivo esticado em segundo plano: exportar logo após mudar o andamento pode responder "áudio ainda sendo preparado, tente de novo".
- Verificado: build Windows (ASIO) verde; testes de core; `tests/console/teste_opcoes.py` (a 60 BPM o clipe de 120 BPM dura o dobro e segue em 440 Hz), `teste_projeto`, `teste_exportar`, `teste_instrumento` e `teste_timbres`, todos sem dispositivo de áudio.
- NÃO verificado: controlador MIDI físico, audição do áudio esticado, acerto do MIDI numa gravação real (só a função pura é testada), a janela aberta com os controles novos; `teste_midi`, `teste_stems` e `teste_edicao` não foram rodados.

## Uma faixa por canal de entrada (2027-01-01)

### Branch de trabalho

- Branch: `feat/faixa-por-canal` (tipo feat, base `develop`), enviada ao remoto, **sem merge em `develop`**: falta a conferência do agente principal e o teste do dono. Sem tag nem release.
- Regras de git: `master` é produção; `develop` é teste; tarefa nova em `feat/` ou `fix/` a partir de `develop`; ao terminar, merge `--no-ff` em `develop` e a branch é apagada; `master` só a pedido explícito do dono; nunca `--force`, amend ou reset.

### O que mudou

- `ui/stems/StemsWindow` substitui o diálogo e a barra antigos (mockups `docs/design/mockups/Separar`, `FolhaStems`, `St*`, `Dt*`). Regras puras em `core/StemWindow.h`.
- Modos: 4 (Stem Fission v1-Small, ver a seção abaixo; `htdemucs` como reserva) e 6 (`htdemucs_6s`). O de 12 fica desligado: o DeFormer pede mais de 22 GB de placa. `roformer_hybrid` continua só no console.
- Faixas no grupo "Stems de <clipe>" no fim da lista, com cor e ícone por instrumento; arquivos `<clipe>_voz.wav`; um só passo de desfazer. Faixa com `dawStem` ganha "Detalhar" no menu.
- Andamento no rodapé; gravar pausa o separador (arquivo `pausa` na pasta do job).
- Detalhar: agora faz a separação (ver a seção "Detalhar: cascata" abaixo). O "em breve" saiu.

### Stem Fission (padrão do modo de 4 instrumentos)

- `tools/stems/fission.py` usa a API do Stem Fission (commit `5f4ab8b`, v1-Small) com andamento real por trecho de 8 s. Modelo no separador e no console: `stem_fission`. Código e pesos MIT (também PupuM2D): `LICENSE-stem-fission.txt`, `LICENSE-PupuM2D.txt` e `AVISOS-DE-TERCEIROS.txt`.
- A janela só o usa com placa de vídeo e com o pacote e os pesos presentes (`stems/python/Lib/site-packages/stem_fission` e `stems/modelos/fission`). Senão usa `htdemucs`, com aviso para reparar a separação (instalação antiga) ou a nota de que no processador ele é lento demais.
- Processador: medido nesta máquina, 20 s de áudio levaram 146 s (placa: 27 s contando o carregamento). Por isso fica de fora.
- Instalador (só variante NVIDIA): torch e torchaudio passaram de 2.8.0 para 2.11.0 (cu128), com torchcodec 1.0.0 e setuptools 81.0.0; os oito arquivos `.py` vêm do GitHub no commit fixado, com SHA-256; os pesos (1,8 GB) vêm com os outros modelos e ninguém apaga modelos já instalados. A variante de processador não mudou. Download estimado passou de 4,6 para cerca de 5,7 GB.
- Testado com áudio gerado de 20 s no ambiente `C:\Users\johnm\dev\teste-deformer\venv` (torch 2.11): `stem_fission` na placa e no processador, `htdemucs` e `htdemucs_6s` na placa. A lista de pacotes passou em `pip install --dry-run --require-hashes`.
- NÃO testado: o instalador em si (não foi rodado), o `setup` compilado, o Python embeddable com estas versões, o modo `roformer_hybrid` (só console) com torch 2.11, música de verdade pela janela.

### Como verificar

- `tests/stem_window_test.cpp`, `stem_job_test.cpp`, `edit_rules_test.cpp`, `tests/stems/teste_separar_stems.py` (separadores falsos).
- Snapshot: `DAW_SNAPSHOT_SOMENTE=stems-` com `--snapshot <pasta> --sem-audio`.
- Console, separador falso: `DAW_NO_AUDIO=1` e `python tests/console/teste_stems.py <daw_console> <pasta>`.
- Verificado em 2027-01-01, já com a `develop` (Opções 3-4 e uma faixa por canal) mergeada na branch: build Release verde, testes puros verdes (inclusive `options_model_test`), `teste_separar_stems.py` verde, console 31 checagens sem falha, snapshots `stems-*` conferidos contra os mockups. Os testes de console das outras frentes (`teste_opcoes.py`, `teste_canais.py`) não foram rodados sobre esta junção.

### Limites e o que não foi verificado

- NÃO verificado: separação real (GPU ou processador) por esta janela, cliques no app aberto, som, pausa durante gravação real (no Windows usa `NtSuspendProcess`), memória da placa esgotada de verdade.
- Sem suporte: download de modelo de dentro do app (a janela manda ao instalador dos stems), "Localizar arquivo" (o motor não religa o áudio de um clipe), atalhos de teclado além de Esc dentro da janela.
- Os tempos previstos são os números do design, não medidos nesta placa; o tempo restante vem da velocidade real.
- A janela é modal (escurece o fundo); o design a mostra solta sobre o app.

- Botão "Criar faixas" em Opções > Áudio > Entradas em uso e item "Uma faixa por canal de entrada" no menu Faixa. Cria, num só desfazer, uma faixa de áudio por canal mono aberto ainda sem faixa, com a entrada escolhida e o nome dado nas Opções (ou o do driver). Não arma nem liga monitor. Canal desmarcado nas Opções fica de fora.
- Regra em `core/ChannelTracks.h`; motor em `ITracks::addForInputs`; console `track canais`.
- Sem placa de áudio, `DAW_SIM_INPUTS=32` finge 32 canais (até 256).
- Correção: o menu de entrada da faixa na timeline cortava a lista (32 canais dão 49 linhas); agora rola. Mixer e Opções já rolavam.

### Como verificar

- `tests/channel_tracks_test.cpp` e `tests/console/teste_canais.py <daw_console.exe>`.
- Verificado: build completo no Windows; `teste_canais`, `teste_projeto` e `teste_midi` sem falhas; snapshot `opcoes-audio` conferido. `teste_edicao` teve 1 falha em "undo do join" com a pausa padrão (limite já conhecido; não repetido com `--pausa 1`).

### Limites e o que não foi verificado

- NÃO verificado: mesa real (X32), cliques no app aberto, rolagem do menu com o mouse.
- No WASAPI o Windows pode expor menos canais que a mesa tem; para os 32, usar o driver ASIO da mesa.

## Janela Opções, janela de atualização e tela de inicialização (2027-01-01)

### Branch de trabalho

- Branch: `feat/janela-opcoes` (tipo feat, base `develop`), enviada ao remoto, **sem merge em `develop`**: falta a conferência do agente principal e o teste do dono. Já contém o merge de `feat/exportar-mercurio`. Sem tag nem release.
- `feat/opcoes-motor` (fases 3 e 4, outro agente) parte desta branch.
- Regras de git: `master` é produção; `develop` é teste; tarefa nova em `feat/` ou `fix/` a partir de `develop`; ao terminar, merge `--no-ff` em `develop` e a branch é apagada; `master` só a pedido explícito do dono; nunca `--force`, amend ou reset.

### O que mudou

- Opções (`ui/options/`): oito seções do design, abertas pelo menu Opções, Ctrl+, e Ajuda. Substitui Áudio e MIDI, o seletor de tema e o diálogo de atualização. Preferências em `core/Preferences.h`.
- Cópia automática em `<pasta do projeto>/Cópias` (10 mais recentes); nunca grava por cima do projeto (`IProject::saveCopy`). Fade de 5 ms em áudio importado e gravado. Scan de plugins em segundo plano com Cancelar.
- Atualização: janela `ui/update/UpdateWindow` (textos em `UpdateModel.h`), mesmo estado que a seção Sobre. Manifesto e assinatura inalterados.
- Abertura: `ui/splash/`.

### Como verificar

- `tests/preferences_test.cpp`, `options_model_test.cpp`, `update_model_test.cpp`, `splash_model_test.cpp`.
- Snapshot: `DAW_SNAPSHOT_SOMENTE=opcoes-`, `atualizacao-` ou `abertura-`.

### "Em breve" (sem suporte no motor nesta branch)

Saída principal (escolha de canais), pasta de Gravações, controles MIDI por porta, tocar pelo teclado do computador, mapeamento, esperar o valor, acertar o MIDI, seguir o andamento, próxima cena, tom, escala, fórmula de compasso, registros do app.

### Limites e o que não foi verificado

- NÃO verificado: nenhum clique ou tecla no app aberto; som de teste; scan real; download, instalação e reabertura reais; abertura real (o motor abre áudio, MIDI e lista de plugins de uma vez, então esses três sulcos fecham juntos; o sulco não gira enquanto o motor carrega).
- A contagem de entrada vai até 2 compassos (o design prevê 4). Não há "Localizar" para plugin ausente. Entrada desmarcada só some da escolha da faixa.
- Monitor e cor da faixa nova criam passos a mais no desfazer.
- "App já aberto" não mudou: o app continua permitindo duas instâncias, então a abertura aparece de novo.

## Exportar áudio e tema Mercúrio (2027-01-01)

### Branch de trabalho

- Branch: `feat/exportar-mercurio` (tipo feat, base `develop`), enviada ao remoto, **sem merge em `develop`**: falta a conferência do agente principal e o teste do dono. Nada de tag nem release.
- Regras de git: `master` é produção; `develop` é teste; tarefa nova em `feat/` ou `fix/` a partir de `develop`; ao terminar, merge `--no-ff` em `develop` e a branch é apagada; `master` só a pedido explícito do dono; nunca `--force`, amend ou reset.

### O que mudou

- Tema Prata passou a se chamar Mercúrio (mesmas cores). É o padrão; quem tinha "prata" salvo passa para "mercurio". O tema Espaço foi atualizado conforme o design.
- Arquivo > Exportar áudio abre a janela nova (`ui/dialogs/ExportWindow.{h,cpp}`), igual aos mockups `docs/design/mockups/Exp*.dc.html` e à FolhaExportar: WAV, FLAC e MP3; profundidade ou qualidade; taxa; Master, uma por faixa, só marcadas ou uma faixa; projeto inteiro, loop ou trecho; fim dos efeitos (até 30 s); dither; mono; normalizar; Substituir; progresso com Cancelar; aviso de pico.
- Regras puras em `core/AudioExport.h`; motor em `engine/ExportJob.cpp` e `engine/Mp3Writer.cpp` (Media Foundation, sem dependência nova). Os arquivos são escritos como provisórios na pasta de destino e trocados no fim.
- Console: `export` ganhou opções (ver README); a forma antiga continua igual.

### Como verificar

- `tests/audio_export_test.cpp` (núcleo) e `tests/console/teste_exportar.py` (ponta a ponta, 0 falhas em 2027-01-01).
- Snapshot: `DAW_SNAPSHOT_SOMENTE=exp-` com `--snapshot <pasta> --sem-audio`.
- Mockups renderizados: `tools/mockserve/server.py` e `shim.html?board:ExpJanela`.

### Limites e o que não foi verificado

- NÃO verificado: a janela com cliques reais (exportar, cancelar, trocar pasta, Abrir pasta, Esc), som dos arquivos ouvido por alguém, disco cheio de verdade, projeto grande, plugins VST no export.
- MP3 em mono vai até 128 kbps (limite do codificador do Windows); a janela mostra só essa qualidade em mono.
- No trecho escolhido, um clipe que atravessa o fim continua tocando dentro da cauda. Clipes que começam depois do fim não entram.
- Uma por faixa: sem os efeitos do Master e do grupo; mute e solo não contam.
- A pasta padrão é `Exportações` (a do projeto); o mockup mostra "Exportados".

## Versão 0.1.1 preparada (2027-01-01)

- 0.1.1 publicada a pedido do dono: merge em `master`, tag `v0.1.1` e Release pública no GitHub (Setup, `playrec-update.txt` e `.sig`). Inclui tema Prata, detecção de stems instalados e ícone na pasta do projeto (não conferido no Explorer).
- O dono confirmou em 2027-01-01 que a atualização automática de 0.1.0 para 0.1.1 pelo app funcionou.

## Repositório renomeado e tema Prata (2027-01-01)

- Repositório: `Jcamihao/PlayRec-Daw`. Tema Prata é o padrão. Os dois itens estão em `develop`, ainda fora da `master` (a tag `v0.1.0` usa o endereço antigo, que o GitHub redireciona).
- Clone Windows único: `C:\Users\johnm\dev\myDAW`, em `develop`. Não há branch de trabalho aberta.
- `git submodule update` retornou erro nesse clone; o build passou mesmo assim. Não investigado.

## Versão 0.1.0: develop e master (2027-01-01)

- O dono pediu o merge de `feat/telas-completas` em `develop` e em `master`, com a tag `v0.1.0`. A branch de trabalho foi apagada depois do merge.
- Branch de trabalho: nenhuma. Próxima tarefa abre `feat/` ou `fix/` a partir de `develop`.
- Clone Windows principal: `C:\Users\johnm\dev\myDAW`.
- Aprovado pelo dono: agulha, editor de clipe, duas entradas, ASIO4ALL e o instalador (abriu e instalou).
- Entrou sem teste do dono: timbres, drum rack, sampler, amp, pasta do projeto, atualização pelo app, stems pelo assistente, medidor de grupo, pan e volume na faixa recolhida.
- Pendentes: timbre salvo depois do projeto aponta para a cópia dentro da pasta (quebra ao mover); nenhuma Release publicada; licenças e certificado; chave de atualização em `%USERPROFILE%\.playrec\release` precisa de backup.

## Atualização pelo próprio app (2027-01-01)

- Ao abrir (em segundo plano, silêncio em falha) e em Ajuda, "Procurar atualizações". Fonte: `playrec-update.txt` e `.sig` da última GitHub Release de `Jcamihao/myDAW` (repositório **público**). O endereço fica só em `DAW_UPDATE_URL` no `CMakeLists.txt`; a versão só em `project(daw VERSION ...)`.
- Segurança: manifesto assinado com ECDSA P-256 (CNG do Windows, sem biblioteca extra), chave pública em `core/UpdateKey.h`; o manifesto fixa versão, nome, tamanho e SHA-256 do Setup. Só HTTPS, só versão maior; o hash é reconferido com o arquivo travado antes de executar. A assinatura própria vale com ou sem certificado Authenticode.
- **Chave privada:** `%USERPROFILE%\.playrec\release\update-key.bin` na máquina do dono, fora do repositório. Precisa de cópia de segurança: sem ela, os apps instalados não aceitam mais atualização. Quem a tiver publica atualizações.
- Fluxo: aviso com versão e novidades, baixar, "Instalar e reabrir" (recusado tocando ou gravando), diálogo de salvar, Setup com `/SILENT /NOCLOSEAPPLICATIONS /REABRIR=1`.
- Publicar (agente principal): subir a versão no CMake, escrever `tools/installer/NOTAS.txt`, rodar `build-setup.bat` e anexar à release o Setup, `playrec-update.txt` e `playrec-update.txt.sig` de `build\installer`. A release precisa ser a "latest" (não pré-release).
- Testes: `tests/update_test.cpp`; `python tests/update/teste_updater.py build\Release\daw_update_probe.exe <pasta vazia>` (11 casos com servidor local e o script de assinatura real).
- NÃO verificado: nada disso no app aberto (aviso, botões), atualização real de ponta a ponta, reabertura, redirecionamento real do GitHub, redirecionamento HTTPS para HTTP (depende da política do WinHTTP e da checagem da URL final). Se o usuário negar o UAC depois do app fechar, nada é instalado e ele reabre o app.

## Instalador (Inno Setup) (2026-12-31)

Branch de trabalho: `feat/telas-completas` (tipo feat, base `develop`), enviada ao remoto, **sem merge em `develop`**: falta o teste do dono.

- Gerar: `tools\installer\build-setup.bat` no clone Windows (`-SemBuild` usa o exe já compilado por `build-final.bat`). Sai em `build\installer\PlayRecDAW-Setup-<versão>.exe`. Precisa do Inno Setup 6 (instalado por usuário via `winget install -e --id JRSoftware.InnoSetup --scope user`). Para ASIO num build novo: variável `DAW_ASIO_SDK_DIR`.
- Assinatura: `tools\installer\assinar.ps1`, com `PLAYREC_CERT_THUMBPRINT` ou `PLAYREC_CERT_PFX` + `PLAYREC_CERT_PASSWORD` no ambiente. Sem certificado gera sem assinar e avisa.
- Telas: pasta de instalação, pasta dos projetos, stems (desmarcado; NVIDIA ou processador, detectado por `nvcuda.dll`), tarefas (.prc, área de trabalho, Menu Iniciar), resumo, fim (abrir o app; link do ASIO4ALL).
- Os stems instalam **dentro do assistente** (`tools/installer/stems.iss`): etapas (Python, baixar bibliotecas, instalar, modelos), barra com MB, log ao vivo, Cancelar, e em falha o motivo e o log `<app>\stems\instalacao.log`. Nenhum console. O atalho de reparo é `<app>\instalador\PlayRecStems.exe` (`reparar-stems.iss`, mesmo código). A tela mostra o Python do sistema só como informação.
- Instalação do dono em 2027-01-01 (versão antiga, janela preta, CUDA): o log do PowerShell mostra início 17:49:41, fase do pip a partir de 17:49:44, sem evento de encerramento; desinstalado 17:51:31. Nenhum erro achado: tudo indica que foi interrompido durante o download (3,5 GB).
- Testado em `setup-test` com o assistente de reparo silencioso e sem admin (`/DPrivilegios=lowest`, `/APP=`, `/SEMMODELOS=1`), variante CPU: instalação completa, cancelar no meio, reinstalar por cima, progresso dos modelos (sem o motor de voz). NÃO verificado: a aparência das telas.
- Stems instalados em `<app>\stems` (Python 3.12.10 embeddable, bibliotecas fixadas em `requisitos-{cpu,cuda}.txt` com hash, modelos). Instalar ou reparar depois: atalho no Menu Iniciar. O app usa `<app>\stems\python` se existir; senão o `python` do PATH (desenvolvimento).
- Pasta dos projetos: `<app>\pasta-projetos.txt`, gravado só quando difere de `Documentos\PlayRec DAW` (novo padrão). O navegador continua listando `Documentos\PlayRec`.
- Corrigido junto: o app com janela não tratava o processo filho do scan de plugins (abriria outra DAW).
- Verificado: build Windows e do Setup; provisionamento variante CPU numa pasta temporária (hashes, pip), download e conferência dos dois modelos demucs, separação real com `htdemucs_6s` pelo Python instalado; `--PluginScan:` inválido encerra sem janela.
- NÃO verificado: o Setup.exe nunca foi executado (telas, registro, atalhos, elevação, desinstalação, VC runtime); variante CUDA (só URLs e hashes do índice); download do motor de voz e separação `roformer_hybrid`; scan de plugins real no app; diálogos de salvar/abrir com a pasta nova; assinatura com certificado.
- Antes de distribuir: ver `tools/installer/AVISOS-DE-TERCEIROS.txt` (JUCE, Tracktion, SoundTouch, ASIO SDK, pesos do demucs, licença do próprio app).

## Projeto salvo em pasta própria (2026-12-31, noite)

Branch de trabalho: `feat/telas-completas` (tipo feat, base `develop`), enviada ao remoto, **sem merge em `develop`**: falta o teste do dono.

Estrutura (subpastas só existem quando há o que guardar):

    <pasta escolhida>/<Nome>/<Nome>.prc
      Gravações/    takes gravados
      Áudio/        importados e consolidados
      Samples/      drum rack, sampler e .sfz (com os samples dele)
      Modelos/      .nam e IR
      Exportações/  destino padrão do Exportar WAV
      stems/        separações feitas com o projeto aberto

- Regra: na memória as referências são absolutas; no `.prc` gravado são relativas (`engine/ProjectFiles`, `core/ProjectLayout.h`). Por isso o desfazer continua válido depois de salvar.
- Todo salvar copia o que vem de fora. Nada do usuário é apagado, movido ou sobrescrito: nome repetido com outro conteúdo ganha " (2)"; conteúdo igual não é copiado de novo. Falha na cópia desfaz só o que aquela tentativa criou e mantém o projeto anterior. Arquivo ausente: salva e lista na tela.
- "Salvar como" (menu e Ctrl+Shift+S) é novo. Escolher de dentro de uma pasta já chamada `<Nome>` não cria outra.
- Projeto `.tracktionedit` ou `.prc` solto (antigos) continua abrindo, e "Salvar" não muda a pasta dele; "Salvar como" converte.
- Console: `saveas x.qualquer` agora grava `x/x.prc` e imprime `aviso:` para cada arquivo ausente.
- Verificado (console sem áudio, build Windows): `teste_projeto.py` (24 checagens: salvar, mover e renomear a pasta, reabrir, exportar igual), `teste_stems`, `teste_instrumento`, `teste_midi`, `teste_timbres`, `teste_edicao` (com `--pausa 1`; com a pausa padrão "undo do join" falha às vezes, limite já conhecido), `fx_redo_test`, `tests/project_layout_test.cpp`.
- NÃO verificado: nada no app aberto (diálogos, "Salvando o projeto", pasta padrão do Exportar, navegador); gravação real indo para `Gravações`; `.nam` (só IR foi testado); disco cheio (a falha foi simulada com uma pasta impossível de criar); VST3 não é copiado.
- Limites: caminho absoluto escrito dentro de um `.sfz` não fica portátil (o app avisa); timbre salvo depois do projeto aponta para as cópias dentro da pasta do projeto, então mover o projeto quebra o timbre.

## Agulha, menus, BPM, editor de clipe e pastas de plugins (2026-12-31, fim do dia)

Branch de trabalho: `feat/telas-completas` (tipo feat, base `develop`), enviada ao remoto, **sem merge em `develop`**: falta o teste do dono.

- Transporte: a régua (compassos, tempo e puxador da agulha) posiciona a agulha com snap (Alt ou Shift sem snap); duplo clique em Parar volta ao início; "Seguir cursor" funciona na timeline e no editor de clipe (ligado por padrão, pagina; rolagem manual suspende até o próximo play); Shift+roda rola um passo a partir da posição atual; o BPM aceita digitação, arrasto e roda.
- Botão direito em qualquer ponto do cabeçalho da faixa abre o menu; "Cor" e "Ícone" abrem a janela de cor. Mixer e Session não têm menu de faixa.
- Editor de clipe (`ui/clip/ClipEditor`, `core/PianoRoll.h`): abre pelo botão "Clipe" do rodapé, duplo clique no clipe, "Abrir no editor", menu Exibir e "Abrir no piano roll" da Session. MIDI: criar (duplo clique ou lápis), mover, redimensionar, apagar (Del, botão direito, duplo clique), velocidade, transpor, oitava, metade/dobro, ligar, inverter, encaixar, variar e subida de velocidade, grade, tom e escala. Áudio: onda real, ganho, fades, loop, início/fim/tamanho, renomear (duplo clique no nome), cor, duplicar, mostrar o arquivo.
- Sem motor (aparência do design, sem ação): aba Envelopes, "Seguir o andamento", Modo, BPM original, Transpor de áudio, "Tocar ao contrário", Compasso, Balanço, marcadores de warp e arrasto das pontas do loop na régua do editor.
- Diferenças do design: "Só as usadas" começa desligado (para dar para criar notas em alturas novas). Desligar "Repetir o clipe" encurta o clipe para o tamanho de uma volta (comportamento do Tracktion).
- Plugins: "Escanear plugins" olha também `C:\Program Files\VSTPlugins` e as pastas adicionadas em Lugares, mostra um aviso com o total e diz quando uma pasta só tem `.dll` (VST2, não suportado). O mesmo plugin em duas pastas aparece uma vez. A pasta de Lugares lista os `.vst3` (arrastáveis depois do scan). O scan continua síncrono (a janela espera).
- Console: `clip info|nome|audio|loop|borda` (precisa de `untitled` ou `new` antes).
- Verificado: 37 testes C++ (novos: `seek_test`, `piano_roll_test`, `plugin_folders_test`); build Windows; snapshot das cenas `clipe-*`; console sem áudio para informar, renomear, ganho/fades, desfazer, bordas e loop de clipe de áudio e MIDI.
- NÃO verificado: nenhum clique, arrasto ou tecla no app aberto; nenhum som; nenhum scan de plugins (nem a listagem de `.vst3` na pasta de Lugares na tela).
- O exe em uso pelo dono não é fechado: antes do build ele foi renomeado para `PlayRecDAW-anteriorN.exe` (pode apagar os antigos).

## VST3 na cadeia e janela própria (2026-12-31)

- Causa: a aba Plugins listava só `effects().list()`, que filtrava os efeitos nativos; o VST de efeito carregava e ficava invisível, e nada abria a janela.
- Feito: `EffectKind::vst` (só na lista, no mover, ligar/desligar e remover; `fx add` recusa); peça própria na cadeia (ligar, "Abrir janela", "Remover", duplo clique, arrasto para reordenar); aparece nos espaços de efeito do mixer (antes vinha da lista de plugins, que saiu do mixer e do rodapé para não contar em dobro). Inserir um VST (arrasto, duplo clique, menu de instrumento) abre a janela dele. Instrumento solto em faixa de áudio mostra o aviso que já existia para o menu.
- Os mockups não têm peça VST na cadeia: o desenho dela segue a peça comum.
- Verificado no console sem áudio (Surge XT Effects, TONEX e Surge XT da lista já conhecida, sem scan): carregam sem travar, aparecem em `fx ls` na ordem da cadeia, reordenam, desligam, removem com undo e voltam ao reabrir. Não verificado: peça e janelas na tela, arrasto com o mouse.
- Build do app de 2026-12-31 gerado com tudo acima (`7ed6a14`).

## Duplo clique volta ao padrão (2026-12-31)

- Novo: faders do mixer (canais e grupos 0 dB, master -3 dB), pan do mixer (C), fader, caixa de dB e pan do cabeçalho de faixa (0 dB, C), caixa de dB do master na timeline (-3 dB). Um passo de desfazer; arrastos agora só começam depois de 3 px, para o tremido do clique não mudar o valor.
- Já existia: botões giratórios de efeitos, Drum rack, Sampler e Amp (`FxKnob`), pontos e bandas de EQ (ganho 0 dB) e largura da peça. No número do botão o clique continua abrindo a digitação.
- A Session não tem fader nem pan próprios (usa o mixer de baixo). NÃO verificado com mouse.

## Onda real e travamento com áudio longo (2026-12-31)

- Causa: a onda na timeline era desenhada por fórmula (`waveShape`), com cerca de 140 mil pontos num arquivo de 85 minutos, redesenhada inteira a cada repintura.
- Feito: porta `IWaveforms` (`engine/TracktionWaveforms`, `juce::AudioThumbnail`, picos lidos em segundo plano, cache por arquivo); a timeline pede só as colunas visíveis e respeita offset, velocidade, loop e takes (`core/WaveMap.h`, `tests/wave_map_test.cpp`). A onda de desenho ficou só no snapshot, com teto de pontos; as notas MIDI de desenho também têm teto.
- Medição sem dispositivo de áudio: `DAW_SNAPSHOT_WAV=<arquivo>` junto com `--snapshot <pasta> --sem-audio`.

## Canais de entrada por faixa e painel do driver (2026-12-31, tarde)

- Feito (branch `feat/telas-completas`): cada faixa de áudio escolhe "Entrada N" (mono) ou o par "Entrada N+N+1" no seletor do cabeçalho; a lista vem dos canais abertos do driver (`core/InputChannels.h`, `IDevices::inputChannels`), com o nome que o driver informa entre parênteses, relida a cada abertura do menu. O projeto guarda a chave ("Entrada 2"); "Input 1" e "Input 1 + 2" antigos ainda são entendidos. Na janela "Áudio e MIDI": linha com os canais detectados e, com ASIO e painel próprio, o botão "Configurar driver" (`IAudioSetup::showControlPanel`, que reabre a placa depois).
- Onde o seletor aparece: campo "entrada" do cabeçalho da timeline (faixa normal e expandida com cabeçalho de 300 px ou mais); menu da faixa, item "Entrada" (qualquer largura e altura); linha "Entrada" do mixer em tela cheia. A Session view e o mixer do painel inferior não têm campo de entrada.
- Causa do problema: o menu do cabeçalho oferecia os nomes das placas, que o motor recusava como canal.
- Como o Tracktion agrupa: cada par de canais é um dispositivo estéreo **ou** dois monos (`DeviceManager::setDeviceInChannelStereo`). O motor abre em par só os pares que alguma faixa pede. Limite: não dá para uma faixa usar "Entrada 1+2" e outra "Entrada 1" ao mesmo tempo (o app recusa com mensagem). O caminho alternativo (`describeWaveDevices`) permitiria a sobreposição, mas muda a leitura de arquivos mono no `AudioFileCache` e foi descartado.
- Verificado: `tests/input_channels_test.cpp` e os demais testes; build Windows.
- NÃO verificado: nenhum dispositivo de áudio foi aberto. Gravação de duas faixas, monitor por canal, par estéreo, troca de driver, painel do ASIO4ALL e o desenho da janela com o botão.

## Ponto de parada (2026-12-31, madrugada)

- O dono abriu o app, aprovou seguir testando e vai testar no dia 31 tocando um instrumento real e com ASIO4ALL (problema de saída com ASIO4ALL relatado antes e ainda não investigado).
- Corrigido após o primeiro teste: fader e caixa de dB do cabeçalho de faixa iam direto a +6 dB (4a3b9e0, 88c1c4d). Exe recompilado; confirmação do dono pendente.
- Sem teste de mouse nem de som. Nada foi para develop.

## Integração das telas: feat/telas-completas (2026-12-30, noite)

**Este bloco vale sobre os blocos "Branch atual", "Branch de trabalho" e "Ponto de retomada" mais abaixo.**

### Branch de trabalho

- Atual: `feat/telas-completas` (tipo feat, base `develop` em 90fdaf9, worktree `/home/caminhao/coding/myDAW-final`), enviada ao remoto. **Sem merge em `develop`**: falta o teste do dono.
- Depois recebeu as telas base (`feat/base-topo`, `feat/base-navegador`, `feat/base-mixer`) e a rodada de fidelidade da tela inteira. Controles sem função e diferenças que sobraram: `docs/superpowers/notes/final.md`. Comparação lado a lado: `C:\Users\johnm\dev\daw-test\final\cmp\`.
- Reúne, com `merge --no-ff` e nesta ordem: `feat/amp-nam`, `feat/instrumento-carga`, `feat/timbres` e `feat/telas-timeline`. `feat/telas-efeitos` já estava dentro delas.

### Como compilar e testar

- Clone Windows: `C:\Users\johnm\dev\myDAW-final`. Script: `C:\Users\johnm\dev\daw-test\build-final.bat` (ASIO ligado). `third_party` JUCE e Tracktion copiados de `myDAW-d2`; NeuralAmpModelerCore por `git submodule update --init --recursive`.
- Exe: `C:\Users\johnm\dev\myDAW-final\build\PlayRecDAW_artefacts\Release\PlayRecDAW.exe`; console: `build\Release\daw_console.exe`.
- Testes puros: cada `tests/*.cpp` com `g++ -std=c++20 -Wall -Wextra -Werror -pthread -I.` mais os `.cpp` sem JUCE dos headers incluídos (`chain_order_test` precisa de `ui/chain/ChainOrder.cpp`).
- Console (Python do Windows, com `DAW_NO_AUDIO=1` e `DAW_TIMBRES_DIR` próprio): `C:\Users\johnm\dev\daw-test\final\console.bat`. `teste_edicao.py` roda do WSL, com `WSLENV=DAW_NO_AUDIO`.
- Snapshot: `daw-test\final\snap.bat` (cópia `final\snap-all.bat` roda tudo: 381 PNGs em `final\snap`; `snap.bat cmp- snap-cmp` gera só as cenas de comparação).

### Verificado

- Build limpo em clone novo: EXIT=0. Depois das correções, build incremental: EXIT=0.
- 31 testes C++: 0 falhas. `daw_amp_test`: ok.
- Console sem dispositivo: `teste_midi`, `teste_stems`, `teste_instrumento`, `teste_timbres` (com caso novo de Gate e Drum rack), `fx_redo_test` e os testes de stems: ok.
- `teste_edicao.py`: com a pausa padrão (0,3 s) falhou uma vez em "undo do join" (limite já conhecido, ver "Atalhos e área de transferência"); duas execuções com `--pausa 1`: 0 falhas.
- Snapshot: 381 imagens, conferidas por amostra, inclusive 1024x600. Main, Session, Canais, projeto vazio e cadeia de plugins comparados lado a lado com os mockups.

### Corrigido na integração

- Menu da faixa único, com Instrumento (só MIDI) e Timbre somados ao menu de edição.
- Timbre passa a guardar o Gate, o Drum rack e o Sampler SFZ (antes o instrumento próprio sumia e um timbre com Gate ficava ilegível).
- Um só campo de busca no navegador; a busca filtra também a lista de instrumentos.
- Linha do timbre não cobre mais o aviso de carga do instrumento.
- Menu da faixa não sai cortado em 1024x600 (passa para a janela inteira).

### NÃO verificado

- Som real, ASIO, gravação, monitor ao vivo, VST3 pela tela, CPU e estalos com amp.
- Mouse e teclado no app aberto: cliques, arrastos (timbre, instrumento, peça da cadeia, pontos do EQ), menus, atalhos, busca digitada, fechar menu ao clicar fora.
- App aberto com janela (só snapshot e console).

### Roteiro de teste manual (dono)

1. Abrir o exe, criar faixa de áudio, importar um WAV e tocar.
2. Aba Plugins: adicionar Amp NAM, carregar um `.nam`, mexer nos botões; adicionar Gate e EQ 8 (arrastar pontos) e reordenar a cadeia pelo cabeçalho.
3. Salvar como timbre, aplicar em outra faixa, alterar, "Voltar ao timbre salvo", arrastar um timbre do navegador.
4. Faixa MIDI: menu da faixa, Instrumento, Drum rack (soltar samples nos pads) e Sampler SFZ; trocar e desfazer.
5. Botão direito em clipe, área vazia, faixa e grupo; Ctrl+C/X/V/D/E/J, Ctrl+Z; menu Atalhos.
6. Ctrl+F e digitar na categoria Instrumentos e em Timbres.
7. Salvar, fechar, reabrir e exportar WAV.

Última atualização: 2026-12-30

## feat/telas-efeitos: D3 marcas de automação nos botões (2026-12-30)

- Feito: `EffectParamInfo` passa a dizer se o parâmetro tem pontos de automação e os extremos da curva (`automated`, `autoMin`, `autoMax`); os botões das telas (janela e peça na cadeia) mostram o losango no nome e o risco de fora; o rodapé da janela diz quem segue a automação; nos EQs, o ponto do gráfico ganha a faixa vertical do ganho. A mistura do reverb usa a curva do `wet-level`.
- Diferenças: os botões ainda podem ser movidos num parâmetro automatizado (a curva volta a mandar ao tocar); a faixa vem dos pontos da curva, então com um ponto só ela aparece como um traço curto. A automação continua sendo criada na linha de automação da faixa.
- Verificado: testes verdes (`autoRange`); build Windows EXIT=0; snapshots novos `fx-reverb|delay|eq8-automacao-*`, olhados.
- Não verificado: comportamento tocando (o valor acompanha a curva), criar ou apagar pontos com a janela aberta, projeto salvo e reaberto.

## feat/telas-efeitos: D2 filtro na realimentação do delay (2026-12-30)

- Feito: delay próprio `dawDelay` (`engine/DawDelayPlugin.h`, DSP em `core/FeedbackDelay.h`) com `filter` (200 a 20000 Hz, automatizável), passa-baixas de 12 dB/oitava dentro da realimentação; botão "Filtro" na tela (criado em 8 kHz; preset 3,2 kHz).
- Compatibilidade: projetos antigos continuam com o `delay` do Tracktion, sem filtro (o botão fica apagado). Delay novo com o filtro em 20 kHz repete como o antigo.
- Thread de áudio: sem alocação (o anel de 2 s é reservado no `initialise`; o delay do Tracktion alocava no processamento), lock ou I/O; `tests/feedback_delay_test.cpp` conta 0 alocações.
- Diferença do design: sem os desenhos "Ecos no tempo" e "Filtro" do mockup Efeito (fora das fatias pedidas).
- Verificado: testes verdes; build Windows EXIT=0; snapshots `fx-delay-janela` e `fx-delay-cadeia`.
- Não verificado: som, automação, projeto antigo aberto no app, export.

## feat/telas-efeitos: D1 pré-atraso do reverb (2026-12-30)

- Feito: `pre-delay` (0 a 200 ms, automatizável) no `DawReverbPlugin`; atrasa só o som refletido, o direto é somado depois com a mesma rampa do `juce::Reverb`. A troca de atraso funde os dois toques em 512 amostras (`core/PreDelay.h`), sem estalo.
- Compatibilidade: sem a propriedade no projeto o valor é 0, então projetos antigos soam igual; a tela cria o efeito com 20 ms (preset "Sala grande": 45 ms). `fx add` no console cria com 0.
- Thread de áudio: sem alocação, lock ou I/O; o anel é alocado no `initialise`; `tests/pre_delay_test.cpp` conta 0 alocações.
- Verificado: testes verdes; build Windows EXIT=0; snapshots do reverb.
- Não verificado: som (inclusive se o nível do seco ficou idêntico ao anterior), automação, export.

## feat/telas-efeitos: S04b desenhos do reverb (2026-12-30)

- Feito: "Cauda no tempo" e "Largura" na janela, cauda e célula "Cauda" na peça (`ui/fx/FxGraphs`).
- A duração mostrada é a fórmula do design (0,3 s a 8 s conforme o Tamanho), não uma medida do reverb do motor.
- Verificado: testes verdes; build Windows EXIT=0; snapshots `fx-reverb-janela` e `fx-reverb-cadeia`.
- Não verificado: som; o quanto o desenho se aproxima da cauda real.

## feat/telas-efeitos: S19 curva de resposta do gabinete IR (2026-12-30)

- Feito (commit fc2821d): o motor calcula a FFT do IR ao carregar (`core/IrSpectrum.h`, média de 1/6 de oitava) e a devolve por `IEffects::response`; a tela desenha o arquivo em cinza e o resultado (cortes, volume e mistura) em laranja, com taxa e duração no cartão.
- Verificado: testes verdes (`ir_spectrum_test`, curva corrigida); build Windows EXIT=0; snapshots `fx-ir-ok-janela` e `fx-ir-ok-cadeia`.
- Não verificado: som; a curva comparada com uma medição real; a FFT roda na thread de mensagens ao carregar (um IR de 20 s trava a tela por um instante, não medido).

## feat/telas-efeitos: S13 EQ gráfico na curva e A/B (2026-12-30)

- Feito: EQ gráfico 10/15/31 com pontos na curva (arrasto só de ganho), fileira de bandas embaixo, menu da banda (zerar ganho) e botão Saída; substitui os faders (`ui/fx/FxBands` apagado). EQ 8 e gráficos ganharam A e B, "Copiar para B" (janela) e "Zerar tudo".
- A/B: dura a sessão, por projeto e efeito; não é salvo no projeto. Trocar de lado é um passo de desfazer, mas desfazer não volta a letra ativa.
- Diferenças do mockup EqGrafico: sem o seletor 8/10/15/31 (cada tipo é um efeito separado no motor); sem espectro (o motor não mede); sem o painel de baixo com tipo, frequência e Q nos gráficos (o motor só tem ganho); banda dos gráficos não liga/desliga; EQ 8 mantém os botões da banda à esquerda.
- Verificado: testes verdes (inclui A/B); build Windows EXIT=0; snapshots das janelas e peças do EQ 8, 10 e 31.
- Não verificado: arrasto, menu, A/B e zerar no app em execução; som.

## feat/telas-efeitos: S22 ordem e efeitos no mixer (2026-12-30)

- Feito: canais do painel inferior mostram o primeiro efeito, "+N" e o botão "+"; o espaço abre a lista (`ui/mixer/EffectsPopup`, mockup OrdemJanela) com liga/desliga, arrasto de ordem, abrir janela, "Inserir efeito" e "Ver na cadeia de plugins". Na tela cheia cada efeito é um botão: clique abre a janela, arrasto muda a ordem (mockup OrdemMixer). O menu "Adicionar efeito" agora é aberto pela `MainView` (cadeia, painel e tela cheia).
- Diferenças do design: os canais seguem o desenho atual do app (não há linhas Entrada/Monitor/Automação do OrdemMixer); canal de 60 px corta o nome do efeito; plugins VST aparecem depois dos efeitos e não são arrastáveis; arrasto na tela cheia não mostra risco de destino; o master não tem efeitos (o motor só aceita em faixa e grupo).
- Verificado: testes verdes; build Windows EXIT=0; snapshots `mixer-efeitos-lista`, `mixer-tela-cheia-efeitos` (também 1024x600).
- Não verificado: cliques e arrastos no app em execução (só o código), desfazer da troca de ordem, som.

## feat/telas-efeitos: S12 ganho de saída do EQ (2026-12-30)

- Feito: parâmetro `out` (-12 a +12 dB, automatizável) em `BandEqPlugin`, aplicado depois das bandas com rampa de 20 ms (`daw::OutputGain` em `core/EqDesign.h`); em 0 dB parado não toca no áudio. Botão "Saída" no EQ 8 e nos gráficos; "Padrão" zera.
- Thread de áudio: sem alocação nem lock; `tests/eq_design_test.cpp` conta alocações durante o processamento (0) e mede o salto da rampa.
- Verificado: testes verdes; build Windows EXIT=0; snapshot `fx-eq8-janela` e `fx-geq31-janela` olhados.
- Não verificado: som; automação do `out` no app; a curva não soma o ganho de saída (mostra só as bandas).

## feat/telas-efeitos: revisão das fatias S10, S11, S17, S18, S20 e S21 (2026-12-30)

- Achados e correções: o risco de destino do arrasto aparecia no lugar errado ao arrastar para a frente (agora `chainorder::riskX`, testado) e ficava atrás das peças; um clique simples no cabeçalho já apagava a peça (agora o arrasto começa depois de 4 px). Gabinete IR: a tela não seguia o desenho (faixa do arquivo de 56 px com Procurar/Trocar e Remover, aviso embaixo); "Remover" existe (`setIr` com caminho vazio, com desfazer); escolher de novo o mesmo caminho relê o arquivo; o disco só é consultado quando o motor não carregou.
- EQ gráfico (S10, S11): o layout de faders grandes não é o do desenho (`EqGrafico`); é refeito na S13.
- Verificado: `tests/*.cpp` verdes; build Windows EXIT=0; snapshot com `fx-ir-ausente-*`, `fx-ir-invalido-*` e `fx-ir-ok-*` olhados (ausente e inválido).
- Não verificado: cliques, arrasto e desfazer com mouse no app aberto.

## feat/telas-efeitos: S11 EQ gráfico 15 e 31 feita (2026-12-30)

- Feito: `EQ gráfico 15` e `EQ gráfico 31` (`geq15`, `geq31`) como Specs em `ui/fx/FxModel.h`, iguais ao 10 e com as frequências do motor (`geq10Freqs()`, `geq15Freqs()`, `geq31Freqs()`, espelhos de `engine/BandEqPlugin.cpp`). `geqControls(freqs)` gera os `bN-gain` e os nomes (curto e longo, ex.: "1,25 k", "1,25 kHz"). `faderRows(spec, window)`: a janela usa uma linha; a peça usa duas quando há mais de 15 bandas. `FxBands(count, rows)` reparte as colunas em linhas; a peça tem largura fixa de 360 px (`kCardFaderW`).
- Verificado: `tests/*.cpp` verdes no WSL (`fx_model_test` com 15 e 31 bandas, linhas, nomes curtos e longos); build Windows EXIT=0 sem warning C (`build-s11.log`); `efeitos-snap.bat` EXIT=0; `fx-geq31-janela.png` e `fx-geq31-cadeia.png` olhados: 31 colunas em uma linha na janela; na peça, 16 + 15 em duas linhas, números 1 a 31, valores 0,0.
- Diferenças do design: a janela e a peça não têm os botões de liga por banda nem o menu; a peça de 31 bandas fica com colunas de 22 px (letra de 9 pt nos valores e números). O rótulo de frequência não aparece em lugar nenhum da linha de faders (só os números); a curva tem só 100 Hz, 1 kHz e 10 kHz.
- Não verificado: arrasto e setas em 15 e 31 no app (sem mouse nem teclado); comparação com o mockup `EqgCadeia/EqgJanela` (não renderizei a referência de 15 e 31 com o shim); legibilidade do valor em 22 px de coluna com "−12,0" (olhei só o 0,0).
- Próximo: S12 (ganho de saída do EQ, `out` em `BandEqPlugin`, revisor obrigatório por causa da thread de áudio).

## feat/telas-efeitos: S10 EQ gráfico 10 (faders) feita (2026-12-30)

- Feito: `EQ gráfico 10` (`EffectKind::geq10`) como Spec em `ui/fx/FxModel.h`: 10 controles `bN-gain` (-12 a +12 dB, padrão 0, bipolar), `Graph::eqResponse` (curva reaproveitada da S08), `Spec::bandFaders` (campo novo). `geq10Controls()`, `faderGain()` (trilha inteira = 24 dB, Shift = fino) e `faderStep()` (setas, 0,5 dB) são funções puras. Componente novo `ui/fx/FxBands.{h,cpp}`: uma coluna por banda, com o número da banda em bolinha, trilha, linha de 0 dB, maçaneta e valor em cima/embaixo. Arrastar (um passo de desfazer por gesto, `continuing`), duplo clique zera, setas sobem e descem 0,5 dB. `FxView` cria o `FxBands` quando `bandFaders`: escondo os `FxKnob` (continuam sendo o dado), o fader escreve pelo mesmo `set()` e `refresh()` lê os knobs. Janela: curva e faders embaixo (702 px de largura, 472 px de altura). Peça: 3 + 236 de curva + 360 de faders.
- Mudança de plumbing: `refresh()`, `set()` e `apply()` leem a curva por `spec_.graph == eqResponse` (antes `eqBands() > 0`); para EQ 3, 5 e 8 é o mesmo conjunto.
- Verificado: `tests/*.cpp` verdes no WSL (`fx_model_test` com checks do EQ gráfico 10 e do fader); build Windows EXIT=0 sem warning C (`build-s10.log`); `efeitos-snap.bat` EXIT=0; `fx-geq10-janela.png` e `fx-geq10-cadeia.png` olhados: 10 faders, números, valores 0,0, curva plana, dica no rodapé. Referência do mockup renderizada (`ref/eqg10.png`, `shim.html?board:EqGrafico~est:b10`) e comparada.
- Diferenças do design: sem botão Liga de cada banda (o motor tem `bN-on`, mas a fatia não pediu; fica para depois); sem frequência no fader (o desenho também não mostra; o eixo da curva é o único lugar com frequência, e aqui só tem 100 Hz, 1 kHz e 10 kHz); trilha no centro da coluna (o desenho põe a barra à direita); preset "Plano" é invenção (o desenho não deu nome para o padrão do gráfico; preset = padrão = 0 dB). Os botões 8/10/15/31, A/B, Copiar para B, Zerar tudo e o menu são da S13 e S22 ou fora; não existem aqui.
- Não verificado: arrasto, duplo clique e setas no app (sem mouse nem teclado simulado); comparação pixel a pixel com o mockup (a referência é o layout de 10 bandas do shim, com barras e curva em posições um pouco diferentes); janela em 1280x720 e 1024x600 não olhadas em detalhe.
- Próximo: S11 (EQ gráfico 15 e 31 com `faderRows`: 31 bandas na peça em duas linhas, na janela em uma).

## feat/telas-efeitos: S08 curva de resposta dos EQs 3, 5 e 8 feita (2026-12-30)

- Feito: `Graph::eqResponse` (FxModel.h) nos Specs do EQ 3, EQ 5 e EQ 8. `fx::eqFreqs()` (150 frequências de 20 Hz a 20 kHz, em log), `fx::eqFreqToX` e `fx::eqDbToY` (eixo de +16 a -16 dB, limitado). `FxView::refresh` lê `backend_.effects().response(id, 48000, eqFreqs())` e guarda em `response_`. `fxgraph::eqResponseCurve` (FxGraphs) desenha grade (12, 6, -6, -12 dB; 100 Hz, 1 kHz, 10 kHz), linha 0 dB tracejada e a curva; na janela (702x204, acima dos botões) e na peça (236x195).
- Verificado: `fx_model_test` com eixo de frequência e dB e os três EQs com `Graph::eqResponse`; build Windows EXIT=0 sem warning C; `efeitos-snap.bat` EXIT=0; `fx-eq8-janela.png` e `fx-eq8-cadeia.png` olhados: grade e rótulos aparecem, curva plana no padrão (ganhos 0 dB, correto).
- Diferenças do design: sem espectro (o motor não mede sinal; anotar, não criar). Taxa fixa de 48 kHz na curva (o motor usa a taxa do projeto? não conferido). Rótulos de dB não foram desenhados (só a grade).
- Altura da janela: EQ 8 com curva e botões de banda passou de ~750 para ~960 px (não cabe em 720 px). EQ 5 e EQ 3 também cresceram. Risco para S09 e para a tela 1280x720.
- Não verificado: forma da curva com ganho (o snapshot só tem o padrão plano); clique e arrasto (S09); comparação com o mockup renderizado.
- Próximo: S09 (pontos arrastáveis na curva), que é [DIFÍCIL] e vai para Sonnet; antes disso, decidir se a altura da janela do EQ 8 precisa de ajuste.

- Feito: chaves `bN-type`, `bN-slope`, `bN-on` do motor (`BandEqPlugin`, já existiam) na janela do EQ 8, para a banda escolhida: linha 0 = 8 bandas (escolhe a banda), linha 1 = 6 tipos, linha 2 = 3 inclinações (apagadas fora de Corta-baixas e Corta-altas) e a liga. Em `ui/fx/FxModel.h`: `BandAjuste`, `eq8Padrao()`, `eq8Preset()`, `bandKey()`, `eq8IsCut()`, `eq8TypeName()`; flag `Spec::bandButtons`. `applyBandSettings()` (FxView.h) é usado no add da cadeia (`ChainView::addEffect`), no snapshot (`ui/app/Snapshot.cpp`) e em Padrão / preset (`FxView::apply`), num passo de desfazer. Cada clique é um passo de desfazer.
- Padrão do desenho: tipos 3,1,0,0,0,0,2,4 e bandas 1 e 8 desligadas. Preset "Limpeza geral": tipos 3,1,0,5,0,0,2,4, todas ligadas. Inclinação 12 em tudo (contrato não fixou; padrão do motor).
- Diferenças do design: os botões de tipo usam os nomes do desenho ("Corta-baixas", "Corta-altas"), não os do motor; o desenho tem "Zera" e "Volta" por banda, fora desta fatia. Console `fx add eq8` não aplica o padrão do desenho (só a tela aplica).
- Janela do EQ 8 ficou com ~750 px de altura (3 linhas de botões + 3 linhas de banda + rodapé): não cabe em 720 px de altura.
- Verificado: `tests/*.cpp` verdes no WSL (`fx_model_test` com teste do padrão, preset, chaves e inclinação só nos cortes); build Windows EXIT=0 sem warning C; `efeitos-snap.bat` EXIT=0; `fx-eq8-janela.png` olhado: "Padrão" sem "(alterado)", banda 1 Corta-baixas 12 dB/oitava desligada, banda 8 desligada, tipos e rótulos batem com o desenho.
- Não verificado: clique real no app (sem mouse); comparação pixel a pixel com o mockup renderizado (conferido só contra a especificação do `Efeito.dc.html`); `fx-eq8-janela-1280x720.png` cortado pela altura; som (proibido).
- Próximo: S08 (curva de resposta dos EQs).

- Feito: `Unit::q` (fator Q, 2 casas, sem ":1") em `ui/fx/FxModel.h`; `eq8Controls()` (24 controles na ordem da janela: 8 ganhos, 8 frequências, 8 Qs; faixas do contrato; padrão e preset "Limpeza geral" de cada banda); Spec do EQ 8 sem desenho, 8 colunas na janela, peça com `cardOrder` {5, 13, 21} (banda 6). Molde: `cardOrder` pode ser subconjunto (a peça esconde os outros, `shownCount` para largura e célula de redução); botões grandes só com até 5 colunas (`FxView`, construtor).
- Verificado: `tests/*.cpp` verdes no WSL (`fx_model_test`: 24 controles em 3 linhas, banda 6 na peça, "0,71" e "12,00" para Q); build Windows EXIT=0 (`build-s07.log`); `efeitos-snap.bat` EXIT=0; `fx-eq8-janela.png` olhado: 24 botões em 3 linhas de 8, valores e unidades certos (30 Hz... 18 kHz, Q 0,71); `fx-eq8-cadeia.png`: peça com Ganho 6, Freq. 6 e Q 6.
- Diferenças do design: o preset "Limpeza geral" não é aplicado como ação (abre em Padrão, como nas outras fatias); a peça mostra só a banda 6 (decisão do contrato); a folha `FolhaEq8` mostra o espectro e a curva, não um card de controles, então não serviu de referência de peça; sem curva, tipo, inclinação e "ligada" por banda (S08, S07b, S09). O motor não tem parâmetro de tipo nesta fatia: nada de controle morto.
- Não verificado: clique, arrasto e digitação no EQ 8 no app aberto (sem mouse); comparação pixel a pixel (a referência é só o espectro da folha); `Ef8Minima` (1024x600) não renderizado; o som (proibido).
- Próximo: S07b (eq8 tipo, inclinação e liga por banda).

## feat/telas-efeitos: S21 ordem na cadeia feita (2026-12-30)

- Feito: arrasto da peça pelo cabeçalho na cadeia (card). Peça arrastada a 35% de opacidade, risco vertical no destino (`Risk` em ChainView). Destino pela lógica da S20 (`chainorder::dropIndex`). Soltar chama `backend_.effects().move` uma vez (um passo de desfazer); soltar no mesmo lugar não muda nada. Esc cancela (FxView::keyPressed). Janela não arrasta pela cadeia (continua movendo a janela). Peça com o motor não suportado (stub) não arrasta.
- Mudança de código: `FxView::onPieceDrag` (fase 0 início, 1 arrasto, 2 soltar, 3 cancelar); `FxView::mouseUp` está em `ui/fx/FxEq.cpp` (já existia lá) e ganhou o caso do arrasto.
- Verificado: testes standalone verdes; build Windows EXIT=0; `efeitos-snap.bat` EXIT=0 e `fx-eq5-cadeia.png` olhado (peça sem regressão visível).
- Não verificado: o arrasto em si (precisa de mouse; não rodei). Risco e opacidade só pelo código, não pela tela. Peças não se afastam para abrir espaço no destino (só o risco mostra); o mockup pede o mesmo.
- Próximo: S22 [DIFÍCIL] (ordem e efeitos na janela e no mixer; Sonnet).

## feat/telas-efeitos: S20 ordem, lógica do arrasto feita (2026-12-30)

- Feito: `ui/chain/ChainOrder.{h,cpp}` (sem JUCE): `chainorder::dropIndex` recebe as larguras das peças, o espaço entre elas, a origem, o índice da peça arrastada e o centro x do arrasto; devolve o índice de destino (quantas outras peças têm centro à esquerda). Igual à origem = nada muda; -1 = entrada inválida. Teste em `tests/chain_order_test.cpp`, incluído no CMake.
- Verificado: teste standalone verde; os demais `tests/*.cpp` verdes; build Windows EXIT=0.
- Não verificado: nada visual (esta fatia não muda tela). Ainda não ligado à cadeia: quem usa é a S21.
- Próximo: S21 (ordem na cadeia, arrasto pelo cabeçalho da peça).

## feat/telas-efeitos: S18 gabinete IR, arquivo e estados feita (2026-12-30)

- Feito: `Graph::file` (valor novo do enum) e `irStateOf` (vazio, carregado, ausente, inválido) em `ui/fx/FxModel.h`; o Gabinete IR usa `Graph::file`. `FxView` ganha a área do arquivo: na peça (236x195, no lugar do desenho) e na janela (702x204, acima dos botões). Botão de escolher por `juce::FileChooser` (só `*.wav`, começa na pasta do arquivo atual); arrastar `.wav` para a peça ou a janela (`FileDragAndDropTarget`); `setIr` com um passo de desfazer; erro do motor vai para a barra de status. `refresh()` lê `ir()` a cada 30 Hz.
- Verificado: `tests/*.cpp` verdes no WSL (inclui `irStateOf` e o desenho do gabinete); build Windows EXIT=0 (`build-s18c.log`); `efeitos-snap.bat` EXIT=0; `fx-ir-janela.png` e `fx-ir-cadeia.png` olhados: estado "Sem arquivo" na janela e na peça, comparado com `ListaPlugins` (`est=semarquivo`).
- Diferenças do design: o estado vazio do mockup tem botão com ícone de onda e fundo cheio; aqui é caixa tracejada sem ícone. Sem botão "Remover" (o motor não limpa o IR; anotado, não criado). Sem "Carregando" (carga é síncrona). Taxa e duração não são mostradas. Motivo de inválido vem do texto de erro do motor.
- Não verificado: estados "Arquivo não encontrado" e "Arquivo inválido" no app (o snapshot só tem o vazio); escolher, arrastar e soltar, Cancelar e desfazer no app aberto (sem mouse); carregar um .wav real (som proibido). `GabJanela.dc.html` do mockup é a janela do plugin externo, não o gabinete nativo, então não serviu de referência.
- Próximo: S07 (eq8: controles).

## feat/telas-efeitos: S06 delay Figura / ms feita (2026-12-30)

- Feito: `figureList()` (13 figuras, da 1/32 à 1/1, em semínimas), `figureMs`, `figureAt` (figura quando `length` é igual ao tempo arredondado da figura; senão tempo livre), `nearestFigure`, `figureBase`/`figureVariation`/`figureIndex` em `ui/fx/FxModel.h`. `Spec` ganhou `figureButtons` (só o Delay liga). Janela: painel embaixo da linha de botões (Figura | ms, 6 figuras, Reta / Pontuada / Tercina, texto "313 ms em 96 BPM"; em ms: "Figura mais próxima" e "Encaixar na figura"). BPM vem de `backend_.transport().tempo()` (padrão 120 se falhar). Peça não tem botões.
- Regras de clique: Figura vai para a figura mais próxima (se estiver em tempo livre); ms, estando numa figura, anda 1 ms (sai da figura); figura e variação trocam o tempo mantendo a outra escolha; variação sem figura (1/32 pontuada) cai na reta. Cada clique é um passo de desfazer.
- Verificado: `tests/*.cpp` verdes no WSL (`fx_model_test`: 1/8 em 96 BPM = 313 ms, 1/8 pontuada = 469 ms, ida e volta de variação, base inexistente); build Windows EXIT=0 (`build-s06.log`); `efeitos-snap.bat` EXIT=0; `fx-delay-janela.png` olhado: Figura ativa, 1/8 e Reta marcados, "313 ms em 96 BPM".
- Diferenças do design: o mockup põe Figura/ms numa coluna ao lado do botão Tempo; aqui o painel fica embaixo da linha de botões (a janela ganha 90 px de altura); preset "Eco pontuado" continua não aplicado (como nas outras fatias); 1/1 passa de 2000 ms abaixo de 120 BPM (limite do motor), então não há 1/1 nesse BPM.
- Não verificado: clique real no painel (sem mouse no app aberto); o som dos tempos (proibido: dispositivo de áudio); trocar o BPM no app e ver o texto atualizar (só o código, o timer de 30 Hz repinta); comparação pixel a pixel com o mockup (sem Chrome no WSL).
- Próximo: S07 (eq8: controles).

## feat/telas-efeitos: S05 delay tela feita (2026-12-30)

- Feito: `Spec` do Delay em `fxSpecs()` (`ui/fx/FxModel.h`): Tempo (ms, log, 1 a 2000), Realimentação (peça "Realim.", `Map::dbToPercent`: motor = 20·log10(% / 100), faixa 3,17 a 95%) e Mistura (`mix-proportion`, % 0 a 100). Sem desenho, 3 botões numa linha na janela, peça em grade 2 colunas. `Map::dbToPercent` novo com teste de ida e volta (`tests/fx_model_test.cpp`).
- Verificado: `tests/*.cpp` verdes no WSL (`fx_model_test` com o mapa novo); build Windows EXIT=0 (`build-s05.log`); `efeitos-snap.bat` EXIT=0, `fx-delay-cadeia.png` e `fx-delay-janela-1280x720.png` olhados: peça e janela com Tempo 313 ms, Realimentação 35%, Mistura 25%. Nomes de chave conferidos no vendor: `feedback` em dB (min..0) e `mix proportion` (vira `mix-proportion` em `keyOf`).
- Diferenças do design: o mockup mostra o preset "Eco pontuado" (469 ms / 52% / 30%) e a snapshot mostra "Padrão" (os botões abrem no padrão, mesma situação das fatias anteriores); o motor tem Mistura padrão de 30%, o design pede 25% e a tela mostra 25%; filtro na realimentação fica de fora (D2); botões Figura / ms e modo ms ficam para S06.
- Não verificado: comparação pixel a pixel com o mockup (sem Chrome no WSL, sem `ref-delay.png`; `Efeito.dc.html` não foi renderizado); o som do delay (proibido: dispositivo de áudio); clique, arrasto e digitação no app aberto; se o motor de fato guarda 3,17 a 95% sem clamp (conferido só no código do vendor).
- README: não tem seção de fatias, não foi alterado.
- Próximo: S06 (delay: botões Figura / ms).

## feat/telas-efeitos: S04 reverb tela feita (2026-12-30)

- Feito: `Spec` do Reverb em `fxSpecs()` (`ui/fx/FxModel.h`): Tamanho, Amortecimento (curto "Amortec."), Largura e Mistura, todos em % (`Map::percent`, motor = mostrado / 100). Peça: Tamanho, Amortec., Mistura, Largura (`cardOrder` {0,1,3,2}); janela: os 4 numa linha. Pré-atraso fica de fora (D1), cauda e largura ficam para S04b.
- Verificado: `tests/*.cpp` verdes (`fx_model_test` com `Map::percent` ida e volta); build Windows EXIT=0; `efeitos-snap.bat` EXIT=0, `fx-reverb-cadeia.png` e `fx-reverb-janela*.png` gerados e olhados (peça e janela com os 4 botões nas posições certas, valores 50% / 40% / 100% / 25%).
- Diferenças do design: o mockup mostra o preset "Sala grande" (72% / 62% / 80% / 32%) e a janela tem 5 botões e dois desenhos; aqui os botões abrem no padrão (50 / 40 / 100 / 25) porque o preset não é aplicado como ação (mesma situação das fatias anteriores); pré-atraso e desenhos de fora (D1, S04b).
- Não verificado: o áudio do reverb em cada valor (proibido: dispositivo de áudio); comparação pixel a pixel com o mockup (a referência em `ref-reverb.png` foi renderizada com Chrome headless, mas o snapshot do app é de tela inteira, não recortado na mesma escala).
- Próximo: S04b (cauda no tempo e largura, desenho) ou S05 (delay), conforme o dono quiser.

## feat/telas-efeitos: S03 reverb `mix` feita (2026-12-30)

- Feito: parâmetro `mix` (Mistura, 0 a 1, sem unidade) só no reverb. `core/Effect.h`: `reverbLevelsOf` (mistura para wet e dry) e `reverbMixOf` (volta). `engine/TracktionEffects.cpp`: `params` lista `mix`; `setParam` grava wet-level e dry-level num só passo de desfazer. `wet-level` e `dry-level` continuam na lista.
- Verificado: `tests/*.cpp` verdes (`fx_model_test` com ida e volta em 0, 0,25, 0,5, 0,75, 1; 0,5 dá 1/3 e 0,5); build Windows EXIT=0; `efeitos-snap.bat` EXIT=0 (148 PNG, nenhum reverb ainda: `fx-reverb-*` sai na S04).
- Diferenças do design: nenhuma (fatia só de motor, sem tela).
- Não verificado: o som (ganho wet/dry no áudio real, proibido: dispositivo de áudio); se `IAutomation` ignora `mix` na prática (só lido no código); o valor 0,5 do motor antes da mudança é igual ao padrão novo (checado no teste, não no DAW).
- Próximo: S04 (reverb: tela).

## feat/telas-efeitos: S02 eq3 feita (2026-12-30)

- Feito: `Spec` do EQ 3 em `fxSpecs()` (`ui/fx/FxModel.h`): 3 ganhos bipolares (±12 dB) e 2 frequências em log (grave 50 Hz a 1 kHz, agudo 1 kHz a 18 kHz), 5 botões numa linha, peça com os 5 botões, sem desenho. Padrão 0 dB e 250 Hz / 2,5 kHz; preset 3 / -2,5 / 4 dB e 200 Hz / 3,2 kHz.
- Verificado: `tests/*.cpp` verdes (incluindo `fx_model_test`); build Windows EXIT=0; snapshot `fx-eq3-cadeia.png`, `fx-eq3-janela*.png` olhados: peça e janela com os 5 botões, valores e unidades certos.
- Diferenças do design: faixa do motor de ganho ±12 dB (design ±15); sem curva de resposta (S08); sem seletor de corte 24/48 dB por oitava e sem "Ligado/Cortado" por banda, porque o EQ 3 do motor é shelf + sino + shelf sem tipo nem inclinação ajustáveis (anotar, não criar controle morto); o botão "Ligado" da janela é o do efeito, não de banda.
- Não verificado: a janela EQ 3 do mockup (o shim mostra o Compressor para `fx:EQ 3`, e `FolhaEq3.dc.html` traz só o card da aba de plugins); clique, arrasto e digitação no EQ 3 (proibido: dispositivo de áudio); o preset "Mais presença" não foi aplicado como preset real (só o valor de referência do `Spec`).
- Próximo: S03 (reverb: parâmetro `mix` no motor).

## feat/telas-efeitos: S01 eq5 feita (2026-12-30)

- Feito: `Spec` do EQ 5 em `fxSpecs()` (`ui/fx/FxModel.h`), 10 botões (5 ganhos bipolares, 5 frequências em log), janela em 5 colunas (2 linhas), peça com os 10 botões, sem desenho.
- Verificado: `tests/fx_model_test.cpp` e demais `tests/*.cpp` verdes; build Windows EXIT=0; snapshot `fx-eq5-cadeia.png`, `fx-eq5-janela*.png` olhados. Peça e janela mostram os botões, rótulos curtos ("Méd-grave", "Méd-agudo") e unidades ("1,0 kHz", "3,5 kHz").
- Diferenças do design: faixa do motor ±12 dB (design ±15); padrão de frequência da tela 3500 Hz / 10 kHz (motor tem 4000 Hz de início); o nome "Voz limpa" aparece, mas os valores de preset não foram aplicados nesta fatia; a curva e o "Espectro" do card ficam para S08 (o motor não mede espectro).
- Não verificado: a janela EQ 5 do mockup. O shim não a renderiza: `Efeito.dc.html` ignora `fx:EQ 5` (`EF[...].bandas` cai no Compressor) e `FolhaEq5.dc.html` só traz o card da aba de plugins. Comparação feita só com esse card e com a peça. Clique, arrasto e digitação no EQ 5 não testados (proibido: dispositivo de áudio).
- Próximo: S02 (eq3).

## feat/telas-efeitos: item 1 feito (janela comum de efeito + Compressor)

- Código: `ui/fx/` (FxModel.h com a tabela de efeitos, FxKnob, FxGraphs, FxView), `ui/chain/ChainView` (aba Plugins), `engine/DawCompressorPlugin.h` (medidores), `IEffects::meter` e `setParam(..., continuing)`.
- Decisão do dono: os itens 2 a 5 NÃO serão feitos por este agente; viram fatias pequenas em `.superpowers/sdd/telas-efeitos/contrato.md`.
- Verificado: build Windows exit 0, testes de `tests/*.cpp` verdes no WSL, snapshot (`fx-cadeia`, `fx-compressor*`) olhado contra o mockup. PNGs em `C:\Users\johnm\dev\daw-test\efeitos`.
- Design mesclado depois do item 1: versão 1798652878-e321 (telas Timbre* fora do escopo).
- NÃO verificado: mouse e teclado no app aberto, menus, desfazer na tela, medidores com som, console e `fx_redo_test.py` (abrem dispositivo).
- Próximo passo: fatia S01 do contrato.
- Diferenças contra o design: faixas do motor (limiar -40 a 0 dB, razão 1,1 a 20, ataque 0,3 a 200 ms, soltura 10 a 300 ms, ganho -10 a +24 dB); curva com joelho duro e razão na amplitude (é o que o motor faz; o design mostra joelho de 6 dB); sem marca de automação; o botão de recolher da peça virou o de abrir janela; preset "alterado" aparece como "*" na peça; "+ Adicionar efeito" é um menu simples até o MenuEfeitos.

## Branch atual: feat/telas-efeitos (histórico do item 0)

(worktree /home/caminhao/coding/myDAW-efeitos)

- Base: origin/develop (design 1798651714-ac45). Remoto: `origin/feat/telas-efeitos` (push -u feito).
- Clone Windows: `C:\Users\johnm\dev\myDAW-efeitos` (third_party copiado de myDAW-d2). Build: `C:\Users\johnm\dev\daw-test\build-efeitos.bat`.
- Item 0 FEITO: merge --no-ff de origin/feat/cab-overdrive e origin/feat/eq8 (conflitos em README, HANDOFF, Effect.h, effects.cpp, fx_redo_test.py resolvidos com os dois lados). Build Windows exit 0. Testes de core (`tests/*.cpp`) verdes no WSL. `fx_redo_test.py` e console NÃO rodados nesta branch.
- Itens 1 a 4 (telas de efeito, EQ gráfico, menu de adicionar, ordem por arrasto): NÃO iniciados. Não há UI de efeito no repo (`ui/` não tem janela de efeito).
- Pendente: ler o design novo (FolhaGabinete, FolhaOverdrive, Gab*, Ovd*, MenuEfeitos, JanelaFx, Add*, Ef*, Eqg*) depois dos merges de design; regra do dono: tela idêntica ao mockup, sem controle morto.

---

Última atualização: 2026-12-30

## Branch atual: feat/telas-design-2 (2026-12-30)

- Worktree: `/home/caminhao/coding/myDAW-d2`. Clone de build no Windows: `C:\Users\johnm\dev\myDAW-d2` (sincronizar copiando os arquivos alterados; origin do clone é o caminho do worktree). Build: `C:\Users\johnm\dev\daw-test\build-d2.bat`. Snapshot: `d2-snap.bat <nome>`; referência do mockup: `d2-shot.bat` com o servidor `tools/mockserve/server.py` (porta 8731).
- Feito: item A, W e H (commit 8c462b5); item B, ícone por faixa e grupo (roadmap 29, commit cb1bb92); item C, linha de automação (fase 2 do plano, item 1e do plano), commit no log desta branch.
- Revisão dos três itens (2026-12-30): corrigidos o clique no cabeçalho de faixa automatizada (criava ponto), o Delete apagando ponto em vez do clipe, o texto quebrado do item Ícone, o bloqueio dos clipes sob a linha e o H, que agora segue o design (recolher ou expandir não o desliga). Build Windows exit 0, testes de `tests/*.cpp` verdes, snapshot em `daw-test\d2\rev`. Mouse e teclado reais não foram testados.
- Não verificado no app aberto com mouse (ícones, linha de automação) nem o comando `track icon` no console (o console não foi rodado para não abrir dispositivo). Ver as notas "NÃO verificado" em `docs/superpowers/plans/2026-12-30-telas-v2.md` (itens 1c, 1d e 1e).
- Armadilha: edição no worktree WSL não aparece no build Windows até copiar para o clone.

## Telas v2 (histórico: worktree myDAW-telas, branch feat/telas-novas)

Projeto: o app "PlayRec DAW" (C++20, JUCE 8 + Tracktion). As telas seguem o design em `docs/design/mockups/`; o plano está em `docs/superpowers/plans/2026-12-30-telas-v2.md` (fases 1 a 7).

### Branch de trabalho
- Branch: `feat/telas-novas` (tipo feat), base `develop`, enviada ao remoto (`origin` = GitHub, `git push -u` feito na fase 1).
- Worktree: `/home/caminhao/coding/myDAW-telas`. Clone de build no Windows: `C:\Users\johnm\dev\myDAW-telas` (third_party copiado de myDAW-integracao; origin do clone é o caminho local do worktree, só para sincronizar).
- Sincronizar o clone: `git -C C:/.../myDAW-telas fetch /home/caminhao/coding/myDAW-telas feat/telas-novas` e `merge --ff-only FETCH_HEAD`. Ou copiar os arquivos alterados.

### Status das fases (2026-12-30)
- Fase 1 (cabeçalho da timeline): FEITA, commit `1e95516`. Faixa 105; cabeçalho 250/355/480 com três layouts (estreito < 300, padrão, largo >= 420); bloco de cor com o nome; número = botão de mudo; S; R; monitor Off/Auto/On (cíclico no estreito, apagado sem entrada na placa); dB com barra; pan fora do estreito; medidor; botão Automação sem valor.
- Fase 1b (layout do design Faixas, 2026-12-30): FEITA (commit de código logo abaixo do merge `6baea19`). Coluna de cabeçalhos à DIREITA dos clipes (borda de redimensionar é a esquerda da coluna); "+ Faixa" e "Importar áudio" no topo da coluna; visão geral de 18 px (miniaturas, moldura: arrastar anda, pontas dão zoom pela conta de zoom existente); régua de compassos com agulha e loop; linha Master de 40 px no rodapé (nome, volume arrastável, pico que zera ao clicar, medidor); régua de tempo m:ss de 20 px que segue BPM, zoom e rolagem; texto "Solte áudio ou plugins aqui para criar uma faixa" no espaço livre. Verificado: build Windows exit 0 (`build-telas-1b.log`); snapshot `daw-test\telas\1b\timeline-espaco-1920x1080.png` olhado ao lado de `ref-Faixas.png`.
- Fases 2 a 7: NÃO iniciadas. A porta de automação já existe (`core/ports/IAutomation.h`: alvos, pontos, add, move, remove, select), mas a linha de automação na tela ainda é só placeholder (`paintRow`, bloco `expanded`).

### Como verificar uma fase
1. Build no Windows: `C:\Users\johnm\dev\daw-test\build-telas.bat` (DAW_ASIO=ON). Rodar com `cmd.exe /c` a partir do WSL; exit code real. Fase 1: exit 0.
2. Captura do app fora da tela: `C:\Users\johnm\dev\daw-test\telas-snap.bat <pasta>` (roda `PlayRecDAW.exe --snapshot`). Saídas em `C:\Users\johnm\dev\daw-test\telas\<pasta>`. Inclui `cabecalho-250` e `cabecalho-480`.
3. Mockup: servidor `tools/mockserve/server.py` (porta 8731) + `C:\Users\johnm\dev\daw-test\telas-shot.bat <nome> <w> <h> <url>` com `http://localhost:8731/shim.html?board:Faixas~cab:250`. Saídas em `daw-test\telas`. O board `Faixas` é a referência do cabeçalho; `Cab*` não mostra cabeçalho (é o Main com outra medida).
4. Comparação feita só visual (zoom com PIL). Não há diff automático.

### Dúvidas e diferenças que sobraram (fase 1)
- Valor da curva de automação no pill da linha 3: o design mostra valor; a UI ainda não lê a curva. Pill fica vazio.
- "Auto calado" e "sinal presente" no ícone do monitor: sem backend. Não desenhado.
- Altura 64 em janela baixa (design): limiar não achado no mockup. Não feito.
- Cabeçalho recolhido (44 px): gatilho não achado no design. Não feito.
- Caixa de pico: o design não mostra no cabeçalho 355; o clique no topo do medidor zera o pico.
- O botão M saiu do cabeçalho (mudo agora é o número, como no design). Atalhos existentes não foram mexidos.
- Não verificado: som, dispositivo real, teclas, mouse, comportamento do snapshot sobre dispositivo de áudio (o caminho `--snapshot` cria o Backend; não confirmei se abre placa).

### Diferenças que sobraram contra o design (fase 1b)
- O snapshot é a janela inteira do app (navegador, transporte, painel de baixo com Mixer): a referência é só a timeline. O painel de baixo corta a timeline (Master e régua de tempo sobem para ~704 px). Isso é a fase 4.
- Conteúdo de exemplo diferente da referência (clipes, nomes, faixa em gravação, loop). Zoom da régua de compassos: rótulo a cada 4 compassos (a área é menor que a da referência, que rotula de 2 em 2).
- Master mostra mono nos dois canais do medidor (o backend dá um nível só).
- Barra de stems "Cancelar" aparece no snapshot (só mudou de posição; ver `StemsBar::setVisible`). Não investigado por que aparece no exemplo.
- Não verificado: clique, arrasto e zoom pela visão geral no app aberto (só compilado e fotografado); arrasto do volume do Master; menus e renomear nas novas posições.

### Próximo passo
Fase 2 (linha de automação) com a porta `IAutomation`, depois fases 3 a 7 na ordem do plano. Fase 6 (editor de clipe) é grande e pede plano próprio.

## Ponto de retomada imediato

**2026-12-30, tarde.** Branch atual: `develop` (worktree `/home/caminhao/coding/myDAW-integracao`), enviada ao remoto; vale sobre os blocos "Branch de trabalho" antigos abaixo. `feat/telas-design-2` (W/H, ícone por faixa, linha de automação, limite de zoom out) foi aprovada pelo dono, mergeada e apagada. A correção do maximizar entrou junto e ainda não foi testada pelo dono. Exe atual: `C:\Users\johnm\dev\myDAW-d2\build\PlayRecDAW_artefacts\Release\PlayRecDAW.exe`. Abertas: `feat/cab-overdrive` e `feat/eq8`.

**Telas (fases 1 e 1b) e zoom/rolagem da timeline estão na `develop` desde 2026-12-30, aprovados pelo dono no app.** Próximo: ícone por faixa (item 29) e fases 2 a 7 de `2026-12-30-telas-v2.md`. Sem aprovação: `feat/cab-overdrive` e `feat/eq8`. Build com este código: `C:\Users\johnm\dev\myDAW-telas\build\PlayRecDAW_artefacts\Release\PlayRecDAW.exe`.

**`feat/stems` (com `feat/midi-sampler` e `fix/importar-audio`) está na `develop` desde 2026-12-30.** O dono testou no app: importar áudio, arrastar arquivo e separar stems funcionaram. MIDI e sampler só têm testes automáticos. Falta aprovar `feat/cab-overdrive`; `feat/telas-novas` tem apenas a fase 1. Build com este código: `C:\Users\johnm\dev\myDAW-midi\build\PlayRecDAW_artefacts\Release\PlayRecDAW.exe`.

**A integração está na `develop` (2026-12-30), mergeada de `feat/integracao` depois de o dono testar sem ASIO e aprovar. Sem merge em `master`.** Reúne, com `merge --no-ff` sobre `origin/develop` e nesta ordem: `feat/monitor` (0efb480), `feat/telas-v2` (621f12d), `feat/efeitos` (41cc3ee) e `feat/baixa-latencia` (7527293). Essas quatro já contêm `feat/automacao`, `feat/layout`, `feat/telas-mixer` e `feat/telas-session`.

Executáveis com ASIO (build de 2026-12-30, exit 0, sem patch):

- `C:\Users\johnm\dev\myDAW-integracao\build\Release\daw_console.exe`
- `C:\Users\johnm\dev\myDAW-integracao\build\PlayRecDAW_artefacts\Release\PlayRecDAW.exe`

Script: `C:\Users\johnm\dev\daw-test\build-integracao.bat` (`-DDAW_ASIO=ON`, headers ASIO em `C:\Users\johnm\dev\asio-sdk\common`, fora do repositório). O `third_party` do clone é uma cópia do de `myDAW-asio` (JUCE 8.0.6).

Correções feitas na integração: a faixa colada nasce com o monitor desligado (antes dobrava a entrada ao vivo); README ganhou `track monitor` e deixou de dizer que não há monitoração por software; `tests/console/teste_edicao.py` passou a ler os ids (o plugin de monitor muda a sequência).

Verificado em 2026-12-30:

- Core no WSL (`g++ -Wall -Wextra -Werror`): `audio_setup_test`, `eq_design_test`, `monitor_block_test`, `monitor_gate_test` passaram.
- Console, com patch temporário que impede abrir dispositivo (removido e recompilado depois): `fx_redo_test.py` 420 ciclos e 0 falhas; `teste_edicao.py` 23 checagens e 0 falhas; roteiro extra de encontro entre as features (`daw-test\integracao\encontro.py`, fora do repositório) sem falhas: consolidado sai seco e o export aplica o efeito uma vez só, monitor e efeitos sobrevivem a join, export, copiar faixa, desfazer e reabrir, automação lista o efeito e não o monitor, comandos de áudio sem placa respondem com erro.

NÃO verificado: som real, ASIO4ALL, monitor ao vivo, troca de driver/buffer/taxa com placa, app gráfico aberto (só compilado), teclas e mouse.

Relato do dono sobre ASIO (no build `myDAW-asio`, antes da integração): `latency` mostrou ASIO4ALL v2, 44100 Hz, 3,9 ms com buffer 128, mas não saiu áudio e houve um estouro distorcido. O dono disse que já sabe a causa e vai testar depois. Não investigado.

## Backend por fases (roadmap 2026-12-29), branch empilhada `feat/midi-sampler`

- Fase 5 (2026-12-30): ferramentas MIDI `note quantise|transpose|humanise`. Core `core/MidiTools.h` (teste standalone `tests/midi_tools_test.cpp`, verde no WSL). Engine `TracktionNotes` (uma transação de undo por operação). Syntax-check do engine e do console OK com os headers do Tracktion. Não verificado: execução no console Windows e efeito no som.

- Fase 11 (2026-12-30): trava de escala no backend. `core/Scale.h` (teste `tests/scale_test.cpp`), comando `note scale`. A trava em si (bloquear e mostrar no piano roll) é da tela; a escala não é guardada no projeto ainda.

- Fase 12 (2026-12-30): step sequencer. `core/StepPattern.h` (teste `tests/step_pattern_test.cpp`), porta `IStepClips`, adaptador `TracktionStepClips` (tracktion::StepClip). Comandos `step add|row|set|ls`. Limites: linhas fixas em 8; `StepClip::isMidi()` é falso no Tracktion. Não verificado: som, undo/redo no console Windows.

- Fase 4 (2026-12-30): sampler e drum rack. `core/Sampler.h` (teste `tests/sampler_zone_test.cpp`), porta `ISampler`, adaptador `TracktionSamplers` (SamplerPlugin, zonas com undo). Comandos `sampler add|zone|rm|ls`. Limites: caminho absoluto do arquivo (não copiado para o projeto); sem DrumSamplerPlugin no Tracktion desta versão. Não verificado: som e undo no console Windows.

- Fase 13 (2026-12-30, branch `feat/stems`): separação de stems. Script próprio `tools/stems/separar_stems.py` (processo separado), modelos `roformer_hybrid` (padrão) e `htdemucs_6s`. Core `core/StemJob.h` e `core/JsonLine.h`. Engine `StemRunner` (thread própria) e `TracktionStems` (grupo, faixas, clipes e mute num único desfazer). Console `stems sep|status|cancel|config`. UI: "Separar Stems" no menu do clipe de áudio, janelinha de opções, barra de progresso com cancelar. Instalação e verificação: seção "Stems" abaixo.
- Fases 14, 15 e 16 canceladas (Stem-Machine não entra no DAW). Fases 17 a 19 (palco) suspensas pelo dono. Fase 6 (capture MIDI) pulada: sem CaptureManager no Tracktion desta versão.
- Stems: licença dos PESOS (decisão do dono antes de distribuir). Código do demucs MIT. Autor do demucs: a licença dos pesos do htdemucs "não é clara" (dados do MusDB só para pesquisa); o htdemucs_6s provavelmente é CC-BY-NC. Pesos do motor de voz (MelBandRoformer, HuggingFace KimberleyJSN) indicam MIT no card, README vazio. Código vendorizado (Music-Source-Separation-Training e BS-RoFormer) é MIT; ver `tools/stems/vendor/README.md`. Verificado pela web em 2026-12-30; não baixado nem instalado.

## Stems: instalar e rodar

O DAW não instala nada. O dono roda, no Prompt de Comando do Windows (o Python 3.12 já existe na máquina; em 2026-12-30 ele não tinha numpy, torch nem demucs):

```bat
python -m pip install --upgrade pip
python -m pip install torch torchaudio demucs==4.1.0 numpy einops beartype rotary-embedding-torch packaging
python -c "import torch, torchaudio, demucs, numpy, einops, beartype, rotary_embedding_torch, packaging; print('ok', torch.cuda.is_available())"
```

- Com placa NVIDIA e "Usar GPU", instalar antes o torch com CUDA, com o comando que https://pytorch.org/get-started/locally/ indicar para Windows e pip. Sem isso o torch é só CPU.
- Os comandos acima não foram executados neste ambiente; a resolução de versões é presumida a partir dos metadados do PyPI.
- Downloads na primeira separação, por HTTPS e com aviso na barra: motor de voz (913 MB, `%USERPROFILE%\.playrec\modelos`, revisão e SHA-256 fixados em `roformer.py`) e modelos do demucs (site da Meta, cache do torch hub).
- Pela janela: o DAW usa o `python` do PATH e acha `tools\stems\separar_stems.py` subindo a partir do executável. Fora disso, no console: `stems config python=<python.exe> script=<repo>\tools\stems\separar_stems.py` (a configuração vale só até fechar).

Segurança dos pesos: `torch.load` de um checkpoint executa código se o arquivo for malicioso. O motor de voz abre com `weights_only=True` e hash completo. Os checkpoints do demucs são pickles de modelo inteiro e só abrem no modo antigo se o nome for um dos dois oficiais e o SHA-256 começar como o publicado (8 caracteres: a Meta não publica o hash inteiro). O carregamento pelo Hugging Face do demucs 4.1 não é usado.

Comportamento: cancelar, fechar ou trocar o projeto e sair encerram o Python e os filhos e apagam a pasta incompleta; salvar o projeto durante a separação leva os stems junto; gravando, os stems esperam o stop. Clipe com loop, esticado, transposto, invertido ou em slot da Session é recusado. O mute vale para a faixa original inteira.

Testes (2026-12-30): `python tests/stems/teste_separar_stems.py` (verde no Windows e no WSL); `python tests/console/teste_stems.py <daw_console> <pasta>` (31 checagens, 0 falhas) e `teste_midi.py` (mesmo uso, 16 ciclos, 0 falhas) com o separador falso e console sem dispositivo; `tests/stems/teste_wav_io.py` precisa de numpy e ainda não rodou. NÃO verificado: separação de verdade (nenhum pacote nem peso instalado), download, GPU, janela e menu (só compilados), som, stems durante gravação.

Clone e build deste trabalho: `C:\Users\johnm\dev\myDAW-midi`, script `C:\Users\johnm\dev\daw-test\build-midi.bat` (`DAW_ASIO=ON`); executáveis em `build\Release\daw_console.exe` e `build\PlayRecDAW_artefacts\Release\PlayRecDAW.exe`.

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

- Atual (2026-12-30): `feat/zoom-timeline` (tipo feat, base `develop` em 798aaf8, worktree `/home/caminhao/coding/myDAW-zoom`). Aberta, SEM merge em `develop`: o dono pediu só a branch. Código em b709632; docs no commit seguinte.

- Atual (2026-12-30): base `develop` (worktree `/home/caminhao/coding/myDAW-integracao`), com as fases 5, 11, 12, 4 e 13. Fase 6 pulada; fases 14 a 16 canceladas; 17 a 19 suspensas. Abertas: `feat/cab-overdrive` e `feat/telas-novas`, ambas no remoto.

- `feat/integracao` foi mergeada na `develop` em 2026-12-30 (`merge --no-ff`) e apagada. Base para trabalho novo: `develop`.
- Há trabalho em paralelo, em outros worktrees, em `feat/stems`, `feat/cab-overdrive` e `feat/midi-sampler`, todos com a integração no histórico.
- `feat/monitor`, `feat/telas-v2`, `feat/efeitos` e `feat/baixa-latencia` já estão contidas na `develop`, mas continuam abertas nos worktrees `myDAW`, `myDAW-ui`, `myDAW-fx` e `myDAW-asio`.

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
- Placa do dono: Behringer UMC2. Monitorar pelo botão Direct Monitor da própria placa (o monitor por software é o `track monitor`, desligado por padrão; não use os dois juntos).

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

### Gabinete IR e overdrive (branch feat/cab-overdrive, 2026-12-30; só backend, fases 23 e 24)

- Branch criada de origin/feat/integracao. Plano: docs/superpowers/plans/2026-12-30-gabinete-overdrive.md. O commit do plano saiu sem a linha Co-Authored-By (sem amend pelas regras).
- Código: engine/CabinetPlugin (tipo dawCabinet, juce::dsp::Convolution, cortes com BandFilter, volume, mistura) e engine/DrivePlugin (tipo dawDrive, WaveShaper em juce::dsp::Oversampling 4x, tom, nível, tipo). Comandos: fx add ... ir|drive e fx ir <id> [arquivo]. Porta IEffects ganhou setIr e ir. O export chama syncCabinets antes do render; o plugin espera o IR ativo no render offline (até 10 s).
- Revisado e medido em 2026-12-30 no Windows, com patch temporário que impede abrir dispositivo (conferido: `latency` e `rate` respondem "nenhuma placa de áudio aberta"), depois removido e recompilado. Só áudio e IRs gerados por script, render em 44,1 kHz, medição nas amostras exportadas: 74 checagens, 0 falhas; `fx_redo_test.py` 430 ciclos, 0 falhas. Scripts fora do repositório: `C:\Users\johnm\dev\daw-test\timbre\harness.py` e `audio_test.py` (exigem o build com o patch).
- Corrigido na revisão: IR não ficava ativo fora do export (o `Convolution` só instalava ao processar, e o plugin não processava sem IR ativo); troca para IR de mesmo tamanho exportava o anterior; o distortion dobrava o sinal acima do teto (limitava a saída da cúbica, não a entrada); NaN ou infinito na entrada silenciava o efeito para sempre; cortes no extremo coloriam o IR (até 2 dB no pico); o drive deixava 2 amostras de latência sem compensar; o gabinete começava com os valores padrão e fazia rampa até os salvos (volume, mistura, cortes).
- Medido: convolução igual à esperada (erro abaixo de 1e-6, mono e estéreo, IR de 19 s); cortes a 0,001 dB da curva; volume exato; IR de 48 e 96 kHz a no máximo 0,22 dB até 5 kHz; aliasing do drive entre -74 e -109 dBc (sem oversampling: -13 a -28); atraso residual do drive 0,3 amostra (filtro de tom a 16 kHz); carregar IR estéreo de 20 s leva 0,24 s na thread de controle.
- NÃO verificado: som real e placa; reprodução ao vivo (troca de IR ou de tipo tocando pode estalar, não há crossfade); render em 48 ou 96 kHz (sem placa o motor usa 44,1 kHz); app gráfico. Observado fora deste escopo: o export sem efeito já sai 2 amostras depois do clipe de entrada (4410 sai em 4412), causa não investigada.
- Cada IR carregado cria uma thread (fila do `Convolution` do JUCE); não compartilhar a fila, ela aceita um só produtor.
- Para o dono ouvir: `C:\Users\johnm\dev\myDAW-timbre\build\Release\daw_console.exe` (sem patch, ASIO ligado).

### Anterior (integração)

O estado geral está em "Ponto de retomada imediato". Abaixo, os detalhes por área, todos presentes em `feat/integracao`.

### Baixa latência: driver, buffer e ASIO

- Core `core/AudioSetup.h` e porta `IAudioSetup`; engine `TracktionAudioSetup`; console `drivers`, `driver`, `buffer`, `rate`, `latency`.
- ASIO compila com o JUCE 8.0.6 usando os headers ASIO distribuídos pelo JUCE 8.0.13 (GPLv3), copiados para fora do repositório. `DAW_ASIO` é OFF por padrão.
- Histórico: subir o JUCE para 8.0.13 não compila com o Tracktion 3.2; o submódulo ficou em 8.0.6, sem patch em `third_party`.
- O modo exclusivo do WASAPI não é exposto. A persistência do driver escolhido (`saveSettings`) é presumida pelo código, não rodada.

### Monitor de entrada por faixa

- Comando `track monitor <id> off|auto|on` (padrão off). Plugin interno `dawMonitor` no índice 0 de cada faixa de áudio; o sinal ao vivo passa pelos efeitos da faixa. Não aparece em `plugin ls`, `fx ls` nem `auto ls`. Export não inclui a entrada ao vivo.
- `syncMonitors` roda após toda mudança de projeto, play, rec, export e reinício do dispositivo.
- Limites: o gate decide pelo início do bloco; até 256 clipes por faixa e 8192 frames por callback; `auto` olha só a timeline, não os slots; projeto salvo com `on` já abre monitorando.
- Testes que criam `EngineContext` abrem o dispositivo padrão (inclusive o microfone). Para evitar, só no clone de teste, faça `DawEngineBehaviour` devolver `false` em `autoInitialiseDeviceManager` e `addSystemAudioIODeviceTypes`, e desfaça depois.
- Não verificado: som real, latência medida, gravação com monitor ligado, duas faixas na mesma entrada, troca física de placa.

### Automação

- Porta `IAutomation`, adaptador `TracktionAutomation`, comandos `auto ls|sel|pts|add|mv|rm`. Vale para volume, pan e parâmetros de plugins e efeitos.
- Não feito: linha de automação na timeline e fader seguindo a curva na tela. Limite: parâmetro de plugin fica no último valor ao apagar a última curva. Não verificado: reprodução em tempo real e grupo.

### Efeitos e EQ (console)

- `fx ls|add|rm|on|off|mv|params|set|resp`: `eq`, `comp`, `reverb`, `delay` e EQs próprios `eq3`, `eq5`, `geq10`, `geq15`, `geq31`. Detalhes no README, seção "Efeitos". Sem tela ainda.
- Verificado por amostra na branch `feat/efeitos` (export); na integração, o `fx_redo_test.py` foi repetido.
- Limites: master sem efeitos; tipo, inclinação e ligada são lidos pela thread de áudio sem atômico; Q só vale no corte de 12 dB; a escolha das frequências do `geq15` precisa de confirmação do dono. Não verificado: tempo real, ouvido, grupo, faixa mono, clique no `fx on|off`.

### Zoom e rolagem da timeline (branch `feat/zoom-timeline`, 2026-12-30)

- Conta em `ui/timeline/TimelineZoom.h` (sem JUCE). Vista de 1 a 512 compassos visíveis; começa em 32. Rolagem vai até o fim do último clipe mais 8 compassos, nunca menos que 32.
- Atalhos: Ctrl+= / Ctrl+- (e do numérico), Ctrl+roda (zoom com o compasso sob o mouse parado), Shift+roda (rolagem; para baixo avança). Sem barra de rolagem nova. Cabeçalhos não mudam; desenho recortado fora da coluna de cabeçalhos.
- Régua, grade, laço, clipes, agulha, clique, Ctrl+E, arrasto de clipe e arquivo solto do Explorer usam a mesma conversão tempo-pixel (`TimelineView::xOfBars`, `barsAtX`, `barsPerPixel`).
- Shift+roda: vale o maior eixo (deltaX ou deltaY), com a inversão de `isReversed` do JUCE. A direção segue o pedido do dono (para baixo avança, corrigido pelo dono em 2026-12-30); não foi testada na máquina.
- Verificado: `g++ -std=c++20 -Wall -Wextra -Werror` com `tests/timeline_zoom_test.cpp` (OK); `build-midi.bat` no clone `myDAW-midi` com os 6 arquivos copiados, exit 0, sem warning nos arquivos da timeline.
- NÃO verificado: nenhuma tecla, roda ou arrasto no app (não foi aberto, de propósito). Shift+roda no Windows, `isReversed`, régua com rótulos em zoom alto/baixo, drop de arquivo com zoom, arrasto de clipe com zoom.
- Limites: Ctrl+roda sobre a barra vertical da timeline rola na vertical; cada evento da roda é um passo (touchpad acelera); o nome do clipe não acompanha a parte visível quando o início está fora da tela; sem rolagem automática no arrasto.

### Atalhos e área de transferência

- Ctrl+C/X/V, Ctrl+J (consolidar), Ctrl+E (cortar) no app; `copy`, `cut`, `paste`, `clip join` no console. O clipe consolidado sai sem os efeitos da faixa (eles continuam valendo na reprodução).
- Limites: com comandos em rajada o desfazer do join já falhou (o teste usa pausa de 0,3 s); o render do join é síncrono e trava a tela em arquivo longo.
- Não verificado: as teclas em si, Ctrl+G, Ctrl+E por clique.

### Layout e design

- Mixer de largura fixa, navegador e cabeçalho da timeline redimensionáveis, verificados por snapshot. Não verificado: arrasto real da borda, nome longo no mixer.
- O design novo está em `develop`; o plano de adequação (`docs/superpowers/plans/2026-12-30-telas-v2.md`, fases 1 a 7) NÃO foi implementado.

### Telas, fase 4: session (branch `feat/telas-session`, 2026-12-30)

Código em `ui/session/` (`SessionModel`: leitura do backend; `SessionGrid`: grade de slots, cenas, faixas e canais; `SessionView`: barra superior, rolagem e estado vazio). Integração em `ui/shell/CentralView` e `MainView`. Leituras novas no port `ISession` (cenas, quantização, lançamentos, faixas na session), implementadas em `engine/TracktionSession`. A timeline deixou de mostrar clipes de slot. Plano: `docs/superpowers/plans/2026-12-30-telas-session.md`.

Revisão da fase 4 (2026-12-30). Corrigido:

- Menus do slot ("Novo clipe MIDI", "Cor", "Apagar clipe") não respondiam ao clique: o fundo do cartão engolia o clique antes dos botões.
- Textos com acento quebrados, abas e botão do painel acesos na Session, barras de rolagem sem tema (e a horizontal sobrando).
- Estado do canal ("Session, cena N", "Timeline", "Timeline muda") e o aviso na barra, que o backend já permitia.
- Projeto novo não tem cenas: a tela mostra no mínimo 8 linhas e cria a cena na primeira ação no slot (ler não altera o projeto).
- Quantização de lançamento ligada na barra de transporte (Nenhuma, Tempo, Compasso).
- Clique sob o cabeçalho, a faixa de canais ou a coluna de cenas não alcança mais o que está rolado por baixo.
- Menu e seletor fecham quando a faixa, a cena ou o clipe somem, ao trocar de vista ou de projeto; Esc e Del agem no menu aberto; Ctrl+T não sai mais da Session.
- A grade só desenha o que está visível (consumo de CPU no nível do da timeline).
- Snapshot com os dados do mockup (7 faixas, tocando, na fila, parando). Esses estados são injetados só no `--snapshot`.

Verificado em 2026-12-30:

- Build Release Windows no clone próprio `C:\Users\johnm\dev\myDAW-session` (`build-session`); o clone do dono não foi tocado.
- PNGs em `C:\Users\johnm\dev\daw-test\snap-session\rev-final`, comparados com o mockup pelo shim.
- Por código temporário dentro do próprio processo (não versionado): lançar clipe e cena, fila, parada, parar o transporte, ler 200 vezes sem mexer no desfazer, salvar e reabrir slots e quantização, criar clipe pelo menu, remover faixa ou clipe com menu aberto, trocar de projeto e de vista.
- No app aberto, por UI Automation: Session, Timeline, "+ Faixa", "+ Cena", quantização e desfazer.
- Console: faixas, ganho, mudo, solo, master, desfazer, refazer, slot MIDI, lançar, parar, salvar, fechar e reabrir.
- `ui/` sem Tracktion e sem cor literal.

Diferenças que restam em relação ao mockup, por falta de backend: progresso de loop ("Loop 3 de 4", "Entra no 14"), gravando, preparando, arquivo ausente, "Abrir no piano roll" (desabilitado), arrastar do navegador para o slot, e o slot vazio de faixa armada ("gravar neste slot"), que fica sem ação.

Não verificado: clique e teclado reais, importar áudio pelo diálogo de arquivo, audição do áudio dos slots, escala do Windows de 125% a 200%.

### Telas, fase 3: mixer (branch `feat/telas-mixer`, 2026-12-29)

Código em `ui/mixer/` (`BottomPanel`: abas e painel inferior; `MixerView`, `MixerStrips`, `MixerMaster`: mixer do painel, segundo `Mixer.dc.html`; `MixerTela.cpp`: tela cheia, segundo `Canais.dc.html`/`MixerTela`). Plano: `docs/superpowers/plans/2026-12-29-telas-mixer.md`.

A tela cheia abre com um clique na aba "Mixer" já ativa (o design não mostra como abrir; é decisão aberta). Fecha com novo clique na aba, Timeline, Session, botão do painel inferior ou o chevron.

Commits: f25615f, 7b88f1d, bcd21cf (implementação) e 0549251, 0285281 (revisão).

A revisão corrigiu: tela cheia diferente do design e sem caminho para abrir; medidores da timeline zerados porque o mixer lia antes (`TracktionLevels` agora guarda a leitura por 40 ms); fader e pan com atraso de até 100 ms; Del, F2 e Ctrl+G agindo na timeline escondida; "1 faixas"; arco de pan em faixa muda; "-100" cortado na escala.

Verificado em 2026-12-29:

- Build Release Windows verde e console sem regressão (criar faixa, `level ls`, master, desfazer, refazer, salvar).
- Snapshots em `C:\Users\johnm\dev\daw-test\snap-mixer-rev` (painel, tela cheia, grupo aberto e recolhido, solo, vazio, 4 temas, 1024x600 a 3840x2160), comparados com o mockup. Diferenças só de dados e de fonte (o shim não tem Google Fonts).
- No app aberto, por mensagens dirigidas à janela do próprio processo e UI Automation: botão do painel, chevron, aba Mixer para tela cheia, voltar pela Timeline, mudo, solo, arrasto de pan, fader e master (cada arrasto volta com um único desfazer) e faixas removidas por desfazer com o mixer aberto, sem travamento.
- `ui/mixer`, `ui/widgets`, `ui/shell` e `ui/transport` sem Tracktion e sem cor literal.

**Não verificado:** medidores, nível e pico com áudio real (inclusive o clique no pico); mouse real; escala do Windows de 125% a 200%; remover faixa pelo menu com o mixer aberto.

**Limites conhecidos:** inserts de plugin são cortados quando não cabem (sem rolagem); não há renomear nem selecionar faixa pelo mixer; o "+" de plugin está inativo; grupo não tem medidor. Projeto novo nasce com master em -3 dB (valor gravado pelo motor; não alterado).

### Telas, fase 2: timeline (branch `feat/telas-timeline`, 2026-12-29)

Código em `ui/timeline/` (`TimelineView`: régua, estado, menus e atualização a 10 Hz; `TimelineBody`: pintura própria e lista de áreas clicáveis; `TimelinePopups`: menu e seletor de cor). Plano: `docs/superpowers/plans/2026-12-29-telas-timeline.md`. Atalhos da timeline: Ctrl+T, Ctrl+Shift+T, Ctrl+G (agrupar), Ctrl+Shift+G (desagrupar), F2, Del/Backspace e Esc. Arrastar o fader ou o pan conta como um único passo de desfazer (`IMixer::setGain/setPan` com `continuing`).

A revisão corrigiu: fidelidade ao design (linha recolhida e expandida, cartão de projeto vazio, seleção, medidores, chevrons), animação de remover, seleção múltipla e agrupar, atalhos que não chegavam à timeline, repintura só quando o estado muda, popups presos à tela e cores literais trocadas por tokens.

Verificado em 2026-12-29:

- Build Release do app e do console.
- `--snapshot` em 10 resoluções (960x540 a 3840x2160) e 4 temas; comparação visual com o mockup nas telas principais.
- No app aberto, por mensagens de janela e UI Automation: mudo, solo, armar, "+ Faixa", menus, cor, entrada, recolher, remover (inclusive durante a reprodução e com clipe gravado), desfazer e refazer, tocar, parar, gravar, salvar como, novo e reabrir. Sem travamento.
- Console: ganho, pan, mudo, solo, renomear, mover, agrupar, remover, desfazer, refazer, salvar e reabrir.
- `ui/` não usa Tracktion; `core/` não inclui JUCE nem Tracktion. As cores literais que restam são a matemática de cor do seletor.

**Não verificado** (exige mouse e teclado reais, que não foram tomados porque o PC estava em uso): atalhos de teclado, arrastar fader, pan, clipe, divisor de altura e cabeçalho para dentro de grupo, seleção com Ctrl/Shift e agrupar pela tela, digitar o novo nome, animações vistas ao vivo, escala do Windows de 125% a 200%.

**Limites conhecidos (fora do escopo ou sem backend):**

- A forma de onda e as notas dos clipes são o desenho sintético do design; não há porta de picos.
- Sem rolagem horizontal além do compasso 32.
- Automação e canal MIDI aparecem inertes (sem backend).
- A preferência "seguirWindows" das animações não é respeitada e o esmaecimento de conteúdo (150 ms) não existe.
- Sem medidor de grupo e sem reordenar faixas arrastando (o design só mostra entrar e sair de grupo).
- Takes na tela ficam para a fase 5. As cores recentes do seletor valem só na sessão.
- O nome padrão de faixa sem nome segue a posição (`Track 1` passa a `Track 3` ao ser reordenada); comportamento do motor, anterior a esta fase.

**Armadilha de ambiente:** se uma DAW antiga estiver aberta a partir de `build\`, o link falha com LNK1104. Na revisão o build de teste foi para `C:\Users\johnm\dev\daw-test\build-rev`; o executável de `C:\Users\johnm\dev\myDAW\build` precisa ser recompilado depois que ela for fechada.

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
- Várias faixas de áudio armadas gravavam a mesma entrada. **Resolvido em 2026-12-29**: `track in` por faixa; conferido com gravação real no fifine. Não conferido: duas portas na UMC2 (ouvir cada canal), undo do `track in`, nível MIDI em faixa MIDI.
- Session view (tarefa 7): lançar, parar, quantização e desfazer foram conferidos na fase 4 das telas; audição dos slots, loop e notas em slot não.
- Áudio em slot usa SoundTouch (LGPL, ligado no CMake) para seguir o andamento; qualidade e compilação no MSVC não conferidas.
- `stop` do transporte para os slots e devolve as faixas à timeline. `stop track|all` só para os clipes: a timeline da faixa fica muda até o `stop`.
- `launch scene` para as faixas com slot vazio (como no Ableton). Faixa lançada e gravada antes do `stop` grava num slot livre (comportamento do Tracktion).
- Quantização "beat" é calculada no motor; no arquivo aparece como `quarter` do Tracktion.
- `clip mv` e `clip split` recusam clipe de slot.
- Nota gravada ganha id no `stop` (e ao abrir o projeto). Se o motor parar a gravação sozinho, `note ls` mostra id 0 até um `stop`.
- Efeitos, automação e monitor: ver as seções próprias acima.
- Volume máximo +6 dB (limite do fader do Tracktion); `GainDb` mudou de +12 para +6.
- VST3 (tarefa 6): carga e janela conferidas pelo dono com o Surge XT. O scan usa processo filho (o próprio executável) com limite de 300 s por arquivo. Arquivos recém-bloqueados saem no log (stderr).
- Arquivo que trava ou cai no scan vai para a lista negra do JUCE e não é retentado; não há comando para limpar. O filho travado pode sobrar no Gerenciador de Tarefas.
- Carga roda dentro do app: plugin que cai ao carregar (ou ao reabrir o projeto) derruba o app. Plugin ausente aparece como "(ausente)" e mantém o estado salvo.
- O scan bloqueia o loop de mensagens até terminar.
- Submódulos adicionados com `--depth 1`; JUCE fixado em 19edd538429c93d277bf95b55aaa7e3eb545f951.
- Export (tarefa 8): conferido por amostra nas fases de automação, efeitos e integração. Sai em WAV 24 bits, na taxa do dispositivo de saída, do zero até o fim do último clipe da timeline, sem cauda de reverb/delay.
- Export recusa arquivo que já existe (assim nenhum áudio do projeto é sobrescrito) e exige o transporte parado.
- Export bloqueia o console até terminar. Falha de escrita no meio (disco cheio) pode deixar WAV cortado e responder `ok`.
- Export recusa o projeto se algum clipe de áudio (timeline ou slot) está com o arquivo ausente.
- Export responde "áudio ainda sendo preparado, tente de novo" se o proxy de um clipe (MP3, OGG, FLAC ou áudio esticado) não está pronto, e pede a geração. Conferir no Windows que a tentativa seguinte passa.
- Conferir se o export marca o projeto como "com alterações não salvas".

### Entrada por faixa e nível/pico (branch `feat/entrada-e-nivel`, 2026-12-29)

Item 1 do `PROMPT-CONTINUAR.md`. Plano: `docs/superpowers/plans/2026-12-29-entrada-e-nivel.md`. Core: `TrackInfo.input`, `ITracks::setInput`, `LevelInfo`, `ILevels`. Engine: `dawInput` no estado da faixa, roteamento por faixa em `RecordingInputs`, `TracktionLevels` (lê `LevelMeterPlugin` por faixa e `masterLevels` do contexto de reprodução; pico nosso, retido até reset). Console: `track in`, `track ls` mostra `entrada "..."`, `level ls`, `level reset`. Conferido no Windows (build verde + scripts): validações com lista de portas, `track ls`, `save`/`open` preservando, `rec` com WAV gravado, `level` se mexendo com `play`/`click`, `level reset`. Medidor de grupo (submix) ainda não sai no `level ls` nem na tela.

## 7. O que falta

1. Dono testar com ASIO4ALL (o teste sem ASIO foi aprovado).
2. Apagar as branches e os worktrees já contidos na `develop`.
3. Telas novas, fases 1 a 7 do plano `2026-12-30-telas-v2.md`.
4. Gerador de IA (fase própria; ACE-Step como serviço local separado).

## 8. Desafios e riscos

- Poucos testes automatizados; o que depende de placa, ouvido ou mouse só o dono confere.
- Carga de plugin roda dentro do app; um plugin ruim derruba o programa. Sem comando para limpar a lista negra do scan.
- `click`, `countin`, `track arm` e os destinos de entrada ficam fora do undo.
- Nome de faixa é cortado em 64 caracteres sem aviso.
- Fechar durante a gravação deixa o WAV gravado sem clipe no projeto.
- Licenças: JUCE (AGPLv3 ou comercial), Tracktion (GPLv3 ou comercial), SoundTouch (LGPL). Distribuir o programa exige abrir o código ou comprar licença.

## 9. Decisões abertas do dono

- Mixer em tela cheia: abrir pelo clique na aba "Mixer" já ativa (como está) ou outro controle.
- Volume inicial do master: manter -3 dB (padrão do motor) ou começar em 0 dB.
- Frequências do `geq15`: confirmar a escolha (dois terços ISO de 31,5 Hz a 20 kHz).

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
- Repositório novo nasce com `master` e `develop`.

## Telas de efeito (contrato docs/../.superpowers/sdd/telas-efeitos/contrato.md)

- S14 feito: menu "Adicionar efeito" da cadeia em `ui/chain/AddMenu` (tela própria, sem PopupMenu). Lista os nativos com tela (`fxSpecs`) em ordem alfabética, com categoria. Design novo (1798655186-afd7) não muda a lista: Amp NAM e Gate não têm tela, EQ gráfico ainda não tem spec (S10/S11).
- Diferença do desenho: o menu mostra EQ 5, que o desenho não lista (o contrato manda listar todos os nativos com tela).
- Não verificado: visual do menu (o snapshot não tem caso do menu; não há PNG dele). Só o build Windows (EXIT=0) e os testes puros.
- S16 feito: desenho da onda do Overdrive (`FxGraphs::driveWave`, tanh ou cúbica com pré-ganho do drive) e botões Overdrive / Distortion na janela (controle `type`, já existia no motor, com undo). Forma em `driveShape`/`driveOut` (FxModel.h), com teste. Padrão e preset não mudam o tipo (desenho não diz). Desenho do mockup usa outra curva aproximada (expoente 0,58 e corte em 0,8); o app segue o motor. Não verificado contra o mockup renderizado.
- S17 feito: Gabinete IR com Volume, Corte de graves, Corte de agudos e Mistura (chaves do motor). Corte em 20 Hz ou 20 kHz mostra "Desligado" (unidade `cutHz`). Sem tela de arquivo ainda (S18). Ajuste de largura: peça com menos de 3 colunas de células ganhou largura mínima, senão o cabeçalho se sobrepõe; as células ficam à esquerda. Isso mexe no Overdrive e no Reverb (peça mais larga). Padrões de preset do desenho usados (-2,5 dB, 85 Hz, 6,8 kHz, 85%). Não verificado: comparação com o mockup `FolhaGabinete` renderizado; só snapshot do app.
- S15 feito: Spec do Overdrive (Drive, Tom, Nível de saída). Teto do motor +6 dB (desenho +12). Padrões no add: 12 dB, 5 kHz, 0 dB (preset do desenho 21, 3400, -4 não usado no add, como nas outras telas).
- Snapshot `fx-drive-janela.png` olhado: três botões, rótulos e unidades ok. Referência do mockup: o shim do Chrome abriu o Compressor em vez do Overdrive (shim, não o app), então a comparação lado a lento não foi feita.

- Revisão das fatias Haiku (S01 a S08, S14 a S18) corrigida: janela do EQ 8 (24 botões, maior que 600 px) trocada pelo desenho do EQ 8 (curva, banda escolhida à esquerda, fileira de 8 bandas), na janela (720x361) e na peça (681 px); janelas com duas linhas de botões (EQ 5) usam botões pequenos e cabem em 600 px; o ícone de janela não cobre mais o nome da predefinição na peça estreita.
- S09 feito (`ui/fx/FxEq.cpp`): pontos na curva dos EQs 3, 5 e 8. EQ 5 e 8 arrastam ganho e frequência; EQ 3 só ganho. Shift: fino. Roda sobre o ponto: Q (0,3 a 12). Duplo clique: ganho em 0 dB. Botão direito: menu da banda (tipo e dB por oitava no EQ 8, ligar/desligar, zerar ganho). No EQ 3 e no EQ 5, "Padrão" também devolve Q e liga de fábrica.
- Diferenças do desenho: menus são `PopupMenu` (não a lista própria); sem espectro (o motor não mede); ganho de ±12 dB; inclinação 12/24/48 no menu (o desenho fixa 24). O desenho atual não traz mais a peça do EQ 8 nem a do EQ 5; a referência foi o `ListaPlugins` do commit 935a01d. O EQ 8 não tem janela no desenho: a janela usa o mesmo corpo da peça.
- Não verificado: nenhum gesto de mouse foi executado (arrasto, roda, duplo clique, menu, desfazer do gesto, balão) e não há teste de áudio. Conferido só por testes puros, build Windows (EXIT=0) e snapshots, inclusive 1024x600.

## 11. Onde estão os detalhes

- Comandos do console: `README.md`
- Design e plano: `docs/superpowers/`
- Prompt das telas: `docs/design/PROMPT-TELAS.md`
- Referências visuais e ideias: `docs/referencias/` (`LEIA.md`, `features.md`)
