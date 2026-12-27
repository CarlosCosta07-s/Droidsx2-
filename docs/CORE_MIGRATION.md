# Migração para o núcleo próprio Droidsx2

## Objetivo

Substituir progressivamente o núcleo de execução ARMSX2/PCSX2 atualmente usado pelo APK por implementações próprias do Droidsx2. O resultado deve ser um único núcleo Droidsx2, uma única sessão PS2 e uma única fonte ativa de estado de hardware.

A compatibilidade é definida pelo comportamento visível ao software de PS2: mesmos valores de registradores e tabelas, mesma ordem de efeitos na memória, mesmos resultados aritméticos/vetoriais, exceções e interrupções corretas, mesmas transferências, pixels/texturas equivalentes, áudio e resultados de leitura de mídia. O algoritmo interno pode ser diferente.

## Estado inicial confirmado

- Backend ativo do APK: droids2-core compila o host Android de ARMSX2 e liga o target PCSX2 em app/src/main/cpp/droids2_upstream_attach.cmake.
- Host Android: NativeApp e NativeSession preparam BIOS/dados, ciclo de vida, superfície, entrada e chamam a VM upstream.
- Núcleo próprio: app/src/main/cpp/core é compilado como `droids2-original` e agora também é ligado estaticamente à mesma `libdroids2-core.so`. A ponte JNI permite executar BIOS + instruções em modo diagnóstico exclusivo, somente quando NativeApp confirma que a VM de jogo está parada. Isso não substitui o backend de jogo nem inicia jogos ainda.
- Módulos próprios existentes incluem memória EE/IOP, TLB/COP0, barramentos, interpretadores EE/IOP, timers, INTC, DMAC/SIF, GIF, GS local memory e CLUT.
- hardware_data.hpp centraliza dados factuais de hardware. docs/ARMSX2_DATA_CATALOG.md mantém referências e proveniência das tabelas.
- Revisão fixada do backend em uso: ARMSX2/ARMSX2 commit e101b7feae6c0b0b55b8ef7121986691591e66af. O comportamento PCCR/PCR é consultado em `pcsx2/COP0.cpp` (`PERF_ShouldCountEvent`, `COP0_UpdatePCCR`) e nos campos de `PERFregs` de `pcsx2/R5900.h`. Essa revisão é uma referência de comportamento e histórico, não o destino final do produto.
- A função de memória de profundidade do GS adicionada em f45c65f permanece no motor próprio e nos testes host; ainda não está ligada ao renderer ativo.

## Invariantes de compatibilidade

1. **Valores factuais:** manter endereços, tamanhos, offsets, máscaras, reset values, enums e codificações de comandos. Uma alteração só ocorre quando houver evidência técnica documentada.
2. **Estado da máquina:** preservar larguras de registradores, lanes, endianness, alinhamento, aliases, wrap, modos de exceção, delay slots, prioridades e regras de reset.
3. **Efeitos colaterais:** a igualdade deve incluir escritas de memória/MMIO, flags, interrupções, consumo/produção de FIFO e progressão de ciclos; comparar somente o valor final de um registrador é insuficiente.
4. **Saída audiovisual:** comparar buffers de pixels/formatos GS e PCM SPU2 com tolerâncias apenas quando o hardware ou o caminho de saída justificar arredondamento.
5. **Disco e saves:** preservar respostas de setores, comandos, descritores e estado observável dos dispositivos.
6. **Licenças e procedência:** implementar algoritmos de forma independente. Dados factuais não tornam código de terceiros livre de licença; qualquer código reutilizado deve preservar seus notices e ser inventariado.

## Processo para cada função substituída

Cada função ou unidade pequena passa pelo mesmo ciclo:

