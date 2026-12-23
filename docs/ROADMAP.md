# Roteiro de desenvolvimento

A prioridade atual é substituir o backend de hardware ARMSX2/PCSX2 por implementações próprias Droidsx2. Cada função será migrada individualmente, com paridade de valores, tabelas, efeitos colaterais e resultados observáveis antes de assumir a execução do jogo. O processo obrigatório está em docs/CORE_MIGRATION.md.

A prioridade é construir um motor próprio e demonstrar cada subsistema com testes. O primeiro boot só será considerado concluído quando a BIOS executar código real do EE e a saída gráfica apresentar um frame produzido pelo GS.

## Experiência Android e controles virtuais

Marco de interface concluído nesta etapa:
- [x] Adotar controles virtuais transparentes com contornos claros, mantendo a imagem do jogo visível sob os botões.
- [x] Reorganizar o layout horizontal padrão com ombros no topo, direcional e analógico esquerdo à esquerda, botões de ação e analógico direito à direita e Select/Start na região inferior central.
- [x] Manter o editor existente de posição, escala, opacidade, visibilidade, calibração dos analógicos e deslize do direcional.
- [x] Posicionar o HUD de desempenho no canto superior direito, atualizado uma vez por segundo com FPS, velocidade, uso EE/GS/VU/GPU, tempo médio de frame (quando o timer de GPU existe) e estado térmico reportado pelo Android.
- [x] Coalescer pressões repetidas do analógico virtual antes da JNI, com liberação de teclas e testes de regressão.
- [x] Adicionar opção Android de desempenho sustentado, opt-in e limitada a sessões em aparelhos que declaram suporte; suspender automaticamente no estado térmico severo ou superior.
- [ ] Validar o novo layout em aparelhos físicos de diferentes proporções e densidades; os valores padrão são apenas ponto de partida e o editor continua sendo a opção para ajustar posições.
- [ ] Medir frame time, custo de CPU/GPU, temperatura e estabilidade de FPS durante sessões longas em aparelhos físicos; o HUD expõe parte dos contadores nativos e o nível térmico do sistema, mas ainda não substitui um benchmark controlado.
- [ ] Criar resultados comparáveis por jogo e backend com cenas repetíveis, duração igual, resolução interna igual e métricas de FPS médio/1% low, frame time, ocupação EE/GS/VU/GPU, memória e estado térmico.
- [x] Expor captura manual de clocks/limites CPU-GPU, zona térmica mais quente e posicionamento de threads via JNI, fora do loop de emulação.
- [x] Adicionar captura manual, fora do loop da emulação, de clocks/limites CPU-GPU, zona térmica e posicionamento de threads; os dados permanecem opcionais conforme a exposição de sysfs do fabricante.
- [ ] Integrar opções reais de escala interna do GS, fila de comandos, VSync e frameskip somente quando houver APIs funcionais no renderer Android e testes por jogo.
- [ ] Adicionar atalho de velocidade/fast-forward apenas depois de existir uma chamada nativa segura para controlar a velocidade da VM e o áudio em conjunto.

**Limite desta etapa:** o ADPF continua sendo a única dica de agendamento de CPU exposta ao usuário; o modo sustentado é uma solicitação separada ao perfil de desempenho da janela. A redução de chamadas JNI redundantes melhora o caminho de entrada, mas não demonstra aumento do FPS do jogo. A mudança do contador e o redesenho dos controles também não substituem otimizações do renderer. A sessão de gameplay ainda usa o host PCSX2/ARMSX2 integrado; o núcleo próprio Droidsx2 permanece em diagnóstico.

## Prioridade atual — substituição do núcleo

- [x] Fixar a revisão ARMSX2/PCSX2 atualmente usada como referência de comparação.
- [x] Centralizar dados factuais de hardware em tabelas locais e documentar sua procedência.
- [x] Definir processo de substituição por função com testes de paridade e integração obrigatória no APK.
- [ ] Concluir a matriz de dependências e cobertura por subsistema.
- [ ] Migrar o EE/R5900 próprio para o caminho ativo do runtime Android.
- [ ] Ampliar a cobertura do EE próprio por grupos pequenos; o lote atual encaminha shifts constantes e variáveis (`SLL/SRL/SRA`, `DSLL/DSRL/DSRA`, variantes 32 e versões com Rs) para `EeIntegerAlu`, com CI Android e teste diferencial ainda pendentes.
- [ ] Migrar o IOP/R3000A próprio e a interconexão de dispositivos.
- [ ] Migrar VU, GS, SPU2 e CD/DVD por contratos e testes diferenciais.
- [ ] Remover a dependência do núcleo PCSX2/ARMSX2 somente após substituir todas as responsabilidades de hardware.

## M0 — Fundação Android
- [x] Criar projeto Android e módulo de aplicativo.
- [x] Configurar Kotlin, Compose, CMake e NDK.
- [x] Definir ABI inicial arm64-v8a.
- [x] Criar interface JNI própria do Droidsx2.
- [x] Garantir que o ARMSX2 não seja carregado como uma segunda biblioteca/runtime independente (arquitetura anterior).
- [x] Reintegrar a configuração CMake Android/ARM64 e o host JNI upstream sob o artefato único `droids2-core`.
- [x] Migrar `NativeSession` para inicializar e executar `VMManager` na thread dedicada, com `Surface` Android encaminhada ao host GS.
- [x] Gerar APK arm64-v8a no CI.
- [ ] Instalar e abrir o APK em aparelho Android ARM64.

