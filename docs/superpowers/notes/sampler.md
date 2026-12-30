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
