# Estudo de emuladores Android e escolha da base técnica

**Data da revisão:** 18 de dezembro de 2026  
**Objetivo:** orientar um emulador de PlayStation 2 desenvolvido exclusivamente para Android, aproveitando o núcleo PCSX2 sem carregar uma interface de desktop para o aplicativo.

Este documento registra uma análise de arquitetura e código-fonte. Ele não afirma que qualquer projeto examinado já foi incorporado ou compilado dentro do Droidsx2.

## Conclusão executiva

A descoberta mais relevante é o **ARMSX2**, uma derivação do PCSX2 voltada a ARM64. Seu README declara que o fork implementa recompiladores JIT para EE, IOP, VU0 e VU1, além de manter um aplicativo Android próprio em `platforms/android`.

Por isso, o ARMSX2 é atualmente o candidato mais promissor para ser a referência técnica do núcleo ARM64 do Droidsx2. Isso não significa importar o projeto inteiro sem revisão: precisamos fixar uma revisão, auditar as diferenças em relação ao PCSX2 original, verificar licenças e dependências e comprovar a compilação Android com NDK real antes de adotá-lo.

**Revisão examinada do ARMSX2:** `82ebc6e67e0362784e031b786cef1c755de454fb` (branch `master`, consultada em 18/12/2026).

## Projetos examinados

### 1. ARMSX2 — candidato principal para o núcleo ARM64

Repositório: https://github.com/ARMSX2/ARMSX2

O projeto se descreve como um fork do PCSX2. Seu README afirma que o upstream PCSX2 oferece interpretação ARM64, mas não os recompiladores JIT de alto desempenho para EE, IOP, VU0, VU1 e fast memory. O fork declara implementar esses recompiladores e possuir testes unitários extensivos. Essas são afirmações do próprio projeto; Droidsx2 ainda precisa verificá-las com testes independentes.

O repositório contém uma implementação Android real:
- Aplicativo Kotlin em `platforms/android/app`.
- Biblioteca nativa C++ e ponte JNI em `platforms/android/app/src/main/cpp/native-lib.cpp`.
- Ponto de entrada CMake Android separado, compilando o núcleo compartilhado `common/` e `pcsx2/`.
- Backend de áudio Oboe.
- SDL3 para parte dos serviços de plataforma e entrada.
- Caminhos gráficos Vulkan e OpenGL.
- Código Android para superfície de vídeo, controles, bateria, identificação de hardware e diagnóstico de GPU.

Partes técnicas que merecem estudo:
- `pcsx2/arm64/`: recompiladores e código específico AArch64.
- `platforms/android/app/src/main/cpp/native-lib.cpp`: fronteira nativa, inicialização, controle da VM e funções expostas ao aplicativo.
- `platforms/android/app/src/main/cpp/CMakeLists.txt`: ligação do núcleo ao target Android.
- `platforms/android/app/src/main/java/com/armsx2/runtime/EmulationSurface.kt`: ciclo de vida da superfície Android, alterações de tamanho, rotação e atualização da superfície nativa.
- `platforms/android/app/src/main/java/com/armsx2/DeviceTier.kt`: leitura defensiva de núcleos de CPU e memória para sugerir configurações iniciais.
- `platforms/android/app/src/main/java/com/armsx2/BatteryWatcher.kt`: leitura de bateria por broadcast, com histerese para evitar alertas repetidos.

**Ressalva:** o ponto de entrada CMake Android examinado contém comentários indicando que partes da ligação ainda precisavam de validação com um NDK Android real. Mesmo havendo distribuição Android anunciada e commits recentes no app, não devemos tratar README ou comentários como prova suficiente de que a revisão exata compila no nosso ambiente. A primeira verificação deve reproduzir o build da revisão fixada.

**Decisão:** avaliar ARMSX2 como primeira opção de base ARM64, preservando Droidsx2 como aplicativo exclusivamente Android. Não copiar cegamente o aplicativo inteiro nem remover a rastreabilidade do PCSX2 upstream.

### 2. AndroSX2Core — referência de port Android direto do PCSX2

Repositório: https://github.com/hugo94110/AndroSX2Core

Este projeto documenta uma integração nativa do PCSX2 com Android. Seu README informa:
- Baseado em PCSX2 v1.7.2310.
- Alvo `arm64-v8a`.
- Recompiladores EE/VU/IOP retargetizados para AArch64 usando VIXL.
- Renderizadores GS por software, OpenGL e Vulkan.
- Áudio Oboe.
- Ponte JNI em `native-lib.cpp`.
- SDL2 adaptado para superfície, entrada e sensores Android.
- Geração de `libemucore.so` e `libSDL2.so`.