1. Mapear assinatura, chamadores, estado lido/escrito, sincronização, threads e dependências.
2. Descrever o contrato de hardware: entradas, saídas, exceções, máscaras, efeitos laterais e timing.
3. Criar vetores de teste e snapshots de referência a partir de comportamento verificável do backend atual e/ou especificações de hardware.
4. Implementar a função no módulo próprio Droidsx2, usando os dados/tabelas catalogados e sem copiar o corpo upstream.
5. Executar testes unitários, testes de integração e comparação diferencial. Em caso de divergência, não trocar o caminho ativo.
6. Ligar a implementação própria na fronteira real de droids2-core; a mesma operação não pode atualizar dois estados de hardware independentes.
7. Executar CI Android e validar no aparelho. Só depois marcar a unidade como substituída e remover o uso upstream correspondente.

Uma função só conta como **substituída** quando é chamada pelo caminho de jogo do APK. Estar em core/, compilar ou passar em testes host, isoladamente, significa apenas que a implementação existe.

## Ordem de migração

### Etapa 0 — Contratos, dados e observabilidade

- [x] Fixar a revisão do backend atual usada para comparação.
- [x] Consolidar dados factuais de hardware em tabelas tipadas locais e documentar sua origem.
- [x] Definir processo de substituição por função com testes de paridade e integração obrigatória no APK.
- [ ] Criar uma matriz completa de subsistemas, funções, dependências, cobertura de teste e estado de integração.
- [ ] Criar uma forma repetível de capturar traces/snapshots de execução no backend atual para as unidades que serão substituídas.

### Etapa 1 — Emotion Engine (EE/R5900)

Prioridade inicial: estado da CPU, decodificação/execução, memória, TLB, COP0, exceções, interrupções e relógio. O Droidsx2 já possui uma base própria, mas o interpretador ainda é parcial e não executa a sessão real do APK.

