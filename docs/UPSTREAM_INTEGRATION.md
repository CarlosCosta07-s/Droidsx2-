# Política de referências, procedência e licenças

## Direção do projeto

Droidsx2 é um emulador independente para Android. O motor e os adaptadores nativos são implementados dentro deste repositório. Os projetos externos são referências técnicas, não bibliotecas executáveis carregadas pelo aplicativo.

## PCSX2 — referência de emulação

- Repositório: https://github.com/PCSX2/pcsx2
- Código e documentação são estudados para compreender o hardware PS2 e validar decisões de arquitetura.
- Droidsx2 não compila o target desktop, a interface Qt ou a biblioteca do PCSX2.
- Antes de reutilizar ou adaptar qualquer trecho de código, registrar arquivo de origem, commit, autoria, licença e mudanças locais. Preservar notices e cumprir a GPL-3.0-or-later quando aplicável.

## ARMSX2 — referência de Android/ARM64

- Repositório: https://github.com/ARMSX2/ARMSX2
- Submódulo de pesquisa: external/ARMSX2, fixado na revisão 82ebc6e67e0362784e031b786cef1c755de454fb.
- É consultado para estudar NDK/CMake Android, JNI, ciclo de vida de superfície, áudio e otimizações AArch64.
- Não é target CMake, dependência do Gradle, biblioteca JNI, asset de runtime ou núcleo de emulação do Droidsx2.
- Não copiar o host Android inteiro nem assumir que um caminho de build upstream está validado para o Droidsx2.

## Revisão recente de desempenho ARMSX2

- Release upstream consultada: ARMSX2 3.0.4, commit `1a505bd7714a6a675752fd4a3c32a4aaf78a4eee`, publicado em 18/12/2026.
- A release confirma o avanço do projeto em recompilação ARM64 nativa. A estratégia adotada pelo Droidsx2 é incremental: otimizações locais e verificáveis primeiro, depois benchmark em aparelho e, somente então, desenho de um recompiler/JIT.
- O marco NEON do Droidsx2 é código próprio: transferência little-endian de largura fixa e saturating-add de quatro lanes para `PADDUW`. Nenhum arquivo do núcleo ARMSX2 foi copiado ou ligado ao aplicativo.
- O submódulo de consulta continua fixado na revisão `82ebc6e67e0362784e031b786cef1c755de454fb` para reprodutibilidade; a consulta à release mais recente não altera silenciosamente esse snapshot.

## Código original

O código em app/src/main/cpp/core e os adaptadores JNI são implementações do Droidsx2. Compartilhar endereços de hardware, formatos e comportamento documentados não torna o código um fork. Se uma otimização ou implementação futura for adaptada de um upstream, sua procedência será declarada no arquivo e nos avisos de terceiros.

## Licenças

O projeto mantém AGPL-3.0 no repositório. PCSX2 e componentes do ARMSX2 têm seus próprios avisos e condições, e as dependências Android podem possuir licenças distintas. Antes de distribuir um binário que contenha código reutilizado, fazer auditoria por componente, manter notices e verificar compatibilidade e obrigações de oferta do código-fonte.

## Conteúdo do usuário

BIOS, jogos e arquivos protegidos não são distribuídos pelo Droidsx2. O aplicativo usa arquivos selecionados pelo usuário.

## Catálogo de dados factuais de hardware

O Droidsx2 pode consultar o ARMSX2/PCSX2 para **dados factuais** de hardware — endereços físicos, offsets, tamanhos de memória, valores de reset, máscaras, campos de bits e enumerações. Esses dados são registrados em tabelas próprias e tipadas no arquivo `hardware_data.hpp`, com snapshot e arquivos de origem documentados em `docs/ARMSX2_DATA_CATALOG.md`.

A regra de implementação é explícita: **nenhuma rotina de emulação, função, classe, algoritmo, arquivo de implementação ou biblioteca do ARMSX2 é copiada para o núcleo**. Os controladores EE, GIF, GS, DMA, VIF, IOP e demais unidades são codificados e testados no repositório Droidsx2. Os dados catalogados são tratados como referência, não como garantia de comportamento de hardware; discrepâncias serão anotadas e verificadas contra outras fontes e testes.