## M1 — Memória e inicialização básica do PS2
- [x] Criar biblioteca nativa própria droidsx2_core e biblioteca do motor droidsx2_engine.
- [x] Implementar 32 MiB de RAM principal do EE.
- [x] Implementar 16 KiB de scratchpad.
- [x] Implementar janela da ROM principal da BIOS de 4 MiB com leitura apenas.
- [x] Implementar aliases físicos/cacheados/não cacheados para RAM e BIOS.
- [x] Criar carregador da ROM principal da BIOS fornecida pelo usuário.
- [x] Criar testes C++ para little-endian, aliases, ROM somente leitura, reset e ciclo de vida.
- [x] Implementar o tradutor TLB independente de 48 entradas, com PageMask, pares de páginas variáveis, ASID/global, validade, dirty, cache mode e scratchpad.
- [x] Cobrir tradução TLB, probe, permissões, páginas inválidas e reset com testes nativos.
- [x] Implementar banco COP0 inicial com TLBR, TLBWI, TLBWR, TLBP e Random/Wired isolados e testados.
- [x] Ligar MFC0/MTC0, TLBR, TLBWI, TLBWR, TLBP e ERET ao primeiro interpretador EE parcial.
- [x] Ligar TLBR/TLBP do runtime Android ao EeCop0 usando as 48 entradas ativas do backend por instrução, sem um segundo banco permanente de TLB.
- [x] Migrar a normalização dos modos de cache usados por TLBWI/TLBWR para o Droidsx2, mantendo o array TLB, CacheTLBEntry, MapTLB e a invalidação JIT no host.
- [x] Migrar a transição `ERET` do runtime Android para `EeCop0::returnFromException`, preservando as notificações de modo de CPU, rechecagem de interrupções e retomada do fluxo no host.
- [x] Migrar `EI/DI` do runtime Android para `EeCop0::setExtendedInterruptEnable`, preservando a autorização por EDI/EXL/ERL/KSU e a rechecagem de interrupções apenas após `EI` autorizado.
- [ ] Validar no APK Android e em aparelho ARM64 o caminho de `ERET` migrado.
- [ ] Validar no APK Android e em aparelho ARM64 os caminhos `EI/DI` migrados.
- [x] Migrar o cálculo de `MapTLB/UnmapTLB` para o plano Droidsx2 consumido pelo runtime Android; preservar publicação VTLB, buffer SPR e invalidação de blocos como callbacks host até a substituição própria da memória.
- [x] Transferir ao `EeTlb::visitMappingOperations` o percurso de páginas 4 KiB e a aritmética de endereços/wrap; manter no host os efeitos reais sobre VTLB, scratchpad e cache JIT até existir um gerenciador próprio equivalente.
- [x] Consolidar a seleção Index/Random e a preparação normalizada da entrada TLBWI/TLBWR em uma única operação do COP0 próprio, consumida sem uma segunda captura dos registradores pelo runtime.
- [x] Migrar o cálculo de `CacheTLBEntry` para o plano próprio.
- [x] Migrar inserção, busca e compactação da tabela fastmem para `EeTlbFastmemTable`, mantendo os arrays autoritativos compartilhados com o host.
- [x] Migrar o reset do contador em `RestoreTLBMappings` para `EeTlbFastmemTable::reset`, sem limpar os arrays e sem alterar a ordem de remapeamento.
- [x] Migrar para `EeTlb::visitRestoreOperations` a sequência de restauração de 48 slots; o host fornece flags de igualdade e continua responsável pelos efeitos reais de VTLB, fastmem e JIT.
- [x] Mover a captura e preparação dos quatro registradores de `WriteTLB` para o COP0 próprio; manter no host somente a publicação e a invalidação.
- [x] Migrar a geração da chave e as operações de inserção, busca e compactação fastmem para o Droidsx2; os arrays originais permanecem como armazenamento único compartilhado com o host.
- [x] Ligar a seleção e o limite de índice de `TLBWI/TLBWR` ao COP0 próprio, mantendo as operações de mapeamento VTLB no runtime.
- [ ] Substituir a publicação de páginas VTLB/fastmem e a invalidação JIT por caminhos próprios testados, incluindo aliases e scratchpad de 16 KiB.
- [x] Converter falhas do barramento em exceções TLB, AdEL/AdES e IBE/DBE.
- [x] Implementar entrada em exceções de nível 0/1: BadVAddr, Context, EntryHi, Cause, EPC, EXL, BEV, delay slot e vetores refill/general.
- [x] Preservar EPC em exceções aninhadas e implementar ERET por EPC/ErrorEPC.
- [ ] Implementar entrada de exceções especiais em ERL (reset/NMI/debug).
- [x] Corrigir PRid do EE para `0x00002E20`, somente leitura, e testar o caminho de decisão do stub de reset da BIOS.
- [x] Implementar barramento do EE com KSEG0/KSEG1 diretos, tradução TLB nos demais segmentos e fetch/load/store de 8/16/32/64 bits.
- [x] Integrar memória, COP0 e barramento ao ciclo de vida da sessão `Ps2System`.
- [x] Ligar fetch/load/store escalares e tradução TLB ao primeiro interpretador EE parcial.
- [x] Implementar aritmética inteira básica, desvios e branch delay slot com testes sintéticos.
- [x] Implementar `PADDUW` (MMI1[16]) encontrado no stub de inicialização da BIOS, com teste de saturação nos quatro lanes.
- [x] Implementar HI1/LO1 e as operações `DIV1/DIVU1`, `MULT1/MULTU1`, `MADD1/MADDU1`, `MFHI1/MFLO1`, `MTHI1/MTLO1`; validar a sequência de divisão e leitura usada no caminho inicial da BIOS.
- [x] Implementar `POR` (MMI3[18]) encontrado no vetor de inicialização da BIOS, com teste do opcode original e do OR nas duas lanes.
- [x] Aplicar NEON AArch64 à operação MMI1 `PADDUW`, mantendo fallback escalar e cobertura de saturação nos quatro lanes.
- [x] Unificar as transferências little-endian EE/IOP em helpers C++17 compartilhados; o IOP usa loads/stores nativos seguros em ARM64 e mantém fallback portátil, incluindo acessos não alinhados.
- [ ] Criar benchmark repetível de fetch, load/store e execução EE para medir ganho real em aparelho ARM64 antes de ampliar o SIMD/JIT.
- [ ] Ampliar cobertura do conjunto R5900 e validar contra programas de teste independentes.
- [x] Instrumentar blocos básicos do EE com contador fixo, comprimento médio/máximo e seleção dos quatro candidatos mais quentes.
- [x] Versionar páginas de código em RAM/scratchpad/BIOS e validar stamps virtuais/físicos pelo barramento, incluindo escrita self-modifying e remapeamento TLB.
- [x] Decodificar os blocos quentes do EE em cache fixa de opcodes, incluindo branch delay slots e validação de stamps virtuais/físicos.
- [x] Emitir imagens de código AArch64 para o subconjunto DADDU/DSUBU/AND/OR/XOR/NOR/DADDIU/ANDI/ORI/XORI/LUI, preservando desvios e instruções ainda não suportadas no interpretador.
- [x] Corrigir a emissão AArch64 de `NOR` para implementar `~(rs | rt)` por `ORR` + `MVN`, com teste de words AArch64. A imagem ainda é publicada em RW→RX, mas não é chamada pelo runner.
- [x] Manter cache fixa de quatro imagens ARM64, validada pelos stamps de código e com retomada no PC da primeira instrução não compilada.
- [x] Implementar cache Android ARM64 de páginas anônimas com transição RW→RX, prefixo BTI C, sincronização do instruction cache e fallback sem execução quando a publicação falha.
- [ ] Validar a alocação/proteção RW→RX em dispositivo Android ARM64 e comparar blocos executados com o interpretador antes de habilitar chamadas JIT.
- [ ] Implementar VTLB/fast path somente após medir e validar o interpretador de referência.
- [ ] Implementar ROM1/ROM2 e validação ROMDIR/ROMVER.
- [x] Mapear a janela de extensão DMA `0x1000F500–0x1000F5FF` como armazenamento de bootstrap, sem semântica DMA completa.
- [x] Consolidar tabelas factuais de hardware em `hardware_data.hpp`: mapa físico EE, tamanhos e aliases de memória, registradores GIF/GS/VIF/VU/IPU/SPU2/CDVD, campos de bits, IDs A+D, primitivas/PSM, comandos e formatos UNPACK do VIF, memórias/janelas e registradores especiais VU0/VU1, comandos/campos IPU e limites de FIFOs, registradores SPU2/CDVD, formatos de áudio e disco, canais DMA EE D0–D9, campos de DMA tags e registradores globais DMAC CTRL/STAT/PCR/SQWC/RBSR/RBOR, fontes INTC, registradores IOP e canais DMA IOP 0–12.
- [x] Fazer memória EE, timers, controlador GIF e barramento GS/IOP consumirem a tabela de dados centralizada, mantendo toda a lógica de emulação em código próprio.
- [x] Adicionar testes host para endereços, máscaras, valores de reset e enumerações do catálogo de hardware.
- [x] Implementar banco inicial RCNT0–3 com count/mode/target/hold e divisores de clock.
- [x] Implementar banco inicial INTC com INTC_STAT write-one-to-clear, INTC_MASK toggle-on-write e quinze fontes EE catalogadas.
- [x] Separar as linhas externas INTC/DMAC no COP0: Status.IE/EIE e gates 0x400/0x800, Cause.IP, vetor de interrupção e amostragem na fronteira de instruções sem interromper branch delay slot.
- [x] Migrar a semântica inicial da ALU R5900 para `EeIntegerAlu`, compartilhada entre o interpretador próprio e os handlers ativos: DADDU/DSUBU, AND/OR/XOR/NOR, DADDIU, ANDI/ORI/XORI e LUI.
- [x] Migrar também o cálculo assinado de overflow de 64 bits de DADD/DSUB/DADDI para `EeIntegerAlu`, mantendo despacho de exceção e efeitos de PC no host.
- [x] Migrar também overflow de 32 bits de ADD/SUB/ADDI para a mesma ALU, preservando sinal-extensão e despacho de exceções do host.
- [x] Migrar wrap de 32 bits e sinal-extensão de ADDIU/ADDU/SUBU para a ALU comum, sem transferir ao núcleo próprio dispatch ou estado GPR do host.
- [x] Migrar SLT/SLTU/SLTI/SLTIU para comparações próprias compartilhadas; SLTIU preserva a extensão com sinal do imediato antes da comparação unsigned.
- [ ] Validar diferencialmente os opcodes ALU migrados no runtime Android com BIOS/jogos antes de ampliar a cobertura.
- [x] Migrar `Count` e a decisão de polling `Compare/IM7` do `R5900::_cpuTestTIMR` para `EeCop0`; o host continua emitindo a exceção no ciclo de evento correto.
- [ ] Validar Count/Compare migrado em aparelho, com timer ativo/inativo e exceções durante branch delay.
- [x] Migrar a verificação pura de elegibilidade INTC/DMAC do host R5900 para o COP0 próprio; o host mantém evento, escalonamento, callbacks e exceções.
- [x] Migrar os predicados de causa pendente INTC/DMAC para `EeIntc`/`EeDmac`, mantendo leituras MMIO e fonte de estado no host.
- [ ] Validar no aparelho as novas fronteiras de causa pendente e elegibilidade de interrupções.
- [ ] Validar em aparelho a elegibilidade INTC/DMAC no caminho de jogo com IE/EIE/EXL/ERL variando.
- [x] Encaminhar eventos de target/overflow dos quatro timers ao INTC; manter a interrupção DMAC independente, condicionada aos masks CIS/BEIS, DMAE e master enable.
- [x] Gerar IRQ dos timers apenas na transição 0→1 de TargetReached/OverflowReached; flags latched não reapresentam interrupções a cada lote de ciclos.
- [x] Testar as quatro linhas de overflow dos root counters e confirmar o mapeamento independente para INTC sources 9–12.
- [ ] Implementar MMIO completo, registradores DMA e semântica real de todos os dispositivos.

