# Política de referências, procedência e licenças

> **Diretriz vigente (20/12/2026):** para novas funcionalidades, correções da aplicação e otimizações, seguir `docs/DEVELOPMENT_POLICY.md`. O núcleo atualmente integrado em `droids2-core` permanece inalterado enquanto não houver um defeito reproduzível. Não serão importadas novas implementações do ARMSX2/PCSX2 nem criados runtimes paralelos. As seções históricas abaixo registram a procedência, os estudos e decisões da integração já existente; planos antigos de portar novos subsistemas externos estão superseded pela política vigente.

## Identidade e arquitetura do núcleo

Droidsx2 é um emulador independente para Android, e o único núcleo carregado pelo aplicativo é `droids2-core`, baseado na VM Android/ARM64 upstream. As implementações originais Droidsx2 continuam preservadas em `droids2-original` e nos testes host, mas não são ligadas ao APK nem executadas em paralelo.

A identidade do produto e do núcleo é Droidsx2. Isso não elimina a procedência de código de terceiros: qualquer trecho copiado ou adaptado deve conservar os avisos de copyright, a licença e a referência ao arquivo/commit de origem. O nome Droidsx2 identifica o motor integrado, não uma alegação de autoria exclusiva sobre código upstream incorporado.

## Fusão de implementações

A build Android foi reconfigurada para compilar a VM e o host Android upstream diretamente dentro de `droids2-core`, sem selecionar o target `emucore` como segunda biblioteca. `NativeSession` agora prepara as pastas/BIOS e inicia `VMManager` na thread dedicada; `NativeEmulationSurface` envia a `Surface` real ao host GS. O target local `droids2-original`, os testes host e `droidsx2_jni.cpp` permanecem preservados, mas não são ligados ao APK. A compilação final, a primeira inicialização real da BIOS, o vídeo GS e o áudio ainda precisam de validação.

O conjunto MMI0 também cobre agora PADDSH/PSUBSH, PADDSB/PSUBSB com NEON AArch64 e fallback escalar, e as operações PEXTLW/PEXTLH/PEXTLB, PPACW/PPACH/PPACB, PEXT5 e PPAC5 para expansão/compactação de lanes. A primeira fusão de otimização de CPU foi ampliada: o interpretador R5900 possui caminhos NEON AArch64 para MMI0 `PADDW`/`PSUBW`/`PCGTW`/`PMAXW`, `PADDH`/`PSUBH`/`PCGTH`/`PMAXH`, `PADDB`/`PSUBB`/`PCGTB`, `PADDSW`/`PSUBSW` e MMI1 `PABSW`/`PABSH`, `PCEQW`/`PCEQH`/`PCEQB`, `PMINW`/`PMINH`, `PADDUH`/`PSUBUH`/`PADDUB`/`PSUBUB`, além de `PADDUW`. A faixa lógica de 128 bits agora cobre MMI2 `PAND`/`PXOR` e MMI3 `POR`/`PNOR`, com operações NEON e fallback escalar; `PMFHI`/`PMFLO` e `PMTHI`/`PMTLO` transferem as duas metades de 64 bits dos registradores HI/LO. A camada escalar de permutações MMI cobre ainda `PINTH`, `PCPYLD`, `PEXEH`, `PREVH`, `PEXEW`, `PROT3W`, `PINTEH`, `PCPYUD`, `PEXCH`, `PCPYH` e `PEXCW`. O grupo de shifts variáveis agora inclui `PSLLVW`/`PSRLVW` em MMI2 e `PSRAVW` em MMI3; essas instruções usam as lanes pares e sign-extend cada resultado de 32 bits para os dois slots de 64 bits. `MADD`/`MADDU` foram integradas no grupo SPECIAL do R5900, com produto signed/unsigned de 32 bits e acumulação modular em HI/LO. `PLZCW` também está implementada na tabela MMI primária, com contagem de bits iguais ao sinal nas duas words inferiores. `PMFHL.LW`/`UW`/`SLW`/`LH`/`SH` e `PMTHL.LW` transferem e reorganizam as lanes de HI/LO, incluindo os modos de saturação. Os deslocamentos vetoriais primários `PSLLH`/`PSRLH`/`PSRAH` e `PSLLW`/`PSRLW`/`PSRAW` operam independentemente nas oito halfwords ou quatro words, inclusive os deslocamentos máximos. A aritmética MMI também cobre `PMADDH`/`PMSUBH`, `PHMADH`/`PHMSBH`, `PMADDW`/`PMSUBW` e `PMADDUW`, `PMULTW`/`PDIVW`, `PMULTUW`/`PDIVUW`, `PMULTH` e `PDIVBW`, com HI/LO em ambas as lanes, distribuição de produtos halfword, divisões de palavra por halfword, tratamento dos casos especiais de divisão e testes determinísticos. Os testes exercitam ordem das lanes, alias e extensão de sinal. Os padrões SIMD ARM64 foram estudados em `pcsx2/arm64/iMMI-arm64.cpp`, mas a integração usa o estado `EeGpr128`, o despachante e os testes do Droidsx2. `PADSBH` e `PSUBUW` também foram integrados com NEON AArch64 e fallback escalar. `PEXTUW`, `PEXTUH` e `PEXTUB` completam a extração/intercalação das lanes superiores em MMI1, com snapshots de entrada para alias seguro. O estado SA do EE e as instruções MFSA/MTSA/MTSAB/MTSAH também estão integrados; QFSRV agora usa esse estado para deslocar a concatenação Rt:Rs em bytes, com casos especiais para os limites de 64 bits. O fallback escalar permanece e nenhuma rotina da unidade upstream foi copiada literalmente.