- [x] Adicionar teste de integração host do `Ps2System`: carregar BIOS sintética, executar quatro instruções desde o vetor de reset, verificar estado GPR/COP0 compartilhado, trace, limites de execução, falha de inicialização e encerramento.
- [x] Ligar o núcleo próprio à única biblioteca Android `droids2-core` com PIC e JNI de diagnóstico; bloquear a operação quando a VM upstream estiver ativa e liberar o estado ao final.
- [x] Estado inicial R5900, interpretador parcial e barramento EE próprio.
- [x] Preservar a regra de destino nulo de MFC0: leituras para `$zero` não atualizam registradores normais/PCRs, mas `MFC0 Count` ainda materializa o contador.
- [x] Tratar `MFC0/MTC0 rd=24` como no-op de compatibilidade: preservar Rt e não criar estado gravável para o registrador de depuração.
- [x] Materializar os contadores de desempenho por diferença de ciclos em leituras/escritas arquiteturais e nas transições EXL/ERL; aplicar o incremento mínimo somente quando a diferença real for zero, sem somar um ciclo extra a cada tick do scheduler.
- [x] Implementar `PCCR/PCR0/PCR1` do EE: seletores MFC0/MTC0, CTE, filtros KSU/EXL/ERL, eventos que a referência contabiliza como ciclos, atualização mínima de um ciclo e wrap de 32 bits. Os demais eventos continuam sem contagem e overflow não gera exceção, conforme o comportamento efetivamente implementado pela referência fixada; o relógio continua provisório (um ciclo por passo).
- [x] Ao entrar em uma exceção normal, substituir `Cause` pelo novo código; na entrada de interrupção, gravar somente as linhas IP fornecidas pelo evento atual (INTC/DMAC ou timer), sem carregar bits IP antigos. A mesma atribuição de 16 bits baixos limpa `Cause.CE` na exceção Coprocessor Unusable, como na revisão fixada. A arbitragem também respeita a ordem observada: INTC/DMAC primeiro e timer depois, com entrada aninhada se ambos vencerem no mesmo teste de evento.
- [x] Implementar escrita de `MTC0 Config` no COP0 próprio: preservar os bits graváveis, limpar a faixa somente-leitura `0xFC0` e forçar o padrão fixo `0x440`, com testes para valores de entrada extremos e arbitrários.
- [x] Preparar o COP0 próprio para usar os bancos de registradores/performance e os ciclos pertencentes à CPU hospedeira, sem criar um segundo estado; teste nativo confirma leitura/escrita diretamente sobre o mesmo armazenamento.
- [x] Ligar MFC0/MTC0 do runtime Android ao `EeCop0` por uma ponte de estado externo; `COP0_UpdatePCCR` também passa pela implementação Droidsx2, sem manter uma cópia de registradores ou contadores. Esta substituição fica condicionada à CI Android e a testes no caminho de jogo.
- [x] Migrar TLBR/TLBP do runtime Android para o EeCop0. A leitura/probe recebe as 48 entradas efetivas do backend a cada instrução, sem usar o array interno de testes nem manter um segundo banco permanente de TLB.
- [x] Migrar a normalização dos modos C de EntryLo para o Droidsx2 na fronteira WriteTLB; a publicação das entradas, CacheTLBEntry, MapTLB, UnmapTLB e invalidação de código seguem no host.
- [x] Migrar também a captura do snapshot PageMask/EntryHi/EntryLo e a normalização em `EeCop0::prepareTlbWriteEntry`; o host continua publicando a entrada e invalidando o JIT.
- [x] Migrar a transição de estado do `ERET` no runtime Android para `EeCop0::returnFromException`, preservando no host `cpuUpdateOperationMode`, `cpuTestIntsAfterStatusChange` e `intSetBranch`.
- [x] Migrar `EI/DI` do runtime Android para o `EeCop0`, mantendo a regra de privilégio e a ordem de rechecagem: `EI` só chama `cpuTestIntsAfterStatusChange` quando a instrução é autorizada; `DI` não agenda uma checagem adicional.
- [ ] Validar no APK Android e em aparelho ARM64 o caminho de `ERET` migrado.
- [ ] Validar no APK Android e em aparelho ARM64 os caminhos `EI/DI` migrados.
- [x] Implementar no `EeTlb` o plano de mapeamento e consumi-lo no runtime Android em `MapTLB/UnmapTLB`: faixas de 4 KiB por EntryLo válido e SPR contíguo de 16 KiB; publicação VTLB e invalidação JIT continuam nos callbacks do host.
- [x] Mover a expansão de cada faixa para operações individuais de página em `EeTlb::visitMappingOperations`; o host recebe endereços já calculados e continua responsável por publicar/remover páginas VTLB, mapear SPR e invalidar o JIT.
- [x] Migrar o cálculo de `CacheTLBEntry` para `EeTlb::buildCachePlan` e a inserção/remoção/compactação da tabela de fastmem para `EeTlbFastmemTable`, operando diretamente nos arrays autoritativos do host.
- [x] Migrar também a chave PFN/PageMask usada na remoção de registros fastmem (`UnmapTLB`); o host mantém apenas a estrutura de armazenamento, que é passada por ponteiros sem criar uma segunda tabela.
- [x] Migrar o reset de `cachedTlbs.count` em `RestoreTLBMappings` para `EeTlbFastmemTable::reset`; a rotina zera somente o contador, preserva os arrays e mantém a ordem original antes de `UnmapTLB` e do recache.
- [x] Unificar no `EeCop0::prepareTlbWrite` a seleção/validação do índice de `TLBWI/TLBWR` e a captura/normalização dos quatro registradores; a entrada preparada é passada uma única vez à publicação do host. `UnmapTLB`, atualização da tabela ativa, cache fastmem, VTLB e invalidação JIT continuam no host.
- [x] Migrar a coordenação de `RestoreTLBMappings` para `EeTlb::visitRestoreOperations`: primeiro remove todos os slots alterados, depois reconstrói os registros de cache de todos os slots e por último republica os slots alterados. O host ainda fornece a comparação autoritativa de cada entrada e executa os efeitos VTLB/JIT/fastmem.
- [x] Migrar o cálculo puro de `CPCOND0` para `EeDmac::evaluateCop0Condition0`; o runtime Android fornece snapshots CIS/CPC da DMAC hospedeira e não mantém estado duplicado.
- [x] Migrar a decisão booleana de BC0F/BC0T/BC0FL/BC0TL para `EeInterpreter::shouldTakeCop0Branch`; o host ainda controla a emissão do branch e o tratamento de delay slot.
- [x] Migrar a elegibilidade pura de interrupções INTC/DMAC (`cpuIntsEnabled`) para `EeCop0::externalInterruptsEnabledForStatus`, passando o snapshot atual de Status e a máscara da fonte; o host continua responsável pela temporização do evento, callbacks de dispositivos e despacho da exceção.
- [x] Migrar os predicados puros de causa pendente INTC (`STAT & MASK`) e DMAC (`STAT & MASK` ou BEIS) para `EeIntc`/`EeDmac`; o runtime Android ainda lê os registradores MMIO autoritativos e passa os snapshots à implementação própria.
- [ ] Validar no APK Android e em aparelho ARM64 a migração dos predicados INTC/DMAC no caminho real de interrupções.
- [ ] Validar no APK Android e em aparelho ARM64 a nova fronteira de elegibilidade INTC/DMAC, incluindo alternância IE/EIE/EXL/ERL durante uma sessão real.
- [ ] Substituir os publicadores `memSetPageAddr/memClearPageAddr`, o mapeamento VTLB/fastmem e a invalidação JIT por infraestrutura própria; remover callbacks do host apenas após paridade de aliases, scratchpad e caches de tradução.
- [x] Implementar `Count/Compare` no COP0 próprio: leitura MFC0 sincroniza ciclos, escrita MTC0 Count reposiciona a base, IP7 é reconhecido na fronteira de instrução e o timer preserva a janela observada de 1000 ciclos do backend de referência; o relógio global ainda avança provisoriamente um ciclo por passo do interpretador.
- [x] Avançar `Count` no ciclo de eventos mesmo com IE/EIE desabilitados ou EXL/ERL ativos. Na revisão fixada, IM7 controla o evento do timer e seu `cpuException` não é bloqueado por IE/EIE (EXL gera entrada aninhada; ERL segue o vetor de reset/NMI `0xBFC00000`); INTC/DMAC continuam sujeitos às máscaras globais.
- [x] Migrar `R5900::_cpuTestTIMR` para `EeCop0::updateTimerAndShouldInterrupt`: o núcleo próprio atualiza Count pelo contador de ciclos compartilhado e avalia IM7/Compare; o host mantém a chamada de `cpuException` e a ordem do evento.
- [x] Compartilhar a semântica de `DADDU`, `DSUBU`, `AND`, `OR`, `XOR`, `NOR`, `DADDIU`, `ANDI`, `ORI`, `XORI` e `LUI` em `EeIntegerAlu`; `EeInterpreter` e o dispatcher R5900 ativo usam a mesma implementação, mantendo no host a propriedade do banco GPR e o despacho de instruções.
- [x] Compartilhar também os cálculos puros de overflow assinado de 64 bits para `DADD`, `DSUB` e `DADDI`; a ALU própria retorna resultado + sinalizador, enquanto o host mantém `cpuException` e preserva o ajuste de PC específico de `DSUB`.
- [x] Compartilhar os cálculos de overflow assinado de 32 bits para `ADD`, `SUB` e `ADDI`, com resultado estendido corretamente para 64 bits; o host continua responsável pela exceção e o caminho `SUB` mantém seu ajuste de PC.
- [x] Compartilhar também wrap de 32 bits e sinal-extensão de `ADDIU`, `ADDU` e `SUBU`; o executor upstream preserva dispatch, leituras/escritas GPR e a regra de destino `$zero`.
- [x] Compartilhar as comparações assinadas e sem sinal de `SLT`, `SLTU`, `SLTI` e `SLTIU`; o imediato de `SLTIU` é estendido com sinal antes da comparação sem sinal.
- [x] Implementar na ALU própria `SLL/SRL/SRA` e `DSLL/DSRL/DSRA`, incluindo as variantes `DSLL32/DSRL32/DSRA32`, com máscaras de shift arquiteturais e extensão de sinal explícita; o patch CMake encaminha os handlers do runtime R5900 para essas funções sem alterar dispatch ou propriedade de GPR.
- [x] Compartilhar também os shifts variáveis `SLLV/SRLV/SRAV` e `DSLLV/DSRLV/DSRAV`; os contadores de shift usam apenas os 5/6 bits inferiores de Rs e os resultados word-width são sign-extended. O interpretador próprio e os handlers do runtime usam agora as mesmas funções `EeIntegerAlu`, com testes de execução para shifts constantes e variáveis.
- [x] Compartilhar `MULT/MULTU/DIV/DIVU` com o runtime R5900: multiplicação de palavras, divisão assinada/sem sinal, casos de divisor zero, `INT_MIN / -1`, sinal-extensão dos resultados HI/LO e escrita de `Rd` em MULT/MULTU usam a mesma implementação `EeIntegerAlu`; a comparação de integração cobre os quatro opcodes no interpretador próprio.
- [x] Compartilhar `MADD/MADDU`, `MULT1/MULTU1`, `DIV1/DIVU1` e `MADD1/MADDU1` com o runtime MMI: a ALU comum calcula produto, divisão e acumulação para as duas bancas HI/LO; o runtime mantém dispatch, armazenamento e transferência para `Rd`, sem duplicar a aritmética.
- [x] Compartilhar `PADDW/PSUBW`, `PCGTW/PMAXW`, `PADDH/PSUBH`, `PCGTH/PMAXH`, `PADDSW/PSUBSW` com o runtime MMI por helpers próprios de lane; a implementação Droidsx2 define wrap de 32/16 bits, comparação assinada e saturação assinada, enquanto o host conserva o acesso ao GPR de 128 bits e o dispatch.
- [x] Compartilhar `PSLLH/PSRLH/PSRAH` e `PSLLW/PSRLW/PSRAW` com a ALU MMI própria; os helpers usam operações unsigned e propagação explícita do bit de sinal, evitando shifts signed dependentes da implementação. O runtime mantém apenas o despacho e a gravação das oito halfwords/quatro words do GPR. Testes percorrem todos os valores halfword, todos os shifts arquiteturais e 65.536 words determinísticas.
- [ ] Comparar diferencialmente as seis instruções de shift no runtime Android/aparelho ARM64, incluindo os extremos de SA e efeitos de alias do GPR.
- [x] Compartilhar `PSLLVW/PSRLVW/PSRAVW` com a ALU MMI própria. As contagens usam somente os cinco bits inferiores da word de Rs (lanes 0 e 2); os resultados são sign-extended para cada lane de 64 bits, inclusive nos shifts lógicos. Testes cobrem os limites das contagens, bits altos ignorados e 65.536 pares determinísticos.
- [ ] Comparar diferencialmente os três shifts variáveis no runtime Android/aparelho ARM64 e confirmar o efeito no GPR de 128 bits.

