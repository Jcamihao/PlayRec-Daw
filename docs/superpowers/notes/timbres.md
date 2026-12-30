# Timbres (prompt 4): notas

Branch `feat/timbres`. Feito: motor, porta, console e testes. Telas não feitas: fatias em
`.superpowers/sdd/timbres/contrato.md`.

## Como funciona

- Timbre é a cadeia inteira de uma faixa ou grupo: efeitos, sampler e VST3, na ordem, com ligado e ajustes.
  Volume, pan e cor ficam de fora. Modelo `.nam`, IR e samples são guardados pelo caminho, não copiados.
- Arquivo: `Documentos/PlayRec DAW/Timbres/<id>.timbre` (XML). `DAW_TIMBRES_DIR` troca a pasta (testes).
  Arquivo fora do formato (versão, nome, grupo, tipo de plugin, DOCTYPE, mais de 32 MB) é ignorado.
- A faixa guarda no projeto só o id (`dawTimbre`). Aplicar, salvar o vínculo e desvincular são um passo de desfazer.
  Renomear, favoritar, apagar e "Salvar alterações" mexem só no arquivo e não têm desfazer.
- "Alterado" compara o estado atual da cadeia com o do arquivo. Automação e janela não contam.
- Porta: `core/ports/ITimbres.h`; regras puras: `core/Timbre.h`; motor: `engine/TracktionTimbres.cpp`;
  console: `timbre ls|show|preview|apply|save|update|revert|detach|rename|fav|rm`.
- `DAW_NO_AUDIO=1` faz o motor não abrir dispositivo de áudio.

## Testes

- `tests/timbre_test.cpp` (regras puras).
- `tests/console/teste_timbres.py <daw_console> <pasta>` (Python do Windows). Não abre dispositivo de áudio.
- Build: `C:\Users\johnm\dev\daw-test\build-timbres.bat`, clone `C:\Users\johnm\dev\myDAW-timbres`.

## Não verificado

- VST3 numa cadeia (salvar, aplicar, ausente, "alterado"): nenhum foi carregado. Um VST3 que devolve estado
  diferente a cada leitura apareceria sempre como alterado.
- Aplicar ou salvar durante a gravação: o bloqueio existe e não foi executado (pede dispositivo).
- Grupo (submix) com timbre, e som de qualquer timbre aplicado.

## Diferenças do design

- Os nomes dos plugins vêm do motor. A tela usa `TimbrePlugin::kind` para mostrar o mesmo rótulo da cadeia.
- "Falta plugin" também vale para arquivo ausente (modelo, IR ou sample); `missingFile` diz qual.

## T1 navegador: lista de timbres

- Feito: categoria "Timbres" no navegador (depois de Efeitos), busca (faixa do navegador), favoritos, grupos que abrem e fecham,
  estrela, aviso de ausente, cadeia do selecionado (clique não toca o som), estados vazios; "Limpar" e "Mostrar todos" funcionam.
- Arquivos: `ui/shell/timbres/TimbreList.h` (regra pura), `ui/shell/timbres/TimbresPanel.{h,cpp}`, `ui/shell/Navigator.*`,
  `ui/shell/MainView.*`, `ui/widgets/Icons.*` (ícones timbre e estrela vazia), `tests/timbre_list_test.cpp`.
- Teste: `g++ -std=c++20 -Wall -Wextra -Werror -I. tests/timbre_list_test.cpp` -> ok.
- Build Windows (build-timbres.bat): EXIT=0.
- Não verificado: visual contra o mockup (sem cena de snapshot para timbres ainda); "+ Salvar" e "Aplicar" só desenhados (ligados na T3);
  a lista é relida ao abrir a categoria e após favoritar, não ao mudar o projeto; rótulo do plugin usa o tipo cru (`kind`).
- Diferenças do design (provisórias): texto do botão de estado vazio "Salvar a cadeia da faixa" (sem nome da faixa, que vem na T3);
  contagem no cabeçalho da lista não desenhada; sem navegação por setas.

## T2 diálogos: salvar, trocar, apagar

- Feito: `ui/dialogs/timbres/TimbreDialogs.{h,cpp}` com `SaveTimbreDialog` (460 px), `ReplaceChainDialog` (520 px) e
  `DeleteTimbreDialog` (440 px), só com callbacks. Nome repetido: aviso e botão "Substituir". Enter confirma, Esc cancela.
  Regra pura de nome repetido em `ui/shell/timbres/TimbreDialogRules.h`, testada em `tests/timbre_dialog_test.cpp` (ok).
- Quem abre (MainView::showModal) precisa chamar `grabKeyboardFocus()` para Enter/Esc funcionarem. A T3 faz isso.
- Build Windows (build-timbres.bat): EXIT=0.
- Não verificado: visual contra o mockup (sem cena de snapshot para diálogos de timbre ainda); texto do botão "Trocar" e
  aviso de plugin ausente são redação própria (o mockup só dá "Salvar a atual antes", "Substituir", "Salvar e trocar", "Apagar").
- "Salvar e trocar" (fluxo de Salvar a atual antes) fica para a T3.