## PCSX2 e ARMSX2 — integração do núcleo Android/ARM64

PCSX2 é a base histórica de engenharia de hardware do ARMSX2. ARMSX2 é, portanto, uma fonte real de implementações de CPU/ARM64, GS, VIF e áudio, além da integração Android. O objetivo agora é aproveitar o núcleo completo Android/ARM64 do upstream para preencher as lacunas de hardware em menos tempo, sem importar a aplicação desktop e sem criar um segundo núcleo em runtime.

- O projeto final seleciona uma única biblioteca de núcleo: `libdroids2-core.so`.
- O submódulo `external/ARMSX2` fornece a árvore C++ do núcleo e a configuração Android/ARM64 usada para compilar o host JNI e a VM dentro dessa biblioteca, sem criar `libemucore.so` para o app.
- A configuração Android do upstream fornece os módulos de dependência e as flags ARM64 exigidas por VIXL, GS, VIF, SPU2 e demais subsistemas. A ponte JNI do Droidsx2 continua sendo a interface pública da aplicação.
- Não importar Qt, interfaces de PC, APIs de Windows/X11, backends desktop ou caminhos de filesystem incompatíveis com Android.
- Cada arquivo efetivamente incorporado mantém seus avisos SPDX/copyright e é registrado no inventário `docs/UPSTREAM_CODE_IMPORTS.md`.

## PCSX2 — referência e reutilização seletiva

- Repositório: https://github.com/PCSX2/pcsx2
- Revisão consultada para a triagem atual: `74c294ee5397f06a4b0394253f674362c883e2e8` (branch `master`).
- Os arquivos comuns identificados usam avisos SPDX `GPL-3.0+` e o repositório distribui `COPYING.GPLv3`; isso não dispensa confirmar o aviso de cada arquivo e as licenças das suas dependências.
- O Droidsx2 está sob AGPL-3.0. A seção 13 da AGPLv3 permite combinar uma obra coberta pela AGPLv3 com uma obra sob GPLv3; ainda assim, a compatibilidade deve ser verificada por arquivo e por dependência. Esta regra de engenharia não substitui aconselhamento jurídico.
- É permitido adaptar utilitários genéricos, autocontidos e úteis ao alvo Android, por exemplo gestão RAII de recursos, operações de bits ou helpers de hash, desde que a importação passe pelos critérios deste documento.
- A estratégia de aceleração é usar a VM upstream Android/ARM64 como backend único do app e manter o código original Droidsx2 isolado em `droids2-original`/testes host, sem duplicar estados de hardware em runtime.
- Não importar a interface Qt, host desktop, APIs exclusivas de Windows/Linux, backends desktop ou recompiladores x86 para o alvo Android. A importação deve seguir o build Android/ARM64 e suas dependências efetivamente necessárias.
- Cada trecho reutilizado deve manter avisos de copyright/SPDX aplicáveis e registrar arquivo de origem, commit exato, autoria, licença, dependências, alterações locais e testes em `docs/UPSTREAM_CODE_IMPORTS.md`.

## ARMSX2 — fonte de implementações e otimizações Android/ARM64