Estado: memória, BIOS primária, TLB, COP0, barramento, exceções/ERET e o subconjunto inicial do interpretador EE estão integrados em `Ps2System` e cobertos por testes host. A ponte JNI também registra falhas de execução no Logcat Android com o contexto COP0 para facilitar a validação no aparelho. O interpretador ainda não é completo, as fontes especiais ERL, caches funcionais e controladora de interrupções continuam pendentes. A cache de código ARM64 já publica páginas RW→RX no alvo Android, mas essas páginas ainda não são executadas; a validação em aparelho e a comparação diferencial continuam pendentes. RCNT, PADDUW, HI1/LO1 e POR cobrem parte do trecho de reset com sincronismo provisório; a BIOS real ainda não foi executada ponta a ponta.

## M2 — Emotion Engine
- [ ] Definir estado completo do R5900: GPRs, HI/LO, PC, COP0, FPU/COP1 e unidades multimídia.
- [x] Criar estado de CPU R5900 e passo de execução do interpretador próprio.
- [x] Implementar subconjunto inteiro inicial: aritmética de 32/64 bits, lógica, shifts, comparações e HI/LO básico.
- [x] Implementar desvios/jumps com branch delay slot e testes de controle de fluxo.
- [x] Implementar LB/LH/LW/LBU/LHU/LWU/LD e SB/SH/SW/SD usando o barramento EE.
- [x] Implementar LQ/SQ alinhados silenciosamente e operações parciais LWL/LWR, SWL/SWR, LDL/LDR e SDL/SDR.
- [x] Implementar shifts variáveis de 64 bits, MOVZ/MOVN, instruções de trap e operações EI/DI.
- [ ] Implementar a semântica real da hierarquia de cache; CACHE/PREF ainda são placeholders.
- [x] Ligar MFC0/MTC0, TLBR/TLBWI/TLBWR/TLBP e ERET ao interpretador.
- [x] Implementar primeira fatia COP1 do R5900: 32 FPRs single-precision, MFC1/MTC1/CFC1/CTC1, FCR0/FCR31, LWC1/SWC1, aritmética, acumulador, conversões, comparações e branches BC1 com exceções e flags FCR31 testados.
- [x] Implementar a primeira fatia de transferência VU0/COP2: QMFC2/QMTC2, CFC2/CTC2 no banco VI0–VI15, LQC2/SQC2, VF00 constante {0,0,0,1} e VI00 constante zero; Cause.CE identifica COP2.
- [x] Implementar BC2F/BC2T/BC2FL/BC2TL no COP2, lendo a condição do bit 8 de VU0 VPU_STAT e validando delay slot e branch-likely com testes nativos.
- [x] Implementar leitura/escrita inicial dos registradores de controle COP2 VU0: STATUS com bits sticky, CLIP, R, I/Q, CMSAR0 e máscara de configuração FBRST; MAC/TPC/VPU_STAT são tratados como leitura somente.
- [x] Implementar o strobe de reset de registradores VU0 pelo FBRST: limpar os oito bits inferiores de VPU_STAT/FBRST e preservar o estado superior/configuração, com teste nativo.
- [x] Implementar as operações inteiras macro-mode VIADD, VISUB, VIADDI, VIAND e VIOR do VU0, com operações de 16 bits, VI00 constante zero e testes de wrap/operandos/imediato.
- [x] Implementar VABS, VMOVE e VMR32 no macro-mode VU0, com máscara por componente e testes de preservação/ordem das lanes.
- [x] Implementar VMFIR e VMTIR no macro-mode VU0, com extensão de sinal, seleção de componentes VF, proteção de VI00 e testes de ida/volta.
- [x] Reconhecer VNOP no macro-mode VU0 como instrução válida sem efeitos arquiteturais, com teste de aposentadoria e preservação dos registradores.
- [ ] Implementar force-break do FBRST, handshake VIF0, atualização de flags pela unidade vetorial, aritmética vetorial FMAC macro-mode e execução de microprogramas.
- [ ] Completar COP1 com todas as variantes, validação diferencial, precisão/temporização e integração com o restante do EE.
- [x] Integrar o interpretador ao ciclo de vida de `Ps2System`.
- [x] Criar execução limitada por quantidade de instruções, com teto por chamada e parada em exceção.
- [x] Testar uma sequência de BIOS sintética com aritmética, branch delay slot e exceção BREAK.
- [x] Registrar no Android Logcat PC, opcode, estado de delay slot e registradores COP0 quando um lote de execução encontra uma exceção.
- [x] Preservar e registrar a janela circular das últimas 16 instruções executadas para contextualizar branches, loops e a primeira exceção.
- [x] Executar automaticamente um lote diagnóstico limitado após carregar a BIOS na sessão Android, a partir do vetor de reset e fora da thread de UI.
- [ ] Validar a sequência inicial de uma BIOS real em aparelho Android.
- [x] Implementar a primeira expansão MMI0/MMI1 com PADDW, PSUBW, PCGTW, PMAXW, PADDSW, PSUBSW, PCEQW e PMINW em quatro lanes de 32 bits, incluindo saturação e testes nas duas metades de 128 bits.
- [x] Adicionar caminhos NEON AArch64 para MMI0 PADDW/PSUBW/PCGTW/PMAXW/PADDSW/PSUBSW e MMI1 PCEQW/PMINW; preservar a implementação escalar para hosts não ARM64 e como referência de comportamento.
- [x] Completar a primeira faixa MMI0 de halfword/byte: PADDH, PSUBH, PCGTH, PMAXH, PADDB, PSUBB e PCGTB, com vetorização NEON AArch64 e fallback escalar coberto por testes.
- [x] Completar saturação signed MMI0 com PADDSH/PSUBSH e PADDSB/PSUBSB, usando NEON AArch64 e fallback escalar com testes de limites.
- [x] Implementar PEXTLW/PEXTLH/PEXTLB, PPACW/PPACH/PPACB e conversões PEXT5/PPAC5, com testes de ordem das lanes e round-trip de cor 5:5:5:1.
- [x] Expandir MMI1 para PABSW/PABSH, PCEQH/PMINH/PCEQB e PADDUH/PSUBUH/PADDUB/PSUBUB, incluindo NEON AArch64, fallback escalar e testes de saturação/underflow.
- [x] Implementar MMI2 PAND/PXOR e MMI3 POR/PNOR em 128 bits, com NEON AArch64, fallback escalar e testes nas duas metades do GPR.
- [x] Implementar PMFHI/PMFLO e PMTHI/PMTLO com transferência integral de 128 bits e testes de preservação das metades alta/baixa.
- [x] Ampliar as permutações MMI2/MMI3 com PINTH, PCPYLD, PEXEH, PREVH, PEXEW, PROT3W, PINTEH, PCPYUD, PEXCH, PCPYH e PEXCW; cobrir lanes e alias de registradores com testes.
- [x] Implementar PSLLVW/PSRLVW (MMI2) e PSRAVW (MMI3), usando as lanes pares de 32 bits e a extensão de sinal para os dois destinos de 64 bits, com casos de overflow e shift aritmético nos testes.
- [x] Implementar PMULTW/PDIVW (MMI2) e PMULTUW/PDIVUW (MMI3), incluindo HI/LO de 128 bits, overflow INT_MIN/-1 e divisão por zero; validar produtos, quocientes e restos nas duas lanes.
- [x] Implementar PMULTH e PDIVBW (MMI2), com distribuição dos oito produtos signed halfword, divisão das quatro words por Rt.halfword[0], HI/LO e regras de divisor zero; cobrir todas as lanes em testes.
- [x] Implementar PMADDUW (MMI3), acumulando produtos unsigned nas duas lanes 64-bit, atualizando HI/LO com sign-extension dos halves e preservando o comportamento quando Rd é zero.
- [x] Implementar PMADDW/PMSUBW (MMI2), com acumulador HI/LO de duas lanes, resultados intercalados em Rd e correção específica do primeiro lane do PMADDW observada no R5900.
- [x] Implementar PMADDH/PMSUBH (MMI2), acumulando oito produtos signed halfword em HI/LO e retornando as lanes selecionadas em Rd; testar wrap de 32 bits e lane ordering.
- [x] Implementar PHMADH/PHMSBH (MMI2), operações pairwise em halfword com os dois produtos por par escritos em HI/LO e cobertura do segundo word invertido observado em PHMSBH.
- [x] Completar mais dois opcodes MMI1: PADSBH (subtração nas quatro halfwords inferiores e soma nas quatro superiores) e PSUBUW (subtração unsigned saturada em quatro words), com caminhos NEON e escalar.
- [x] Implementar PEXTUW/PEXTUH/PEXTUB (MMI1), intercalando as lanes superiores de Rt e Rs em words, halfwords e bytes; testar ordem das lanes e alias de Rd.
- [x] Integrar o registrador SA do R5900, MFSA/MTSA/MTSAB/MTSAH e QFSRV; testar deslocamentos por 0, 64, 96 bits e a montagem da janela de 128 bits sem shifts indefinidos.
- [x] Implementar PLZCW na tabela MMI primária, contando os bits iniciais iguais ao sinal nas duas words inferiores e preservando o restante do registrador destino.
- [x] Implementar MADD/MADDU no grupo SPECIAL do R5900, com produtos signed/unsigned, acumulação HI/LO modular e preservação da lane GPR superior.
- [x] Implementar PMFHL.LW/UW/SLW/LH/SH e PMTHL.LW, incluindo saturação signed e preservação das lanes HI/LO não selecionadas.
- [x] Implementar os shifts vetoriais primários PSLLH/PSRLH/PSRAH e PSLLW/PSRLW/PSRAW, com fallback escalar portátil e testes dos limites de deslocamento.
- [ ] Completar a cobertura de instruções do interpretador EE (MMI, COP1 e COP2 ainda parciais), priorizando a execução real da BIOS antes de JIT.
- [x] Medir blocos básicos concluídos no runner e expor os candidatos quentes no diagnóstico Android, preservando blocos que atravessam lotes de execução.
- [x] Implementar branch delay, exceções iniciais e loads/stores escalares no subconjunto atual.
- [ ] Completar exceções ERL, demais fontes de interrupção e instruções de memória especiais e comportamento completo de loads/stores.
- [x] Integrar avanço provisório de ciclos ao runner e registrar o banco RCNT0–3.
- [ ] Substituir HBlank sintético de 18.800 ciclos por eventos reais do GS, implementar gates e encaminhar IRQs dos timers.
- [ ] Criar testes de instruções e programas de teste controlados.
- [ ] Iniciar a BIOS pelo endereço de reset e executar um trecho verificável do código.

