# Inventário de reutilização de código upstream

Atualizado em 2026-12-20.

Este arquivo registra somente trechos efetivamente incorporados e candidatos em avaliação. A referência upstream pode avançar; toda importação deve apontar para um commit imutável.

## Compatibilidade de licença

- Droidsx2: AGPL-3.0.
- PCSX2: os arquivos comuns revisados nesta triagem usam cabeçalhos SPDX `GPL-3.0+` (GPL-3.0-or-later) e o repositório contém `COPYING.GPLv3`.
- A seção 13 da AGPLv3 permite combinar uma obra AGPLv3 com uma obra GPLv3, mantendo os termos aplicáveis a cada parte. Isso não substitui a verificação das licenças de cada arquivo e de suas dependências.
- Referência PCSX2 fixada para esta triagem: `74c294ee5397f06a4b0394253f674362c883e2e8`.

## Código adaptado e incorporado

| Código local | Origem PCSX2 | Licença upstream | Uso no Droidsx2 | Testes |
|---|---|---|---|---|
| `app/src/main/cpp/core/include/droidsx2/core/common/scope_guard.hpp` | `common/ScopedGuard.h` | GPL-3.0-or-later | Helper RAII de saída de escopo, adaptado para C++17 e sem dependência de `Pcsx2Defs.h`; protege o mapeamento temporário de código ARM64 até a publicação RW→RX. | `testScopeGuardLifecycle` em `ee_arm64_executable_cache_tests.cpp`; caminho de publicação continua coberto pelos testes do cache. |

O helper local preserva a atribuição SPDX upstream e indica a revisão exata. Ele não importa o target `common` nem as APIs de host do PCSX2.

## ARMSX2 — código adaptado e incorporado

- Referência fixada: `ARMSX2/ARMSX2` commit `e101b7feae6c0b0b55b8ef7121986691591e66af` (submódulo atualizado; ver também a revisão original da adaptação Android abaixo).
- Código local: `app/src/main/java/org/droidsx2/device/AndroidDeviceProfile.kt`.
- Origem: `platforms/android/app/src/main/java/com/armsx2/DeviceTier.kt`.
- Licença: GPL-3.0-or-later, conforme `COPYING.GPLv3` do snapshot ARMSX2; o histórico do arquivo identifica Brian Degenhardt como autor/committer da revisão funcional consultada (`19b23ea4278062ca6a9d8ee905eb00d1ed7e7054`).
- Adaptação: coleta defensiva do identificador SoC/hardware, processadores disponíveis, RAM total e sinalizador Android `isLowRamDevice`; removida a classificação heurística low-end e qualquer efeito automático em configurações.
- Integração: cartão de diagnóstico em Ajustes > Sistema. Os valores são informativos e não equivalem a benchmark de desempenho PS2.
- Testes: `AndroidDeviceProfileTest` cobre formatação, dados indisponíveis e limites de apresentação.

### Otimizações ARM64 referenciadas e reimplementadas localmente

- Fonte: `pcsx2/arm64/iMMI-arm64.cpp`, commit `e101b7feae6c0b0b55b8ef7121986691591e66af`, arquivo SHA `aade3403dd8836c8db54bbf28e95df4fbfd0a4a7`, SPDX `GPL-3.0`.
- Uso no Droidsx2: referência para a organização vetorial das operações MMI em ARM64. O código local em `ee_interpreter.cpp` usa intrinsics NEON sobre `EeGpr128` para MMI0 PADDW/PSUBW/PCGTW/PMAXW/PADDH/PSUBH/PCGTH/PMAXH/PADDB/PSUBB/PCGTB/PADDSW/PSUBSW e MMI1 PABSW/PABSH, PCEQW/PCEQH/PCEQB, PMINW/PMINH e PADDUW/PADDUH/PSUBUH/PADDUB/PSUBUB; PADDUW mantém seu caminho NEON de saturação independente.
- Procedência: nenhum trecho-fonte da unidade upstream foi copiado literalmente nessa fusão; o caminho local foi escrito para o estado e os contratos do Droidsx2. A referência permanece listada para facilitar auditoria e comparação.
- Testes: `ee_interpreter_tests.cpp` cobre operações MMI de word/halfword/byte, comparações, absoluto saturado, wrap e saturação/underflow unsigned; o caminho escalar permanece como fallback fora de AArch64.


## ARMSX2 — backend Android/ARM64 integrado ao runtime único

- Submódulo e revisão de origem: `external/ARMSX2`, `ARMSX2/ARMSX2` commit `e101b7feae6c0b0b55b8ef7121986691591e66af`.
- Estratégia: a árvore upstream é compilada diretamente pela configuração CMake Android/ARM64 do próprio ARMSX2. O CMake de anexação do Droidsx2 cria `droids2-core`, seleciona o host JNI Android e liga o alvo `PCSX2`. Não criamos nem carregamos o alvo de frontend upstream `emucore` como segunda biblioteca.
- Arquivos de host nativo compilados de forma direta a partir do submódulo:
  - `platforms/android/app/src/main/cpp/native-lib.cpp` — blob `d3484e1`.
  - `platforms/android/app/src/main/cpp/remote_play.cpp` — blob `e21b649`.
  - `platforms/android/app/src/main/cpp/remote_play_upnp.cpp` — blob `2b6fd85`.
