# Contrato JNI mínimo do ARMSX2

A revisão fixada do ARMSX2 exporta mais de 200 funções JNI sob a classe `kr.co.iefriends.pcsx2.NativeApp`. O Droidsx2 não precisa expor todo esse conjunto para alcançar o primeiro boot, mas precisa respeitar a classe e os callbacks que o núcleo exige.

## Classe adicionada

Foi criada uma implementação Android mínima em:

`app/src/main/java/kr/co/iefriends/pcsx2/NativeApp.java`

Ela não carrega automaticamente `libemucore.so`, porque o target CMake atual do Droidsx2 continua sendo um stub de diagnóstico. O método `loadCoreLibrary()` só deve ser chamado depois que a integração Gradle/CMake gerar a biblioteca real.

## Callbacks que o núcleo procura durante initialize()

A implementação C++ usa `FindClass("kr/co/iefriends/pcsx2/NativeApp")` e procura estes métodos estáticos:

| Callback | Assinatura JNI | Estado no Droidsx2 |
| --- | --- | --- |
| `vmSetPaused` | `(Z)V` | Listener opcional |
| `onPadRumble` | `(III)V` | Listener opcional |
| `playSound` | `(Ljava/lang/String;)V` | Listener opcional |
| `onAutoTuneCommitted` | `(Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;)V` | No-op documentado |
| `onAutoTuneDisplayScale` | `(I)V` | No-op documentado |
| `onEyeToyCameraWanted` | `()V` | Listener opcional |
| `openContentUri` | `(Ljava/lang/String;)I` | Implementado com ContentResolver e FD destacado |
| `createDirectoryPath` | `(Ljava/lang/String;)Z` | Implementado com File API |
| `createFilePath` | `(Ljava/lang/String;)Z` | Implementado com File API |
| `findSiblingChds` | `(Ljava/lang/String;)[Ljava/lang/String;` | Retorna lista vazia no primeiro marco |

A JNI busca os callbacks durante a inicialização nativa. Métodos ausentes podem deixar IDs nulos e provocar falhas quando uma thread nativa tentar chamar o host.

## Entradas nativas mínimas declaradas

A classe contém as declarações para a primeira sessão: initialize, runVMThread, pause, resume, shutdown, hasActiveVM, ciclo de vida de superfície, atualização de taxa de tela, estado em background, entrada PAD e métricas básicas.

A declaração Java não significa que o núcleo já esteja ligado. Ela apenas estabelece nomes e assinaturas compatíveis com os símbolos exportados pelo código nativo da revisão fixada.

## Limitações intencionais

- O CMake do Droidsx2 ainda não produz `emucore`.
- `NativeApp.loadCoreLibrary()` não é chamado pelo aplicativo atual.
- Auto-tune, EyeToy, som de notificações e vibração só têm callbacks de fronteira; integração funcional permanece pendente.
- `findSiblingChds` ainda não descobre volumes irmãos de CHD.
- O app ainda não implementa o fluxo de boot, BIOS, superfície de jogo ou controles.

## Próxima etapa

Apontar o Gradle diretamente para o CMake do submódulo, configurar dependências e ABI, compilar `emucore`, e então testar os callbacks em um dispositivo ARM64 antes de remover a ponte de diagnóstico atual.
