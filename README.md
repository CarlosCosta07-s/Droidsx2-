# Droidsx2

<p align="center">
  <img src="assets/droidsx2-icon.webp" alt="Ícone oficial do Droidsx2" width="180" />
</p>

**Emulador de PlayStation 2 desenvolvido exclusivamente para Android.**

Droidsx2 é um projeto independente que pretende adaptar o núcleo de emulação do PCSX2 para uma experiência construída de ponta a ponta para celulares e tablets Android. Não haverá edição para Windows, Linux, macOS ou outras plataformas.

> **Estado atual:** o APK de diagnóstico já foi gerado com sucesso no CI. O modo experimental também configurou o CMake do ARMSX2 com o NDK real e iniciou a compilação ARM64; a tentativa parou no `librashader` porque faltava o alvo Rust `aarch64-linux-android`. O workflow agora instala esse alvo antes do build seguinte. O núcleo completo ainda não foi compilado, instalado ou testado em dispositivo; não há primeiro boot confirmado.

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
| Ponte Kotlin/JNI/C++ | Interface mínima e controlador de sessão implementados; aguardam teste |
| Fonte candidata ARM64 | ARMSX2 fixado como submódulo |
| Núcleo ligado ao app | Caminho Gradle/CMake experimental; compilação pendente |
| Renderizador GS Android | Ponte SurfaceView implementada; primeiro frame pendente |
| Áudio e controles | Pendentes; Oboe ainda não validado em execução |
| APK de diagnóstico | Gerado com sucesso no CI; ainda sem teste em aparelho |
| Build do núcleo `emucore` | Compilação iniciada; pendente concluir o target Rust e a linkagem |
| APK completo com ARMSX2 | Ainda não validado |

## Fonte do núcleo ARM64

O código-fonte do ARMSX2 está fixado em `external/ARMSX2`, na revisão `82ebc6e67e0362784e031b786cef1c755de454fb`. É a base candidata ARM64; o caminho de build experimental está configurado, mas ainda não foi compilado.

Clone o repositório com `git clone --recurse-submodules`. Em um clone existente, execute `git submodule update --init --recursive`.

## Compilação

O projeto usa Android Gradle Plugin, Kotlin, Jetpack Compose, CMake 3.31.6 e Android NDK 29. O alvo inicial está configurado para `arm64-v8a`.

O Gradle Wrapper está incluído. O build padrão continua sendo o shell de diagnóstico. Para preparar o Shaderc e selecionar o núcleo real, execute:

```bash
python tools/prepare_armsx2.py
./gradlew -Pdroidsx2.useArmsx2Core=true :app:assembleDebug
```

O modo experimental também inclui os recursos de runtime do ARMSX2 no APK e prepara a pasta `resources` antes da inicialização nativa. O CI já configurou o CMake com SDK/NDK reais, preparou as dependências Shaderc e gerou o APK diagnóstico. A primeira tentativa do núcleo parou porque faltava o target Rust `aarch64-linux-android`; o workflow foi atualizado para instalá-lo. A linkagem de `emucore`, a inicialização da VM e o primeiro frame continuam pendentes. A existência do código de sessão não prova que o boot funcione.

## BIOS e jogos

Droidsx2 não distribui BIOS, jogos ou arquivos protegidos por direitos autorais. A futura integração trabalhará com arquivos fornecidos pelo próprio usuário, obtidos de forma legal e conforme a legislação aplicável.

## Interface

O app abre numa interface inspirada no menu do PS5, com identidade visual do PS2: abertura animada na primeira execução, biblioteca em capas e ajustes. Veja [docs/UI_DESIGN.md](docs/UI_DESIGN.md).

## Documentação

- [Arquitetura](docs/ARCHITECTURE.md)
- [Roteiro de desenvolvimento](docs/ROADMAP.md)
- [Integração e licenças](docs/UPSTREAM_INTEGRATION.md)
- [Estudo de emuladores Android](docs/ANDROID_EMULATOR_STUDY.md)
- [Plano de integração ARM64/Android](docs/ARMSX2_ANDROID_PORT_PLAN.md)
- [Contrato JNI do ARMSX2](docs/ARMSX2_JNI_CONTRACT.md)
- [Preparação das dependências nativas](docs/ARMSX2_DEPENDENCIES.md)

## Créditos e licenças

O projeto pretende utilizar o núcleo PCSX2/ARMSX2. Os avisos, licenças e dependências de cada componente serão preservados e auditados antes da incorporação do código. O repositório Droidsx2 já contém uma licença AGPL-3.0; a combinação das licenças deverá ser revisada antes da distribuição.

Droidsx2 é um projeto independente e não é afiliado nem endossado pelas equipes PCSX2/ARMSX2 ou pela Sony.
