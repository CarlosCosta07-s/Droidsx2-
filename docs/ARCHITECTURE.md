# Arquitetura do Droidsx2

## Produto

Droidsx2 é um emulador de PlayStation 2 desenvolvido exclusivamente para Android. **Estado atual:** a sessão de jogo ainda usa a VM Android/ARM64 de ARMSX2/PCSX2. **Objetivo de arquitetura:** substituir progressivamente as implementações de hardware dessa VM por módulos próprios Droidsx2, função por função, preservando valores, tabelas e resultados observáveis. O processo e os critérios de paridade estão em docs/CORE_MIGRATION.md.

## Camadas

### Aplicativo Android — Kotlin

Responsável por navegação, biblioteca, configurações, seletor de documentos, permissões persistentes, ciclo de vida da Activity e integração com controles Android. A interface usa Jetpack Compose.

### Fronteira Android — Java/JNI/C++

`NativeBridge.java` é responsável por carregar a única biblioteca de execução, `libdroids2-core.so`. A classe Java `NativeApp` fornece ao host nativo o contrato Android de inicialização, ciclo de vida da VM, superfície, armazenamento por URI e callbacks de entrada. `Droidsx2SDLBridge` inicializa a ponte Java do SDL3 incluída a partir do submódulo.

A superfície Android é criada e gerenciada pelo aplicativo. `NativeEmulationSurface` encaminha criação, alteração e destruição da `Surface` para o host nativo, que a entrega ao renderer GS. A passagem da superfície está conectada no código; o primeiro frame e a estabilidade gráfica ainda precisam de validação em aparelho.

O host Android atual ainda inicializa a VM upstream e executa VMManager em um worker dedicado. A BIOS e a mídia do usuário são encaminhadas pelo contrato Android de armazenamento. Durante a migração, esse host e a superfície Android podem continuar como camada de plataforma; a substituição do hardware PS2 ocorrerá dentro do mesmo droids2-core, sem segunda VM ou dois estados ativos.

### Motor Droidsx2 — C++

A biblioteca compartilhada droids2-core é a única biblioteca de runtime carregada pelo aplicativo. Ela liga o target PCSX2 e inclui o host Android upstream (native-lib.cpp, remote_play.cpp e remote_play_upnp.cpp); emucore não é empacotado como segunda biblioteca. Os módulos próprios em app/src/main/cpp/core são compilados como droids2-original e ligados estaticamente à mesma biblioteca, com PIC. A ponte JNI própria oferece um diagnóstico de BIOS/instruções sob exclusão mútua: o teste só começa quando NativeApp.hasActiveVM() retorna falso e libera Ps2System no fim do lote. A VM upstream continua sendo o único backend de jogo; essa integração ainda não substituiu rotinas de EE na execução de jogos.

Estrutura atual:

