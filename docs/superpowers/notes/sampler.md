# Notas: Drum rack e Sampler SFZ

Branch `feat/sampler-drum`. Fatias restantes em `.superpowers/sdd/sampler/contrato.md`.

## Feito

- Vozes (64, sem alocação no processamento) e leitor de SFZ próprios, sem dependência nova (`core/`).
- Instrumento como plugin do motor, carga em thread própria, troca sem bloquear a thread de áudio.
- Telas Drum rack e Sampler SFZ, na cadeia e em janela; entradas no "+ Adicionar efeito" de faixa MIDI sem instrumento.
- Comando `inst` no console; `--sem-audio` no console e no snapshot.

## Diferenças do design

- Sem lista nem setas de preset ou kit e sem salvar timbre (não há formato de preset).
- Sem o botão "<" de recolher no cabeçalho da peça.
- Sem automação (losangos) nos botões do instrumento.
- Arrasto de sample só a partir do sistema, não do navegador do app.
- Botão direito no pad não faz nada.

## Limites do SFZ

- Ignora `ampeg_*` (o envelope é o dos botões), `#include`, `#define`, geradores `*sine` e gatilhos diferentes de `attack`.
- Até 1,5 GB de amostras na memória e 600 s por amostra.
- Os caminhos ficam absolutos no projeto; as amostras não são copiadas para a pasta dele.

## Verificado

- Testes puros de `tests/*.cpp` (o das vozes aborta se o processamento alocar).
- `tests/console/teste_instrumento.py`: export offline sem dispositivo (pad toca, mudo, volume, desfazer, reabrir, SFZ parcial).
- Telas por snapshot.

## Não verificado

- Som em dispositivo real, toque pelo mouse (pads e teclado) e teclado MIDI ao vivo.
- Cliques, arrasto dos botões, escolha de arquivo e arrastar e soltar (só o desenho foi conferido).
- Estados "tocando", "carregando", "Soltar aqui" e "desligado".
- Troca de instrumento enquanto toca (carga concorrente com o processamento em dispositivo real).

## Aviso sobre o snapshot

As primeiras execuções do snapshot deste bloco inicializaram o dispositivo de áudio padrão (comportamento que já existia no app), sem tocar nem gravar. Passe `--sem-audio` depois da pasta para evitar.

## Bloco: escolha de instrumento e carregamento (branch `feat/instrumento-carga`)

Os mockups (`Ins*`, `Car*`, `MenuInstrumento`, `FolhaEscolha`, `FolhaCarga`) não estão nesta branch; foram lidos de `origin/develop`.

### Feito

- Motor: escolher, trocar e tirar o instrumento (drum rack, sampler, VST3) em um só desfazer; se o VST não abre, o antigo fica. Console: `inst escolher` e `inst atual`.
- Menu de instrumento com busca, peças "Sem instrumento", VST, carregando e falha, botão de trocar no cabeçalho, avisos com Desfazer, Tentar de novo e Criar faixa MIDI, e recusa durante a gravação.
- Instrumento como primeiro espaço do canal MIDI no mixer, "Instrumento" no menu da faixa, "Carregando" e "Não abriu" no cabeçalho.
- Lista de instrumentos no navegador, com duplo clique, "Criar faixa com ele" e arrasto para a timeline.
- Faixa MIDI nova pela timeline abre a aba Plugins.

### Diferenças do design

- A abertura de um VST3 é síncrona na thread de interface: o giro e a barra ficam parados, o "está demorando" e o Cancelar não agem durante a abertura, e a carga aparece sem a espera de 0,3 s.
- As telas de "projeto abrindo" (`CarProjeto`) não foram feitas: a abertura do projeto também é síncrona.
- A peça de VST não tem botões de parâmetro nem notas tocando (o motor não informa as notas); mostra "Em silêncio".
- No mixer inferior o espaço do instrumento é estreito: o nome aparece cortado e a falha mostra só o triângulo. Não há linha "Entrada" no mixer em tela cheia.
- O menu da faixa não ganhou Copiar, Colar, Agrupar, Timbre e Cor (outros blocos).
- A lista do navegador usa um ícone único, sem colunas, favoritos, ordenação ou busca.
- Faixa MIDI criada pela Session não abre a aba Plugins sozinha.

### Verificado

- `tests/instrument_choice_test.cpp` e `tests/console/teste_instrumento.py` (export offline, sem dispositivo).
- Troca real de VST3 (Surge XT) pelo console com `--sem-audio`: escolher, trocar e desfazer.
- Telas por snapshot (`ins-*.png` e `car-*.png`).

### Não verificado

- Cliques, teclado, rolagem, duplo clique e arrasto na interface (só o desenho foi conferido).
- Carga, demora, falha e cancelamento reais pela interface (as cenas do snapshot são montadas).
- Som em dispositivo real e troca enquanto toca.
- Um cartão de "não abriu" deixado na tela ao abrir outro projeto não é limpo explicitamente.
