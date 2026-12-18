# Estudo técnico PCSX2 e Android/ARM64

**Objetivo:** orientar o desenvolvimento de um emulador PS2 independente, exclusivo para Android.

## Decisão de arquitetura

Droidsx2 mantém seu próprio motor C++ e sua própria fronteira JNI. O PCSX2 é a referência primária para entender o hardware do PlayStation 2 e validar comportamento. O ARMSX2 é uma referência de engenharia para estudar como um emulador PS2 é adaptado para ARM64 e Android. O ARMSX2 não é o núcleo de Droidsx2 e não é compilado, ligado ou empacotado pelo aplicativo.

O submódulo external/ARMSX2 permanece fixado em 82ebc6e67e0362784e031b786cef1c755de454fb exclusivamente para consulta. O CI não o inicializa.

## PCSX2 — referência do hardware PS2

Repositório: https://github.com/PCSX2/pcsx2

Áreas prioritárias de estudo:
- pcsx2/Memory.cpp e pcsx2/Memory.h: memória do EE, ROM, scratchpad, IOP e tradução de endereços.
- pcsx2/R5900/: comportamento do Emotion Engine e seus caminhos de execução.
- pcsx2/Iop/: processador IOP, temporização e dispositivos associados.
- pcsx2/VUmicro/: VU0/VU1 e microprogramas.
- pcsx2/GS/: Graphics Synthesizer, renderizadores e sincronização.
- pcsx2/SPU2/: som e temporização de áudio.

O código do PCSX2 é uma base de conhecimento técnico. A implementação Android não depende da interface Qt nem dos serviços desktop. Qualquer reutilização futura de código exigirá análise de origem, licença e obrigações de redistribuição.

## ARMSX2 — referência de implementação Android/ARM64

Repositório: https://github.com/ARMSX2/ARMSX2

Áreas úteis para estudo na revisão fixada:
- CMake Android: organização de targets NDK e dependências nativas.
- JNI: inicialização e encaminhamento de eventos para o host Android.
- EmulationSurface: ciclo de vida da superfície Android.
- pcsx2/arm64/: referência de rotinas e recompilação em AArch64.
- Oboe e Vulkan/OpenGL: referências para backends móveis.

Não copiar o aplicativo inteiro nem ligar sua biblioteca de emulação. As lições são convertidas em interfaces e implementações pertencentes ao Droidsx2, com testes próprios.

## Referências adicionais

- Dolphin: biblioteca Android, armazenamento SAF, controle de sessão e mapeamento de gamepads.
- PPSSPP: seleção de backend gráfico, cache de shaders e perfis de desempenho móvel.
- Play!: referência complementar de JNI, superfície Android e entrada em um emulador de PS2 com arquitetura própria.

Esses projetos não substituem a especificação do hardware PS2 e não são dependências do Droidsx2.

## Lições a aplicar

### JNI e ciclo de vida

Manter uma fronteira JNI pequena com operações de alto nível. Executar futuramente o loop de emulação fora da thread principal. Pausa, retomada, destruição da superfície e encerramento precisam ser explícitos e sincronizados.

### ARM64 e desempenho

Começar com um interpretador de referência correto. Depois, comparar resultados com testes determinísticos antes de otimizar caminhos quentes com código ARM64/JIT. Não implementar JIT antes de existir especificação de execução e testes de referência.

### Primeira aplicação de otimização ARM64

A revisão upstream mais recente consultada do ARMSX2 foi a release 3.0.4, commit `1a505bd7714a6a675752fd4a3c32a4aaf78a4eee` (18 de dezembro de 2026). O projeto documenta recompilação nativa ARM64 para EE, IOP e VUs, além de manter o interpretador como referência de correção. O Droidsx2 aplica a mesma direção em etapas pequenas e testáveis, sem incorporar o núcleo do ARMSX2:

- `EeMemory` usa `memcpy` de tamanho fixo para leituras/escritas de 16/32/64 bits em hosts little-endian, produzindo loads/stores nativos e preservando acessos desalinhados seguros na camada de memória.
- `PADDUW` usa `vqaddq_u32` no AArch64 para somar quatro palavras de 32 bits com saturação; a implementação escalar permanece como referência e para testes host.
- O CI compila Debug e Release para `arm64-v8a`, garantindo que a variante NEON e a configuração otimizada do NDK sejam compiladas.
- Não fixamos `-mcpu` em um modelo específico de SoC, preservando compatibilidade entre aparelhos ARM64. Também não ativamos `-ffast-math` no motor, pois alterações de semântica numérica são inaceitáveis em um emulador.

Essa primeira etapa reduz trabalho escalar em transferências de memória e na operação vetorial identificada no caminho de bootstrap da BIOS. O ganho global ainda não foi medido em dispositivo; o benchmark ARM64 continua obrigatório antes de alegar melhoria percentual ou ampliar a estratégia para um JIT.

### Emissão de código ARM64

O motor possui um emissor AArch64 próprio para um subconjunto inicial de operações inteiras sem efeitos laterais de exceção: DADDU, DSUBU, AND, OR, XOR, NOR, DADDIU, ANDI, ORI, XORI e LUI. O compilador gera apenas o prefixo linear seguro do bloco; branch, delay slot, SYSCALL, BREAK, ERET e opcodes desconhecidos permanecem no interpretador. A imagem contém PC de retomada, contador de instruções e stamps das páginas de código. Uma cache de quatro imagens invalida o código gerado quando a memória ou o TLB deixam os opcodes obsoletos.

Esta etapa produz words AArch64 e verifica o resultado contra uma sequência de referência montada independentemente. Ela ainda não mapeia memória executável nem chama os bytes. A próxima etapa Android será W^X (escrita RW, depois execução RX), limpeza do instruction cache e validação diferencial no dispositivo antes de ativar qualquer caminho de execução recompilada.

### Vídeo

Manter o estado do GS independente da superfície Android. Tratar destruição e recriação da Surface como eventos normais. Vulkan e OpenGL devem ser avaliados em aparelhos reais; nenhum backend é declarado funcional neste marco.

### Áudio

Manter DSP/SPU2 e mixagem separados da saída Android. Oboe é uma opção a avaliar; o callback de áudio não poderá bloquear em I/O nem na thread da interface.

### Entrada e armazenamento

Separar estados lógicos do controle PS2 dos dispositivos Android. Usar Storage Access Framework para BIOS, jogos e cartões de memória, preservando permissões persistentes de URI quando concedidas.

### Temperatura e bateria

Medir desempenho sustentado e temperatura em aparelhos de teste. Ajustes automáticos devem ser transparentes, reversíveis e baseados em medições.

## Primeiro marco concluído no motor próprio

A camada EeMemory implementa RAM principal, scratchpad e janela da ROM principal, além de testes de aliases, leitura/escrita little-endian, proteção de ROM e reset. O carregador usa o arquivo fornecido pelo usuário e mapeia os primeiros 4 MiB como ROM principal. Não valida ainda ROMDIR/ROMVER nem carrega ROM1/ROM2.

O próximo marco é implementar TLB/COP0 e MMIO suficientes para um interpretador EE de referência. Até lá, carregar uma BIOS não equivale a iniciar o sistema PS2.

## Fontes primárias

- PCSX2 Memory.cpp: https://github.com/PCSX2/pcsx2/blob/master/pcsx2/Memory.cpp
- PCSX2 Memory.h: https://github.com/PCSX2/pcsx2/blob/master/pcsx2/Memory.h
- PCSX2 BiosTools.cpp: https://github.com/PCSX2/pcsx2/blob/master/pcsx2/ps2/BiosTools.cpp
- ARMSX2 Android JNI: https://github.com/ARMSX2/ARMSX2/blob/82ebc6e67e0362784e031b786cef1c755de454fb/platforms/android/app/src/main/cpp/native-lib.cpp
- ARMSX2 Android CMake: https://github.com/ARMSX2/ARMSX2/blob/82ebc6e67e0362784e031b786cef1c755de454fb/platforms/android/app/src/main/cpp/CMakeLists.txt