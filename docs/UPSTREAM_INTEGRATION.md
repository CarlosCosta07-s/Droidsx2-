# Política de referências, procedência e licenças

## Direção do projeto

Droidsx2 é um emulador independente para Android. A arquitetura Android, os adaptadores nativos e a integração de sessão continuam próprios deste repositório. Projetos externos podem ser referências técnicas e, quando aprovado, fontes de trechos portáveis de código; nenhum núcleo desktop completo é carregado pelo aplicativo.

## Fusão de implementações no núcleo original

O Droidsx2 pode combinar informações de hardware, abordagens algorítmicas e utilitários selecionados das referências para produzir uma implementação integrada própria. O objetivo não é manter dois motores em paralelo: cada comportamento novo deve atuar diretamente sobre os estados, registradores, callbacks e testes do subsistema original.

Primeiro exemplo integrado: a política comum de habilitação do EE DMAC combina DMAE/master-disable com PCE/CDE do D_PCR. Os serviços originais consultam o mesmo gate; D8 e D9 mantêm estados e direções separados. A segunda fusão conecta a máscara CPCOND do D_PCR às instruções BC0F/BC0T/BC0FL/BC0TL do R5900: a condição é calculada diretamente dos flags CIS selecionados, permitindo aguardar várias transferências sem depender de IRQ. A fórmula foi reimplementada no Droidsx2, sem trazer um controlador upstream como bloco. Na CPU, os primeiros grupos MMI0/MMI1 também são implementações próprias por lane, com a tabela de decodificação conferida na referência PCSX2 e sem copiar sua rotina de execução.

## PCSX2 — referência e reutilização seletiva

- Repositório: https://github.com/PCSX2/pcsx2
- Revisão consultada para a triagem atual: `74c294ee5397f06a4b0394253f674362c883e2e8` (branch `master`).
- Os arquivos comuns identificados usam avisos SPDX `GPL-3.0+` e o repositório distribui `COPYING.GPLv3`; isso não dispensa confirmar o aviso de cada arquivo e as licenças das suas dependências.
- O Droidsx2 está sob AGPL-3.0. A seção 13 da AGPLv3 permite combinar uma obra coberta pela AGPLv3 com uma obra sob GPLv3; ainda assim, a compatibilidade deve ser verificada por arquivo e por dependência. Esta regra de engenharia não substitui aconselhamento jurídico.
- É permitido adaptar utilitários genéricos, autocontidos e úteis ao alvo Android, por exemplo gestão RAII de recursos, operações de bits ou helpers de hash, desde que a importação passe pelos critérios deste documento.
- Não importar diretórios inteiros nem o motor PCSX2 como bloco. Não trazer Qt, host desktop, APIs exclusivas de Windows/Linux, backends de vídeo/áudio desktop ou recompiladores x86 para o alvo Android.
- O Droidsx2 não compila o target desktop, a interface Qt ou a biblioteca completa do PCSX2.
- Cada trecho reutilizado deve manter avisos de copyright/SPDX aplicáveis e registrar arquivo de origem, commit exato, autoria, licença, dependências, alterações locais e testes em `docs/UPSTREAM_CODE_IMPORTS.md`.

## ARMSX2 — referência de Android/ARM64

- Repositório: https://github.com/ARMSX2/ARMSX2
- Submódulo de pesquisa: external/ARMSX2, fixado na revisão 82ebc6e67e0362784e031b786cef1c755de454fb.
- É consultado para estudar NDK/CMake Android, JNI, ciclo de vida de superfície, áudio e otimizações AArch64.
- Não é target CMake, dependência do Gradle, biblioteca JNI, asset de runtime ou núcleo de emulação do Droidsx2.
- Reutilização Android seletiva é permitida após revisão por arquivo. A primeira adaptação é `DeviceTier.kt` → `AndroidDeviceProfile.kt`, apenas para consulta defensiva de dados públicos do dispositivo; a heurística upstream de tier não é usada como benchmark nem força configurações.
- Não copiar o host Android inteiro nem assumir que um caminho de build upstream está validado para o Droidsx2.

## Revisão recente de desempenho ARMSX2

- Release upstream consultada: ARMSX2 3.0.4, commit `1a505bd7714a6a675752fd4a3c32a4aaf78a4eee`, publicado em 18/12/2026.
- A release confirma o avanço do projeto em recompilação ARM64 nativa. A estratégia adotada pelo Droidsx2 é incremental: otimizações locais e verificáveis primeiro, depois benchmark em aparelho e, somente então, desenho de um recompiler/JIT.
- O marco NEON do Droidsx2 é código próprio: transferência little-endian de largura fixa e saturating-add de quatro lanes para `PADDUW`. Nenhum arquivo do núcleo ARMSX2 foi copiado ou ligado ao aplicativo.
- O submódulo de consulta continua fixado na revisão `82ebc6e67e0362784e031b786cef1c755de454fb` para reprodutibilidade; a consulta à release mais recente não altera silenciosamente esse snapshot.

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
