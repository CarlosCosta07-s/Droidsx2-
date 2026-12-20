# Inventário de reutilização de código upstream

Atualizado em 2026-12-19.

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
