# DAW pessoal: design da base (backend primeiro)

Data: 2026-12-28. Nome "daw" é provisório.

## Intenção
DAW própria, para uso pessoal, para não pagar Ableton nem usar Reaper. Não é produto à venda por ora. Objetivo final inclui gerador de faixas estilo Suno.

## Objetivos da fase 1 (backend completo da base)
- Projeto: criar, salvar, abrir.
- Transporte: tocar, parar, gravar, posição, BPM.
- Faixas de áudio e MIDI: criar, remover, renomear, reordenar.
- Clipes: gravar, importar arquivo de áudio, mover, cortar, apagar.
- MIDI: criar, editar e apagar notas (o que o piano roll vai usar); entrada de teclado MIDI.
- Mixer: volume, pan, mute, solo, master.
- Plugins VST3: escanear, carregar em faixa (instrumento e efeito), remover, abrir a janela do próprio plugin, salvar estado no projeto.
- Exportar WAV.
- Session view (além da timeline): grade de clipes por faixa, cenas, disparar e parar clipes e cenas com quantização.
- Desfazer e refazer.
- Metrônomo, contagem de entrada e loop.
- Escolha do dispositivo de áudio e MIDI.

## Fora da fase 1
- Telas (fase seguinte, na mesma linha visual de Ableton e OpenDaw).
- Testes automatizados (o dono pediu o backend antes de tocar em testes).
- Gerador de IA (fase própria, logo após a base; ACE-Step como serviço local separado).
- Automação, partitura, editor destrutivo de áudio, looper, efeitos próprios, sends e buses.
- Gravar a performance da Session view na timeline; overdub e quantização de MIDI.

## Anti-objetivos
- Nenhum código copiado do OpenDaw. Só referência de funções e layout.
- Escrever motor de áudio próprio: playback, mixagem e DSP são do Tracktion Engine.

## Restrições
- Roda no Windows (PC principal, RTX 5060 8 GB). Código escrito no WSL; compilação e som só se verificam no Windows.
- C++20, CMake, JUCE (AGPLv3 ou comercial) e Tracktion Engine (GPLv3 ou comercial). Uso pessoal sem custo; distribuir exige abrir o código ou comprar licença.

## Abordagens
| Caminho | Ganho | Custo |
|---|---|---|
| A. JUCE + Tracktion Engine em C++ (escolhido pelo dono) | timeline, mixer, MIDI, VST3 e export prontos; um programa só | C++; modelo de projeto do Tracktion |
| B. Tauri + motor JUCE | telas web mais rápidas | dois programas para sincronizar |
| C. Rust com motor próprio | controle total | muito mais demorado |

## Arquitetura (proposta do construtor, o dono pode corrigir)
- `core/`: tipos e casos de uso, sem JUCE nem Tracktion. Define as interfaces (portas).
- `engine/`: implementa as portas com Tracktion/JUCE. Única camada que fala com a biblioteca.
- `app/`: executável. Na fase 1 é só um console mínimo que chama os casos de uso, para ouvir o resultado no Windows. A fase de telas troca o console por interface JUCE, sem mudar `core/`.
- Comandos devolvem resultado explícito (o que foi feito ou o erro). A futura tela observa o estado por notificações do `core/`.
- Formato de projeto: o do Tracktion. O `Edit` do Tracktion é a única fonte da verdade; `core/` não duplica o modelo, só define comandos, IDs, DTOs e portas separadas por área (transporte, faixas, clipes, mixer, plugins).
- O loop de mensagens do JUCE (necessário para janelas VST3) fica em `engine/` ou na composição, nunca em `core/`.
- Áudio via WASAPI do Windows; sem ASIO na fase 1. Placa do dono: Behringer UMC2 (monitorar ao gravar pelo botão Direct Monitor da própria placa; sem monitoração por software na fase 1).
- Dependências como submódulos Git em versão fixa.

## Pronto quando
Compila no Windows e, pelo console, dá para: gravar uma faixa de áudio, tocar notas MIDI num VST3, ajustar o mixer, disparar clipes na Session view, desfazer e refazer, salvar, reabrir e exportar WAV.

## Risco aceito
Sem testes e sem telas na fase 1, defeitos podem aparecer só na fase de telas.

## Fica a cargo do construtor
Nomes de classes, divisão de arquivos, sintaxe dos comandos do console, versões exatas das dependências.

## Compilação
O código é escrito no WSL sem compilar. O dono compila tudo no PC principal (Windows, Visual Studio com C++, CMake, Git).

## Decisão aberta do dono
- Como levar o código ao PC principal (sugestão: repositório privado no GitHub; push só com pedido).