- [ ] Confirmar no CI Android a aplicação dos patches de deslocamentos constantes e variáveis e executar comparação diferencial em BIOS/jogos no runtime ativo.
- [x] Ampliar o compilador ARM64 próprio para emitir shifts constantes/variáveis de 32/64 bits; o teste confere as codificações AArch64 e a sign-extensão word-width. O JIT continua sem execução no caminho de gameplay.
- [ ] Comparar os resultados do primeiro lote ALU migrado em BIOS/jogos no runtime Android antes de ampliar o dispatcher próprio.
- [ ] Comparar diferencialmente overflow de `DADD/DSUB/DADDI`, incluindo exceção em delay slot, no runtime Android e em snapshots de referência.
- [ ] Validar em APK/aparelho ARM64 a atualização Count/Compare migrada, incluindo MTC0 Count/Compare, IM7, branch delay e a janela Compare + 1000.
- [x] RAM, scratchpad, BIOS principal, TLB de 48 entradas e primeiro banco COP0.
- [x] Preservar o comportamento observado da revisão fixada para `COP0.Random`: `cpuReset()` zera o banco (Random inicia em 0), `MTC0 Random` escreve o registrador via caminho genérico, `MTC0 Wired` não o altera, não há decremento periódico e `TLBWR` consome `Random & 0x3f`.
- [x] Subconjuntos inteiros, MMI, COP1/COP2 e exceções iniciais cobertos por testes próprios.
- [x] Corrigir a tradução AArch64 de `NOR`: emitir `ORR` seguido de `MVN` (alias `ORN Rd, XZR, Rd`) e cobrir os words gerados com teste de regressão. O cache JIT continua dormente; ainda não executa blocos no caminho de jogo.
- [ ] Completar a cobertura restante de instruções e os comportamentos de cache/temporização.
- [ ] Completar MMIO, interrupções, sincronização e integração com os dispositivos.
- [ ] Integrar o EE próprio ao caminho ativo de execução do APK, em vez do EE do target PCSX2.
- [ ] Remover os caminhos upstream do EE somente após equivalência de BIOS e jogos de teste.