- `core/ps2/ee_memory`: RAM do EE, scratchpad e ROM principal da BIOS.
- `core/ps2/ee_tlb`: banco TLB do EE e tradução virtual→física isolada.
- `core/ps2/ee_cop0`: banco de registradores COP0, manutenção de TLB e transições iniciais de exceção/ERET.
- `core/ps2/ee_memory_bus`: tradução de endereços virtuais, operações de memória de 8/16/32/64/128 bits, MMIO inicial e encaminhamento de falhas para COP0. Os canais DMA EE D5 (SIF0) e D6 (SIF1) executam transferências normais bidirecionais entre EE RAM/scratchpad e as FIFOs correspondentes; ambos avançam por quadword, preservam dados em backpressure e atualizam MADR/QWC, conclusão/CIS e BEIS para endereços inválidos.
- `core/ps2/iop_sif`: mailboxes MSCOM/SMCOM e semáforos MSFLAG/SMFLAG compartilhados entre EE/IOP, além de FIFOs circulares fixas de 128 palavras para SIF0 (IOP → EE) e SIF1 (EE → IOP), com leitura/escrita parciais, preservação de ordem, backpressure e reset. Os canais EE D5/D6 já movimentam quadwords entre RAM/scratchpad do EE e as FIFOs SIF0/SIF1 em modo normal; D5 destination-chain e D6 source-chain têm suporte parcial a tags, e os canais IOP DMA9/SIF0 e DMA10/SIF1 implementam o caminho inicial de pacotes com IRQ; suporte completo às variantes de tags, arbitragem global, temporização e IRQs SIF dedicadas ainda está pendente.
- `core/ps2/ee_timers`: registradores RCNT0–3, contagem por divisores e fonte HBlank provisória para testes do bootstrap.
- `core/ps2/ee_interpreter`: primeiro decodificador/interpretador parcial do R5900 para instruções inteiras, desvios com delay slot, loads/stores escalares e operações COP0.
- `core/ps2/ps2_system`: ciclo de vida inicial dos recursos de sistema.
- `core/ps2/ee_block_profiler`: seleção dos blocos básicos mais executados sem alocação no caminho do EE.
- `core/ps2/ee_decoded_block_cache`: cache limitada de opcodes pré-decodificados, com branch delay slots e invalidação por versão de página/TLB.
- `core/ps2/ee_arm64_block_compiler`: emissor AArch64 para o subconjunto inteiro não condicional e cache limitada de imagens compiladas, protegida pelos stamps das páginas-fonte.
- `core/ps2/ee_arm64_executable_cache`: publicação Android ARM64 de páginas anônimas com transição estrita RW → RX, prefixo BTI C, sincronização do instruction cache, cache de quatro páginas e fallback explícito. As entradas publicadas ainda não são chamadas; o interpretador continua sendo o único backend de execução até a validação diferencial em aparelho.
- `droidsx2_jni.cpp`: ponte JNI própria ligada à mesma `libdroids2-core.so`; expõe identificação do núcleo, inicialização por BIOS, execução limitada de instruções e shutdown. É usada apenas pelo diagnóstico exclusivo, nunca em paralelo com uma sessão de jogo upstream.

## Subsistema de memória implementado

A primeira camada modela 32 MiB de RAM principal do EE, 16 KiB de scratchpad e a janela de 4 MiB da ROM principal da BIOS. A RAM e a ROM são expostas por seus endereços físicos e pelos aliases diretos de kernel mapeados no subsistema. A ROM é somente leitura. Acesso a regiões não implementadas, incluindo MMIO, falha explicitamente em vez de ser tratado como RAM.

