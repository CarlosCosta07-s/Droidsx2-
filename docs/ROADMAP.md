# Roteiro de desenvolvimento

O roteiro prioriza alcançar um primeiro boot reproduzível antes de investir em funcionalidades cosméticas.

## M0 — Fundação Android

- [x] Criar projeto Android e módulo de aplicativo.
- [x] Configurar Kotlin, Compose, CMake e NDK.
- [x] Criar a fronteira inicial Kotlin/JNI/C++.
- [ ] Validar sincronização Gradle e build em Android SDK/NDK.
- [ ] Instalar e abrir o primeiro APK em dispositivo ARM64.

**Estado:** estrutura de código criada; build ainda não verificado neste ambiente.

## M1 — Escolher e integrar o núcleo ARM64 derivado do PCSX2

- [x] Estudar ports e aplicativos Android de referência.
- [x] Identificar ARMSX2 como candidato prioritário por declarar recompiladores ARM64 e manter um host Android.
- [ ] Fixar uma revisão do ARMSX2 e registrar o commit-base do PCSX2.
- [ ] Comparar alterações em EE, IOP, VU, GS/Vulkan, áudio e serviços Android.
- [ ] Auditar licenças, dependências e avisos de terceiros antes de importar código.
- [ ] Reproduzir o build Android com o NDK exigido pelo projeto candidato.
- [ ] Importar o núcleo validado, sem trazer interface de desktop.
- [ ] Fazer o target nativo compilar para `arm64-v8a`.
- [ ] Verificar a correção dos recompiladores EE, IOP, VU0 e VU1 contra o interpretador.

**Critério de saída:** biblioteca nativa ligada ao núcleo real, validada em Android ARM64, sem símbolos de stub no caminho de inicialização.

## M2 — Primeiro boot e primeiro frame

- [ ] Inicializar BIOS fornecida pelo usuário.
- [ ] Ligar VM, GS e renderer Android.
- [ ] Exibir primeiro frame de forma estável.
- [ ] Fazer pausa, retomada e encerramento sem travamentos.
- [ ] Registrar logs nativos úteis para diagnóstico.

**Critério de saída:** boot de sistema reproduzível em dispositivo Android real.

## M3 — Sessão jogável

- [ ] Leitura de imagens de disco pela URI concedida pelo usuário.
- [ ] Entrada por tela sensível ao toque e controles físicos.
- [ ] Mixagem e saída de áudio Android.
- [ ] Cartões de memória e estados salvos.
- [ ] Biblioteca com metadados e configurações por jogo.

**Critério de saída:** executar um jogo de propriedade do usuário com imagem, som, controle e salvamento funcionais.

## M4 — Desempenho e estabilidade Android

- [ ] Perfil por dispositivo e por jogo.
- [ ] Escala de resolução interna e limites de velocidade.
- [ ] Ajuste de frameskip apenas quando tecnicamente necessário e com transparência.
- [ ] Resposta a pressão de memória, aquecimento e perda de foco.
- [ ] Testes prolongados para detectar degradação térmica e vazamentos.

## M5 — Preparação da primeira versão pública

- [ ] Matriz de compatibilidade documentada.
- [ ] Relatório de licenças e avisos de terceiros completo.
- [ ] Fluxo de configuração inicial claro, incluindo BIOS do usuário.
- [ ] Testes de regressão e pacote Android assinado.
- [ ] Notas de versão que descrevam somente funções realmente testadas.

## Fora do escopo

Versões para PC, Linux, macOS, iOS ou outros sistemas não fazem parte deste projeto.
