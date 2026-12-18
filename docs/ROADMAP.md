# Roteiro de desenvolvimento

O roteiro prioriza alcançar um primeiro boot reproduzível antes de investir em funcionalidades cosméticas.

## M0 — Fundação Android

- [x] Criar projeto Android e módulo de aplicativo.
- [x] Configurar Kotlin, Compose, CMake e NDK.
- [x] Criar a fronteira inicial Kotlin/JNI/C++.
- [x] Adicionar Gradle Wrapper 9.4.1 e alinhar AGP/Kotlin/NDK com a revisão de referência.
- [x] Validar o build do shell de diagnóstico em CI e gerar o APK correspondente.
- [ ] Instalar e abrir um APK em dispositivo ARM64.

**Estado:** o APK de diagnóstico foi gerado no CI; o teste em aparelho continua pendente.

## M1 — Escolher e integrar o núcleo ARM64 derivado do PCSX2

- [x] Estudar ports e aplicativos Android de referência.
- [x] Identificar ARMSX2 como candidato prioritário por declarar recompiladores ARM64 e manter um host Android.
- [x] Fixar a revisão `82ebc6e67e0362784e031b786cef1c755de454fb` do ARMSX2 como submódulo.
- [x] Inspecionar o ponto de entrada CMake Android, o target JNI `emucore`, os serviços de superfície e os backends Oboe/SDL3/Vulkan.
- [ ] Comparar em profundidade as alterações de EE, IOP, VU e GS com o PCSX2 correspondente.
- [ ] Auditar licenças, dependências e avisos de terceiros antes de importar ou distribuir código.
- [x] Configurar o CMake Android do ARMSX2 com NDK real e iniciar a compilação Ninja do target `emucore`.
- [x] Preparar as dependências Shaderc nas revisões fixadas.
- [x] Identificar a falta do target Rust `aarch64-linux-android` e adicionar sua instalação ao workflow de CI.
- [ ] Concluir a compilação e linkagem de `emucore`; a primeira tentativa parou no `librashader` antes de gerar a biblioteca.
- [x] Mapear callbacks exigidos por `initialize()` e criar a interface Java JNI mínima.
- [x] Implementar o primeiro controlador de sessão com worker dedicado para `runVMThread()` e executor separado para pause/resume/shutdown.
- [x] Despachar mudanças de estado Compose para a thread principal e descartar callbacks atrasados de sessões anteriores.
- [x] Manter pedidos de encerramento pendentes durante a inicialização da VM.
- [x] Aguardar a superfície Android antes do boot nativo e impedir o início quando ela não estiver pronta.
- [x] Criar a ponte `SurfaceView` para criar, redimensionar e destruir a superfície nativa.
- [x] Preparar assets de runtime no APK experimental e copiá-los para `DataRoot/resources` antes de `initialize()`.
- [x] Criar fluxo inicial de seleção/importação privada de BIOS e seleção de imagem por URI.
- [ ] Revisar e validar o ciclo de vida da sessão em dispositivo ARM64.
- [x] Adicionar modo Gradle experimental que aponta diretamente ao CMake do submódulo, sem inclusão incorreta via `add_subdirectory`.
- [x] Validar a configuração CMake desse modo com NDK real.
- [ ] Fazer o target nativo compilar e linkar para `arm64-v8a`.
- [ ] Verificar a correção dos recompiladores EE, IOP, VU0 e VU1 contra o interpretador.

**Critério de saída:** biblioteca nativa ligada ao núcleo real, validada em Android ARM64, sem símbolos de stub no caminho de inicialização.

## M2 — Primeiro boot e primeiro frame

- [ ] Inicializar BIOS fornecida pelo usuário.
- [ ] Ligar VM, GS e renderer Android.
- [ ] Exibir primeiro frame de forma estável.
- [ ] Fazer pausa, retomada e encerramento sem travamentos.
- [ ] Registrar logs nativos úteis para diagnóstico.

**Critério de saída:** boot de sistema reproduzível em dispositivo Android real, com BIOS do usuário e primeiro frame apresentados sem falhas de ciclo de vida.

## M3 — Sessão jogável

- [ ] Leitura de imagens de disco pela URI concedida pelo usuário.
- [ ] Entrada por tela sensível ao toque e controles físicos.
- [ ] Mixagem e saída de áudio Android.
- [ ] Cartões de memória e estados salvos.
- [ ] Biblioteca com metadados e configurações por jogo.

**Critério de saída:** executar um jogo de propriedade do usuário com imagem, som, controle e salvamento funcionais.

## M4 — Desempenho e estabilidade Android

- [ ] Perfil por dispositivo e por jogo.
- [ ] Escala de resolução interna e limites de velocidade.
- [ ] Ajuste de frameskip apenas quando tecnicamente necessário e com transparência.
- [ ] Resposta a pressão de memória, aquecimento e perda de foco.
- [ ] Testes prolongados para detectar degradação térmica e vazamentos.

## M5 — Preparação da primeira versão pública

- [ ] Matriz de compatibilidade documentada.
- [ ] Relatório de licenças e avisos de terceiros completo.
- [ ] Fluxo de configuração inicial claro, incluindo BIOS do usuário.
- [ ] Testes de regressão e pacote Android assinado.
- [ ] Notas de versão que descrevam somente funções realmente testadas.

## Fora do escopo

Versões para PC, Linux, macOS, iOS ou outros sistemas não fazem parte deste projeto.