O tradutor TLB do EE possui 48 entradas, PageMask validado, pares de páginas pares/ímpares, ASID/global, validade, permissões, cache mode, probe e mapeamento especial de scratchpad. O banco COP0 implementa os registradores usados nessa etapa, TLBR, TLBWI, TLBWR, TLBP e evolução de Random em relação a Wired. O reset também define `PRid=0x00002E20` como identificador de hardware somente leitura, conforme a configuração de reset EE usada como referência. O barramento do EE aplica acesso direto nos segmentos KSEG0/KSEG1 e consulta o TLB nos demais segmentos; fornece fetch de 32 bits, load/store de 8/16/32/64/128 bits e falhas estruturadas para desalinhamento, miss, página inválida, escrita em página limpa e região física não mapeada. `Ps2System` possui memória, COP0, barramento e interpretador EE com ciclo de vida conjunto. Esses componentes são cobertos por testes nativos, inclusive leitura do vetor de reset da BIOS. O barramento também pode encaminhar falhas ao COP0: TLB miss/invalid/modified, AdEL/AdES e IBE/DBE. O COP0 atualiza BadVAddr, Context e EntryHi para falhas de endereço, grava Cause.ExcCode e BD, atualiza EPC/EXL e escolhe o vetor de refill ou geral conforme BEV; exceções aninhadas preservam o EPC original. ERET usa ErrorEPC quando ERL está ativo ou EPC nos demais casos. A entrada de exceções especiais de nível ERL (reset/NMI/debug) ainda não foi implementada. `Ps2System` cria e destrói o interpretador junto com a sessão. `runInstructions(limit)` oferece avanço síncrono limitado (máximo de um milhão de instruções por chamada), com parada imediata em exceção; a chamada deve ser serializada e executada por um worker Android, nunca na thread de UI. O primeiro `EeInterpreter` começa no PC de reset `0xBFC00000` e executa um subconjunto explícito de instruções inteiras/controladoras, incluindo MMI0/MMI1 por lane de 32 bits (`PADDW`, `PSUBW`, `PCGTW`, `PMAXW`, `PADDSW`, `PSUBSW`, `PCEQW`, `PMINW` e `PADDUW`), `DIV1/DIVU1`, `MULT1/MULTU1`, `MADD1/MADDU1`, `MFHI1/MFLO1` e `MTHI1/MTLO1` na sub-tabela MMI1, além de `POR` na sub-tabela MMI3: shifts, aritmética de 32/64 bits, lógica, comparações, desvios com delay slot, loads/stores LB/LH/LW/LBU/LHU/LWU/LD, LQ, LDL/LDR, LWL/LWR e SB/SH/SW/SD, SQ, SWL/SWR e SDL/SDR, MFC0/MTC0, TLBR/TLBWI/TLBWR/TLBP, EI/DI, traps e ERET. Instruções não suportadas geram Reserved Instruction em vez de serem ignoradas. A fatia VU0/COP2 já implementa transferências GPR/VF/VI, leitura de VPU_STAT, LQC2/SQC2 e BC2F/BC2T/BC2FL/BC2TL; os desvios consultam o bit 8 de VPU_STAT e preservam as regras de delay slot e branch-likely. O subconjunto de macro-mode também executa VIADD, VISUB, VIADDI, VIAND e VIOR, com aritmética modular de 16 bits e VI00 hardwired em zero, além de VABS, VMOVE e VMR32 com máscara por componente, e VMFIR/VMTIR para transferências de 16 bits entre os bancos VI e VF (com extensão de sinal no VMFIR). VNOP é reconhecida como operação sem alteração de estado. A aritmética vetorial FMAC, atualização de flags pela VU e execução de microprogramas ainda não existem. O strobe de reset do FBRST limpa os oito bits inferiores de VPU_STAT e FBRST, preservando os campos superiores; a ligação ao estado VIF0 permanece pendente. O estado preserva os dois lanes de 64 bits de cada GPR, e os lanes superiores de HI/LO armazenam os acumuladores secundários HI1/LO1. Este marco tem testes com programas sintéticos, incluindo falha de TLB durante um delay slot, `PADDUW` com quatro lanes saturadas, a sequência `DIV1`/`MFLO1` e `POR` nas duas lanes; não representa compatibilidade completa com BIOS. O COP1 ainda possui apenas uma primeira fatia single-precision; o restante do conjunto MMI, operações vetoriais macro-mode e microprogramas VU0/VU1, LL/SC, hierarquia de cache e prefetch funcionais, controladora de interrupções, cache real, VTLB/fast path, restante do MMIO/DMA do IOP, validação da ROM0 real e ROMs adicionais permanecem pendentes. O R3000A já é escalonado pelo runner em um passo por ciclo IOP, com avanço de timers antes da amostragem de IRQ; esse custo ainda é provisório e não modela stalls. `CACHE` e `PREF` ainda são tratados como no-op; EI/DI alteram apenas Status.EIE. A janela `0x1000F500–0x1000F5FF` é apenas armazenamento inicial dos registradores de extensão DMA, sem executar DMA. RCNT0–3 implementam count/mode/target/hold e os divisores de clock; `runInstructions` avança provisoriamente um ciclo por instrução e gera HBlank sintético a cada 18.800 ciclos. Isso permite testar o polling do contador encontrado na BIOS, mas não é temporização sincronizada com o GS; gates, eventos de vídeo e IRQs de timer ainda não são encaminhados.

