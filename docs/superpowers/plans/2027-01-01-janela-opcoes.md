# Janela Opções: plano (2027-01-01)

Fonte do design: artifact do PlayRec DAW, arquivos `Opcoes.dc.html`, `FolhaOpcoes.dc.html` (regras e estados) e `Op*.dc.html`. Versões-alvo: fases 1 e 2 na 0.2.0, fases 3 e 4 depois.

## Regras que valem para todas as fases (da folha do design)

- Oito seções: Áudio, MIDI e teclado, Aparência, Gravação e clipes, Arquivos, Plugins VST, Projeto, Sobre.
- Tudo vale na hora; não há OK nem Cancelar. As opções são do app; só a seção Projeto é salva no projeto.
- Abre por qualquer item do menu Opções; Ctrl+, abre na última seção; Ajuda > Sobre abre em Sobre.
- Gravando: dispositivo, saída, entradas, taxa, buffer e formato ficam presos, com o motivo.
- Substitui as janelas soltas de hoje (Áudio e MIDI, Tema, atualização), sem manter duas formas de mudar a mesma coisa.

## Fase 1: a janela e o que já existe no motor

| Seção | Controles |
|---|---|
| Áudio | sistema de áudio, dispositivo, saída, taxa, buffer, atraso, painel do driver, dispositivo desligado |
| MIDI e teclado | portas MIDI |
| Aparência | tema, animações, seguir o Windows |
| Gravação e clipes | contagem de entrada |
| Plugins VST | pastas, escanear, progresso e cancelar, problemas |
| Projeto | tom, escala, usar o tom, andamento |
| Sobre | versão, copiar dados, atualização (mesmas peças da janela de atualização), registros, licenças |

Pontos de atenção: o escaneamento de plugins hoje congela a janela e precisa ir para segundo plano; fórmula de compasso diferente de 4/4 precisa de suporte no motor e na régua (conferir antes).

## Fase 2: preferências novas, de comportamento simples

Um único lugar de preferências em `core/` (valores e padrões, com teste), gravado pelo app. Controles: testar a saída, entradas em uso, teclado do computador, tamanho da interface, força da grade, cor de faixa e de clipe novos, formato do arquivo, monitor da faixa nova, armar e solo uma por vez, fade curto nas bordas, pastas de projetos, gravações e biblioteca, cópia automática, abrir o último projeto, comportamento das janelas de plugin, procurar plugins ao abrir, verificar atualização ao abrir.

Risco: a cópia automática nunca pode salvar por cima do projeto.

## Fase 3: funções novas no motor

Mapeamento de teclas e de controles MIDI (com "esperar passar pelo valor"), acertar o MIDI ao gravar, quantização dos disparos e "ir para a próxima cena" na Session.

## Fase 4: seguir o andamento

Depende de esticar o áudio sem mudar a afinação. Hoje o controle equivalente do editor de clipe é só aparência. Fica separado por ser o item de maior risco.

## Execução

Uma fase por vez: contrato das portas, um subagente, revisão do agente principal, build, snapshots comparados com o mockup, merge em `develop`. Áudio nunca é aberto nos testes.

## Decisão aberta do dono

Controles das fases 3 e 4 enquanto não funcionam: aparecer desligados com "em breve" (recomendado, mantém o desenho) ou ficar escondidos.
