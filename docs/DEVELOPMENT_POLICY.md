# Política vigente de desenvolvimento

Esta política define as próximas etapas do Droidsx2 e prevalece sobre planos antigos de portabilidade quando houver conflito.

## Núcleo de emulação

- Manter o núcleo de emulação atualmente integrado em `droids2-core` exatamente como está enquanto não houver um defeito reproduzível.
- Não substituir o núcleo, não criar um segundo runtime e não manter dois estados de hardware do PS2 em paralelo.
- Só alterar arquivos do núcleo quando houver um erro concreto que exija correção. A mudança deve ser mínima, isolada, acompanhada de reprodução/teste de regressão e documentada.
- A existência de uma funcionalidade ausente, por si só, não autoriza importar ou reescrever partes internas do núcleo.

## Implementações próprias

Todo desenvolvimento novo deve ser código original do Droidsx2, incluindo:

- subsistemas de Android, entrada, controles, armazenamento, biblioteca, configurações e ciclo de vida;
- novos serviços e sistemas auxiliares que se integrem ao núcleo pela fronteira já existente;
- correções de bugs da aplicação e da integração Android/JNI;
- otimizações da aplicação, gerenciamento de recursos, sincronização, escalonamento e apresentação;
- ferramentas de diagnóstico, telemetria, perfis por dispositivo e benchmarks.

Referências externas podem ser consultadas para entender APIs públicas, formatos, protocolos e comportamento esperado. Não devem ser tratadas como fonte para importar novas implementações. Qualquer trecho externo só poderá ser incorporado quando for necessário para corrigir um defeito real do núcleo e após revisão de licença/procedência.

## Arquitetura e integração

- O aplicativo deve continuar carregando uma única biblioteca: `libdroids2-core.so`.
- Novos módulos Droidsx2 devem ficar em camadas próprias e comunicar-se pelas interfaces existentes, sem introduzir outro emulador.
- Preservar as implementações originais Droidsx2 e suas suítes de testes.
- Não alterar o submódulo ou a revisão atual do núcleo como parte de uma funcionalidade nova.
- Mudanças no wrapper JNI, no Kotlin/Java, no Compose, no CMake do aplicativo e nos serviços Android devem permanecer claramente separadas do código interno do emulador.

## Qualidade e validação

- Cada sistema novo deve ter responsabilidade delimitada, tratamento de falhas e testes adequados.
- Otimizações precisam de benchmark reproduzível e comparação antes/depois; não declarar ganho sem medição.
- Bugs precisam de passos para reprodução e teste de regressão.
- Uma compilação bem-sucedida não prova funcionamento em aparelho. Marcar separadamente testes host, testes Android, build APK e validação física em ARM64.
- Atualizar documentação e roteiro de desenvolvimento quando uma entrega alterar o estado real do projeto.

## Fluxo de trabalho

- Trabalhar diretamente na branch `main`.
- Não criar branches adicionais.
- Cada mudança deve ter um commit pequeno, com mensagem que descreva o resultado.
