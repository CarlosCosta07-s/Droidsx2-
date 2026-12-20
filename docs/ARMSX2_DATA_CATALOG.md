# Catálogo de dados de hardware PS2

Este catálogo reúne **dados factuais** usados pelo núcleo Droidsx2: intervalos de endereços, registradores, campos de bits, códigos de enumeração e dimensões de memória. Ele não contém rotinas de emulação importadas; otimizações e algoritmos portados/reimplementados são rastreados separadamente em `docs/UPSTREAM_INTEGRATION.md` e `docs/UPSTREAM_CODE_IMPORTS.md`.

## Regra de integração

- As tabelas de endereços e valores foram organizadas em uma estrutura própria no arquivo `hardware_data.hpp`.
- O controlador GIF, o barramento EE, o DMAC, o GS e os periféricos continuam sendo implementações originais do Droidsx2.
- Este catálogo não incorpora funções, classes ou arquivos de implementação do ARMSX2/PCSX2. O núcleo passou a portar/reimplementar otimizações selecionadas em módulos separados; a origem e o tipo de integração ficam registrados no inventário de procedência.
- Valores de compatibilidade observados em um emulador devem ser tratados como referência e confrontados com outros comportamentos e testes; não substituem automaticamente a especificação de hardware.

## Snapshot de referência