### Etapa 2 — IOP/R3000A

- [x] Memória IOP e primeira fatia do interpretador próprio.
- [ ] Completar ISA, exceções, timers, IRQs, hardware page e DMA IOP.
- [ ] Integrar o IOP próprio com SIF/DMA e EE sem manter estados paralelos.
- [ ] Substituir o R3000A upstream no caminho ativo.

### Etapa 3 — Interconexão e unidades de transferência

- [x] Primeiras camadas próprias de INTC, DMAC, SIF, GIF e FIFOs.
- [ ] Completar canais DMA, tags, backpressure, arbitragem, VIF0/VIF1, IPU, path 1/2/3 e sincronização de ciclos.
- [ ] Trocar cada canal/unidade no caminho real depois de testes de memória e traces diferenciais.

### Etapa 4 — VU e GS

- [x] Memória GS local própria, CLUT e primeiras operações de swizzle/formato, com testes host.
- [ ] Completar VU0/VU1 macro/micro, memórias, flags, stalls e integração VIF.
- [ ] Completar GS local memory, registradores, transferência, rasterizador e saída Android.
- [ ] Substituir o GS upstream mantendo equivalência de pixel, textura, blending e frame.

### Etapa 5 — SPU2 e CD/DVD

- [ ] Implementar SPU2, vozes, ADSR, DMA, reverb, mixagem, resampling e saída Android.
- [ ] Implementar CDVD e leitura de ISO/CHD/CSO/ZSO no núcleo próprio, preservando o contrato de armazenamento Android.
- [ ] Comparar PCM, setores, comandos, timing e persistência antes de trocar cada serviço.

