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

## PPSSPP — referência de otimização móvel

Fontes primárias consultadas:
- [PPSSPP — configurações gráficas recomendadas](https://www.ppsspp.org/docs/settings/recommended/)
- [PPSSPP — configurações gráficas](https://www.ppsspp.org/docs/settings/graphics/)
- [PPSSPP — controles e controles de toque](https://www.ppsspp.org/docs/settings/controls/)
- [PPSSPP — ferramentas de desenvolvimento](https://www.ppsspp.org/docs/development/developer-tools/)

Lições aproveitáveis, sem importar o núcleo nem presumir equivalência entre PSP e PS2:

- O backend Vulkan é recomendado pelo PPSSPP quando está disponível; OpenGL permanece como alternativa de compatibilidade. Droidsx2 só deve oferecer seleção de backend depois de confirmar que a opção altera o renderer realmente usado pelo host Android.
- Escala interna de renderização deve ser ajustável por aparelho e jogo. Para aparelhos limitados, reduzir a resolução interna pode ajudar; não se deve expor um controle fictício antes de conectá-lo ao renderer GS do Droidsx2.
- Frameskip é uma concessão de último recurso: pode reduzir o custo de renderização, mas diminui a fluidez e pode introduzir cintilação. Não ativar automaticamente sem telemetria e teste por jogo.
- Buffering entre CPU e GPU é uma troca entre paralelismo/desempenho e latência. A configuração de baixa latência deve ser avaliada em partidas reais, não copiada diretamente da pilha gráfica PSP.
- A renderização multithread pode reduzir gargalos em backends específicos. Só deve ser habilitada quando o backend escolhido oferecer essa execução e quando a sincronização do GS estiver validada.
- No controle por toque, o PPSSPP oferece layout arrastável, controle de tamanho/opacidade, ocultação por inatividade, deslize entre botões, direcional persistente e calibração do analógico. Droidsx2 já possui editor arrastável, visibilidade por grupo, escala/opacidade, auto-ocultação, deslize do direcional e zona morta/sensibilidade dos analógicos; esta etapa aproxima a apresentação visual do layout de linhas transparentes mostrado na referência.

Estado real do Droidsx2 nesta revisão:
- A sessão de jogo Android continua usando o host PCSX2/ARMSX2 integrado ao alvo nativo único. O interpretador próprio Droidsx2 continua sendo um caminho de diagnóstico, não o backend de gameplay.
- O HUD Android lê um snapshot do monitor nativo: FPS, velocidade da emulação, ocupação de EE/GS/VU, uso de GPU quando o backend oferece timer, tempo médio de frame e estado térmico oficial do Android. A amostragem de desempenho ocorre uma vez por segundo e não depende da taxa de atualização do painel. O ADPF continua opcional. O modo sustentado permanece opt-in, mas é suspenso quando o Android informa estado térmico severo ou superior; se a leitura térmica não estiver disponível, o modo sustentado não é ativado. Ainda não há controles Droidsx2 próprios e comprovadamente ligados à escala interna GS, frameskip ou fila de comandos do renderer.
- A próxima otimização deve começar por medir frame time, tempo de CPU/GPU e estabilidade térmica em aparelhos ARM64. Só depois disso devem ser adicionados perfis automáticos ou opções gráficas; valores de FPS isolados não identificam o gargalo.
- As recomendações deste estudo descrevem princípios técnicos observados na documentação do PPSSPP. Não implicam que código, configurações ou resultados de um emulador PSP sejam diretamente transferíveis para PS2.

### Otimização do caminho de entrada Android

O PPSSPP reforça a importância de manter os caminhos quentes pequenos e evitar sincronização e trabalho repetido. No Droidsx2, cada movimento do analógico virtual podia chamar quatro vezes `NativeApp.setPadButton`, mesmo quando a pressão quantizada de uma direção não havia mudado.

A camada `VirtualPadOutputState` agora guarda a última pressão enviada por tecla. O dispatcher só cruza a JNI quando o valor realmente muda; a pressão continua com a resolução inteira de 0 a 32767. Ao ocultar o painel ou desmontar a tela da partida, as teclas ainda pressionadas são liberadas e o cache é limpo. Testes unitários cobrem valores repetidos, transição entre lados do eixo, liberação e limites de pressão.

Esta mudança reduz chamadas JNI redundantes no caminho dos controles. Ela não altera a frequência de emulação, a precisão do núcleo, o número de frames renderizados nem constitui uma medição de aumento de FPS.

### Desempenho sustentado no Android

A opção "Desempenho sustentado para sessões longas" usa `PowerManager.isSustainedPerformanceModeSupported()` e `Window.setSustainedPerformanceMode()`. Ela é opt-in, fica ativa apenas enquanto uma sessão de jogo está em execução e só é aplicada quando o aparelho declara suporte. O desligamento é feito ao parar a sessão ou remover a tela.

Fontes oficiais:
- [Android — PowerManager.isSustainedPerformanceModeSupported](https://developer.android.com/reference/android/os/PowerManager#isSustainedPerformanceModeSupported())
- [Android — Performance Hint API (ADPF)](https://source.android.com/docs/core/perf/performance-hint-api)

O modo sustentado solicita uma condição de desempenho mais consistente por períodos prolongados; não é um overclock e não garante aumento de FPS. O comportamento é definido pelo fabricante e pode reduzir os picos de desempenho para preservar consistência. O ADPF existente permanece separado: ele envia dicas para o escalonador, enquanto o modo sustentado solicita o perfil de operação da janela. Nenhum dos dois deve ser anunciado como ganho comprovado sem medições em aparelho.

## Primeiro marco concluído no motor próprio

A camada EeMemory implementa RAM principal, scratchpad e janela da ROM principal, além de testes de aliases, leitura/escrita little-endian, proteção de ROM e reset. O carregador usa o arquivo fornecido pelo usuário e mapeia os primeiros 4 MiB como ROM principal. Não valida ainda ROMDIR/ROMVER nem carrega ROM1/ROM2.

O próximo marco é implementar TLB/COP0 e MMIO suficientes para um interpretador EE de referência. Até lá, carregar uma BIOS não equivale a iniciar o sistema PS2.

## Fontes primárias

- PCSX2 Memory.cpp: https://github.com/PCSX2/pcsx2/blob/master/pcsx2/Memory.cpp
- PCSX2 Memory.h: https://github.com/PCSX2/pcsx2/blob/master/pcsx2/Memory.h
- PCSX2 BiosTools.cpp: https://github.com/PCSX2/pcsx2/blob/master/pcsx2/ps2/BiosTools.cpp
- ARMSX2 Android JNI: https://github.com/ARMSX2/ARMSX2/blob/82ebc6e67e0362784e031b786cef1c755de454fb/platforms/android/app/src/main/cpp/native-lib.cpp
- ARMSX2 Android CMake: https://github.com/ARMSX2/ARMSX2/blob/82ebc6e67e0362784e031b786cef1c755de454fb/platforms/android/app/src/main/cpp/CMakeLists.txt

## Otimização Android — padrões observados e plano de validação (dezembro de 2026)

### Emuladores e recompiladores

- **PPSSPP:** a documentação recomenda Dynarec/JIT como núcleo de CPU de melhor desempenho geral; o IR Interpreter é uma alternativa intermediária mais rápida que interpretar instruções MIPS individualmente em alguns casos. Para GPU, Vulkan é recomendado quando compatível; em aparelhos limitados, reduzir primeiro a resolução interna e deixar frameskip como último recurso. O Droidsx2 deve adotar a mesma ordem de diagnóstico, mas com as regras de GS/EE do PS2.
- **Dolphin:** as opções Hybrid Ubershaders ilustram como reduzir stutter de compilação de shaders sem pagar sempre o custo de manter shaders genéricos ativos. A lição transferível é medir e gerenciar compilação/cache de shaders no GS; não copiar o pipeline de GameCube/Wii.
- **NetherSX2:** o projeto documenta que as configurações padrão Optimal/Safe são a base de compatibilidade e desempenho e que o melhor renderer/ajuste varia entre GPUs e variantes do núcleo. Vulkan e a redução de readbacks podem ajudar em determinados aparelhos, mas devem permanecer vinculados a suporte real e perfis testados por jogo.
- **ARMSX2 v2.9:** a cobertura pública sobre a atualização descreve Automatic Performance Tuning que altera uma configuração por vez, além de recompilação AOT de VU1 e execução do IOP em thread separada. Isso reforça a necessidade de testes A/B isolados e métricas por subsistema. O Droidsx2 deve reimplementar a lógica própria e preservar os valores/efeitos observáveis; não importar o núcleo ou assumir que paralelismo sempre melhora todos os SoCs.
- **Recompilações estáticas Android:** projetos como Zelda64Recomp Android mostram o potencial de transformar um jogo específico em código nativo ARM64, com requisitos Vulkan/GPU explícitos. São exemplos de arquitetura por jogo, não substitutos diretos de um emulador universal de PS2: cada port recompilado conhece previamente o binário e não precisa implementar uma VM completa de hardware.

### Ferramentas de medição

- **Android Performance Analyzer (APA):** ferramenta de profiling do ecossistema Android anunciada em 19/05/2026, com System Profiler em beta pública para CPU, GPU, memória e energia. É a ferramenta prioritária para capturar traces no aparelho.
- **Perfetto:** usar traces de escalonamento, frequências de CPU, filas e eventos do sistema para distinguir saturação de CPU, contenção e limitação térmica.
- **Android GPU Inspector (AGI):** usar System/Frame Profiler e contadores quando o aparelho/driver oferecer suporte. As fontes Android documentam suporte a contadores de Adreno, Mali e PowerVR; a presença de suporte deve ser verificada no dispositivo concreto.
- **Android Performance Tuner/ADPF:** APT é orientado a telemetria de qualidade/configuração por dispositivo e cenas; ADPF orienta o uso sustentável dos recursos térmicos e de CPU. O Droidsx2 já apresenta um snapshot nativo no HUD; ainda faltam traces de aparelho e benchmarks repetíveis.

### Corpus proposto para teste de PS2

A lista abaixo serve para detectar regressões e separar cargas, não para classificar universalmente os jogos. Relatos e comparativos públicos de emulação Android usam repetidamente títulos como *Black*, *God of War II*, *Gran Turismo 4*, *Shadow of the Colossus*, *Zone of the Enders: The 2nd Runner*, *Burnout 3* e *The Simpsons: Hit & Run*. O conjunto deve combinar esses casos mais pesados com um baseline mais leve, como *Final Fantasy X* ou *Marvel vs. Capcom 2*. Cada teste precisa registrar serial/CRC, região, cena/rota, duração, renderer, resolução interna, escala de EE/VU, configurações por jogo e versão exata do APK.

Para cada execução, coletar:
1. FPS e velocidade da emulação, com média, mediana e 1% low.
2. Frame time médio, p95 e p99; quedas e stutter após aquecimento.
3. Uso EE, IOP, VU, GS e GPU quando o monitor nativo fornecer esses valores.
4. Memória residente, temperatura/thermal status, consumo aproximado e frequências disponíveis no trace.
5. Qualidade visual: regressões de blending, readbacks, efeitos, sincronização e áudio.

Não escolher um único "melhor ajuste Android". Primeiro classificar o gargalo (EE/IOP/VU, GS/GPU, memória, shader compilation ou thermal throttling); depois alterar uma variável por vez. Frameskip, readback skip, underclock e hacks por jogo só podem ser adicionados como opções explícitas e testadas, pois podem trocar velocidade por compatibilidade.

### Próximas etapas técnicas do Droidsx2

1. Fechar o CI e a comparação diferencial do lote de shifts EE constantes e variáveis já encaminhado para `EeIntegerAlu`.
2. Adicionar medições nativas de tempo por subsistema, evitando estimar carga a partir de FPS isolado.
3. Medir e reduzir custos de chamadas/janelas JNI, alocações e sincronizações do caminho Android sem bloquear callbacks de áudio ou de GPU.
4. Só então conectar ajustes reais de resolução GS, política de readback e fila de comandos ao renderer usado no APK.
5. Migrar EE, IOP, VU, GS e SPU2 em blocos pequenos com valores de hardware preservados, teste de referência e integração no runtime antes de avançar.



### Diagnóstico de clocks e posicionamento no Droidsx2

O menu de jogo agora oferece uma captura manual de CPU/GPU, limites de frequência observados, zonas térmicas e posicionamento de threads. A leitura do host via sysfs é executada apenas após toque do usuário, em worker de I/O; ela não é consultada no loop de emulação nem substitui o uso de CPU/GPU do monitor de performance. Nós sysfs podem estar ausentes ou bloqueados pelo fabricante, por isso o app mostra "indisponível" sem fabricar valores. Os clocks representam amostras instantâneas; para obter tendências, a próxima etapa é comparar várias capturas em uma cena estável e cruzá-las com traces Perfetto/APA.


### Diagnóstico manual de clocks e posicionamento

O host nativo já fornece uma captura JSON de clocks atuais de CPU/GPU, limites da política de frequência, zonas térmicas e posicionamento de threads. O frontend agora a expõe por uma ação manual no HUD, executada em `Dispatchers.IO`; não há polling periódico desses arquivos durante gameplay. A amostra é instantânea e deve ser combinada com o HUD de uso EE/GS/VU/GPU e com traces Perfetto/APA. Como fabricantes podem ocultar ou renomear nós sysfs, dados ausentes são exibidos como indisponíveis, nunca inferidos.


### Uso dos mesmos handlers na referência interna EE

Os handlers do interpretador de referência `EeInterpreter` agora chamam as mesmas funções `EeIntegerAlu` usadas pelos patches no runtime ativo, incluindo shifts de 32/64 bits constantes e variáveis. Isso evita duas implementações próprias divergirem durante a migração. Foram incluídos casos de execução para shift count 31/63, extensão de sinal e deslocamento de 32 bits.


### Índice de blocos do EE por página de código

A atualização ARMSX2 2.9.6 descreve um índice de blocos do EE/IOP organizado por página de memória, reduzindo o trabalho de inserir e localizar blocos quando o jogo gera novo código. O cache decodificado próprio do Droidsx2 foi ajustado com uma tabela hash fixa de páginas virtuais e uma máscara de 64 bits por página para localizar os blocos residentes. A política continua limitada a 64 blocos, não faz alocações dinâmicas, e valida cada bloco contra as gerações da memória e o mapeamento TLB antes de devolver um hit. Um teste com 24 páginas verifica que a busca de uma página examina somente os candidatos daquela página. Esta otimização prepara o recompilador próprio; o cache JIT ainda não executa no caminho de gameplay Android, então ela não deve ser contabilizada como ganho atual de FPS.


### Cobertura do recompilador ARM64 próprio — shifts EE

O compilador de blocos AArch64 próprio agora aceita `SLL/SRL/SRA`, `SLLV/SRLV/SRAV`, `DSLL/DSRL/DSRA`, variantes `DSLL32/DSRL32/DSRA32` e shifts variáveis `DSLLV/DSRLV/DSRAV`. Os shifts word usam instruções W e emitem `SXTW` antes de gravar o GPR, preservando a extensão de sinal do R5900. Os casos de 64 bits usam instruções X. Os testes comparam os words gerados com codificações montadas independentemente por assembler AArch64. A cobertura amplia o JIT próprio, mas ele continua dormente e ainda não substitui o recompilador do backend no jogo Android.
