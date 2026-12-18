# Droidsx2

**Emulador de PlayStation 2 desenvolvido exclusivamente para Android.**

Droidsx2 é um projeto independente que pretende adaptar o núcleo de emulação do PCSX2 para uma experiência construída de ponta a ponta para celulares e tablets Android. Não haverá edição para Windows, Linux, macOS ou outras plataformas.

> **Estado atual:** fundação do aplicativo. A interface Android e a ponte JNI inicial foram criadas; o núcleo PCSX2 ainda não foi integrado e nenhuma versão atual executa jogos.

## Direção do projeto

- Aplicativo, interface, controles e gerenciamento de biblioteca projetados para Android.
- Núcleo de emulação em C++, separado da interface Kotlin.
- Integração com o ciclo de vida Android, armazenamento por seletor de arquivos, controles de toque e controles físicos.
- Renderização acelerada por GPU, com validação prioritária do caminho Vulkan em dispositivos ARM64.
- Controles de desempenho que considerem temperatura, consumo de bateria e memória disponível.

## Situação técnica

| Componente | Situação |
| --- | --- |
| Estrutura Android | Inicializada |
| Ponte Kotlin/JNI/C++ | Inicializada; ainda sem emulador |
| Núcleo PCSX2 | Não integrado |
| Renderizador GS para Android | A definir e adaptar |
| Recompiladores ARM64 | Candidato identificado; ainda não integrado |
| Áudio, controles e jogos | Não integrados |
| Build instalável | Ainda não validado |

## Compilação

O projeto usa Android Gradle Plugin, Kotlin, Jetpack Compose, CMake e Android NDK. Abra a pasta raiz no Android Studio com os componentes indicados nos arquivos Gradle instalados. O primeiro alvo nativo está configurado para `arm64-v8a`.

A compilação ainda precisa ser validada em um ambiente com Android SDK/NDK e Gradle instalados. A ponte nativa atual só informa seu estado; ela não inicializa o PCSX2.

## BIOS e jogos

Droidsx2 não distribui BIOS, jogos ou arquivos protegidos por direitos autorais. A futura integração deverá trabalhar com arquivos fornecidos pelo próprio usuário, obtidos de forma legal e de acordo com a legislação aplicável.

## Documentação

- [Arquitetura](docs/ARCHITECTURE.md)
- [Roteiro de desenvolvimento](docs/ROADMAP.md)
- [Integração e licenças do PCSX2](docs/UPSTREAM_INTEGRATION.md)
- [Estudo de emuladores Android e escolha da base ARM64](docs/ANDROID_EMULATOR_STUDY.md)

## Créditos e licenças

O projeto pretende utilizar o núcleo do [PCSX2](https://github.com/PCSX2/pcsx2), desenvolvido pela equipe PCSX2 e distribuído sob GNU GPL versão 3 ou posterior. O repositório Droidsx2 atualmente contém uma licença AGPL-3.0; os avisos, licenças e dependências do núcleo ou de um fork derivado serão preservados e auditados antes da incorporação do código.

Droidsx2 é um projeto independente e não é afiliado nem endossado pela equipe PCSX2 ou pela Sony.