- Repositório: https://github.com/ARMSX2/ARMSX2
- Submódulo: `external/ARMSX2`, atualizado para o commit imutável `e101b7feae6c0b0b55b8ef7121986691591e66af` (branch `master`, consultado em 20/12/2026 UTC).
- O repositório contém a aplicação Android, mas também a árvore de núcleo baseada em PCSX2; os diretórios `pcsx2/arm64`, `pcsx2/GS`, `pcsx2/SPU2` e o backend VIF são fontes para portabilidade seletiva.
- Arquivos ARM64 prioritários na revisão fixada: `pcsx2/arm64/iMMI-arm64.cpp` (SHA `aade3403dd8836c8db54bbf28e95df4fbfd0a4a7`), `iR5900-arm64.cpp` (SHA `2b14b04b18489e97a3b634b476fc7cf09c7bb3d3`), `Vif_UnpackNEON.cpp` (SHA `28509329b4c7b575cf52a40ac3af2d9b56f818a7`), `GSLocalMemoryMultiISA.cpp` (SHA `05a03ef79af14fe0f1680e9de95e41ddd3782e79`) e `SPU2/spu2_neon.cpp` (SHA `e2284ef04e84d2ae64de5ffd304f0f560ad7253e`).
- Esses caminhos usam classes e serviços do PCSX2, incluindo VIXL, estado global do recompiler, tipos GS/VIF e roteamento de funções. Não são arquivos isolados prontos para adicionar ao CMake atual.
- A adaptação Android já existente `DeviceTier.kt` → `AndroidDeviceProfile.kt` é mantida, com a revisão original de origem registrada no inventário.
- A primeira fusão de CPU é a vetorização NEON MMI0/MMI1 no interpretador R5900 do Droidsx2. Ela preserva a estrutura e o fallback local, usando o backend ARMSX2 como referência de instruções e estratégia, sem copiar a unidade upstream inteira.
- O submódulo é a origem versionada do código que será integrado. O resultado de runtime deve continuar sendo uma única biblioteca de núcleo, `libdroids2-core.so`; não empacotar nem carregar `libemucore.so` ou qualquer segunda biblioteca de emulação.
- As implementações originais do Droidsx2 devem permanecer no repositório e continuar cobertas por testes. Quando um subsistema upstream substituir uma lacuna, conectar seus estados/barramentos ao ciclo de vida único do núcleo; não manter dois estados paralelos para EE, IOP, VU, GS ou SPU2.
- A configuração Gradle sincroniza as dependências ausentes do Shaderc a partir do script oficial `utils/git-sync-deps`, seguindo as revisões imutáveis em `DEPS`.
- Toda inclusão de código ARMSX2/PCSX2 deve preservar os avisos originais e ser registrada com commit, arquivo, autor, licença, dependências e testes. A licença raiz do ARMSX2 é GPL-3.0; confirmar o SPDX do arquivo exato e de cada dependência.

## Plano de portabilidade do núcleo

1. Núcleo Android/ARM64: estabilizar o build do conjunto upstream dentro de `droids2-core`; migrar a sessão JNI para `VMManager` e validar a primeira inicialização real da BIOS em aparelho.
2. GS: usar a lógica de formatos, swizzle e otimizações Multi-ISA como fonte para completar leitura de textura, primitivas e rasterização, conectando tudo à memória GS/GIF que já existe.
3. VIF/VU: implementar primeiro o contrato de comandos, estado e memória no núcleo original; depois portar o unpack NEON e o microVU ARM64 com fronteiras claras.
4. SPU2 e CD/DVD: integrar processamento de áudio/mídia ao relógio e aos barramentos Droidsx2 antes de importar otimizações de mistura/ressamostragem.
5. Em cada etapa, manter caminho de referência escalar, testes host, build NDK e validação em aparelho. Não marcar subsistema como completo apenas por compilar.


## Código próprio e código adaptado

O motor e os adaptadores JNI pertencem ao Droidsx2, mas "implementação própria" não significa proibição absoluta de reutilizar código externo. Os controladores EE, GIF, GS, DMA, VIF, IOP e demais unidades continuam integrados e testados dentro desta arquitetura Android; utilitários genéricos selecionados podem manter a autoria/licença upstream quando forem adaptados.

Para cada importação:
1. Revisar o cabeçalho de licença do arquivo exato, não apenas a licença raiz do repositório.
2. Inspecionar includes, macros, bibliotecas e dependências transitivas.
3. Confirmar compilação no C++17/NDK usado pelo Droidsx2 e ausência de APIs desktop.
4. Preservar avisos e incluir o texto de licença exigido.
5. Registrar o commit upstream imutável, arquivo, autoria, licença, alterações e motivo de uso.
6. Adicionar testes de comportamento e regressão; não aceitar código não exercitado só porque compila.
7. Atualizar o inventário de importações antes de distribuir APKs que contenham o trecho.

## Licenças

O repositório mantém AGPL-3.0. PCSX2, ARMSX2 e seus componentes podem ter avisos e condições diferentes. Antes de distribuir um binário que contenha código reutilizado, auditar cada componente, manter os notices, fornecer o código-fonte correspondente e cumprir as demais obrigações aplicáveis. Dependências Android e bibliotecas de terceiros continuam sendo auditadas separadamente.

## Conteúdo do usuário

BIOS, jogos e arquivos protegidos não são distribuídos pelo Droidsx2. O aplicativo usa arquivos selecionados pelo próprio usuário.

## Catálogo de dados factuais de hardware

O Droidsx2 pode consultar ARMSX2/PCSX2 para dados factuais de hardware — endereços físicos, offsets, tamanhos de memória, valores de reset, máscaras, campos de bits e enumerações. Esses dados são registrados em tabelas próprias e tipadas em `hardware_data.hpp`, com snapshot e arquivos de origem documentados em `docs/ARMSX2_DATA_CATALOG.md`.

Dados catalogados são referências, não garantias automáticas do comportamento real. Discrepâncias devem ser verificadas contra outras fontes, traces e testes. A implementação comportamental continua no Droidsx2, exceto pelos utilitários genéricos explicitamente inventariados.
