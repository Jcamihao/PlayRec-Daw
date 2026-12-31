# Prompts para o Claude Design

Um prompt por vez, na ordem abaixo. Cada um já traz as regras comuns.

| Ordem | Prompt | Quando precisa |
|---|---|---|
| 1 | Efeitos nativos | agora (backend em andamento) |
| 2 | EQ gráfico | agora (backend em andamento) |
| 3 | Edição na timeline e atalhos | agora (backend em andamento) |
| 3A | Gabinete IR e overdrive | agora (backend pronto) |
| 4 | Timbres prontos | antes do item de amp |
| 5 | Amp e pedais | junto do item de amp |
| 6 | Sampler e drum rack | depois |
| 7 | Palco | depois |
| 8 | Stems, YouTube e IA | stems: agora (backend em andamento); o resto por último |

## 1. Efeitos nativos

```text
No projeto PlayRec DAW, use os mesmos tokens, os quatro temas, fontes e componentes das telas atuais. Nenhum estado depende só da cor, alvos de clique de pelo menos 22 px, números com vírgula decimal. Desenhe também o caso de janela 1024x600.
Desenhe os efeitos nativos: compressor, reverb, delay, EQ de 3 bandas (grave, médio, agudo) e EQ de 5 bandas (grave, médio-grave, médio, médio-agudo, agudo).
Cada um tem duas formas: a peça compacta na cadeia de plugins do painel de baixo (liga/desliga, nome, preset, abrir janela, menu) e a janela grande.
Compressor: limiar, razão, ataque, soltura, ganho de saída, medidor de redução de ganho e curva de compressão.
Reverb: tamanho, amortecimento, largura, pré-atraso, mistura.
Delay: tempo em ms ou em figura musical sincronizada ao BPM, realimentação, filtro, mistura.
EQ de 3 e de 5 bandas: um controle de ganho grande por banda, frequência ajustável, curva de resposta.
Estados: padrão, ajustado, desligado, parâmetro com automação, valor sendo arrastado.
```

## 2. EQ gráfico (paramétrico)

```text
No projeto PlayRec DAW, use os mesmos tokens, os quatro temas, fontes e componentes das telas atuais. Nenhum estado depende só da cor, alvos de clique de pelo menos 22 px, números com vírgula decimal. Desenhe também o caso de janela 1024x600.
Desenhe o EQ gráfico nativo, com curva, como peça compacta na cadeia de plugins (painel de 320 a 640 px) e como janela grande.
Gráfico: 20 Hz a 20 kHz em escala logarítmica, -12 a +12 dB; curva somada em destaque e curva da banda selecionada preenchida; espectro de entrada e saída discreto ao fundo; um ponto numerado por banda (arrastar muda frequência e ganho, roda do mouse muda o Q, duplo clique zera o ganho, clique direito abre o menu da banda).
Banda selecionada: ligar/desligar; tipo (sino, shelf grave, shelf agudo, corta-baixas, corta-altas, notch); frequência 20 Hz a 20 kHz; ganho ±12 dB (sem efeito nos cortes e no notch); Q 0,1 a 18; inclinação 12, 24 ou 48 dB por oitava (só nos cortes).
Geral: 8 bandas paramétricas, ou gráfico de 10, 15 ou 31 bandas; lista compacta das bandas, legível e clicável com 31; ganho de saída; bypass; comparar A/B; zerar tudo; presets.
Estados: tudo zerado; várias bandas ajustadas; corta-baixas de 48 dB com notch estreito; banda desligada; 31 bandas; EQ desligado; Q sendo arrastado com o rótulo visível.
```

## 3. Edição na timeline e atalhos

```text
No projeto PlayRec DAW, use os mesmos tokens, os quatro temas, fontes e componentes das telas atuais. Nenhum estado depende só da cor, alvos de clique de pelo menos 22 px, números com vírgula decimal. Desenhe também o caso de janela 1024x600.
Desenhe na Timeline: seleção de vários clipes de áudio (Ctrl+clique); marca do ponto do último clique, onde o corte acontece; clipe cortado em dois; vários clipes da mesma faixa antes e depois de consolidar (o vão vira silêncio); clipe e faixa recém-colados; várias faixas marcadas antes de agrupar.
Menu de contexto do clipe e da faixa com o atalho ao lado de cada item: copiar (Ctrl+C), recortar (Ctrl+X, só clipe de áudio), colar (Ctrl+V), cortar aqui (Ctrl+E), consolidar (Ctrl+J), agrupar (Ctrl+G), desagrupar (Ctrl+Shift+G).
Avisos quando a ação não pode ser feita: consolidar clipes de faixas diferentes; recortar uma faixa; agir durante a gravação.
Atualize a folha de atalhos com: Tab (Session e Timeline), M (mixer em tela cheia), R (grava e para), Ctrl+B, Ctrl+T, Ctrl+Shift+T, Ctrl+Z, Ctrl+Y, Ctrl+G, Ctrl+C, Ctrl+X, Ctrl+V, Ctrl+J, Ctrl+E, Ctrl+= e Ctrl+- (zoom), Ctrl+roda (zoom), Shift+roda (rolagem horizontal: roda para baixo vai para o fim do projeto, roda para cima volta ao início), W (ajusta a largura), H (ajusta a altura das faixas). W e H só valem com "Teclas" desligado; mostre os dois também como botões, com o estado aceso enquanto o ajuste vale.
```

## 3A. Gabinete IR e overdrive