A limitação central é que o repositório contém o lado nativo, não um aplicativo Android completo. Além disso, a base declarada é PCSX2 v1.7.2310, portanto existe risco de divergência relevante em relação ao núcleo mais atual. É uma referência útil para entender decisões de portabilidade e interfaces JNI, mas não deve substituir automaticamente uma base mais recente.

### 3. Dolphin — referência de aplicativo Android maduro

Repositório: https://github.com/dolphin-emu/dolphin

O Dolphin mantém um projeto Gradle Android e compila componentes nativos em CMake. Seu código Android separa biblioteca nativa, atividade de emulação, biblioteca de jogos, configurações, seleção de arquivos e mapeamento de controles.

Partes úteis para estudar:
- `NativeLibrary.kt`: fronteira entre Kotlin e código nativo.
- `EmulationActivity.kt`: atividade de execução.
- `features/input/`: modelos, detecção de dispositivos e mapeamento.
- `features/settings/`: modelo de configurações.
- `features/DocumentProvider.kt`: integração com documentos e armazenamento Android.

O maior valor do Dolphin para Droidsx2 está no desenho do aplicativo, gerenciamento de biblioteca, ciclo de vida, armazenamento por documentos e entrada — não em copiar seu motor gráfico, que emula hardware diferente.

### 4. PPSSPP — referência de renderização e build móvel

Repositório: https://github.com/hrydgard/ppsspp

O PPSSPP mantém um módulo Android Gradle ligado ao código C/C++ nativo. Sua estrutura de build usa NDK e oferece diferentes caminhos gráficos. A documentação de configurações recomenda Vulkan em muitos dispositivos compatíveis e mantém OpenGL como alternativa de compatibilidade.

O que interessa ao Droidsx2:
- seleção de backend gráfico com fallback;
- separação entre UI Android e renderizador nativo;
- pipeline de shaders e cache;
- opções gráficas graduais, com padrões conservadores;
- adaptação a diferentes GPUs e drivers.

Vulkan não deve ser obrigatório. O aplicativo deve detectar capacidades reais e oferecer OpenGL quando o caminho Vulkan não for confiável naquele dispositivo.

### 5. Play! — referência específica de integração PS2/Android

Repositório: https://github.com/jpd002/Play-

O Play! é outro emulador de PS2 com código C++ e suporte Android. Sua pasta `Source/ui_android` é uma referência direta de como um núcleo de PS2 pode ser ligado ao Android:
- CMake compila o núcleo PlayCore junto com adaptadores GS OpenGL e Vulkan.
- `NativeInterop.cpp` usa JNI para criar, inicializar, pausar e retomar a máquina virtual.
- O backend Vulkan Android trabalha com `ANativeWindow` e recria a superfície quando a janela muda.
- `InputManager.cpp` encaminha botões e eixos e usa `static_assert` para verificar que os identificadores de controle Kotlin/C++ correspondem.
- A camada de áudio Android tem backend próprio.

É uma referência valiosa para superfície gráfica, JNI, entrada e ciclo de vida. Entretanto, Play! possui arquitetura de emulação própria; não é um núcleo PCSX2 e não deve ser misturado ao motor escolhido para Droidsx2.

### 6. NetherSX2/AetherSX2 — referência de experiência e ajustes

Projetos:
- https://github.com/Trixarian/NetherSX2-classic
- https://github.com/Trixarian/NetherSX2-patch

Esses projetos são úteis para estudar opções de controle, compatibilidade e ajustes percebidos pelo jogador. Porém, NetherSX2 se apresenta principalmente como uma distribuição de patches sobre versões existentes do AetherSX2. Isso não equivale a uma base completa e limpa de código-fonte de emulador Android. Não é a escolha indicada para servir de fundação de código do Droidsx2.

## Lições práticas que serão aplicadas ao Droidsx2

### Núcleo e fronteira JNI

A JNI deve expor operações de alto nível: inicializar, iniciar jogo, pausar, retomar, encerrar, enviar entrada e consultar métricas. Não deve ser chamada repetidamente para cada vértice, amostra de áudio ou pequena operação do loop de emulação.

A execução do emulador deve ocorrer fora da thread principal do Android. O controle de parada deve ser explícito, sincronizado e testado para evitar corrida entre pausa, encerramento, perda de foco e destruição da superfície.

### Vídeo

O renderizador deve receber uma superfície nativa Android e suportar sua destruição e recriação. Uma mudança de orientação, janela ou retomada do aplicativo não pode deixar o GS usando uma superfície inválida.

