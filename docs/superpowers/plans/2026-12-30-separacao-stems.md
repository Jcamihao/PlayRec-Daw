# Fase 13: separação de stems (feat/stems)

Data: 2026-12-30. Branch: `feat/stems` (a partir de `feat/midi-sampler`).

## Mudanças do dono nesta fase
- Stem-Machine NÃO entra no DAW. Fases 14, 15 e 16 (BPM, acordes, seções, tom) canceladas.
- Separação com script próprio em `tools/stems/`, processo separado, Python configurável.
- Dois modelos: `roformer_hybrid` (padrão: voz pelo Mel-Band RoFormer; bateria, baixo e outros pelo htdemucs) e `htdemucs_6s` (6 stems, com guitarra e piano).
- Menu de contexto do clipe de áudio: "Separar Stems" abre janelinha (modelo, stems a manter, mutar a original, GPU, Separar e Cancelar).
- Resultado: um grupo "<origem> (stems)" logo abaixo da faixa de origem, uma faixa de áudio por stem, clipes na mesma posição e duração. Original mutada, não apagada. Um passo de desfazer.
- Pastas novas dentro da pasta do projeto (`stems/<faixa>-N`), sem sobrescrever.
- Sem instalar pacote e sem baixar peso nesta sessão.

## Passos
1. `tools/stems/separar_stems.py`: orquestrador (protocolo JSON por linha, cancelamento por arquivo `cancelar`, erro claro sem dependência, código 2). Copiados do Stem-Machine com licença: `separate.py`, `roformer.py`, `vendor/`.
2. `tests/stems/teste_separar_stems.py`: separadores falsos (sem torch, sem pesos).
3. `core/StemJob.h` + `core/JsonLine.h`: opções, protocolo, nomes. `tests/stem_job_test.cpp` (standalone).
4. Engine: `StemRunner` (thread e ChildProcess, sem thread de áudio), `TracktionStems` (porta `IStems`; aplica o resultado numa transação de undo).
5. Console: `stems sep|status|cancel|config`.
6. UI: item no menu de clipe, `StemsDialog`, `StemsBar` (progresso, cancelar).

## Limites
- Nada foi executado com demucs de verdade (não instalado). Teste com separador falso.
- Pesos: ver HANDOFF (licença do htdemucs não clara; htdemucs_6s provavelmente não comercial).
- Cancelamento: o script encerra os filhos; no Windows um Job Object garante que morrem junto com ele.
- Revisão (2026-12-30): build Windows e testes de console feitos (ver HANDOFF, seção Stems). Janela ainda não testada.
