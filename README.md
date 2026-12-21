# Droidsx2

<p align="center">
  <img src="assets/droidsx2-icon.webp" alt="Ícone oficial do Droidsx2" width="180" />
</p>

**Emulador de PlayStation 2 desenvolvido exclusivamente para Android.**

O objetivo técnico atual é transformar gradualmente o backend de hardware ARMSX2/PCSX2 em um núcleo próprio Droidsx2. A substituição será feita função por função, preservando valores, tabelas e resultados observáveis, sem executar duas VMs nem manter estados de hardware duplicados. Até cada etapa passar pelos testes diferenciais e ser integrada ao caminho real do APK, o backend atual permanece como baseline funcional. Consulte [docs/CORE_MIGRATION.md](docs/CORE_MIGRATION.md).

Droidsx2 preserva suas implementações originais e usa o motor Android/ARM64 do ARMSX2/PCSX2 como backend de execução. O aplicativo carrega uma única biblioteca nativa, `droids2-core`, que contém a VM e o host Android upstream sob uma interface Java mantida pelo Droidsx2. O interpretador original continua no repositório e nos testes host, mas não é carregado como um segundo emulador no APK. Todo código externo incorporado mantém avisos de autoria e licenças aplicáveis.

## Estado atual

A build Android está configurada para gerar apenas `libdroids2-core.so`, combinando o núcleo PCSX2/ARMSX2 e seu host Android dentro de uma biblioteca. O target upstream `emucore` não é selecionado nem empacotado como segunda `.so`. `NativeSession` chama o ciclo de vida `VMManager` por meio do host Android; a geração dos APKs Debug e Release já foi confirmada no CI; em 21/12/2026, o usuário confirmou em aparelho real que Scooby-Doo! First Frights iniciou e exibiu sua tela de créditos iniciais. Isso comprova o primeiro boot de jogo e a apresentação de vídeo nesse teste, mas não gameplay completo, áudio, estabilidade prolongada, desempenho ideal nem compatibilidade ampla. A implementação original preservada do Droidsx2 modela memória do Emotion Engine (32 MiB), scratchpad (16 KiB), ROM0 compartilhada de 4 MiB e RAM IOP de 2 MiB. A janela física EE 0x1C000000–0x1C7FFFFF tem 8 MiB e espelha quatro vezes os mesmos 2 MiB de RAM IOP; os acessos escalares e quadword do EE e do objeto IOP usam o mesmo armazenamento. O carregador aceita imagens binárias de BIOS entre 4 MiB e 8 MiB e mapeia os primeiros 4 MiB como ROM principal. Na importação Android, o usuário pode selecionar a imagem diretamente ou um ZIP: o aplicativo verifica as entradas e extrai automaticamente uma única imagem candidata (.bin, .rom ou .bios), rejeitando arquivos ambíguos ou fora dos limites.