### Etapa 6 — Desacoplamento final

- [ ] Identificar e retirar do link os targets/fontes PCSX2/ARMSX2 já substituídos, sem remover dependências de plataforma ainda necessárias.
- [ ] Manter somente o host/plataforma indispensável até que também tenha uma implementação própria.
- [ ] Confirmar que libdroids2-core.so não depende mais do núcleo de hardware upstream.
- [ ] Validar BIOS, jogos, áudio, vídeo, controles, pausas, suspensão e sessões prolongadas em aparelho ARM64.

## Critério de conclusão por unidade

| Verificação | Obrigatória |
|---|---|
| Contrato de estado/registradores documentado | Sim |
| Testes determinísticos de entradas, limites e erros | Sim |
| Comparação diferencial com a referência | Sim |
| Efeitos colaterais e timing cobertos | Sim, quando aplicável |
| Integrada à sessão real Android | Sim |
| CI host e Android aprovados | Sim |
| Smoke test em aparelho | Sim, quando a unidade afeta o runtime |
| Código upstream correspondente removido do caminho ativo | Após aprovação dos itens anteriores |

## Regra de desempenho

Primeiro equivalência e estabilidade; depois otimização. Benchmarks devem usar o mesmo aparelho, BIOS/jogo, cena, resolução e configuração. Uma implementação própria mais rápida só será considerada melhor após medição repetível, sem perda de resultados ou compatibilidade.


- [x] Compartilhar as operações MMI de byte `PADDB/PSUBB`, `PCGTB/PCEQB`, `PADDSB/PSUBSB` e `PADDUB/PSUBUB` com a ALU própria, preservando o dispatch e os registradores de 128 bits do host. Os testes percorrem todos os 65.536 pares de bytes por operação e verificam wrap, comparação assinada, máscara de igualdade e saturação assinada/sem sinal. O patch CMake é separado e idempotente em relação à migração anterior de word/halfword.


