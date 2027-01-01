# Mixer, Session e rodapé: notas do porte

## Feito
- Canal do painel (Mixer.dc.html): 100 px, linhas de efeito, monitor, medidor em segmentos, pico, volume, arco de pan, número (mudo), S e armar. Master compacto de 110 px.
- Mixer em tela cheia (Canais.dc.html): coluna de rótulos, entrada, monitor, efeitos, automação, ícone, pan, volume e pico, fader, M/S/armar e nome.
- Rodapé de 28 px (Rodape.dc.html) em ui/footer. As abas do painel inferior saíram; Plugins, Mixer e tela cheia ficam no rodapé.
- Session (Grade.dc.html): cabeçalho de 26 px, colunas de 120 px, coluna Master, linha de parar e o Mixer no painel de baixo.
- Cenas de snapshot base-* (1920x1032 e 1024x600), com níveis de exemplo nos medidores.

## Diferenças em relação ao design
- Linha de parar da Session: sem a pizza de progresso e sem "3 de 4" ou "Para no 14", nem barra de progresso no slot que toca. A porta ISession não informa progresso.
- O painel inferior não redimensiona por arraste.
- O botão Clipe do rodapé não abre nada (não há editor de notas); clipe de áudio aparece só como linha.
- O mudo do master é só desenho; não há porta no motor.
- Os medidores mostram o nível mono nas duas colunas.
- A Session com rolagem horizontal mostra a barra de rolagem de 8 px, que o mockup não mostra.
- Faixa sem ícone escolhido não ganha o ícone padrão de áudio ou MIDI do mockup.

## Não verificado
- Cliques nos botões novos (rodapé, monitor, parar faixa, arrasto do fader): só houve snapshot fora da tela, sem interação.
- Comportamento com áudio real: o app só rodou com --sem-audio.
- Temas que não o padrão: não foram conferidos a olho.
- Os commits intermediários não foram compilados isoladamente; só o estado final.