O código original preservado possui TLB próprio de 48 entradas, banco COP0 e barramento do EE conectado à memória física. O tratamento inicial de exceções cobre TLBL/TLBS/TLB Modified, AdEL/AdES e IBE/DBE; o COP0 atualiza BadVAddr, Context, EntryHi, Cause, EPC e EXL, seleciona vetores com BEV, preserva EPC em exceções aninhadas e implementa ERET por EPC/ErrorEPC. O interpretador R5900 parcial cobre também `MADD`/`MADDU` (SPECIAL), `PLZCW`, `PMFHL.LW`/`UW`/`SLW`/`LH`/`SH`, `PMTHL.LW`, `PSLLH`/`PSRLH`/`PSRAH`, `PSLLW`/`PSRLW`/`PSRAW`, operações de 128 bits `LQ/SQ`, loads/stores parciais `LWL/LWR`, `SWL/SWR`, `LDL/LDR`, `SDL/SDR`, shifts variáveis de 64 bits, `MOVZ/MOVN`, instruções de trap, `EI/DI` e `PADDW`, `PSUBW`, `PCGTW`, `PMAXW`, `PADDH`, `PSUBH`, `PCGTH`, `PMAXH`, `PADDB`, `PSUBB`, `PCGTB`, `PADDSH`, `PSUBSH`, `PADDSB`, `PSUBSB`, `PEXTLW`, `PPACW`, `PEXTLH`, `PPACH`, `PEXTLB`, `PPACB`, `PEXT5` e `PPAC5`, `PADSBH`, `PSUBUW`, `PEXTUW`, `PEXTUH`, `PEXTUB`, `QFSRV`, `MFSA`, `MTSA`, `MTSAB`, `MTSAH`, `PABSW`, `PABSH`, `PCEQW`, `PCEQH`, `PCEQB`, `PMINW`, `PMINH`, `PADDUW`, `PADDUH`, `PSUBUH`, `PADDUB`, `PSUBUB`, `DIV1/DIVU1`, `MULT1/MULTU1`, `MADD1/MADDU1`, `MFHI1/MFLO1` e `MTHI1/MTLO1` da sub-tabela MMI1, `PAND`/`PXOR` da MMI2, `POR`/`PNOR` da MMI3 e as transferências MMI de 128 bits `PMFHI`/`PMFLO`/`PMTHI`/`PMTLO`, além das permutações `PINTH`, `PCPYLD`, `PEXEH`, `PREVH`, `PEXEW`, `PROT3W`, `PINTEH`, `PCPYUD`, `PEXCH`, `PCPYH` e `PEXCW`, além de `PSLLVW`, `PSRLVW`, `PSRAVW`, `PMADDH`, `PMSUBH`, `PHMADH`, `PHMSBH`, `PMADDW`, `PMSUBW`, `PMADDUW`, `PMULTW`, `PDIVW`, `PMULTUW`, `PDIVUW`, `PMULTH` e `PDIVBW`. O barramento suporta transferências de 128 bits em endereço alinhado, os registradores RCNT0–3 e a janela inicial da extensão DMA. Também reconhece a página de hardware IOP `0x1F803000–0x1F803FFF` usada durante a inicialização da BIOS e as duas páginas iniciais de registradores do GS (`0x12000000–0x12001FFF`), com acessos de 64/128 bits, escrita em SMODE1, leitura espelhada do CSR, registradores privilegiados CSR/IMR/SIGLBLID, reset básico e controle inicial de direção BUSDIR; a atualização real de vídeo, interrupções, VIF e DMA Path 3 ainda dependem dos próximos módulos. O GIF já possui registradores CTRL/MODE/STAT, FIFO Path 2 de 16 QW, parser incremental de GIFtags (PACKED/REGLIST/IMAGE), encaminhamento A+D aos registradores GS e streaming host→local pelo HWREG; isso não é renderização nem transferência DMA completa; o identificador TOOL em `0x1F803204` e os switches em `0x1F803100` seguem os valores de compatibilidade observados no PCSX2, a CPU R3000A possui um primeiro interpretador MIPS-I executado pelo escalonador básico do sistema; agora ele acessa RAM, ROM0 e a página 3 por um barramento IOP próprio, compartilhando com o EE o mesmo backing dessa página. O TOOL board ID e os switches têm readbacks explícitos; o controlador IOP inicial implementa I_STAT (acknowledge por zero), I_MASK, I_CTRL (leitura que retorna e desabilita o gate global) e a linha externa Cause.IP2. Os seis timers IOP já possuem COUNT/MODE/TARGET, prescalers, flags de compare/overflow e encaminhamento de IRQ ao INTC quando `advanceIopCycles` é chamado; timers com clock externo aceitam pulsos explícitos para pixel/HBlank. O runner já converte ciclos provisórios do EE para o domínio do IOP com divisor 8:1 e preserva a fração entre chamadas; os timers de clock interno avançam automaticamente durante `runInstructions`. Ainda se atribui um ciclo EE por instrução e um passo R3000A por ciclo IOP, portanto os custos continuam provisórios e não modelam stalls de pipeline/barramento; a cada fronteira IOP, os timers avançam antes de o processador amostrar suas IRQs. O SIF já possui mailboxes/flags e FIFOs SIF0/SIF1; EE D5/D6 e IOP DMA9/DMA10 transferem dados com backpressure e retomada. O D6 também cobre REFE/CNT/NEXT/REF/REFS/END; CALL/RET seguem o fallback de encerramento para IDs não tratados no caminho SIF1, conforme o helper de cadeia usado pelo PCSX2. O caminho de conclusão IOP DMA9/10 → DICR/DICR2 → I_STAT IRQ3 → Cause.IP2/R3000A está coberto por testes, incluindo W1C, gates de canal/master/DMACINTEN e acknowledge separado. SIF_BD6 foi mapeado como estado compartilhado opaco, sem semântica inventada; o SIF2 agora possui uma primeira fatia DMA normal bidirecional entre EE D7 e IOP D2, com FIFO comum de 128 palavras, D7 QWC/DIR, D2 BCR BS/BC e direções DR/CHCR. DPCR bit 11 habilita D2; FIFO cheia/vazia produz backpressure, com busy bits 7/15 e conclusão CIS/DICR. Modos especiais, PS1/PGIF e o protocolo de comandos SIF2 ainda não foram implementados. A temporização atual de D7 segue a mesma fronteira de ciclo IOP do runner (um QW por tick IOP, razão 8:1); o D7 é atendido antes do DMA IOP no mesmo tick para manter a ordem determinística. Isso ainda não é a arbitragem temporal real do SBUS. SIF_CTRL mantém somente o readback conservador e estes busy bits; outros efeitos colaterais ainda não estão implementados. DMA9/DMA10 compartilham agora um orçamento de quatro palavras por ciclo IOP com prioridade inicial alternada, mas isso ainda é um escalonador determinístico provisório, não a arbitragem temporal final do hardware. Permanecem pendentes modos especiais/PGIF do SIF2, arbitragem global EE/IOP e temporização calibrada; IRQs de CDVD, SIO e SPU também permanecem pendentes. O runner avança um ciclo EE por instrução e produz um HBlank sintético a cada 18.800 ciclos para testar o contador; essa temporização é provisória e ainda não está sincronizada com o GS, nem dispara IRQs reais. `CACHE` e `PREF` são reconhecidas como operações adiadas/no-op porque a hierarquia de cache e o prefetch ainda não existem; `EI/DI` alteram o bit EIE e o EE já possui INTC/DMAC iniciais conectados ao COP0, mas ainda faltam fontes, eventos e temporização de dispositivos para uma implementação completa. `Ps2System` oferece execução limitada por número de instruções (máximo de 1.000.000 por chamada), interrompendo em exceção e retornando PC inicial/final e motivo da parada; essa API é destinada a workers, não à thread da interface. O interpretador original e seus diagnósticos permanecem isolados nos testes host; não são o backend de jogo do APK. A sessão Android usa o host integrado ARMSX2/PCSX2, que recebe a BIOS ou o URI da mídia escolhida pelo usuário. O sucesso de inicialização, o vídeo, o áudio e a compatibilidade de cada jogo ainda precisam ser verificados em aparelhos reais. Os testes cobrem operações de 128 bits, merges little-endian, branch delay, traps e controle EIE por programas sintéticos. O IOP agora possui um primeiro interpretador R3000A separado do R5900, criado no ciclo de vida da sessão. Ele implementa uma fatia de MIPS-I, incluindo load delay e branch delay, e já é executado pelo runner: um passo por ciclo IOP, com os dispositivos avançados antes da amostragem de IRQ. O resultado registra ciclos, instruções aposentadas e exceções do IOP separadamente; a maior parte do MMIO permanece sem implementação.

