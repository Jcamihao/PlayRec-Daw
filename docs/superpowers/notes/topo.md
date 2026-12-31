# Notas do agente do topo: barra de menus e transporte (2026-12-30)

## Diferenças encontradas antes de mexer
- Barra com 40 px; o design usa 32 px (título 24 + barra 32).
- Sem os oito menus: havia só o botão do nome do projeto, com um menu próprio.
- Grupos em "pílula" de fundo preto; o design usa teclas soltas com 2 px de vão e 14 px entre grupos.
- Faltavam: atrasar e adiantar, tom e escala, somar notas, gravar automação, voltar à automação, capturar MIDI, gravar na Session, marcas de entrada e saída, Teclas, luzes de MIDI, MIDI.
- Sobravam: desfazer, refazer, WAV, tempo em minutos, rótulos "Contagem", "Session" e "Timeline".
- Contagem de entrada em ciclo (o design é uma seta com lista), quantização "Compasso" (design "1 compasso").
- CPU sem valor, ícones de Session e outros maiores que no design.

## Feito
- Menus em `ui/shell/menubar/` (lista e itens do mockup Main); nome do projeto ao centro.
- Barra portada em `ui/transport/TransportBar.cpp`, com as larguras de aperto do design (1656, 1460, 1280).
- Medidor de CPU real (`DeviceStatus::cpu`).
- `drawIcon` agora escala pelo viewBox do SVG. Vale para todos os ícones do app, inclusive os das outras áreas.
- `Segment` e o modo "compacto" do `KeyButton` removidos (ficaram sem uso).
- Cenas novas no snapshot: `topo-*` e `topo-menu-*` (1920x1032, 1280x720, 1024x600).

## Desabilitados (sem motor)
- Barra: coluna das faixas, atrasar, adiantar, usar o tom, tom, escala, seguir cursor, somar notas, gravar automação,
  voltar à automação, capturar MIDI, gravar na Session, gravar só a partir do início, parar no fim do loop, desenhar notas,
  teclado como MIDI, Teclas, MIDI. As luzes de MIDI ficam apagadas.
- Menus: Seguir cursor, Gravar automação, Editor de clipe, Coluna das faixas, Tom do projeto, Teclado como MIDI,
  Mapear teclas, Mapear controles MIDI, Sobre o PlayRec DAW.
- 4/4 é fixo (só mostra).

## Diferenças que sobraram
- Os desabilitados usam a aparência "desabilitado" do design; no quadro principal do design eles aparecem habilitados.
- Ajustar largura e Ajustar altura não mostram a marca de ligado.
- Sem áudio e com a janela entre 1280 e 1360 px (valor aproximado), Teclas e MIDI saem da barra para nada se sobrepor.
- Listas de quantização e de contagem usam o menu do JUCE com as cores do tema.

## Não verificado
- Cliques reais, troca de menu ao passar o ponteiro, atalhos vindos do menu, valor de CPU com áudio aberto.
- Marca de item ligado nos menus (nenhuma cena abre um menu com item marcado).
- Temas Realeza, Marinho e Royal só no código (tokens), não olhados.

## Ferramentas
- Clone Windows `C:\Users\johnm\dev\myDAW-topo` (cópia de arquivos, sem git); build `daw-test\build-topo.bat`.
- Saídas em `daw-test\topo`; `snap.bat <pasta> <prefixo>`, `shot.bat <nome> <w> <h> <url>`.
