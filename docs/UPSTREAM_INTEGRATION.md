# Integração do PCSX2

## Fonte de referência

- Repositório: https://github.com/PCSX2/pcsx2
- Documentação do projeto: https://github.com/PCSX2/pcsx2/blob/master/pcsx2/Docs/README.md
- Licença upstream: https://github.com/PCSX2/pcsx2/blob/master/COPYING.GPLv3
- Informações de propriedade intelectual: https://pcsx2.net/intellectualproperty/

A documentação upstream identifica o PCSX2 como um emulador para Windows, Linux e macOS e declara a licença GPL 3.0. A árvore CMake separa `common` e `pcsx2`; a construção de `pcsx2-qt` é condicionada a `ENABLE_QT_UI`. Essa separação é a base para criar um host Android sem carregar a interface Qt.

## Não confundir build com port

Conseguir compilar um target C++ para Android não significa que o emulador esteja portado. Ainda é necessário adaptar os serviços de plataforma, renderer GS, áudio, controles, arquivos, memória executável e sincronização.

O alvo inicial deste repositório é `arm64-v8a`. A compatibilidade e o desempenho dos recompiladores de CPU precisam ser avaliados para ARM64; não se deve presumir que recompiladores x86-64 do desktop possam ser reutilizados sem adaptação.

## Candidato ARM64 fixado: ARMSX2

Em 18/12/2026, a revisão `82ebc6e67e0362784e031b786cef1c755de454fb` do [ARMSX2](https://github.com/ARMSX2/ARMSX2) foi fixada como submódulo em `external/ARMSX2`. O projeto declara recompiladores ARM64 de EE, IOP, VU0 e VU1 e mantém um host Android próprio.

O CMake Android do candidato está em `external/ARMSX2/platforms/android/app/src/main/cpp/CMakeLists.txt` e cria o target `emucore`. O núcleo usa `common/` e `pcsx2/`, além de dependências Android como Oboe, SDL3, shaderc, VIXL e adrenotools.

### Cuidado de integração CMake

O CMake Android do candidato usa `CMAKE_SOURCE_DIR` para localizar dependências em seu próprio diretório `3rdparty`. Não deve ser incluído cegamente com `add_subdirectory()` no CMake provisório do Droidsx2, pois a variável continuaria apontando para o projeto pai.

A integração deve configurar o Gradle para apontar diretamente para o CMake do submódulo, ou adaptar explicitamente os caminhos. O CMake local do Droidsx2 permanece provisório até a ponte JNI estar pronta.

### Contrato JNI

O núcleo espera uma API Java em `kr.co.iefriends.pcsx2.NativeApp`. A classe provisória do Droidsx2, `org.droidsx2.engine.NativeEmulator`, não implementa esse contrato. É necessário mapear callbacks, inicialização, superfície, armazenamento e entrada antes de carregar o novo target.

### Ferramentas observadas na revisão

- Gradle Wrapper: 9.4.1.
- Android Gradle Plugin: 9.2.1.
- Kotlin: 2.4.0.
- Android NDK: 29.0.14206865.
- SDK de compilação/alvo: 37.
- ABI principal: `arm64-v8a`.
- O upstream declara minSdk 26; Droidsx2 mantém minSdk 29 inicialmente.

As versões Gradle/AGP/Kotlin/NDK do Droidsx2 foram alinhadas à revisão de referência. Isso melhora a reprodutibilidade das ferramentas, mas não demonstra que o aplicativo ou o núcleo já compile.

## Estratégia de importação

1. Manter ARMSX2 como submódulo fixado por hash.
2. Registrar a relação da revisão com o PCSX2 upstream.
3. Preservar avisos de autoria e licenças de todos os componentes.
4. Inventariar dependências em `3rdparty` e suas licenças individuais.
5. Isolar alterações específicas de Android em adaptadores e patches pequenos.
6. Manter a possibilidade de comparar e atualizar alterações com o upstream.

## Situação de licenças

O arquivo `LICENSE` deste repositório contém a GNU AGPL versão 3. O PCSX2 declara GPL versão 3 ou posterior. O ARMSX2 mantém seus próprios avisos e licença de núcleo. Antes de distribuir uma build derivada, será necessário preservar os textos aplicáveis, os avisos de autoria e as licenças de todas as dependências, e revisar os termos do conjunto.

Não remover nem substituir a licença upstream como parte de uma simples cópia de código.

## BIOS e jogos

Nenhuma BIOS, imagem de jogo ou outro conteúdo protegido será incluído no repositório ou no aplicativo. O fluxo final deve aceitar arquivos fornecidos pelo usuário e não oferecer downloads desses conteúdos.