**Validação de jogo ainda parcial:** um primeiro boot foi confirmado até a tela de créditos iniciais em um aparelho. Ainda faltam: COP1/FPU possui apenas uma primeira fatia single-precision, sem cobertura completa das operações e flags; conjunto MMI restante, aritmética vetorial FMAC do COP2/VU, flags e microprogramas VU0/VU1, hierarquia de cache real, LL/SC, exceções ERL, fontes restantes e roteamento completo de interrupções, restante do MMIO/DMA e do conjunto de instruções R3000A/IOP, custos reais e stalls do escalonamento EE/IOP, DMA2/PGIF e SIF2 completos, efeitos colaterais de SIF_CTRL/arbitragem global, VU0/VU1, GS, SPU2, CD/DVD e temporização sincronizada ainda precisam ser implementados e validados.

## Otimizações nativas ARM64
Em Ajustes > Sistema, o aplicativo também exibe um diagnóstico básico do Android (identificador SoC/hardware, processadores lógicos, RAM total, sinalização low-RAM do sistema e API). Essa leitura foi adaptada de um utilitário Android do ARMSX2. Ela não é benchmark de PS2, não escolhe perfil gráfico e não limita o aparelho; serve como base observável para futuras medições e otimizações.


A camada de memória usa transferências little-endian de largura fixa, implementadas com acessos nativos seguros em hosts little-endian (incluindo Android ARM64) e fallback portável. A instrução MMI1 `PADDUW` possui um caminho NEON AArch64 com quatro lanes saturadas em paralelo e mantém uma implementação escalar de referência para os testes host. O CI compila os alvos Android Debug e Release para `arm64-v8a`; o build Release valida a variante otimizada do NDK. O motor agora emite e mantém imagens AArch64 para um subconjunto inteiro, com fallback no interpretador e invalidação por página/TLB. No Android ARM64, essas imagens podem ser publicadas em páginas anônimas com transição W^X (RW → RX), sincronização do instruction cache e validação de origem. As páginas ainda não são chamadas: falta validação em aparelho e comparação diferencial com o interpretador. Ainda não há JIT ARM64 funcional nem benchmark de desempenho em aparelho.

## Direção técnica

- O único artefato nativo selecionado pelo aplicativo é `libdroids2-core.so`, com o núcleo Android/ARM64 upstream e o host Android integrados.
- O target upstream `emucore` não é carregado como uma segunda biblioteca. A interface, a biblioteca de jogos, a importação de BIOS, o armazenamento e a sessão Kotlin continuam pertencendo ao Droidsx2.
- O motor original `droids2-original` e seu JNI permanecem no repositório/testes, mas não são ligados ao APK. A build Android Debug/Release já foi aprovada no CI; um primeiro frame de jogo já foi confirmado em aparelho; gameplay prolongado, áudio e desempenho ainda precisam de validação.
- Interface, biblioteca, armazenamento e experiência de uso são construídos para Android com Kotlin e Jetpack Compose.
- ABI inicial: `arm64-v8a`.