Critério de saída: interpretador EE validado por testes determinísticos, com execução controlada da sequência inicial da BIOS.

## M3 — IOP, VUs e comunicação entre processadores
- [x] Catalogar os endereços/valores documentados dos registradores IOP, timers e canais DMA IOP 0–12 (sem implementar ainda a semântica dos dispositivos).
- [x] Implementar RAM IOP de 2 MiB e mapear a janela física EE de 8 MiB (0x1C000000–0x1C7FFFFF) com quatro espelhos para o mesmo armazenamento; compartilhar a ROM0 com o EE.
- [x] Criar o primeiro interpretador R3000A/IOP: subconjunto inteiro MIPS-I, HI/LO, CP0 MFC0/MTC0/RFE, loads/stores byte/halfword/word, LWL/LWR/SWL/SWR, branch delay, load delay e exceções síncronas básicas.
- [x] Criar um barramento IOP separado para RAM/ROM0 e integrar o interpretador R3000A a ele, com DBE preciso para endereços ainda não mapeados.
- [x] Compartilhar a página de hardware 3 entre os barramentos EE e IOP, incluindo readbacks de TOOL board ID/config switches e testes cruzados de leitura/escrita.
- [x] Implementar o controlador IOP I_STAT/I_MASK/I_CTRL, latch e acknowledge W0C, gate global com leitura destrutiva, linha Cause.IP2 e exceção de interrupção no R3000A, incluindo interrupção em branch delay slot.
- [x] Implementar os seis timers IOP com COUNT/MODE/TARGET, largura 16/32 bits, prescalers, flags compare/overflow, zero-return, one-shot/repeat e encaminhamento às fontes I_STAT 4–6 e 14–16.
- [x] Expor avanço explícito por ciclos de sistema e pulsos externos, sem inventar pixel clock/HBlank na ausência do GS.
- [x] Integrar o domínio de clock 8:1 EE:IOP ao runner, preservar a fração entre lotes e avançar os timers IOP automaticamente; manter a contagem EE por instrução como aproximação explicitamente documentada.
- [x] Escalonar a CPU IOP junto ao EE com um passo R3000A por ciclo IOP entregue pelo divisor; avançar timers antes do passo, amostrar IRQ na fronteira do ciclo e expor contagem de instruções/exceções no resultado do runner.
- [ ] Substituir o custo provisório de 1 ciclo EE por instrução e 1 passo R3000A por ciclo IOP por custos reais de instruções/stalls; integrar pulsos reais do GS (gate, pixel clock e HBlank) e conectar DMA/CDVD/SIO/SPU/SIF ao INTC.
- [ ] Implementar VU0/VU1, microprogramas e estado vetorial.
- [ ] Implementar VIF0/VIF1 e GIF.
- [x] Implementar a primeira camada compartilhada do SIF: mailboxes MSCOM/SMCOM e flags MSFLAG/SMFLAG, com permissões por processador, acknowledge por máscara e reset integrado.
- [x] Criar FIFOs circulares independentes de 128 palavras para SIF0 (IOP → EE) e SIF1 (EE → IOP), com transferência parcial, backpressure, wrap circular, isolamento entre filas e reset.
- [x] Integrar o canal EE D6 (SIF1) em modo normal à FIFO SIF1: leitura de QWs da RAM EE, serialização little-endian em quatro palavras, avanço de MADR/QWC, conclusão/CIS, erro BEIS para fonte inválida e stall/retomada sem consumir dados quando a FIFO está cheia.
- [x] Integrar o canal EE D5 (SIF0) em modo normal à FIFO SIF0: consumir quatro palavras por QW, gravar na RAM/scratchpad EE, atualizar MADR/QWC, concluir com CIS, preservar a FIFO em destino inválido com BEIS e aguardar/retomar quando a FIFO ainda não contém um QW completo.
- [x] Implementar a primeira transferência IOP DMA9/SIF0: descritor de RAM IOP, quadword de tag, payload em palavras, atualização TADR/MADR, padding SIF0, backpressure e conclusão/IRQ.
- [x] Implementar a primeira transferência IOP DMA10/SIF1: tag de quatro palavras, cópia retomável do payload para RAM IOP, validação de destino e conclusão/IRQ.
- [x] Implementar DICR/DICR2 com master flag de borda, W1C, IRQ de tag e DMACINTEN (`0x1F80157C`), separando o master flag da entrega de IRQ3 e respeitando as máscaras de canal.
- [x] Validar em CI a pausa e retomada ponta a ponta IOP DMA9 → FIFO SIF0 → EE D5 com payload maior que a FIFO, sem perda ou duplicação.
- [x] Validar em CI o gate D_CTRL.STD=SIF1 para normal/REFS, bloqueio por janela da FIFO em D_STADR, latch SIS, máscara SIM e retomada automática.
- [x] Validar ponta a ponta EE D6 → FIFO SIF1 → IOP DMA10 com 132 palavras, backpressure e retomada sem perda/duplicação.
- [x] Mapear SIF_BD6 (0x1000F260/0x1D000060) como registrador compartilhado opaco, sem atribuir semântica não confirmada; cobrir leitura, escrita e reset pelas duas vistas.
- [x] Implementar SIF2 normal bidirecional pela FIFO de 128 palavras: EE D7 (DIR/QWC) ↔ IOP D2 (DR/CHCR/BCR), gate DPCR bit 11, busy bits 7/15, backpressure e conclusão CIS/DICR; modos especiais, PS1/PGIF e temporização calibrada permanecem pendentes.
- [x] Limitar o orçamento conjunto de IOP DMA9/DMA10 a quatro palavras por ciclo e alternar a prioridade inicial por ciclo; cobrir a concorrência com teste determinístico.
- [x] Unificar D7 e DMA IOP na mesma fronteira de ciclo IOP do divisor 8:1, com ordem determinística D7 → timers/DMA IOP.
- [ ] Completar integração PS1/PGIF e modos especiais do SIF2, estados de erro adicionais, temporização calibrada e arbitragem global EE/IOP.
- [x] Validar DMA9/DMA10 → I_STAT IRQ3 → exceção CP0 do R3000A; testar gates de DICR/DICR2, DMACINTEN, IRQ de tag, W1C e acknowledge de I_STAT independente dos flags do DMAC.
- [ ] Validar sincronização entre EE, IOP, VUs e dispositivos.

