# Plano de integração do núcleo ARMSX2 no Droidsx2

**Revisão fixada:** `82ebc6e67e0362784e031b786cef1c755de454fb`  
**Submódulo:** `external/ARMSX2`  
**Data:** 18/12/2026

## Estado

O ARMSX2 foi registrado como submódulo Git em uma revisão imutável. Nenhum arquivo do núcleo foi copiado para o Droidsx2 e o aplicativo ainda não carrega esse núcleo.

Esta escolha evita manter uma cópia manual de milhares de arquivos e permite comparar futuras atualizações com uma revisão identificável.

## Descobertas de integração

### Target nativo

O CMake Android do ARMSX2 está em `platforms/android/app/src/main/cpp/CMakeLists.txt`. Ele cria o target `emucore`, compila o núcleo `common/` + `pcsx2/` e liga dependências Android como Oboe, SDL3, shaderc, VIXL, adrenotools e miniupnpc. Também há bibliotecas auxiliares como `flurry` e `savers`.

### Cuidado com CMake

O CMake Android do ARMSX2 usa `CMAKE_SOURCE_DIR` para localizar dependências vendorizadas dentro de `platforms/android/app/src/main/cpp/3rdparty`. Incluí-lo cegamente com `add_subdirectory()` a partir do CMake provisório do Droidsx2 faria `CMAKE_SOURCE_DIR` continuar apontando para o Droidsx2 e caminhos de dependências seriam resolvidos incorretamente.

A integração correta deverá apontar o Gradle diretamente para o CMake do submódulo, mantendo o diretório de origem correto, ou adaptar deliberadamente os caminhos. Isso será feito somente depois de fechar o contrato JNI.

### Contrato JNI

O núcleo exporta funções para a classe Java `kr.co.iefriends.pcsx2.NativeApp`. A fronteira provisória do Droidsx2 é `org.droidsx2.engine.NativeEmulator`; elas não são intercambiáveis.

A integração exigirá um adaptador explícito para inicialização, caminhos de dados e BIOS, callbacks Java, superfície `ANativeWindow`, eventos de controle, pausa, retomada e encerramento. Apenas carregar `libemucore.so` não inicializa a VM.

### Ferramentas observadas na revisão

- Gradle Wrapper: 9.4.1.
- Android Gradle Plugin: 9.2.1.
- Kotlin: 2.4.0.
- Android NDK: 29.0.14206865.
- SDK de compilação/alvo: 37.
- ABI prioritária: `arm64-v8a`.
- O upstream declara minSdk 26; Droidsx2 mantém minSdk 29 inicialmente para reduzir variáveis de compatibilidade.

### Dependências

O CMake Android do candidato constrói ou referencia zstd, FreeType, PlutoVG, PlutoSVG, SDL3, libjpeg-turbo, libpng, libwebp, LZ4, Oboe, shaderc, SPIR-V/glslang, adrenotools e miniupnpc. Algumas extensões são opcionais e podem baixar fontes durante a configuração.

Precisamos tornar a cadeia reprodutível e registrar as versões e licenças antes de qualquer pacote público.

## Próximas etapas

1. Reproduzir a configuração CMake com NDK Android real.
2. Compilar `emucore` inicialmente sem extensões opcionais como Discord, librashader e FFmpeg.
3. Mapear a API JNI mínima e todos os callbacks requeridos pelo núcleo.
4. Implementar o adaptador Android do Droidsx2.
5. Ligar uma `ANativeWindow` e iniciar o renderer GS.
6. Inicializar uma BIOS fornecida pelo usuário e confirmar o primeiro boot.
7. Integrar Oboe, controles, salvamentos e biblioteca de jogos.

## Critérios de aceitação

- [ ] Submódulo presente na revisão fixada.
- [ ] CMake configura com NDK Android real.
- [ ] `emucore` compila para `arm64-v8a`.
- [ ] A biblioteca carrega sem `UnsatisfiedLinkError`.
- [ ] Todos os callbacks JNI necessários estão implementados.
- [ ] VM inicializa, pausa e encerra sem corrida.
- [ ] GS sobrevive à destruição e recriação da superfície.
- [ ] BIOS e imagens são selecionadas pelo usuário; nenhum conteúdo protegido é empacotado.

O projeto continua exclusivamente Android. O submódulo é a dependência candidata do núcleo, não uma mudança de plataforma nem um compromisso de distribuir outro aplicativo.