## Compilação Android

Requisitos: JDK 21, Android SDK API 37, Android NDK `29.0.14206865` e CMake `3.31.6`.

```bash
./gradlew :app:assembleDebug
```

O APK de depuração é gerado em `app/build/outputs/apk/debug/app-debug.apk`.

## Testes nativos

Os testes do motor podem ser executados em um host com CMake e compilador C++17. Eles são apenas testes internos do código do motor; não constituem uma versão desktop ou um alvo de distribuição do emulador.

```bash
cmake -S native-tests -B build/native-tests -DCMAKE_BUILD_TYPE=Release
cmake --build build/native-tests --parallel
ctest --test-dir build/native-tests --output-on-failure
```

## Referências de desenvolvimento

- [Arquitetura do Droidsx2](docs/ARCHITECTURE.md)
- [Roteiro de desenvolvimento](docs/ROADMAP.md)
- [Estudo de arquitetura PCSX2/Android](docs/ANDROID_EMULATOR_STUDY.md)
- [Política de integração e procedência](docs/UPSTREAM_INTEGRATION.md)
- [Projeto de interface](docs/UI_DESIGN.md)
- [Guia para testar no Android](docs/ANDROID_TESTING.md)

O código upstream está fixado como submódulo em `external/ARMSX2`; a build Android usa a configuração nativa ARM64 dessa árvore e cria o alvo único `droids2-core`. O Gradle sincroniza as dependências Shaderc listadas no `DEPS` oficial imediatamente antes da configuração CMake. O target `emucore` do projeto upstream não é usado pelo aplicativo.

## Teste no Android

A build de teste atual é destinada a aparelhos Android 10 ou superior com processador ARM64 (`arm64-v8a`). O workflow do GitHub Actions gera APKs Debug e Release. Consulte [o guia de teste](docs/ANDROID_TESTING.md) para instalar o APK, importar uma BIOS própria e tentar iniciar a BIOS ou uma imagem de jogo. O caminho Android entrega a mídia selecionada ao leitor CD/DVD do núcleo integrado; boot completo, primeiro frame, áudio e compatibilidade de jogos ainda não foram comprovados em aparelho e não devem ser presumidos a partir de um build bem-sucedido.

## BIOS e jogos

Droidsx2 não distribui BIOS, imagens de jogos ou outros arquivos protegidos. O aplicativo trabalha com arquivos fornecidos pelo próprio usuário. Use apenas uma BIOS e imagens de jogos que você tenha direito de utilizar.

## Licença

O repositório está licenciado sob AGPL-3.0. Qualquer futura adaptação de código externo deverá preservar autoria, avisos e licenças aplicáveis antes de ser incorporada ou distribuída.


Hardware data catalog: [docs/ARMSX2_DATA_CATALOG.md](docs/ARMSX2_DATA_CATALOG.md).


### EE DMAC — canais de scratchpad
A implementação original do Droidsx2 agora inclui os canais D8 (scratchpad → RAM principal) e D9 (RAM principal → scratchpad) em modo normal. As transferências atualizam MADR/SADR/QWC, respeitam o wrap dos 16 KiB da scratchpad e passam por uma política comum de habilitação que combina DMAE, master-disable e D_PCR.PCE/CDE. Com PCE ativo, CDE pode manter um canal pendente sem bloquear outro canal habilitado; conclusão e erros continuam sinalizados pelo DMAC. Os modos chain, interleave, MFIFO e arbitragem temporal continuam pendentes.
### VU0/COP2 — estado parcial
O interpretador EE já suporta transferências QMFC2/QMTC2, CFC2/CTC2 para VI0–VI15 e uma fatia dos controles VU0 (STATUS sticky, CLIP, R, I/Q, CMSAR0 e configuração FBRST), além da leitura de VPU_STAT, LQC2/SQC2 e dos desvios BC2F/BC2T/BC2FL/BC2TL. O subconjunto macro-mode implementa VIADD, VISUB, VIADDI, VIAND e VIOR com wrap de 16 bits e VI00 constante zero, além das operações de movimentação sem FMAC VABS, VMOVE e VMR32, com máscara de componentes, e VMFIR/VMTIR para transferências de 16 bits entre VI e VF, além de VNOP como instrução válida sem efeito de estado. Os desvios usam o bit 8 de VPU_STAT e têm cobertura para delay slot e branch-likely. O reset básico dos registradores VU0 pelo FBRST já está implementado, mas ainda não aciona um handshake VIF0. Force-break, aritmética vetorial FMAC macro-mode, atualização real das flags, microprogramas VU0 e VU1 ainda não estão implementados.