O carregador local original lê a ROM principal de uma imagem fornecida pelo usuário com tamanho entre 4 MiB e 8 MiB. Nesta etapa, somente os primeiros 4 MiB são mapeados; ROM1/ROM2 e a validação do conteúdo ROMDIR/ROMVER ainda não fazem parte do motor.

## Referências técnicas

- **PCSX2:** referência primária para estudar o desenho e o comportamento do hardware, incluindo o mapa de memória, os componentes EE/IOP/VU/GS e os critérios de compatibilidade. A interface Qt e os serviços desktop não fazem parte do produto Android.
- **ARMSX2:** o submódulo `external/ARMSX2` fornece a configuração CMake Android/ARM64, a VM, o renderer GS e o host Android compilados sob `droids2-core`. `NativeSession` inicia a VM pelo `VMManager` e envia a `Surface` Android ao host. A build Android integrada (testes automatizados e APKs Debug/Release) já foi aprovada no CI; o primeiro frame do GS, a inicialização completa da BIOS e o caminho de áudio ainda precisam de validação em aparelho real. Callbacks opcionais de áudio/rumble permanecem sem ligação completa à UI.

As referências não substituem testes próprios. Toda implementação no motor deve ter testes unitários e, quando alcançar hardware real, testes de integração no Android.

## Decisões

- Plataforma de distribuição: Android, exclusivamente.
- ABI inicial: `arm64-v8a`.
- Interface: Kotlin + Jetpack Compose.
- Motor e adaptadores: C++17 + CMake + Android NDK.
- JNI: operações de alto nível; nunca por vértice, amostra de áudio ou instrução do processador.
- Execução futura: loop de emulação fora da thread principal, com controle explícito de iniciar, pausar, retomar e encerrar.
- Vídeo: integração futura com `ANativeWindow`/superfície Android; backend Vulkan e fallback OpenGL serão avaliados por suporte real do dispositivo.
- Áudio: Oboe é uma referência de backend Android a avaliar, não uma dependência funcional atual.
- Armazenamento: Storage Access Framework e permissões persistentes de URI.
- Memória, bateria e temperatura: perfis reversíveis e medições em dispositivos, sem presumir frequência máxima sustentada.

## Critério de conclusão

Nenhum subsistema será marcado como concluído apenas por compilar. A integração precisa de testes de regressão, verificação de estado e validação em aparelho Android ARM64.


## Publicação de código ARM64

O caminho de publicação é separado do compilador e só é habilitado quando o processo é Android ARM64. A memória anônima começa com permissões RW sem execução; após copiar o prefixo BTI C e as palavras geradas, o código sincroniza o instruction cache e troca as permissões para RX com `mprotect`. Nenhuma região RWX é criada. Se a alocação ou a proteção falhar, a imagem não é publicada e a execução permanece no interpretador. Em kernels sem suporte ao sinalizador opcional `PROT_BTI`, o caminho pode repetir a proteção somente com RX, mantendo o landing pad BTI no início da página.

A cache de páginas executáveis tem quatro entradas, verifica novamente os stamps de código virtual/físico antes da publicação e invalida uma página quando a origem muda. O diagnóstico JNI expõe ocupação, acertos, invalidações, falhas de alocação/proteção, fallback BTI e bytes mapeados. O endereço de entrada é guardado, mas não é invocado nesta etapa: ainda faltam teste real do mapeamento em dispositivo, comparação diferencial bloco-a-bloco com o interpretador e validação de estado/temporização antes de habilitar qualquer execução JIT.


