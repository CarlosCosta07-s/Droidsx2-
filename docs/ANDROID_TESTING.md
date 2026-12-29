# Teste do Droidsx2 no Android

## Build de teste

O Droidsx2 é distribuído para teste somente em Android ARM64 (`arm64-v8a`). O workflow gera APKs Debug e Release; o artefato publicado para instalação é o APK Debug.

- Workflow de validação desta atualização: [Android build — execução 335 (CI aprovado)](https://github.com/CarlosCosta07-s/Droidsx2-/actions/runs/50815039091).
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

Para CHD, CSO e ZSO, o aplicativo preserva o URI SAF original e cria internamente um endereço com extensão explícita quando o provedor substitui o nome por um identificador opaco. A ponte nativa resolve esse endereço de volta para o URI original antes de abrir o descritor de arquivo. O usuário não precisa renomear nem mover a imagem somente por causa do caminho opaco; ainda é necessário que o provedor permita leitura aleatória e que a permissão persistente continue válida.

## O que validar no aparelho

### Resultado já observado

Em 21/12/2026, foi confirmado em aparelho real que **Scooby-Doo! First Frights** iniciou e exibiu a tela de créditos iniciais. No teste mais recente, porém, o aplicativo encerrou durante a primeira transição de carregamento após essa sequência. Portanto, o primeiro vídeo funciona, mas a continuidade até o gameplay ainda não está estável nem validada. Não classifique o título como compatível até concluir várias transições de área e uma sessão prolongada.

A tela de jogo agora expõe os FPS medidos pelo próprio núcleo. O ajuste experimental ADPF fica desativado por padrão e pode ser ativado em Ajustes; ele só atua em Android 13 ou superior e não garante aumento de FPS.

O pacote Android também precisa conter `resources/patches.zip`, fornecido pelos assets Android da revisão ARMSX2 fixada. A tarefa Gradle agora copia esse arquivo explicitamente e falha se ele não chegar ao diretório de assets gerados. No primeiro início após instalar a nova build, confirme que o aviso de patches internos indisponíveis não aparece.

O aplicativo usa a VM Android/ARM64 integrada ao Droidsx2, com o hardware PS2 e o host Android fornecidos pelo submódulo ARMSX2/PCSX2. A superfície Android é entregue ao renderer GS; a ponte de entrada atende controles virtuais e controles físicos compatíveis; o host SDL3 participa da integração Android.

Ainda é necessário validar em aparelho real, separadamente:

- Inicialização da BIOS até o menu do sistema.
- Continuidade da renderização GS além da tela inicial de créditos e estabilidade de vídeo.
- Saída de áudio e sincronização.
- Inicialização de jogos em cada formato.
- Controles virtuais: os analógicos esquerdo e direito devem aparecer com contorno legível; teste movimento em todas as direções e os cliques L3/R3. Se algum estiver oculto, abra a edição de controles e ative “Exibir os dois analógicos”; as posições personalizadas devem ser preservadas.
- Funcionamento de controles físicos e vibração.
- Pausa, retomada e encerramento da sessão sem travar ou fechar o aplicativo.
- Consumo de memória, temperatura e desempenho em sessões prolongadas.

Não interprete a presença do jogo na biblioteca ou o sucesso do build como prova de que ele é compatível. A compatibilidade deve ser registrada por jogo, aparelho e versão do Android.

## Diagnóstico e logs

Ao relatar uma falha, informe o modelo do aparelho, versão do Android, formato da imagem (ISO, CHD, CSO ou ZSO), renderer selecionado e a etapa exata em que o processo encerrou. Os registros Kotlin usam as etiquetas `Droidsx2Session` e `Droidsx2Surface`; o host nativo também redireciona saída para `STDOUT`. Falhas nativas aparecem ainda em etiquetas do sistema, como `libc` e `DEBUG`.

**Captura completa (não filtre por etiquetas):**

```bash
adb logcat -c
adb logcat -b all -v threadtime > droidsx2-crash.txt
```

Inicie a captura antes de abrir o Droidsx2, reproduza a falha uma vez e, depois que o aplicativo fechar, interrompa o comando com `Ctrl+C`. Envie o arquivo `droidsx2-crash.txt`. Não use `-s` nem filtros por tag: eles podem ocultar o tombstone, o motivo de encerramento do Android e a pilha nativa que precisamos analisar.

Em Android 11 ou superior, também é possível consultar o motivo registrado para a última saída:

```bash
adb shell dumpsys activity exit-info org.droidsx2
```

Não envie nem publique o arquivo da BIOS ou imagens de jogos protegidas por direitos autorais.
