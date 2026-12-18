# Plano de integração do núcleo ARMSX2 no Droidsx2

**Revisão fixada:** `82ebc6e67e0362784e031b786cef1c755de454fb`  
**Submódulo:** `external/ARMSX2`  
**Data:** 18/12/2026

## Estado

O ARMSX2 foi registrado como submódulo Git em uma revisão imutável. O aplicativo possui uma opção explícita de build para apontar o Gradle diretamente ao CMake Android do submódulo. Essa opção está desativada por padrão; o shell de diagnóstico continua sendo o build padrão. Uma classe Java mínima `kr.co.iefriends.pcsx2.NativeApp` também foi criada para atender às assinaturas JNI requeridas durante `initialize()`.

A camada de sessão Android e a ponte de superfície estão escritas. O CI já gerou o APK de diagnóstico e configurou o CMake Android do ARMSX2 com SDK/NDK reais. A preparação das dependências Shaderc passou e o Ninja iniciou a compilação de `emucore` (1.172 de 1.885 tarefas registradas), mas a tentativa parou ao compilar `librashader`: o target Rust `aarch64-linux-android` não estava instalado. O workflow agora instala o toolchain Rust estável com esse target antes da próxima tentativa. O núcleo completo ainda não foi compilado nem ligado; nenhum boot foi validado em dispositivo.

## Descobertas de integração

### Target nativo

O CMake Android do ARMSX2 está em `platforms/android/app/src/main/cpp/CMakeLists.txt`. Ele cria o target `emucore`, compila o núcleo `common/` + `pcsx2/` e liga dependências Android como Oboe, SDL3, shaderc, VIXL, adrenotools e miniupnpc. Também há bibliotecas auxiliares como `flurry` e `savers`.

### Cuidado com CMake

O CMake Android do ARMSX2 usa `CMAKE_SOURCE_DIR` para localizar dependências vendorizadas dentro de `platforms/android/app/src/main/cpp/3rdparty`. Incluí-lo cegamente com `add_subdirectory()` a partir do CMake provisório do Droidsx2 faria `CMAKE_SOURCE_DIR` continuar apontando para o Droidsx2 e caminhos de dependências seriam resolvidos incorretamente.

O Gradle agora tem um modo opcional que aponta diretamente para o CMake do submódulo, preservando seu diretório de origem. A opção exige que o submódulo esteja inicializado.

### Contrato JNI

O núcleo exporta funções para a classe Java `kr.co.iefriends.pcsx2.NativeApp`. Uma classe Java compatível mínima foi adicionada. Ela declara o conjunto inicial de operações JNI e implementa os callbacks obrigatórios de pausa, vibração, som, autoajuste e acesso a arquivos/URIs.

O carregamento da biblioteca é explícito. O modo ARMSX2 prepara a pasta `resources`, chama `NativeApp.initialize()` uma vez, define o nome do arquivo BIOS escolhido pelo usuário e executa `runVMThread()` num worker dedicado. Pause/resume/shutdown são enviados por um executor de controle separado. As integrações de autoajuste, EyeToy, som, vibração e descoberta de CHDs continuam limitadas ou provisórias.

### Ferramentas observadas na revisão

- Gradle Wrapper: 9.4.1.
- CMake SDK: 3.31.6.
- Android Gradle Plugin: 9.2.1.
- Kotlin: 2.4.0.
- Android NDK: 29.0.14206865.
- SDK de compilação/alvo: 37.
- ABI prioritária: `arm64-v8a`.
- O upstream declara minSdk 26; Droidsx2 mantém minSdk 29 inicialmente para reduzir variáveis de compatibilidade.

### Dependências

O CMake Android do candidato constrói ou referencia zstd, FreeType, PlutoVG, PlutoSVG, SDL3, libjpeg-turbo, libpng, libwebp, LZ4, Oboe, shaderc, SPIR-V/glslang, adrenotools e miniupnpc. Algumas extensões são opcionais e podem baixar fontes durante a configuração.

Precisamos tornar a cadeia reprodutível e registrar as versões e licenças antes de qualquer pacote público.

## Seleção do CMake nativo

Build padrão (stub de diagnóstico):

```bash
./gradlew :app:assembleDebug
```

Configuração experimental do núcleo real:

```bash
git submodule update --init --recursive
./gradlew -Pdroidsx2.useArmsx2Core=true :app:assembleDebug
```

A opção experimental muda o CMake de origem para o do ARMSX2 e o carregamento JNI para `emucore`. Ela ainda precisa ser testada com Android SDK/NDK reais e pode exigir correções de dependências e do script CMake. A geração do APK não prova que a VM inicializa.

## Sessão Android inicial escrita

`NativeSession.kt` concentra a importação privada da BIOS, prepara `DataRoot/resources`, chama `NativeApp.initialize()` uma vez e executa `runVMThread()` em um worker dedicado. Pause/resume/shutdown são enviados por um executor separado para não disputar a thread que mantém o loop da VM.

`NativeEmulationSurface.kt` encaminha criação, alteração e destruição da `SurfaceView` para os callbacks JNI. A tela inicial permite escolher uma BIOS, selecionar uma imagem por URI, iniciar pela BIOS ou pela imagem, pausar, retomar e encerrar.

Esses caminhos ainda são apenas código integrado ao repositório. Não foram compilados, instalados nem testados em aparelho; não afirmar primeiro boot.

## Próximas etapas

1. Reexecutar o build experimental com o alvo Rust Android instalado pelo CI.
2. Corrigir os próximos erros reais de compilação/link até gerar `libemucore.so` para `arm64-v8a`.
3. Validar carregamento da biblioteca, callbacks JNI e resolução de recursos.
4. Testar BIOS do usuário, `ANativeWindow`, primeiro frame, pause/resume e shutdown.
5. Integrar entrada de controles, áudio Oboe, memory cards, save states e biblioteca de jogos.

## Critérios de aceitação

- [x] Submódulo presente na revisão fixada.
- [x] Interface Java JNI mínima criada com callbacks requeridos por initialize().
- [x] Modo Gradle experimental aponta diretamente ao CMake do submódulo.
- [x] CMake configura com NDK Android real.
- [x] Dependências fixadas de Shaderc são preparadas no CI.
- [x] Workflow instala o alvo Rust Android necessário ao `librashader`.
- [ ] `emucore` compila e liga para `arm64-v8a`.
- [ ] A biblioteca carrega sem `UnsatisfiedLinkError`.
- [ ] VM inicializa, pausa e encerra sem corrida.
- [ ] GS sobrevive à destruição e recriação da superfície.
- [ ] BIOS e imagens são selecionadas pelo usuário; nenhum conteúdo protegido é empacotado.

O projeto continua exclusivamente Android. O submódulo é a dependência candidata do núcleo, não uma mudança de plataforma nem um compromisso de distribuir outro aplicativo.
