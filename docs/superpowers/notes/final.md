# Integração final: notas

Branch `feat/telas-completas`. Este arquivo registra a rodada que juntou as telas base e aproximou a tela inteira do design.

## O que foi feito

- Merge `--no-ff` de `feat/base-topo`, `feat/base-navegador` e `feat/base-mixer`. Conflitos em `ui/shell/MainView.{h,cpp}`, resolvidos mantendo os dois lados. Os commits de merge saíram com a mensagem padrão, sem as linhas de coautoria.
- Ajustes da tela inteira contra `docs/design/mockups` (commits `d9d92d9`, `628ad8a`, `6d0e005`).
- `docs/design/mockups/shim.html` corrigido (`d2748f7`): os atributos de `dc-import` viravam texto, e a Main era renderizada com a coluna de faixas recolhida e só duas faixas. Comparações feitas antes disso com telas compostas não valem.
- Snapshot ganhou as cenas `cmp-main`, `cmp-session`, `cmp-canais`, `cmp-vazio` e `cmp-plugins` (1920x1032). Os níveis, o dispositivo "Behringer UMC2", a CPU e a gravação nessas cenas são dados de demonstração usados só pelo snapshot.

## Controles sem função (aparência normal, sem ação)

- Barra de transporte: coluna das faixas, atrasar, adiantar, usar o tom, tom, escala, seguir cursor, somar notas, gravar automação, voltar à automação, capturar MIDI, gravar na Session, gravar só a partir do início do loop, parar no fim do loop, desenhar notas, teclado como MIDI, Teclas, MIDI e as luzes de MIDI, fórmula de compasso 4/4. "Voltar à automação" e "capturar MIDI" aparecem apagados porque o design os mostra desligados.
- Menus: Seguir cursor, Gravar automação, Editor de clipe, Coluna das faixas, Tom do projeto, Teclado como MIDI, Mapear teclas, Mapear controles MIDI, Sobre o PlayRec DAW.
- Rodapé: botão Clipe (não há editor de notas).
- Outros: mudo do master (só desenho), "+ Novo" no navegador, botão Automação da faixa (parcial).

## Diferenças do design que sobraram

- Nomes: clipes MIDI levam o nome da faixa (o design tem "Baixo verso", "Teclado A"). Faixas MIDI mostram "Sem instrumento" (o design mostra instrumentos VST). O campo de entrada mostra "Padrão" (o design mostra "Teclado", "Ent. 1", "Ent. 2").
- Timeline: a faixa armada não fica tingida quando também está selecionada, e o clipe "Gravando" não é vermelho.
- Navegador: pastas em ordem alfabética, "Pratos" aberta, contagem 10 no lugar de 248, forma de onda da pré-escuta diferente. "Andamento" segue apagado.
- Session: sem o progresso dos slots ("3 de 4", pizza, barra), porque a porta não informa progresso.
- Cadeia de plugins: efeitos e presets "Padrão" diferentes do exemplo, EQ gráfico de 10 bandas (o design mostra o paramétrico), sem medidores entre as peças, sem o botão de recolher a peça.
- Painel inferior: não é redimensionável por arrasto (design `PainelAlto`).
- Automação expandida: faltam os seletores Canal, Automação e Parâmetro do cabeçalho (design `AutoAlturas`).
- Takes: não há lanes de takes no app (design `TakesExpandido`).
- Canais: o exemplo tem 7 faixas (o design tem 19); o app mostra o navegador ao lado.
- Projeto vazio: o título segue o nome do projeto de exemplo.
- Grupo aberto: o cabeçalho do grupo usa o desenho antigo, e nas faixas filhas "Auto" e "Automação" são cortados.

## Verificação

- Build no clone Windows: EXIT=0. 31 testes C++: 0 falhas. `daw_amp_test`: ok.
- Console sem dispositivo (`teste_midi`, `teste_stems`, `teste_instrumento`, `teste_timbres`, `fx_redo_test`, stems): ok. `teste_edicao.py --pausa 1`: 0 falhas.
- Snapshot completo: 381 imagens, conferidas por amostra (12 telas, inclusive 1024x600) e pelos pares em `C:\Users\johnm\dev\daw-test\final\cmp`.
- Não verificado: mouse, teclado, som, dispositivo de áudio, o app aberto em janela, os ícones um a um em todas as 381 imagens.

## Conflitos da integração anterior

- Carga do `ui/fx`: `feat/timbres` trazia uma versão antiga da janela do amp; ficou a de `feat/amp-nam` (com `FxGlue`).
- Áudio desligado: `--sem-audio` e `DAW_NO_AUDIO=1` valem os dois.
- Navegador: duas implementações do campo de busca; ficou uma.
- Menu da faixa: o menu de edição (`EditRules.h`) ganhou as ações Instrumento e Timbre.
