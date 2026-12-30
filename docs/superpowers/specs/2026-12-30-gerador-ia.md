# Gerador de faixas por IA (spec de opções, sem código)

Data: 2026-12-30. Status: SÓ OPÇÕES. Não há plano nem design aprovados. Nenhum código foi escrito.

## Por que existe
O objetivo final do DAW inclui um gerador de faixas estilo Suno (HANDOFF, seção 1). Esta spec junta as opções para o dono escolher. Não decide o modelo.

## Verificado (web, 2026-12-30)
Licenças dos pesos e do código, pelas páginas oficiais:

| Modelo | Código | Pesos | Uso comercial |
|---|---|---|---|
| MusicGen (facebook/musicgen-small, HuggingFace) | MIT | CC-BY-NC 4.0 | não permitido pela licença dos pesos |
| Stable Audio Open 1.0 (stabilityai, HuggingFace) | não verificado nesta rodada | Stability AI Community License | "para uso comercial, consultar" o link da licença (condições não lidas) |
| ACE-Step (GitHub) | Apache 2.0 | CC BY-NC 4.0 com permissão para criadores; empresa precisa de licença comercial negociada | depende de licença comercial |
| YuE (GitHub) | não verificado nesta rodada | não verificado nesta rodada | não verificado nesta rodada |

Leitura: nenhum dos modelos verificados tem pesos livres para uso comercial sem negociar. Se o gerador for vender ou fazer parte de produto pago, a rota é licença comercial ou API.

## Presumido (NÃO verificado; conferir antes de decidir)
- Hardware: os modelos locais pedem GPU com bastante VRAM. Não medi nada. A máquina do dono (Windows, GPU desconhecida) não foi consultada.
- Custo local: só energia e tempo; sem custo por música.
- Custo de API: preço por música não levantado. Não há tabela consultada.
- Qualidade: não comparei áudio dos modelos.

## Opções
1. Local, modelo aberto (ACE-Step ou MusicGen). Vantagem: sem custo por música, sem envio do material para fora. Desvantagem: exige GPU; licença de peso bloqueia uso comercial sem negociação; integração com o motor exige processo separado (como o separador de stems).
2. API de terceiros. Vantagem: sem hardware local. Desvantagem: custo por música; termos de uso e de direitos sobre a saída precisam ser lidos; dependência de rede e de serviço externo.
3. Híbrido: local para testes pessoais e API para produção, depois de ler os termos. Desvantagem: duas integrações.

## Recomendação
Opção 1 para testes pessoais, com ACE-Step (código Apache, pesos só para pesquisa/pessoal). Não usar nada disso em produto pago sem licença comercial. Antes de qualquer código: decidir se o gerador é pessoal ou comercial, porque isso elimina metade das opções.

## Perguntas que o dono precisa responder
1. O gerador é só pessoal ou vai entrar em produto/venda (Praxis)? Isso decide a licença.
2. Qual o computador que vai rodar o modelo (GPU, VRAM, sistema)? Se não houver GPU adequada, só API.
3. Orçamento por música, se for API.
4. A música gerada pode ser publicada/vendida? (Termos da API ou do modelo.)
5. Aceita um processo separado em Python, como o separador de stems?

## Próximo passo
Responder as perguntas 1 e 2. Depois, medir um modelo na máquina dele (sem código no DAW) e só então escrever o plano.