## M4 — Vídeo, áudio e mídia
- [x] Implementar as quatro leituras/escritas de profundidade na memória local do GS do motor original (PSMZ32, PSMZ24, PSMZ16 e PSMZ16S), incluindo XOR de bloco Z e preservação de bits não pertencentes ao pixel; testes próprios validam os aliases com os formatos de cor.
  **Limite:** esta camada está no motor original testado em host; ainda não substitui a memória GS do backend Android ativo.
- [ ] Completar o conjunto de registradores e o caminho de comandos do GS; os uploads host→local PSMCT32/PSMCT24/PSMCT16/PSMCT16S e PSMT4/8 por GIF IMAGE e HWREG têm cobertura determinística, mas ainda não existe rasterizador.
- [ ] Criar backend gráfico Android próprio, inicialmente com caminho de diagnóstico.
- [ ] Implementar SPU2, mixagem e saída Android.
- [ ] Implementar leitura de mídia CD/DVD através de URIs concedidas pelo usuário.
- [ ] Validar BIOS, OSD e primeiro frame sem iniciar jogo.

## M5 — Sessão jogável
- [ ] Implementar controles virtuais e gamepads físicos.
- [ ] Implementar cartões de memória e persistência.
- [ ] Implementar save states depois de o estado de todos os dispositivos estar serializável.
- [ ] Implementar biblioteca, metadados e configurações por jogo.
- [ ] Executar jogos de teste legalmente fornecidos pelo usuário.

