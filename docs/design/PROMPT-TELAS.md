# Prompt para o Claude Design

Como usar: cole o texto abaixo e anexe as 4 imagens de `docs/referencias/`.

---

Desenhe as telas de uma DAW desktop para Windows, de uso pessoal. Nome provisório: "daw". Quero uma identidade própria e bonita. As imagens anexas (Ableton Live e openDAW) são referência de organização e densidade, não para copiar: não use marcas, ícones nem paletas deles.

## Linguagem de implementação
As telas serão programadas em **C++20 com JUCE** (componentes nativos desenhados por código), não em HTML/CSS. Os mockups podem ser HTML, mas só com o que o JUCE reproduz bem:
- cores sólidas e gradientes simples, cantos arredondados, linhas e formas vetoriais;
- ícones como caminhos SVG simples;
- no máximo duas famílias de fonte livres, embutidas no app;
- sem blur de fundo, sem filtros CSS, sem sombras complexas, sem vídeo.

Entregue junto uma folha de tokens (cores em hex, tipografia, espaçamentos, raios, tamanhos) e, para cada componente, os estados normal, hover, pressionado, ativo e desabilitado.

## Temas
O app terá troca de tema em tempo de execução. Todos os temas usam os mesmos nomes de token (por função, ex.: fundo, superfície, texto, destaque, gravação, medidor) e o mesmo layout; só os valores mudam. Cores de faixa e de clipe também são tokens. Nenhum estado pode depender de cor fixa fora da folha de tokens. Entregue a folha de tokens de cada tema em uma tabela única (token x tema), um arquivo JSON por tema e a tela de escolha de tema.

## Telas e painéis
Janela base 1920x1080, redimensionável, mínimo 1280x720.

1. **Barra de transporte** (sempre visível): tocar, parar, gravar, posição (compasso e tempo), BPM (20 a 300), loop ligado/desligado e início/fim, metrônomo, contagem de entrada (nenhuma, 1 ou 2 compassos), desfazer, refazer, alternar Session/Timeline, exportar WAV.
2. **Timeline (Arrangement):** faixas de áudio e MIDI, régua, cursor de reprodução, região de loop, clipes com forma de onda ou notas. Mover, cortar e apagar clipes; importar áudio. Cabeçalho da faixa: nome, armar, mute, solo.
3. **Session view:** grade de slots por faixa, cenas (começam em 0), disparar clipe e cena, parar faixa e parar tudo, quantização (nenhuma, tempo, compasso). Estados do slot: vazio, parado, na fila, tocando, gravando.
4. **Mixer:** por faixa: fader em dB (-100 a +6), pan, mute, solo, armar, medidor, plugins inseridos. Canal master só com ganho e medidor.
5. **Piano roll:** notas (altura, início, duração, velocity 1 a 127), teclado lateral, grade, criar, mover, redimensionar e apagar.
6. **Plugins VST3:** escanear (com progresso), lista de instrumentos e efeitos, inserir e remover na faixa, abrir a janela do próprio plugin, marcar plugin ausente.
7. **Projeto e dispositivos:** novo, abrir, salvar, aviso de alterações não salvas, escolha de saída, entrada de áudio (Behringer UMC2) e entradas MIDI.

## Estados que também preciso
Projeto vazio, sem dispositivo de entrada, erro de operação (mensagem curta), exportando, áudio ainda sendo preparado, plugin ausente.

## Não desenhar
Sends e buses, automação, efeitos próprios, editor de áudio, browser de samples, gerador de IA (virá depois; só deixe espaço para um painel lateral).

## Entrega
Primeiro a tela principal em duas direções visuais diferentes, para eu escolher. Depois o resto na direção escolhida.
