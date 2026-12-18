# Droidsx2

**Emulador de PlayStation 2 desenvolvido exclusivamente para Android.**

Droidsx2 é um projeto independente que pretende adaptar o núcleo de emulação do PCSX2 para uma experiência construída de ponta a ponta para celulares e tablets Android. Não haverá edição para Windows, Linux, macOS ou outras plataformas.

> **Estado atual:** fundação do aplicativo. A interface Android e a ponte JNI inicial foram criadas. A fonte candidata do núcleo ARM64 está fixada como submódulo, mas ainda não está ligada ao aplicativo e nenhuma versão atual executa jogos.

## Direção do projeto

- Aplicativo, interface, controles e gerenciamento de biblioteca projetados para Android.
- Núcleo de emulação em C++, separado da interface Kotlin.
- Integração com o ciclo de vida Android, armazenamento por seletor de arquivos, controles de toque e controles físicos.
- Renderização acelerada por GPU, com Vulkan como caminho prioritário a validar e OpenGL como alternativa.
- Controles de desempenho que considerem temperatura, consumo de bateria e memória disponível.

## Situação técnica

| Componente | Situação |
| --- | --- |
| Estrutura Android | Inicializada |
| Ponte Kotlin/JNI/C++ | Provisória; ainda sem VM |
| Fonte candidata ARM64 | ARMSX2 fixado como submódulo |
| Núcleo ligado ao app | Pendente |
| Renderizador GS Android | Pendente |
| Áudio e controles | Pendente |
| Build instalável | Ainda não validado |

## Fonte do núcleo ARM64

O código-fonte do ARMSX2 está fixado em `external/ARMSX2`, na revisão `82ebc6e67e0362784e031b786cef1c755de454fb`. É a base candidata para a integração ARM64; ainda não está ligada ao target JNI do aplicativo.

Clone o repositório com `git clone --recurse-submodules`. Em um clone existente, execute `git submodule update --init --recursive`.

## Compilação

O projeto usa Android Gradle Plugin, Kotlin, Jetpack Compose, CMake 3.31.6 e Android NDK 29. O alvo inicial está configurado para `arm64-v8a`.

O Gradle Wrapper está incluído. A compilação completa ainda precisa ser validada em um ambiente com Android SDK/NDK instalados. A ponte nativa atual só informa seu estado; ela não inicializa o PCSX2.

## BIOS e jogos

Droidsx2 não distribui BIOS, jogos ou arquivos protegidos por direitos autorais. A futura integração trabalhará com arquivos fornecidos pelo próprio usuário, obtidos de forma legal e conforme a legislação aplicável.

## Documentação

- [Arquitetura](docs/ARCHITECTURE.md)
- [Roteiro de desenvolvimento](docs/ROADMAP.md)
- [Integração e licenças](docs/UPSTREAM_INTEGRATION.md)
- [Estudo de emuladores Android](docs/ANDROID_EMULATOR_STUDY.md)
- [Plano de integração ARM64/Android](docs/ARMSX2_ANDROID_PORT_PLAN.md)
- [Preparação das dependências nativas](docs/ARMSX2_DEPENDENCIES.md)
- [Contrato JNI do ARMSX2](docs/ARMSX2_JNI_CONTRACT.md)

## Créditos e licenças

O projeto pretende utilizar o núcleo PCSX2/ARMSX2. Os avisos, licenças e dependências de cada componente serão preservados e auditados antes da incorporação do código. O repositório Droidsx2 já contém uma licença AGPL-3.0; a combinação das licenças deverá ser revisada antes da distribuição.

Droidsx2 é um projeto independente e não é afiliado nem endossado pelas equipes PCSX2/ARMSX2 ou pela Sony.
