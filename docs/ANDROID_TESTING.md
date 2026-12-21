# Teste do Droidsx2 no Android

## Build de teste

O Droidsx2 é distribuído para teste somente em Android ARM64 (`arm64-v8a`). O workflow gera APKs Debug e Release; o artefato publicado para instalação é o APK Debug.

- Workflow mais recente desta atualização: [Android build — execução 50723373027](https://github.com/CarlosCosta07-s/Droidsx2-/actions/runs/50723373027).
- Artefato: `droidsx2-android-arm64-debug`.
- Arquivo dentro do ZIP: `app-debug.apk`.
- O artefato só aparece em **Artifacts** depois que o workflow termina com sucesso.
- Retenção configurada: 7 dias.

Uma execução concluída com sucesso comprova compilação e testes automatizados, não compatibilidade completa nem funcionamento em todos os aparelhos.

## Requisitos

- Android 10 (API 29) ou posterior.
- Sistema e processador ARM64 (`arm64-v8a`).
- Espaço livre para baixar o ZIP, extrair o APK e instalar.
- BIOS de PS2 e imagens de jogos obtidas legalmente pelo próprio usuário.

Não há build para Windows, Linux ou Android x86 nesta configuração.

## Instalação

1. Abra o workflow acima e confirme que a execução terminou com sucesso.
2. Em **Artifacts**, baixe `droidsx2-android-arm64-debug`.
3. Extraia o ZIP e instale `app-debug.apk`.
4. Abra o Droidsx2.

A build Debug é destinada a testes. Ela não é uma versão pública estável.

## Primeiro início

1. Abra **Ajustes** e importe uma BIOS própria. É possível selecionar a imagem diretamente ou um ZIP que contenha exatamente uma imagem candidata de BIOS.
2. Volte à biblioteca. O item **Menu do sistema** inicia a BIOS sem montar um disco.
3. Para testar um jogo, adicione a imagem à biblioteca e selecione o item correspondente.
4. Para CHDs que dependem de outros arquivos CHD, abra **Ajustes** e selecione a pasta que contém os arquivos relacionados.
5. Ao iniciar uma sessão, mantenha o aplicativo aberto enquanto o host Android/ARM64 prepara a VM e a superfície de vídeo.

A integração passa o URI persistente do seletor de documentos ao host nativo. O aplicativo verifica a permissão de leitura e se o provedor oferece busca aleatória, necessária para a leitura de setores. Se o provedor entregar um fluxo não pesquisável, copie a imagem para um local compatível e adicione-a novamente.

## Formatos aceitos pela biblioteca Android

O fluxo atual habilita imagens com as extensões:

- Imagens planas: ISO, BIN, IMG, MDF e NRG.
- Imagens comprimidas: CHD, CSO e ZSO.

Para CHD, CSO e ZSO, o URI retornado pelo provedor também precisa preservar a extensão no final do endereço, pois o leitor nativo escolhe o formato por essa extensão. Um nome de arquivo visível correto não basta quando o provedor substitui o caminho por um identificador opaco.

## O que validar no aparelho

O aplicativo usa a VM Android/ARM64 integrada ao Droidsx2, com o hardware PS2 e o host Android fornecidos pelo submódulo ARMSX2/PCSX2. A superfície Android é entregue ao renderer GS; a ponte de entrada atende controles virtuais e controles físicos compatíveis; o host SDL3 participa da integração Android.

Ainda é necessário validar em aparelho real, separadamente:

- Inicialização da BIOS até o menu do sistema.
- Primeiro frame renderizado pelo GS e estabilidade de vídeo.
- Saída de áudio e sincronização.
- Inicialização de jogos em cada formato.
- Funcionamento de controles virtuais, controles físicos e vibração.
- Pausa, retomada e encerramento da sessão sem travar ou fechar o aplicativo.
- Consumo de memória, temperatura e desempenho em sessões prolongadas.

Não interprete a presença do jogo na biblioteca ou o sucesso do build como prova de que ele é compatível. A compatibilidade deve ser registrada por jogo, aparelho e versão do Android.

## Diagnóstico e logs

Ao relatar uma falha, informe o modelo do aparelho, versão do Android, formato da imagem e a etapa em que o problema ocorreu. Copie a mensagem apresentada pelo aplicativo e, quando possível, os logs:

```bash
adb logcat -c
adb logcat -v time -s Droidsx2Session Droidsx2Media SDL
```

Não envie nem publique o arquivo da BIOS ou imagens de jogos protegidas por direitos autorais.
