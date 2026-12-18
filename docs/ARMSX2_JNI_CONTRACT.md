# Contrato JNI mínimo do ARMSX2

A revisão fixada do ARMSX2 exporta mais de 200 funções JNI sob a classe `kr.co.iefriends.pcsx2.NativeApp`. O Droidsx2 não precisa expor todo esse conjunto para alcançar o primeiro boot, mas precisa respeitar a classe e os callbacks que o núcleo exige.

## Classe adicionada

Foi criada uma implementação Android mínima em:

`app/src/main/java/kr/co/iefriends/pcsx2/NativeApp.java`

Ela não carrega automaticamente `libemucore.so`. O método `loadCoreLibrary()` é chamado somente quando `-Pdroidsx2.useArmsx2Core=true` seleciona o CMake do submódulo. O build padrão continua carregando o stub de diagnóstico.

## Callbacks que o núcleo procura durante initialize()

A implementação C++ usa `FindClass("kr/co/iefriends/pcsx2/NativeApp")` e procura estes métodos estáticos:

| Callback | Assinatura JNI | Estado no Droidsx2 |
| --- | --- | --- |
| `vmSetPaused` | `(Z)V` | Atualiza o estado do controlador de sessão |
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

A classe contém as declarações para a primeira sessão: initialize, runVMThread, pause, resume, shutdown, hasActiveVM, ciclo de vida de superfície, atualização de taxa de tela, estado em background, entrada PAD e métricas básicas. `NativeSession` executa o loop bloqueante em worker dedicado e envia comandos de controle por outro executor; `NativeEmulationSurface` encaminha os eventos de `SurfaceHolder`.

O build experimental também inclui os assets de runtime do ARMSX2 no pacote e os copia para `<DataRoot>/resources` antes de `initialize()`. Essas mudanças compõem a primeira camada de integração, mas ainda aguardam compilação e teste em Android real.

## Limitações intencionais

- As atualizações do estado Compose são despachadas para a thread principal; callbacks atrasados são descartados por identificador de sessão.
- O target `emucore` ainda não foi compilado nem validado neste ambiente.
- A sequência de boot ainda não foi testada com uma BIOS válida em dispositivo real.
- Auto-tune, EyeToy, som de notificações e vibração só têm callbacks de fronteira; integração funcional permanece pendente.
- `findSiblingChds` ainda não descobre volumes irmãos de CHD.
- A camada inicial de BIOS, seleção de imagem e superfície existe, mas controles PS2 ainda não estão conectados à interface e todo o fluxo aguarda validação.

## Proteção de concorrência no host Android

O controlador `NativeSession` publica o estado observado pela interface exclusivamente na thread principal. Cada sessão recebe um identificador monotônico para descartar callbacks de uma sessão anterior. O pedido de encerramento permanece ativo durante as verificações iniciais: ele aguarda a VM ficar ativa antes de chamar `shutdown()`, ou termina quando o worker nativo retorna. Isso evita enviar o comando de encerramento cedo demais e perder a solicitação.

Essas proteções foram aplicadas no código Kotlin, mas ainda precisam de validação em aparelho, especialmente durante pausa, rotação, retorno do background e encerramento durante o boot.

## Próxima etapa

Compilar `emucore` com o modo experimental, testar os callbacks em dispositivo ARM64 e validar BIOS, `ANativeWindow`, primeiro frame e encerramento antes de ampliar o contrato JNI.