## M6 — Desempenho e estabilidade Android
- [ ] Implementar JIT ARM64 próprio ou adaptar soluções estudadas com proveniência e licença registradas.
- [ ] Medir EE, IOP, VUs, GS e áudio separadamente.
- [ ] Implementar escala de resolução e perfis por dispositivo/jogo.
- [ ] Responder a pressão de memória, aquecimento e perda de foco.
- [ ] Executar testes prolongados e regressões de compatibilidade.

## M7 — Primeira versão pública
- [ ] Matriz de compatibilidade documentada.
- [ ] Avisos de terceiros e auditoria de licenças concluídos.
- [ ] Fluxo de configuração da BIOS claro.
- [ ] Testes de regressão e APK assinado.
- [ ] Notas de versão descrevendo somente recursos realmente testados.

## Fora do escopo

Versões para Windows, Linux, macOS, iOS ou outras plataformas não fazem parte do projeto.


## GIF — estado de implementação
- [x] Decodificar descritores REGLIST e encaminhar escritas de registradores GS pelos caminhos Path 2 e Path 3, com cobertura unitária e integração DMAC→GIF→GS.
- [x] Encaminhar payloads IMAGE/IMAGE2 Path 2/Path 3 para transferências host→local PSMCT32, incluindo BITBLTBUF, TRXPOS, TRXREG, TRXDIR, empacotamento de QWs e mapeamento local swizzled por página/bloco/coluna.
- [x] Implementar transferências host→local PSMCT16, com páginas 64×64, blocos 16×8, armazenamento de dois pixels por palavra de 32 bits e regressão de limites de página/VRAM.
- [x] Integrar PSMCT16S a GIF IMAGE/IMAGE2 com a permutação de blocos própria e validar a leitura subsequente pela CLUT CSM2 CPSM16S.
- [x] Implementar transferências host→local PSMCT24: fluxo RGB de 24 bits contínuo entre QWs, endereçamento swizzled compartilhado com PSMCT32 e preservação do byte superior da VRAM.
- [x] Armazenar índices PSMT8 em transferências GIF IMAGE/IMAGE2, com páginas de 128×64, blocos de 16×16, bytes swizzled e wrap de VRAM. O núcleo já resolve os índices via CLUT CSM2 e TEXA; a amostragem ainda não alimenta um rasterizador.
- [x] Armazenar índices PSMT4 em transferências GIF IMAGE/IMAGE2, com páginas de 128×128, blocos de 32×16, empacotamento de dois índices por byte, swizzle de nibbles, preservação da meia-palavra adjacente e wrap de VRAM. O núcleo já resolve os índices via CLUT CSM2 e TEXA; a amostragem ainda não alimenta um rasterizador.
- [x] Implementar carregamento CSM2 da CLUT por TEX0/TEX2/TEXCLUT: linhas horizontais com 256 entradas PSMT8 ou 16 PSMT4; suporte a CPSM PSMCT32/24/16/16S; CSA de quatro bits para PSMCT32/24 e cinco para PSMCT16/16S; armazenamento de 1024 entradas sem wrap, suficiente para a faixa 496..751 de PSMT8 com CSA=31; política CLD com atualização transacional dos caches CBP0/CBP1.
- [x] Conectar a leitura de índices PSMT8/PSMT4/PSMT8H/PSMT4HL/PSMT4HH à CLUT CSM2 CPSM16/16S/32/24. PSMCT16 usa a seleção linear por CSA; PSMCT32/24 aplicam o swizzle GS por grupos de 16 e o clamp do endereço inicial no caminho PSMT8.
- [x] Expandir entradas CLUT CPSM16/16S com TEXA (TA0, TA1 e AEM) e preservar RGBA nativo de CPSM32. O caminho de compatibilidade CPSM24 CSM2 preserva a palavra de 32 bits carregada, inclusive o byte superior; a consulta retorna RGBA8888 pelo EE bus, mas ainda não alimenta um rasterizador.
- [x] Implementar endereçamento próprio PSMCT16S, com tabela separada de blocos, leitura CSM2, seleção por CSA e expansão TEXA compartilhada com PSMCT16.
- [x] Implementar carregamento CSM1 a partir do bloco CBP, sem TEXCLUT, usando as permutações T16I4/T16I8 para CPSM16/16S e T32I4/T32I8 para CPSM32/24; aplicar CSA e a política CLD transacional.
- [x] Implementar escrita host→local GIF IMAGE para PSMT8H/PSMT4HL/PSMT4HH, preservando bits adjacentes dos pixels PSMCT32 e permitindo resolução pela CLUT CSM2.
- [x] Implementar escrita host→local pelo registrador HWREG em GIF PACKED/A+D, compartilhando o caminho tipado de PSMCT32/24/16/16S e PSMT8/4 com IMAGE/IMAGE2; validar PSMCT16S por CLUT CSM2.
- [x] Implementar a primeira fatia de transferências local→local TRXDIR=2 para cópia sem conversão entre formatos iguais (PSMCT32/24/16/16S e PSMT8/4/8H/4HL/4HH), respeitando a ordem DIR de TRXPOS e validando cópia PSMCT32 com regiões sobrepostas.
- [x] Criar o fluxo-base de leitura GS local→host (`TRXDIR=1`) que empacota pixels em quadwords para a futura rota VIF1/FDR; validar PSMCT32 e PSMCT24, incluindo um pixel de 24 bits que atravessa a fronteira entre dois QWs.
- [x] Integrar a rota VIF1/FDR + DMAC D1 em modo normal, transferindo quadwords do GS para RAM EE. Implementar FIFO reverso circular real de 16 QWs, FDR selecionado por software, BUSDIR e FQC pela ocupação efetiva; modos encadeado/interleave e comandos VIF ainda não fazem parte desta etapa.
- [x] Validar readback PSMCT16 e PSMCT16S pelo fluxo VIF1/FDR + DMAC D1, incluindo escrita de destino na RAM EE e na scratchpad de 16 KiB.
- [x] Validar readback de índices PSMT8, PSMT4, PSMT8H, PSMT4HL e PSMT4HH pela rota VIF1/FDR + DMAC D1, incluindo a ordem dos bytes/nibbles e os campos altos preservados na RAM EE.
- [x] Validar wrap circular de destino SPR no canal D1 ao cruzar o limite de 16 KiB da scratchpad.
- [x] Rejeitar destino D1 fora dos 32 MiB de RAM antes de retirar dados da FIFO VIF1; testar BEIS e preservação do FQC.
- [x] Implementar a primeira fatia de D1 em destination-chain: ler descritores fornecidos pelo fluxo VIF1, aceitar CNT/CNTS/END, endereçar payloads por ADDR/SPR, atualizar MADR/QWC/CHCR.TAG e encerrar por END ou TIE+IRQ; validar cadeia com três blocos, rejeição dos IDs de source-chain e parada após o payload de uma tag com IRQ.
- [x] Validar que D1 destination-chain transfere o QWC inicial programado em MADR antes de ler a primeira tag fornecida pela VIF1.
- [x] Validar destinos de cadeia: rejeição de RAM fora dos 32 MiB sem consumir o payload pendente e wrap circular do SPR ao atravessar 16 KiB.
- [x] Validar rejeição de endereço de destino desalinhado em D1 destination-chain, preservando o payload, MADR e QWC pendentes.
- [x] Validar que tag com IRQ não encerra D1 destination-chain sem CHCR.TIE: a cadeia continua e só termina na tag END seguinte.
- [x] Validar stall/retomada no D1 destination-chain quando a FIFO reversa se esgota antes do QWC: preservar STR, MADR e QWC e continuar quando a fonte GS fornece o QW restante.
- [ ] Completar D1 destination-chain com IRQ por tag, temporalização e casos de retomada confirmados por traços; implementar MFIFO/interleave separadamente. TTE de source-chain não se aplica ao modo de destino.
- [ ] Implementar DMA D1 encadeado, validar CSM1 com capturas/traços reais, conversões entre formatos e temporização real. O rasterizador de texturas ainda não está implementado.