- [x] Compartilhar operações MMI de saturação assinada e sem sinal de halfword, saturação unsigned de word, máscaras de igualdade de halfword/word e absoluto saturado (PADDSH, PSUBSH, PADDUH, PSUBUH, PADDUW, PSUBUW, PCEQH, PCEQW, PABSH, PABSW) com a ALU própria. Os testes percorrem todos os valores de entrada de 16 bits para PABSH e todas as entradas contra os principais limites de saturação para operações pairwise, além dos limites de word. A migração substitui apenas os helpers por lane; wrappers e despacho permanecem intactos.


- [x] Simplificar o resolvedor de regiões do EE para comparar intervalos e offsets unsigned de 32 bits, com validação única da largura contra o espaço restante. Os testes verificam RAM física e aliases KSEG0/KSEG1, scratchpad, BIOS físico/cached/uncached, cruzamento de fim de região e endereços próximos ao limite de 32 bits. A alteração permanece no caminho do núcleo Droidsx2 de diagnóstico e ainda não melhora o gameplay servido pelo backend upstream.


- [x] Compartilhar os helpers assinados de mínimo MMI `PMINW` e `PMINH` com a ALU própria. O patch é idempotente e aplicado depois da etapa de saturação; preserva dispatch, layout dos registradores e execução por lanes do host. Os testes cobrem limites de sinal, igualdade e todos os valores de halfword contra probes de fronteira. Isso ainda é uma migração parcial de helpers, não a substituição do subsistema MMI nem uma mudança comprovada de FPS.


- [x] Migrar `PLZCW` para a ALU própria. O helper conta as cópias consecutivas do bit de sinal depois do bit original, mantendo o comportamento do backend de referência (`CountLeadingSignBits - 1`). Os testes cobrem zero, -1, limites de sinal, bits isolados e 65.536 palavras pseudoaleatórias determinísticas. A substituição preserva a entrada de opcode e o armazenamento dos dois words do registrador vetorial.


- [x] Migrar as operações lógicas MMI `PAND`, `POR`, `PXOR` e `PNOR` para helpers de 64 bits na ALU própria. O opcode continua gravando os dois words de 64 bits do registrador de 128 bits e mantém a regra de destino zero do backend. Os testes comparam padrões extremos/alternados e 65.536 pares determinísticos de qwords com as operações de referência.


- [x] Migrar `PEXCH` e `PEXEH` para permutadores de halfword de 64 bits na ALU própria. `PEXCH` aplica a ordem `[0,2,1,3]` e `PEXEH` a ordem `[2,1,0,3]` em cada metade de 64 bits do registrador de 128 bits. O handler calcula as duas metades antes de gravar o destino, preservando o caso em que origem e destino coincidem. Os testes verificam padrões de borda, cada bit de cada lane e 65.536 qwords determinísticos contra uma referência independente.


- [x] Migrar `PREVH`, `PCPYH`, `PEXCW`, `PEXEW` e `PROT3W` para permutadores próprios de 128 bits. Os helpers implementam reversão/repetição de halfwords e as ordens de word `[0,2,1,3]`, `[2,1,0,3]` e `[1,2,0,3]`. Os handlers leem as duas metades antes de gravar o destino, preservando a operação com `Rd == Rt`. A cobertura usa modelo independente, bits isolados em todas as 128 posições e 65.536 pares determinísticos de qwords.


- [x] Migrar as nove operações MMI de extração/compactação de lanes `PEXTLW/PEXTUW/PPACW`, `PEXTLH/PEXTUH/PPACH` e `PEXTLB/PEXTUB/PPACB` para helpers próprios da ALU. Os handlers calculam o par de qwords antes de gravar o destino, preservando aliases `Rd == Rs/Rt`; os testes usam uma referência independente por lane, vetores de borda e 65.536 amostras determinísticas para word, halfword e byte. O patch CMake possui teste de aplicação e idempotência. Esta é uma substituição dos helpers no runtime MMI, não a troca do dispatcher MMI ou do EE completo.


