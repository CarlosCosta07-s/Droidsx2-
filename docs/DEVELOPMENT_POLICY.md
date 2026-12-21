# Política vigente de desenvolvimento

Esta política rege o desenvolvimento atual do Droidsx2. A prioridade técnica é substituir gradualmente o núcleo de emulação ARMSX2/PCSX2 por implementações próprias do Droidsx2, preservando o comportamento observável do PlayStation 2.

## Objetivo do núcleo

- Transformar o Droidsx2 no proprietário das implementações de EE/R5900, IOP/R3000A, VU, DMA, GIF, VIF, GS, SPU2, CDVD e demais dispositivos.
- Substituir as funções do backend atual uma por uma, conforme os contratos e critérios descritos em docs/CORE_MIGRATION.md.
- Preservar os valores de hardware, endereços, registradores, máscaras, enums, tabelas de formato e resultados observáveis já usados como referência.
- Manter o jogo inicializável durante a migração: o backend atual só perde uma responsabilidade depois que a implementação Droidsx2 correspondente passa nos testes diferenciais e está ligada ao caminho real do APK.
- Manter uma única sessão de emulação e um único estado ativo por dispositivo. Não executar dois núcleos completos em paralelo nem manter cópias concorrentes de EE/IOP/GS/SPU2.

## Implementações próprias

- As implementações novas devem ser escritas no projeto Droidsx2, com interfaces, estados, testes e documentação próprios.
- ARMSX2/PCSX2 podem ser consultados como referência comportamental e de compatibilidade. Dados factuais e tabelas de hardware podem ser registrados no Droidsx2 com fonte e revisão imutáveis.
- Não copiar rotinas ou arquivos inteiros para apenas renomeá-los. A implementação deve ser independente; qualquer reutilização real de código exige revisão de licença, notices e registro em docs/UPSTREAM_CODE_IMPORTS.md.
- Comparar resultados observáveis, e não exigir que a estrutura interna ou o algoritmo seja idêntico ao backend de referência.

## Integração e substituição

- O aplicativo continua carregando uma única biblioteca: libdroids2-core.so.
- O CMake atual ainda liga o target PCSX2; ele é um backend temporário de compatibilidade enquanto as responsabilidades são substituídas.
- Os módulos próprios que hoje são compilados para testes host não são considerados substituições até que sejam conectados ao fluxo real de execução Android.
- Cada migração deve substituir a chamada no caminho ativo, manter os estados e barramentos consistentes e demonstrar a mesma saída antes de remover a implementação antiga.
- O host Android, a superfície SDL/Android e o ciclo de vida da Activity podem ser mantidos temporariamente como plataforma; isso não os torna donos do hardware PS2.

## Qualidade e validação

- Para cada função: definir entrada, saída, efeitos colaterais, flags, exceções, alinhamento, temporização e dependências.
- Criar testes determinísticos antes da substituição. Comparar registradores, memória, IRQs, resultados de pixels/texturas, amostras de áudio e setores de mídia conforme o subsistema.
- Manter testes host, testes Android, build APK e validação física separados. Compilar não significa equivalência funcional.
- Não declarar desempenho melhor sem benchmark no mesmo aparelho, jogo, cena e configuração.
- Atualizar docs/CORE_MIGRATION.md, docs/ROADMAP.md e a documentação da arquitetura em cada marco real.

## Fluxo de trabalho

- Trabalhar diretamente na branch main.
- Não criar branches adicionais.
- Fazer commits pequenos por unidade funcional, agrupando apenas mudanças que dependem umas das outras.