## DMAC — estado de implementação
- [x] Implementar DMAC canal 2 (GIF) nos modos normal e encadeado EE→GIF, com Path 3, avanço MADR/QWC, tags REFE/CNT/NEXT/REF/REFS/CALL/RET/END, pilha ASR0/ASR1, CHCR.TAG, TIE+IRQ, bloqueio master, arbitragem/FIFO e gate inicial STADR para REFS.
- [x] Implementar DMAC encadeado do canal GIF (D2) com REFE/CNT/NEXT/REF/REFS/CALL/RET/END, atualização de TADR/MADR, pilha ASR0/ASR1, CHCR.TAG e interrupção TIE+IRQ.
- [x] Validar CALL/RET aninhado em dois níveis, confirmando retorno por ASR1 e ASR0, restauração de ASP e conclusão sem BEIS.
- [x] Implementar bloqueio inicial de REFS pelo destino GIF/STADR, com retomada quando STADR é atualizado e testes de regressão.
- [x] Suportar origem SPR do canal GIF em tags encadeadas, incluindo leitura QW na scratchpad de 16 KiB e wrap circular de MADR.
- [x] Normalizar endereços DMA EE pelo mask físico de 29 bits depois de tratar o seletor SPR; validar alias de endereço em teste.
- [ ] Implementar TTE quando a integração VIF1 existir; manter interleave/MFIFO, timing real de stall e demais canais pendentes.
- [x] Encaminhar IRQ do DMAC por seu sinal de CPU/COP0 próprio, sem misturá-lo às fontes INTC; reconhecer máscara CIS e BEIS, DMAE e master enable.
- [x] Integrar D_PCR.CPCOND com a condição COP0 CPCOND0 e as instruções BC0F/BC0T/BC0FL/BC0TL, calculando a condição a partir dos canais selecionados e dos flags CIS, com testes de branch delay, branch-likely e W1C.
- [x] Compartilhar a decisão booleana BC0 entre runtime Android e interpretador próprio; o agendamento do branch e annul de delay slot continuam no executor do backend.
- [ ] Completar TTE no caminho VIF1, temporização/arbitragem entre canais, interleave e MFIFO.

