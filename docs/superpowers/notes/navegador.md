# Notas: navegador (branch feat/base-navegador)

## O que foi portado

- Mockup `Navegador.dc.html`: busca e recolher no topo; coluna de 128 px (Coleções, Categorias, Lugares) que vira
  só ícones abaixo de 280 px; trilho de 44 px recolhido; painel com cabeçalho "Nome", tags, grupos, árvore e
  contagem; cartão do item; pré-escuta no rodapé; alça de largura com o valor em px; menu de botão direito.
- Categorias com dados reais: Todos, Plugins VST (por tipo ou fabricante), Instrumentos, Efeitos, Timbres,
  Samples, Clipes, Projetos; coleções (favoritos e marcadores) e lugares (pastas, gravados em
  `%APPDATA%\DAW\navegador.txt`).
- Biblioteca padrão: `Documentos\PlayRec\Samples`. O snapshot usa `DAW_LIBRARY_DIR` e `DAW_NAVIGATOR_DIR`
  apontando para a pasta de saída.
- Pré-escuta: porta `core/ports/IPreview.h`, adaptador `engine/TracktionPreview`, fora do projeto.
- Lógica pura em `core/Library.h`, teste em `tests/library_test.cpp`.

## Diferenças do design que restam

- Posição vertical: o topo e o rodapé do app ainda não são os do design (outras áreas); o navegador começa em
  64 px (design: 56) e vai até o fim da janela (design: até o rodapé).
- Pastas em ordem alfabética (o mockup usa uma ordem própria) e todas abrem por padrão.
- Sem coluna BPM/tom na largura de 460 px: não há de onde ler.
- "Andamento" fica apagado: depende do warping (fase 9).
- Sem "Pastas de VST3" e sem a barra de progresso do escaneamento (o scan é síncrono e usa só as pastas padrão).
- "+ Novo" (marcador com nome) é só desenhado; há os três marcadores fixos.
- Arrastar sample ou efeito para a timeline ainda não existe (instrumento arrasta, como antes).
- O cartão de clipe não tem o botão "Pôr na faixa".
- O menu não mostra o atalho "Espaço" (Espaço é o tocar do transporte).
- Ausente ou travado (grupo "Com problema" dos plugins) não é listado.

## Não verificado

- Som da pré-escuta, cursor andando e volume: nenhum dispositivo de áudio foi aberto.
- Cliques, arrasto, rolagem, FileChooser de "+ Pasta", botão direito e "Mostrar na pasta" no app aberto (só
  snapshot fora da tela).
- Biblioteca grande: a leitura é síncrona, com teto de 3000 arquivos.
