# Teste do Droidsx2 no Android

## Build de teste disponível

- Commit: `d16e530872ea4cf8aedf6010f63020c47035c419`
- Workflow: [Android build — 18/12/2026](https://github.com/CarlosCosta07-s/Droidsx2-/actions/runs/50403746763)
- Artefato: `droidsx2-android-arm64-debug`
- Conteúdo: `app-debug.apk`, dentro do ZIP do artefato.
- Estado do CI nesta atualização: os testes nativos passaram; a compilação Android Debug/Release ainda está em andamento. O ZIP do APK aparecerá na seção **Artifacts** quando o workflow terminar com sucesso.
- Retenção configurada no workflow: 7 dias após a publicação do artefato.

## Requisitos do aparelho

- Android 10 (API 29) ou posterior.
- CPU e sistema Android de 64 bits ARM64 (`arm64-v8a`).
- Espaço livre para baixar o ZIP, extrair o APK e instalar o aplicativo.
- Uma BIOS de PS2 obtida legalmente pelo próprio usuário.

Esta build não tem suporte a x86/x86-64 e não é uma versão para PC.

## Instalar

1. Abra o link do workflow acima.
2. Na seção **Artifacts**, toque em `droidsx2-android-arm64-debug` para baixar o ZIP.
3. Extraia o ZIP e localize `app-debug.apk`.
4. Abra o APK no Android e conclua a instalação pelo instalador do sistema.
5. Abra o Droidsx2.

O artefato é uma build Debug para testes, não uma versão pública estável ou assinada para distribuição.

## Executar o diagnóstico da BIOS

1. Na tela inicial, entre em **AJUSTES**.
2. Na área **BIOS do PlayStation 2**, toque em **IMPORTAR**.
3. Selecione o arquivo de BIOS já extraído e obtido legalmente. O carregador espera uma imagem binária de 4 a 8 MiB; não selecione o ZIP compactado.
4. Aguarde a confirmação de cópia para o armazenamento privado do aplicativo.
5. Volte para **JOGOS**, selecione **Menu do sistema** e toque em **TESTAR BIOS**.
6. Aguarde o diagnóstico limitado do EE. O app executa até 250.000 instruções no worker Android, fora da thread da interface.
7. A tela **DIAGNÓSTICO PARCIAL** apresenta o motivo da parada, a quantidade de instruções, PCs e, se ocorrer exceção, o opcode e os registradores relevantes.

Uma parada por instrução não implementada ou exceção do EE pode acontecer nesta fase e é um resultado útil para depuração. Isso não significa, por si só, que a instalação do APK falhou. Uma mensagem **FALHA NO DIAGNÓSTICO** indica um problema de importação/inicialização ou um erro de execução que precisa ser investigado.

## O que esta build permite testar

- A instalação e abertura do APK no Android ARM64.
- A importação de uma BIOS binária ou de um ZIP pelo seletor de documentos.
- A inspeção das entradas do ZIP e a extração segura da única imagem candidata.
- A cópia da BIOS extraída para a área privada do app.
- A inicialização da memória, COP0, TLB e barramento do EE.
- O lote diagnóstico do interpretador R5900 parcial.
- A apresentação do resultado e a estabilidade do app após o lote.
- O registro técnico no Android Logcat, tag `Droidsx2EE`.

## O que ainda não está pronto

- Boot completo da BIOS/OSD.
- Leitura de CD/DVD, ISO ou CHD pelo motor.
- CPU IOP, VUs, GS e renderer de vídeo.
- SPU2 e saída de áudio.
- Controles de jogo e execução de jogos.
- Chamadas às páginas ARM64 geradas. A cache executável RW→RX existe, mas o JIT continua desativado; o interpretador é o único backend executado.

Adicionar uma imagem à biblioteca só testa o seletor e o catálogo. O arquivo de jogo não é aberto pelo motor nesta build. Por isso, os botões das imagens ficam indisponíveis até o subsistema CD/DVD existir.

## Jogo homebrew recomendado para uma etapa posterior

**Tetris (PS2, versão inicial / tech demo)** é um bom primeiro alvo futuro por ser descrito pelo autor como uma conversão simples, sem áudio e com várias funções removidas. A página de recurso está no [PSX-Place](https://psx-place.com/resources/tetris.431/). A página informa que o teste original foi feito em um PS2 PAL e que o autor esperava compatibilidade com CD/DVD.

Não tente usá-lo como prova de compatibilidade nesta build: o Droidsx2 ainda não implementa o carregador CD/DVD nem executa jogos. Guarde o homebrew para quando esse caminho estiver pronto. Evite baixar imagens comerciais de sites não autorizados.

## Informações para relatar um teste

Ao enviar o resultado, inclua:

- Modelo do aparelho e versão do Android.
- Se a instalação foi concluída.
- Se a BIOS foi importada ou qual mensagem apareceu.
- O texto exibido em **DIAGNÓSTICO PARCIAL** ou **FALHA NO DIAGNÓSTICO**.
- Se o app fechou sozinho, travou ou permaneceu responsivo.

Para obter o log completo com um computador conectado via ADB:

```bash
adb logcat -c
adb logcat -s Droidsx2EE Droidsx2Session
```

Não envie nem publique o arquivo da BIOS ou uma imagem de jogo protegida por direitos autorais.