- [x] Implementar a primeira fatia EE D5/SIF0 destination-chain: tags CNT/CNTS/END, transferência de QWs, conclusão END/TIE+IRQ e retomada após FIFO underflow.
- [x] Cobrir os seis IDs tratados pelo source-chain D6 (REFE/CNT/NEXT/REF/REFS/END) e fixar CALL/RET no fallback de encerramento observado no PCSX2.
- [ ] Completar efeitos colaterais verificados de SIF_CTRL, modos especiais/PGIF SIF2, arbitragem e temporização real.

- [x] Implementar e cobrir EE D6/SIF1 source-chain: REFE/CNT/NEXT/REF/REFS/END, atualização de TADR/MADR, TTE, TIE+IRQ, REFS/D_STADR e backpressure com retomada; testar também a entrega de um pacote à IOP DMA10.
- [x] Validar REFS/D_STADR e a semântica de fim para IDs CALL/RET não tratados pelo helper SIF1 do PCSX2.
- [ ] Completar PGIF/modos especiais SIF2, arbitragem global EE↔IOP e temporização real do SIF.

- [x] Cobrir ponta a ponta IOP DMA9 → FIFO SIF0 → EE D5 → RAM EE com descritor em RAM IOP, tag END, dois QWs de payload e IRQ DMA9.
- [ ] Expandir o teste integrado para retomada por backpressure entre os processadores e validar arbitragem/ciclos reais.


## M9 — Integração verificável do núcleo próprio
- [x] Cobrir o ciclo de vida host de `Ps2System` com BIOS sintética e execução R5900 + COP0 em um único estado.
- [x] Ligar `droids2-original` à única `libdroids2-core.so`, exportar a ponte JNI própria e disponibilizar diagnóstico de BIOS/instruções com bloqueio explícito quando a VM de jogo estiver ativa.
- [ ] Substituir chamadas individuais do EE na sessão de jogo, preservando um único estado de CPU/COP0/memória; o diagnóstico ainda não é backend de gameplay.
- [ ] Comparar traços e efeitos colaterais do EE próprio com snapshots de referência em instruções e sequências de BIOS.
- [ ] Integrar o EE próprio à sessão Android sem manter a VM upstream ativa em paralelo; ainda depende da migração do caminho MMIO, DMA, GS, IOP e dispositivos.

## M8 — Consolidação do núcleo upstream Android/ARM64
- [x] Fixar o submódulo ARMSX2 em uma revisão upstream imutável e atualizada.
- [x] Usar a configuração CMake Android/ARM64 upstream como base da compilação nativa.
- [x] Configurar o único artefato selecionado pelo Gradle como `libdroids2-core.so`; não selecionar o target upstream `emucore`.
- [x] Preservar o código original Droidsx2 no target interno `droids2-original` e manter os testes host ligados a ele.
- [x] Preparar automaticamente as dependências ausentes do Shaderc usando o script oficial e as revisões do `DEPS`.
- [ ] Confirmar build Android Debug/Release ARM64 com o núcleo upstream no CI (a configuração e a ligação ainda não passaram por CI completo).
- [x] Integrar `native-lib.cpp`, `remote_play.cpp` e `remote_play_upnp.cpp` dentro do único alvo `droids2-core`, sem selecionar `emucore`.
- [x] Migrar `NativeSession` para o worker `VMManager` upstream e conectar o ciclo de vida da `Surface` Android.
- [ ] Conectar callbacks de áudio, rumble, pause state e controles do host à interface Droidsx2.
- [ ] Iniciar a BIOS real sem mídia, apresentar o primeiro frame do GS e validar áudio/entrada em aparelho ARM64.
- [ ] Executar testes de regressão do núcleo upstream e do código original preservado.

Critério de saída: o Droidsx2 executa a VM upstream através da sua própria JNI e interface, sem uma segunda biblioteca de núcleo, mantendo o conjunto original de implementações e testes no repositório.