Ordem de preferência a validar:
1. Vulkan quando os recursos exigidos e o driver passarem nos testes.
2. OpenGL como alternativa de compatibilidade.
3. Renderizador por software como diagnóstico ou compatibilidade, pois pode ser pesado para uso normal de PS2.

O backend selecionado deve ser visível nas informações de diagnóstico. Não se deve exigir instalação de drivers externos para o uso básico.

### Áudio

Oboe é a referência mais forte entre os projetos Android estudados para áudio nativo de baixa latência. O áudio deve usar callback dedicado, buffers dimensionados por medição, tratamento de interrupções e mudança de rota de áudio. A renderização e a thread de interface não podem bloquear o callback de áudio.

### Controles

Separar a camada de dispositivos Android da representação do controle PS2. O modelo deve suportar:
- tela sensível ao toque;
- controles USB e Bluetooth;
- mapeamento por dispositivo e por perfil;
- eixos analógicos e gatilhos com deadzones configuráveis;
- vibração quando o dispositivo e o backend permitirem;
- confirmação de que os códigos de botões e eixos correspondem entre Kotlin e C++.

O teste com `static_assert` do Play! é um padrão útil para prevenir divergência de identificadores.

### Armazenamento

Adotar o Storage Access Framework para seleção de jogos, BIOS e arquivos do usuário, mantendo permissões persistentes de URI quando concedidas. Não depender de caminhos absolutos que não são garantidos pelo armazenamento moderno do Android.

### Perfil de dispositivo, bateria e temperatura

Usar modelo do SoC, recursos de CPU/GPU, memória disponível e resultados de benchmark para sugerir configurações iniciais. Essas classificações devem ser sugestões reversíveis, não bloqueios rígidos.

Monitorar bateria e estado térmico sem criar polling constante desnecessário. Qualquer ajuste automático de resolução ou desempenho deve ser gradual, transparente e reversível.

## Decisão técnica proposta

1. **Base do núcleo:** testar a revisão fixada do ARMSX2 antes de iniciar um port manual do PCSX2 atual. É a opção mais alinhada à meta PCSX2 + ARM64.
2. **Comparação histórica:** usar AndroSX2Core para estudar uma integração mais enxuta baseada em uma versão antiga do PCSX2, sem assumir que seus patches devam ser trazidos.
3. **Host Android:** manter o aplicativo Droidsx2 em Kotlin/Compose e desenvolver uma camada nativa enxuta, usando como referências o host Android do ARMSX2, Dolphin e Play!.
4. **Renderização:** Vulkan como caminho principal a validar, OpenGL como fallback; não assumir que backend desktop funciona no Android sem adaptação.
5. **Áudio:** avaliar Oboe como backend nativo.
6. **Escopo de plataforma:** produzir e testar apenas o aplicativo Android e a ABI `arm64-v8a`. Suporte a desktop, iOS ou outras plataformas está fora do projeto.

## Próximo gate técnico

Antes de importar milhares de arquivos para o Droidsx2:
- [ ] Fixar o commit do ARMSX2 e registrar a relação com o commit-base do PCSX2.
- [ ] Comparar alterações de ARM64, GS/Vulkan, áudio e Android host.
- [ ] Reproduzir o build Android com a versão de NDK exigida.
- [ ] Confirmar que o APK inicia e que a biblioteca nativa carrega em um dispositivo ARM64.
- [ ] Fazer um teste mínimo do recompilador ARM64 e comparar resultados com o interpretador.
- [ ] Auditar licenças de código, dependências e assets antes de importar ou redistribuir qualquer componente.

O critério não é apenas gerar um APK: é demonstrar que o núcleo real inicializa no Android, que superfície e áudio funcionam e que a execução ARM64 é correta.

## Fontes principais

- PCSX2: https://github.com/PCSX2/pcsx2
- ARMSX2, revisão examinada: https://github.com/ARMSX2/ARMSX2/tree/82ebc6e67e0362784e031b786cef1c755de454fb
- ARMSX2 Android CMake: https://github.com/ARMSX2/ARMSX2/blob/82ebc6e67e0362784e031b786cef1c755de454fb/platforms/android/app/src/main/cpp/CMakeLists.txt
- ARMSX2 Android JNI: https://github.com/ARMSX2/ARMSX2/blob/82ebc6e67e0362784e031b786cef1c755de454fb/platforms/android/app/src/main/cpp/native-lib.cpp
- AndroSX2Core: https://github.com/hugo94110/AndroSX2Core
- Dolphin: https://github.com/dolphin-emu/dolphin
- PPSSPP: https://github.com/hrydgard/ppsspp
- Play!: https://github.com/jpd002/Play-
- NetherSX2: https://github.com/Trixarian/NetherSX2-classic