```text
No projeto PlayRec DAW, use os mesmos tokens, os quatro temas, fontes e componentes das telas atuais. Nenhum estado depende só da cor, alvos de clique de pelo menos 22 px, números com vírgula decimal. Desenhe também o caso de janela 1024x600.
Desenhe dois efeitos nativos, cada um como peça compacta na cadeia de plugins do painel de baixo (liga/desliga, nome, preset, abrir janela, menu) e como janela grande. Inclua os dois no menu de adicionar efeito.
Gabinete IR: botão para escolher o arquivo .wav, nome do arquivo carregado, trocar e remover, volume em dB, corte de graves e corte de agudos em Hz (no extremo da escala aparecem como desligados), mistura de 0 a 100%.
Estados do gabinete: sem arquivo (o som passa limpo), carregando, carregado, arquivo ausente, arquivo inválido (com o motivo), desligado.
Overdrive e distortion (um efeito só): chave de tipo entre overdrive e distortion, drive em dB, tom em Hz, nível de saída em dB.
Estados comuns: padrão, ajustado, desligado, parâmetro com automação, valor sendo arrastado.
```

## 3B. Escolha de ícone da faixa

```text
No projeto PlayRec DAW, use os mesmos tokens, os quatro temas, fontes e componentes das telas atuais. Nenhum estado depende só da cor, alvos de clique de pelo menos 22 px, números com vírgula decimal. Desenhe também o caso de janela 1024x600.
Não crie janela nova: use a mesma janela da seleção de cor ("Cor de MIDI 7": título, botão de fechar, grade, "Recentes"), com os mesmos tamanhos, espaçamentos e componentes, e acrescente nela a escolha do ícone da faixa, usando os ícones da folha de ícones de música. Desenhe: como alternar entre Cor e Ícone dentro da janela, grade de ícones por categoria com rolagem, busca por nome, ícones recentes, ícone atual marcado, opção sem ícone, e como abrir já no ícone (clique no ícone do bloco de cor e item no menu da faixa). Mostre o ícone no cabeçalho nas alturas recolhida, normal e expandida, e no canal do mixer e da Session.
```

## 4. Timbres prontos

```text
No projeto PlayRec DAW, use os mesmos tokens, os quatro temas, fontes e componentes das telas atuais. Nenhum estado depende só da cor, alvos de clique de pelo menos 22 px, números com vírgula decimal. Desenhe também o caso de janela 1024x600.
Um timbre é uma cadeia inteira salva com nome (instrumento, amp, gabinete, EQ, compressor, efeitos).
Desenhe: categoria Timbres no navegador, separada por violão, guitarra, piano e outros, com busca e favoritos; aplicar por clique ou arrastando para uma faixa; aviso antes de substituir a cadeia atual; salvar a cadeia atual como timbre; renomear e apagar; indicação no cabeçalho da faixa de qual timbre está ativo e se foi modificado; timbre com plugin ausente.
```

## 5. Amp e pedais

```text
No projeto PlayRec DAW, use os mesmos tokens, os quatro temas, fontes e componentes das telas atuais. Nenhum estado depende só da cor, alvos de clique de pelo menos 22 px, números com vírgula decimal. Desenhe também o caso de janela 1024x600.
Desenhe, como peça compacta na cadeia e como janela:
O gabinete IR e o overdrive já foram desenhados no prompt 3A: reaproveite as peças.
Amp NAM: carregar modelo, lista de modelos, ganho de entrada, saída, grave, médio, agudo, noise gate, modelo ausente.
Mostre uma cadeia completa de guitarra (gate, overdrive, amp, gabinete, EQ, delay, reverb).
```

## 6. Sampler e drum rack

```text
No projeto PlayRec DAW, use os mesmos tokens, os quatro temas, fontes e componentes das telas atuais. Nenhum estado depende só da cor, alvos de clique de pelo menos 22 px, números com vírgula decimal. Desenhe também o caso de janela 1024x600.
Desenhe o tocador de samples SFZ (piano): carregar instrumento, teclado com as notas tocando, envelope, volume, afinação, instrumento carregando e arquivo ausente.
Desenhe o drum rack: grade de pads, arrastar sample para um pad, volume, pan e tom por pad, pad tocando, vazio e mudo.
```

## 7. Palco

```text
No projeto PlayRec DAW, use os mesmos tokens, os quatro temas, fontes e componentes das telas atuais. Nenhum estado depende só da cor, alvos de clique de pelo menos 22 px, números com vírgula decimal. Desenhe também o caso de janela 1024x600.
Modo palco, legível de longe e difícil de errar: setlist com ordem arrastável; música atual, próxima e preparação da próxima; pad contínuo por tom; PAN L/R (click no retorno, música no PA); metrônomo sem projeto aberto; seções da música e contagem; aviso de falha de dispositivo; controle remoto pelo celular na rede local com PIN (desenhe também a tela do celular).
```

## 8. Stems, YouTube e IA

```text
No projeto PlayRec DAW, use os mesmos tokens, os quatro temas, fontes e componentes das telas atuais. Nenhum estado depende só da cor, alvos de clique de pelo menos 22 px, números com vírgula decimal. Desenhe também o caso de janela 1024x600.
Desenhe: separar um clipe em stems (item "Separar Stems" no menu de clique direito do clipe de áudio; janela pequena de opções com modelo padrão de 4 stems, voz, bateria, baixo e outros, ou estendido de 6 stems, com guitarra e piano; quais stems manter; mutar a pista original, marcado por padrão; usar GPU; botões Separar e Cancelar; barra de progresso com cancelar; resultado como grupo abaixo da pista de origem, com uma faixa por stem; erro, inclusive Python ou Demucs ausente); baixar áudio do YouTube (colar link, aviso de usar só conteúdo com permissão, progresso, resultado no navegador, erro); gerador por IA (descrição do que criar, progresso, ouvir antes de inserir, inserir na timeline, erro).
```