- [x] Migrar `PMFHL/PMTHL` para a ALU MMI própria. `PMFHL` implementa os modos LW/UW/SLW/LH/SH, incluindo saturação assinada de 64 para 32 bits e de 32 para 16 bits, mantendo os modos SA não suportados como no-op. `PMTHL` centraliza o mapeamento dos quatro words do GPR para as posições LO/HI selecionadas. Os handlers preservam o armazenamento autoritativo e os testes cobrem 32 encodings SA, limites assinados, 65.536 estados determinísticos e todos os 128 bits isolados.


- [x] Migrar `PEXT5/PPAC5` para a ALU MMI própria: expansão RGBA5551 para os campos de 8 bits do formato de 32 bits e compactação inversa, preservando exatamente as máscaras e posições de bits da revisão fixada. Os testes verificam todos os 65.536 valores RGBA5551, ida-e-volta, bits de entrada ignorados e 65.536 words determinísticas para a compactação. O handler conserva o loop de lanes e a gravação no GPR de 128 bits.


- [x] Migrar `PINTH` e `PINTEH` para a ALU MMI própria. O helper monta os oito halfwords de saída com seleção de origem e stride explícitos: `PINTH` intercala `Rt[0..3]` com `Rs[4..7]`, enquanto `PINTEH` intercala as lanes pares de `Rt` e `Rs`. Os handlers preservam a regra `Rd = 0`, capturam os dois registradores antes da gravação e escrevem as duas metades de 64 bits somente após calcular o resultado. Testes usam uma referência independente, padrões de borda e 65.536 pares determinísticos de entradas de 128 bits.


- [x] Migrar `PCPYLD` e `PCPYUD` para a ALU MMI própria. `PCPYLD` monta o destino com `Rt.UD[0]` no qword baixo e `Rs.UD[0]` no alto; `PCPYUD` usa `Rs.UD[1]` no qword baixo e `Rt.UD[1]` no alto. Os handlers capturam os dois GPRs antes de gravar as duas metades, preservando aliases `Rd == Rs/Rt` e a regra `Rd = 0`. Os testes verificam os dois mapeamentos com valores extremos, padrões alternados e 65.536 pares determinísticos.


- [x] Migrar `PMFHI`, `PMFLO`, `PMTHI` e `PMTLO` para a ALU MMI própria. As leituras HI/LO → GPR preservam a guarda de `Rd = 0`; as escritas GPR → HI/LO mantêm a leitura de `Rs` sem introduzir uma guarda inexistente no backend. Todas as transferências movem os dois qwords integralmente e o runtime continua dono dos bancos HI/LO e do GPR. Os testes cobrem padrões extremos e 65.536 conjuntos determinísticos de HI, LO e GPR; o teste CMake verifica os quatro handlers, a ordem de snapshot/escrita e a idempotência.


- [x] Migrar `QFSRV` para a ALU MMI própria. A rotina calcula a janela de 128 bits deslocada em unidades de byte e trata separadamente o caso SA zero e a fronteira de 64 bits, sem executar shifts de 64 bits em C++. O handler captura `Rs`, `Rt` e SA antes de gravar o destino. Testes comparam todos os 16 deslocamentos legais de 0 a 120 bits contra referência byte a byte, usando casos extremos e 65.536 entradas determinísticas.


- [x] Migrar os sete handlers de aritmética packed word (`PMADDW`, `PMSUBW`, `PMULTW`, `PDIVW`, `PMADDUW`, `PMULTUW` e `PDIVUW`) para a ALU MMI própria. A implementação preserva a divisão signed com os casos `INT32_MIN / -1` e divisor zero, a divisão unsigned com divisor zero, a acumulação de 64 bits em lanes independentes e a extensão de sinal dos words gravados em HI/LO. Os handlers capturam `Rs/Rt` antes de qualquer gravação; `PMADDW/PMSUBW/PMADDUW` também capturam os dois acumuladores antes de escrever a primeira lane. Testes com referência independente cobrem limites e 65.536 conjuntos determinísticos, e o teste CMake verifica os sete handlers e a idempotência do patch. O dispatch MMI e o armazenamento arquitetural ainda pertencem ao runtime upstream.
