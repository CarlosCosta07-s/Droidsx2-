# Droidsx2

<p align="center">
  <img src="assets/droidsx2-icon.webp" alt="Ícone oficial do Droidsx2" width="180" />
</p>

**Emulador de PlayStation 2 desenvolvido exclusivamente para Android.**

Droidsx2 é um projeto independente. O motor de emulação, os adaptadores nativos e a integração com Android são implementados dentro deste repositório. O PCSX2 é a principal referência técnica para o comportamento do hardware do PS2; o ARMSX2 é uma referência de engenharia para otimizações ARM64 e integração Android. Nenhum dos dois é carregado como núcleo executável pelo aplicativo.

## Estado atual

A base Android carrega `libdroidsx2_core.so`, uma biblioteca nativa própria ligada ao alvo CMake `droidsx2_engine`. O primeiro subsistema do motor implementado é a memória do Emotion Engine: 32 MiB de RAM, 16 KiB de scratchpad, janela de ROM principal de 4 MiB, aliases físicos/cacheados/não cacheados e leitura/escrita little-endian. O carregador aceita arquivos de BIOS entre 4 MiB e 8 MiB e mapeia os primeiros 4 MiB como ROM principal.

O motor possui um tradutor TLB do EE próprio de 48 entradas, com PageMask, páginas pares/ímpares de tamanho variável, ASID/global, permissões, scratchpad e falhas explícitas. Um banco COP0 inicial também implementa operações isoladas TLBR, TLBWI, TLBWR e TLBP, além do controle de Random/Wired. Cache modes reservados são normalizados para não cacheável em páginas comuns; o mapeamento de scratchpad força modo cacheado. Os testes nativos de memória, TLB e COP0 passam no CI, e o CI também gera o APK Android arm64-v8a. Esse APK foi compilado, mas ainda não foi instalado nem testado em aparelho. **O emulador ainda não executa jogos:** as operações COP0 ainda não estão ligadas ao decodificador, o TLB não participa do caminho real de fetch/load/store e faltam interpretador EE, exceções, IOP, VUs, MMIO, DMA, GS, SPU2, CD/DVD e temporização.

## Direção técnica

- Código do motor e JNI pertencem ao Droidsx2; o target `droidsx2_core` não incorpora `emucore` do ARMSX2 nem o núcleo compilado do PCSX2.
- PCSX2 é a referência primária para estudar arquitetura, comportamento dos componentes, mapa de memória e compatibilidade.
- ARMSX2 fica disponível como submódulo de pesquisa, para estudar a implementação Android/ARM64, NDK, JNI, superfície nativa, áudio e otimizações. Não é dependência de build nem biblioteca do aplicativo.
- Interface, biblioteca, armazenamento e experiência de uso são construídos para Android com Kotlin e Jetpack Compose.
- ABI inicial: `arm64-v8a`.

## Compilação Android

Requisitos: JDK 21, Android SDK API 37, Android NDK `29.0.14206865` e CMake `3.31.6`.

```bash
./gradlew :app:assembleDebug
```

O APK de depuração é gerado em `app/build/outputs/apk/debug/app-debug.apk`.

## Testes nativos

Os testes do motor podem ser executados em um host com CMake e compilador C++17:

```bash
cmake -S native-tests -B build/native-tests -DCMAKE_BUILD_TYPE=Release
cmake --build build/native-tests --parallel
ctest --test-dir build/native-tests --output-on-failure
```

## Referências de desenvolvimento

- [Arquitetura do Droidsx2](docs/ARCHITECTURE.md)
- [Roteiro de desenvolvimento](docs/ROADMAP.md)
- [Estudo de arquitetura PCSX2/Android](docs/ANDROID_EMULATOR_STUDY.md)
- [Política de integração e procedência](docs/UPSTREAM_INTEGRATION.md)
- [Projeto de interface](docs/UI_DESIGN.md)

O submódulo de referência ARMSX2 está fixado em `external/ARMSX2`. Para consultar seus arquivos localmente, use `git submodule update --init --recursive`. O CI não baixa nem compila esse submódulo.

## BIOS e jogos

Droidsx2 não distribui BIOS, imagens de jogos ou outros arquivos protegidos. O aplicativo trabalha com arquivos fornecidos pelo próprio usuário.

## Licença

O repositório está licenciado sob AGPL-3.0. Qualquer futura adaptação de código externo deverá preservar autoria, avisos e licenças aplicáveis antes de ser incorporada ou distribuída.