Repositório consultado: [ARMSX2/ARMSX2](https://github.com/ARMSX2/ARMSX2), baseado no PCSX2 e publicado sob GPL-3.0+. Para rastreabilidade, os dados deste catálogo foram conferidos no snapshot `a95a915de15502536373e90881d63b41cc77f677`.

Arquivos de referência:
- [Hw.h](https://github.com/ARMSX2/ARMSX2/blob/a95a915de15502536373e90881d63b41cc77f677/pcsx2/Hw.h) — mapa físico EE e endereços de registradores.
- [Vif.h](https://github.com/ARMSX2/ARMSX2/blob/a95a915de15502536373e90881d63b41cc77f677/pcsx2/Vif.h), [Vif_Codes.cpp](https://github.com/ARMSX2/ARMSX2/blob/a95a915de15502536373e90881d63b41cc77f677/pcsx2/Vif_Codes.cpp) e [Vif_Unpack.cpp](https://github.com/ARMSX2/ARMSX2/blob/a95a915de15502536373e90881d63b41cc77f677/pcsx2/Vif_Unpack.cpp) — campos VIF, códigos de comando e tamanhos de dados UNPACK.
- [VUmicro.h](https://github.com/ARMSX2/ARMSX2/blob/a95a915de15502536373e90881d63b41cc77f677/pcsx2/VUmicro.h), [VU.h](https://github.com/ARMSX2/ARMSX2/blob/a95a915de15502536373e90881d63b41cc77f677/pcsx2/VU.h) e [Memory.cpp](https://github.com/ARMSX2/ARMSX2/blob/a95a915de15502536373e90881d63b41cc77f677/pcsx2/Memory.cpp) — tamanhos, registradores e janelas físicas das VUs.
- [IPU.h](https://github.com/ARMSX2/ARMSX2/blob/a95a915de15502536373e90881d63b41cc77f677/pcsx2/IPU/IPU.h) e [IPU_Fifo.h](https://github.com/ARMSX2/ARMSX2/blob/a95a915de15502536373e90881d63b41cc77f677/pcsx2/IPU/IPU_Fifo.h) — campos, códigos de comando e capacidades das FIFOs do IPU.
- [SPU2/regs.h](https://github.com/ARMSX2/ARMSX2/blob/a95a915de15502536373e90881d63b41cc77f677/pcsx2/SPU2/regs.h), [SPU2/defs.h](https://github.com/ARMSX2/ARMSX2/blob/a95a915de15502536373e90881d63b41cc77f677/pcsx2/SPU2/defs.h) e [SPU2/spu2.h](https://github.com/ARMSX2/ARMSX2/blob/a95a915de15502536373e90881d63b41cc77f677/pcsx2/SPU2/spu2.h) — offsets SPU2, cores/vozes, memória, taxa e formatos ADPCM.
- [CDVD/CDVD.cpp](https://github.com/ARMSX2/ARMSX2/blob/a95a915de15502536373e90881d63b41cc77f677/pcsx2/CDVD/CDVD.cpp), [CDVD/CDVD_internal.h](https://github.com/ARMSX2/ARMSX2/blob/a95a915de15502536373e90881d63b41cc77f677/pcsx2/CDVD/CDVD_internal.h) e [CDVD/CDVDcommon.h](https://github.com/ARMSX2/ARMSX2/blob/a95a915de15502536373e90881d63b41cc77f677/pcsx2/CDVD/CDVDcommon.h) — registradores, comandos, estados, tipos de disco e modos de setor.
- [Dmac.h](https://github.com/ARMSX2/ARMSX2/blob/a95a915de15502536373e90881d63b41cc77f677/pcsx2/Dmac.h) e [Dmac.cpp](https://github.com/ARMSX2/ARMSX2/blob/a95a915de15502536373e90881d63b41cc77f677/pcsx2/Dmac.cpp) — canais, campos CHCR, DMA tags, modos, máscaras globais e comportamento observado de QWC normal igual a zero (somente como referência de dados/valores).
- [Gif.h](https://github.com/ARMSX2/ARMSX2/blob/a95a915de15502536373e90881d63b41cc77f677/pcsx2/Gif.h) — registradores GIF, campos de status e capacidade FIFO.
- [GS/GSRegs.h](https://github.com/ARMSX2/ARMSX2/blob/a95a915de15502536373e90881d63b41cc77f677/pcsx2/GS/GSRegs.h) — identificadores A+D, primitivas e formatos de pixel.
- [GS.h](https://github.com/ARMSX2/ARMSX2/blob/a95a915de15502536373e90881d63b41cc77f677/pcsx2/GS.h) — campos CSR/IMR e valores de reset de compatibilidade.
- [MemoryTypes.h](https://github.com/ARMSX2/ARMSX2/blob/a95a915de15502536373e90881d63b41cc77f677/pcsx2/MemoryTypes.h) e [Memory.cpp](https://github.com/ARMSX2/ARMSX2/blob/a95a915de15502536373e90881d63b41cc77f677/pcsx2/Memory.cpp) — tamanhos de memória, aliases e páginas de hardware.
- [IopHw.h](https://github.com/ARMSX2/ARMSX2/blob/a95a915de15502536373e90881d63b41cc77f677/pcsx2/IopHw.h) — registradores e DMA do IOP.
- [IopHwRead.cpp](https://github.com/ARMSX2/ARMSX2/blob/a95a915de15502536373e90881d63b41cc77f677/pcsx2/ps2/Iop/IopHwRead.cpp) — bytes de leitura conhecidos das janelas TOOL da BIOS.
- [ps2tek — EE DMAC](https://israpps.github.io/ps2tek/) — semântica documentada dos campos D_PCR.PCE/CDE e dos gates do controlador.

## Dados agora catalogados

| Subsistema | Dados incluídos |
|---|---|
| Memória EE | 32 MiB RAM, espelhos físicos, scratchpad, BIOS/ROM1/ROM2, alias de memória IOP e memória local do GS |
| Barramento EE | Janelas MMIO de timers, IPU, GIF, VIF, FIFOs, DMA, DMAC, INTC e controladores |
| DMA EE | Endereços CHCR/MADR/QWC/TADR/ASR/SADR dos canais D0–D9; campos CHCR, tags, modos, CTRL/STAT/PCR (CPCOND/CDE/PCE), SQWC/RBSR/RBOR, enablers e flags de interrupção |
| GIF | Registradores CTRL/MODE/STAT/TAG/CNT/P3, FIFO de 16 QW, campos de status e formatos GIFtag |
| VIF | Registradores VIF0/VIF1, comandos e diferenças de suporte, campos STAT/FBRST/ERR/CODE, profundidade das FIFOs e tamanhos dos 16 formatos UNPACK |
| VU0/VU1 | Tamanhos de memória de dados e microprograma, janelas/mirrors EE, contagem/largura de registradores, índices especiais, estados e pipes |
| IPU | Códigos de comando, máscaras de CTRL, campos IDEC/BDEC/CSC, capacidades das FIFOs e limites de bitstream |
| SPU2 | Janela IOP, offsets dos dois cores e 24 vozes/core, registradores de voz/efeitos/SPDIF, RAM, frequências e dimensões ADPCM |
| CDVD | Janela IOP, registradores NCMD/SCMD/status, flags de prontidão, códigos NCMD, estados de unidade, tipos de disco e formatos de setor |
| GS | Páginas de registradores, offsets, CSR/IMR, identificadores A+D, tipos primitivos e PSM |
| IOP | Páginas de hardware 1/3/8, registradores SIO/INTC, timers e endereços de DMA 0–12 |

Os dados ficam centralizados em `app/src/main/cpp/core/include/droidsx2/core/ps2/hardware_data.hpp`. O teste `droidsx2_hardware_data_tests` verifica os endereços, máscaras e valores críticos para reduzir divergência entre tabelas e implementações.

## Limites conhecidos

O catálogo não implementa por si só o DMAC, VIF, IPU, GS, IOP ou SIF. Também não afirma que os registradores já cobertos possuam temporização ou efeitos colaterais completos. Esses comportamentos serão codificados e testados separadamente no Droidsx2.


## Implementação própria atualizada

O controlador `EeDmac` do Droidsx2 implementa o canal GIF (D2) nos modos normal e encadeado EE→GIF. O encadeamento cobre REFE/CNT/NEXT/REF/REFS/CALL/RET/END, TADR/MADR/QWC, pilha ASR0/ASR1, CHCR.TAG, TIE+IRQ, pausa por STADR/FIFO e origem SPR com wrap circular da scratchpad de 16 KiB. Endereços de RAM DMA também aplicam a máscara física de 29 bits (`0x1FFFFFF0`) após o tratamento de SPR. O código de emulação é original. Permanecem pendentes TTE no caminho VIF1, interleave, MFIFO, outros canais e temporização real.


### EE DMA8/DMA9 — scratchpad
Os canais originais D8 (SPR_FROM) e D9 (SPR_TO) agora executam transferências em modo normal: D8 copia da scratchpad para a RAM principal e D9 faz o caminho inverso. MADR, SADR e QWC avançam por quadword, SADR faz wrap circular no limite de 16 KiB, DMAE/master-enable bloqueiam a execução e conclusão/erro atualizam CHCR e DMAC_STAT. Os testes de barramento cobrem as duas direções, wrap, DMAE/master-disable, endereços inválidos e o gate individual D_PCR.PCE/CDE. A política comum do Droidsx2 é aplicada aos serviços originais dos canais implementados; quando PCE está ativo, CDE controla quais canais podem avançar. Os modos chain/interleave, MFIFO e arbitragem temporal não fazem parte desta etapa.
