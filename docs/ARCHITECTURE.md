# Arquitetura do Droidsx2

## Restrição de plataforma

Droidsx2 é um aplicativo Android. Não haverá frontend de desktop, camada de compatibilidade para PC nem metas de distribuição para outros sistemas. As decisões de interface, armazenamento, áudio, entrada e ciclo de vida devem partir das APIs Android.

## Camadas

### Aplicativo Android — Kotlin

Responsável por biblioteca, navegação, configurações, seletor de arquivos, permissões persistentes, ciclo de vida da Activity e integração com controles Android. Jetpack Compose será usado para a interface.

### Adaptadores Android — C++/JNI

Uma biblioteca nativa concentra os adaptadores necessários ao núcleo: relógio e temporização, entrada, saída de áudio, acesso aos arquivos, ciclo de vida da superfície de vídeo e comunicação de estado com Kotlin. A JNI deve ser uma fronteira pequena e estável; não se deve atravessar a JNI a cada operação de áudio ou a cada vértice desenhado.

### Núcleo PCSX2 — C++

O núcleo de emulação será derivado do PCSX2 upstream, mantendo a separação entre emulação e interface Qt. A integração terá de substituir os serviços dependentes do desktop sem reescrever a lógica de hardware do PS2 desnecessariamente.

## Decisões iniciais

- **ABI inicial:** `arm64-v8a`. Outras ABIs Android só serão adicionadas após testes próprios.
- **Linguagens:** Kotlin para o aplicativo; C++20 para o núcleo ARMSX2 e os adaptadores nativos que o acompanham.
- **Build nativo:** CMake + Android NDK.
- **GPU:** Vulkan é o caminho prioritário a investigar para o renderer GS. O backend desktop não será considerado compatível com Android sem validação. Um backend OpenGL ES exigiria adaptação própria, não apenas trocar a biblioteca de janela.
- **Execução:** o loop de emulação nunca deve bloquear a thread principal. A sessão terá controle explícito de iniciar, pausar, retomar e encerrar.
- **Superfície gráfica:** criação, perda e recriação da superfície Android devem ser tratadas sem corromper o estado do emulador.
- **Armazenamento:** usar Storage Access Framework e permissões persistentes de URI. Não solicitar acesso irrestrito a todos os arquivos como atalho.
- **Temperatura e bateria:** observar o estado térmico do dispositivo e oferecer limites configuráveis de resolução interna e desempenho; não presumir que clocks máximos sustentados sejam seguros ou eficientes.
- **Dados do usuário:** cartões de memória, estados salvos, configurações por jogo e cache devem ficar em diretórios privados e ter exportação/importação explícita.

## Estrutura atual

- `app/`: aplicativo Android e biblioteca JNI.
- `docs/`: decisões arquiteturais, roteiro e regras de integração upstream.
- `app/src/main/cpp/droidsx2_jni.cpp`: stub de diagnóstico usado no build padrão.
- `external/ARMSX2/`: submódulo com a revisão ARM64 fixada.
- `app/src/main/java/kr/co/iefriends/pcsx2/NativeApp.java`: fronteira JNI mínima esperada pelo núcleo.
- `app/src/main/java/org/droidsx2/engine/NativeSession.kt`: controlador inicial de sessão, importação de BIOS e preparação de recursos.
- `app/src/main/java/org/droidsx2/engine/NativeEmulationSurface.kt`: adaptador inicial de `SurfaceView`.

## Regra de integração

Nenhum componente deve ser marcado como concluído apenas por compilar. A integração precisa de testes de ciclo de vida, regressões de estado e testes em hardware Android real.