- Núcleo de hardware compilado pelo mesmo CMake upstream: `common/` e `pcsx2/`, incluindo CPU EE/IOP, VU, GIF/VIF/GS, SPU2, CDVD, DMA, timers e backends Android/ARM64. A lista exata de arquivos é definida pelo CMake do commit fixado acima; não mantemos cópias locais que possam divergir.
- Licença: a árvore upstream declara GPL-3.0-or-later e contém `COPYING.GPLv3`. Os avisos dos arquivos com SPDX permanecem nos originais do submódulo. A combinação com o projeto AGPL-3.0 deve preservar os avisos e os textos de licença correspondentes na distribuição.
- Arquivo Android copiado para a camada de compatibilidade:
  - `app/src/main/java/kr/co/iefriends/pcsx2/HttpClient.java` vem de `platforms/android/app/src/main/java/kr/co/iefriends/pcsx2/HttpClient.java`, blob `f48557e`. É o adaptador HTTP esperado por `HTTPDownloaderAndroid::BindFromJNI`.
- Arquivos de compatibilidade escritos no Droidsx2, não cópias do host completo:
  - `NativeApp.java` fornece o contrato JNI mínimo, callbacks de arquivo/SAF e preparação de `assets/resources`.
  - `NativeSession.kt` inicia/encerra `VMManager` em worker próprio; `NativeEmulationSurface.kt` encaminha a superfície Android ao host GS.
- Código original preservado: `app/src/main/cpp/core/**` e `droidsx2_jni.cpp` continuam no repositório. O alvo host `droids2-original` é exercitado por `native-tests/**`, mas não é ligado ao APK. Assim, não existe um segundo `Ps2System`/interpretador residente no runtime Android.
- Assets: o Gradle empacota `bin/resources` do submódulo (exceto shaders e `GameIndex.yaml`, que o upstream embute/usa à parte) e `NativeApp.initializeForDroidsx2` copia `resources/` para o DataRoot antes de inicializar a VM.
- Estado de validação: os testes nativos host do Droidsx2 passaram no CI. O build Android Debug/Release com o núcleo upstream ainda está em validação; compilação não equivale a boot/compatibilidade em aparelho.

## Candidatos avaliados, ainda não importados

| Origem PCSX2 | Licença | Avaliação |
|---|---|---|
| `common/BitUtils.h` | GPL-3.0-or-later | Contém alinhamento e contagem de bits úteis, mas depende de `Pcsx2Defs.h` e inclui `std::has_single_bit` (C++20); adaptar somente funções necessárias quando houver uso concreto no C++17 do núcleo. |
| `common/FPControl.h` | GPL-3.0-or-later | Suporta FPCR ARM64, mas depende de `Pcsx2Defs.h` e `VectorIntrin.h`; candidato futuro para COP1, somente após definir a semântica de arredondamento/flush e testar isolamento de estado por thread. |
| `common/HashCombine.h` | GPL-3.0-or-later | Autocontido e C++17; só incorporar quando uma chave composta realmente exigir hash próprio. |
| `common/ByteSwap.h` | GPL-3.0-or-later | Pequeno e autocontido, mas baixa prioridade porque o caminho Android-alvo é little-endian e o motor já tem helpers de memória. |
| `common/LRUCache.h` | GPL-3.0-or-later | Depende de `HeterogeneousContainers.h`; não copiar diretamente sem provar necessidade e revisar dependências. |
| `common/MemoryInterface.h` | GPL-3.0-or-later | Interface útil como referência, mas usa aliases de tipos PCSX2 e concepts C++20; a interface de barramento existente no Droidsx2 é mais adequada ao C++17 atual. |
| `common/VectorIntrin.h` | GPL-3.0-or-later | Seleciona headers de intrinsics, mas inclui macros de arquitetura e dependências do PCSX2; não é uma abstração SIMD portátil pronta para uso. |
| `common/Buffer.h` | GPL-3.0-or-later | Usa tipos PCSX2 e gestão manual de memória; preferir `std::vector`/tipos RAII já disponíveis, salvo necessidade medida. |

## Fora do escopo de importação

Não trazer a interface Qt, integração de janela/host desktop, APIs de Windows/X11, caminhos de filesystem específicos do desktop, backends gráficos/áudio de PC ou o recompiler x86. Código específico de hardware pode ser estudado e reimplementado/adaptado por subsistema, mas não será importado em bloco sem dependências, licença e compatibilidade Android avaliadas.

## Procedimento para próximas importações

1. Escolher um problema existente do Droidsx2 que o trecho resolve.
2. Fixar o commit e revisar os cabeçalhos SPDX do arquivo e de cada dependência.
3. Adaptar apenas a menor superfície útil e manter autoria/licença.
4. Adicionar o uso real ao motor e testes determinísticos.
5. Atualizar esta tabela no mesmo commit da importação.
6. Rodar os testes nativos e o build Android antes de considerar o trecho validado.


### R5900 integer shifts — reimplementação Droidsx2

- Referência comportamental fixada: `ARMSX2/ARMSX2` commit `e101b7feae6c0b0b55b8ef7121986691591e66af`, arquivo `pcsx2/R5900OpcodeImpl.cpp` (handlers SLL/SRL/SRA e DSLL/DSRL/DSRA/variantes 32).
- Implementação própria: `EeIntegerAlu::shiftLeftLogical32`, `shiftRightLogical32`, `shiftRightArithmetic32`, `shiftLeftLogical64`, `shiftRightLogical64` e `shiftRightArithmetic64`.
- O patch `droids2_patch_upstream_ee_shift_alu.cmake` encaminha os handlers constantes do runtime ativo para a ALU Droidsx2. O host continua dono do dispatch e do banco GPR; não há cópia dos corpos upstream.
- A extensão de sinal dos resultados word-width é explícita; os deslocamentos aritméticos propagam o bit de sinal com máscaras unsigned, sem depender de right shift de inteiro negativo definido pela implementação do compilador.
- Testes locais cobrem limites 0/31/32/63/64, word sign-extension e preenchimento aritmético. A validação final ainda depende do CI Android e de teste diferencial em jogo.