## IOP SIF DMA — primeira camada
O módulo `iop_sif_dma` implementa os canais IOP DMA9/SIF0 e DMA10/SIF1 no caminho inicial de pacotes. DMA9 lê descritores da RAM IOP, encaminha o quadword de tag e payload para SIF0 e completa um quadword parcial com a cauda do último quadword completo. DMA10 lê um tag de quatro palavras da FIFO SIF1 e grava o payload na RAM IOP. Ambos preservam o progresso durante espera da FIFO, validam endereços antes de consumir payload e limpam o bit de start ao concluir. O DICR (`0x1F8010F4`) contém o master flag calculado no bit 31 a partir do bus error e dos flags de DICR/DICR2; o DICR2 (`0x1F801574`) contém seis máscaras/flags para os canais 7–12, flags W1C (SIF0 bit 26, SIF1 bit 27) e enables de IRQ por tag nos bits 9/10. O DMACINTEN (`0x1F80157C`) separa a habilitação do master flag da entrega de IRQ3: bit 0 desabilita o master flag de canais, exceto bus error; bit 1 bloqueia a IRQ3 sem alterar o master flag. O master flag só produz uma nova IRQ na transição 0→1. Os tags IOP separam IRQ (bit 30) de END (bit 31): a IRQ de tag ocorre após o payload sem encerrar a cadeia, enquanto END conclui a transferência. SIF0/SIF1 mantêm o caminho especial de IRQ3. DPCR2, DMACEN, arbitragem, SIF2 e temporização real ainda não estão implementados.


## EE D5 / SIF0 destination-chain
A primeira fatia do modo destination-chain consome tags CNT/CNTS/END da FIFO SIF0, transfere quadwords para RAM/scratchpad, encerra por END ou TIE+IRQ e aguarda/retoma quando faltam dados. Os demais IDs de tag, transferências encadeadas completas e temporização ainda estão pendentes. O caminho DMA9 → FIFO SIF0 → D5 tem teste integrado com 132 palavras: o produtor enche a FIFO de 128 palavras, pausa; D5 drena a primeira janela e aguarda; DMA9 retoma e D5 conclui sem perda nem duplicação.


## EE D6 / SIF1 source-chain
O canal EE D6/SIF1 aceita os tags REFE, CNT, NEXT, REF, REFS e END; atualiza TADR/MADR/QWC, honra TIE+IRQ e encaminha o quadword da tag quando CHCR.TTE está ativo. As gravações de tags e payloads na FIFO SIF1 são atômicas por quadword e preservam o progresso quando a FIFO está cheia. O gate D_CTRL.STD=SIF1 calcula a janela de quadwords disponível na FIFO e pausa todo o bloco se MADR + janela ultrapassar D_STADR, tanto em modo normal quanto para tags REFS; os testes nativos de pausa, SIS/SIM e retomada passaram, assim como o CI Android. CALL/RET, arbitragem completa e temporização precisa continuam fora desta fatia.


## Caminho integrado EE D6 → SIF1 → IOP DMA10
O teste de backpressure prepara 132 palavras na RAM EE e um cabeçalho de destino IOP, inicia DMA10 antes de D6 e envia 34 quadwords pela SIF1. D6 enche a FIFO de 128 palavras e pausa; DMA10 consome o cabeçalho e a primeira janela de 124 palavras; D6 retoma com os dois quadwords restantes e DMA10 completa. A CI passou: ordem, integridade das 132 palavras, retomada do D6 e IRQ3 do DMA10 foram verificadas. O teste confirma o caminho determinístico, não a temporização física.

## Caminho integrado IOP DMA9 → SIF0 → EE D5
O teste integrado prepara o descritor e o payload na RAM IOP, inicia DMA9, encaminha a tag destination-chain e dois QWs pela FIFO SIF0, e valida que o canal EE D5 grava os dados na RAM EE. Também verifica a conclusão do DMA9 e o latch da interrupção IOP. Um segundo teste cobre 132 palavras atravessando a FIFO, com backpressure e retomada sem perda/duplicação. Isso valida transferências determinísticas entre os barramentos, sem representar temporização fiel ou boot de jogo.
