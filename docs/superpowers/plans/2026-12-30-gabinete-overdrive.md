# Plano: gabinete IR e overdrive/distortion (fases 23 e 24, só backend)

Branch: feat/cab-overdrive (criada de origin/feat/integracao). Sem telas.

## Decisões
- Gabinete IR: efeito `ir`. `juce::dsp::Convolution` (uniforme, latência 0) com o .wav decodificado na thread de controle e carregado com `loadImpulseResponse` (assíncrono). Depois: corte de graves e agudos (`BandFilter` de core/EqDesign.h, 12 dB/oitava), volume (dB) e mistura com o seco.
- Caminho do IR: salvo no estado do plugin (com undo). Troca só se o arquivo validar (existe, lê, mono/estéreo, até 20 s, sem NaN, não silencioso). Sem arquivo ou inválido: passa limpo e `fx ir` mostra o motivo.
- Troca de IR (revisado após medição): cada IR ganha um `Convolution` novo, preparado na thread de controle (`prepare()` instala na hora) e trocado sob `SpinLock`; a thread de áudio usa `tryLock`. Assim o export e a reprodução já começam com o IR certo, sem espera.
- Overdrive/distortion: efeito `drive`. `juce::dsp::WaveShaper` (tanh no overdrive; cúbica com corte no distortion) dentro de `juce::dsp::Oversampling` 4x (IIR polifásico, latência inteira). Latência reportada por `getLatencySeconds` (PDC do Tracktion).
- Parâmetros do drive: drive (dB), tom (Hz, LPF), nível (dB), automatizáveis. Tipo (0 overdrive, 1 distortion): ajuste com undo, sem automação.
- Ganhos e mistura por rampa linear dentro do bloco; cortes com passos de 32 amostras (como o EQ de bandas). Sem alocação na thread de áudio: buffers e filtros criados em `initialise`.
- Mono: entrada mono é processada em estéreo e volta mono (média L/R no IR). Taxa: IR reamostrado pelo JUCE; overdrive recria o oversampling em `initialise`.
- Sem IR de terceiros no repositório: os testes usam IR gerado por script.

## Partes
1. core: `EffectKind::cabinet` (ir) e `drive`; `IrInfo` em core/Effect.h; `setIr`/`ir` na porta IEffects.
2. engine: `CabinetPlugin`, `DrivePlugin` (registro no EngineContext), `EffectPlugins.h`, `TracktionEffects`, sincronia do IR antes do export.
3. app: `fx ir`, `fx add ... ir|drive`.
4. CMake, tests/fx_redo_test.py (novos efeitos e tipo), README e docs/HANDOFF.md.
5. Verificação no Windows: clone `C:\Users\johnm\dev\myDAW-timbre` (third_party copiado, sem tocar no integracao), `build-timbre.bat` em daw-test. Testes em `daw-test\timbre` com áudio e IRs gerados por script; console com patch temporário no clone (sem dispositivo), removido depois.

## Pronto quando
Build Windows verde; IR de teste conhecido sai no export com a resposta esperada; cortes e volume medidos; drive gera harmônicos e menos aliasing que sem oversampling; IR ausente/inválido passa limpo com erro; export espera o IR; undo/redo e fx_redo_test cobrem os novos efeitos. O que não rodar fica listado como não verificado.
