# Desempenho Android: pesquisa e plano de validação

Atualizado em 24/12/2026. Este documento separa melhorias já aplicáveis no Droidsx2 de recursos que ainda precisam de integração e teste no aparelho.

## O que a pesquisa confirma

- **ARMSX2 3.0.5 (22/12/2026):** a versão estável mais recente consultada adiciona Panel Sync, leitura de disco em memória, pacing dinâmico para jogos selecionados e melhorias de cadência/latência. A parte de frame generation LSFG depende de DLL externa e não deve ser tratada como aumento da velocidade real de emulação Android. Fonte: [ARMSX2 3.0.5](https://armsx2.net/updates/3.0.5).
- **ARMSX2 2.9–2.9.2:** a linha introduziu compilação VU1 antecipada, IOP em thread separada, ajustes automáticos por jogo e otimizações do recompilador IOP. A documentação oficial cita Shadow of the Colossus, God of War II e Burnout 3 como títulos que podem se beneficiar da separação do IOP, mas os ganhos dependem da CPU e do jogo. Fontes: [ARMSX2 2.9](https://armsx2.net/updates/2.9), [ARMSX2 2.9.2](https://armsx2.net/updates/2.9.2).
- **NetherSX2:** a FAQ recomenda Vulkan como primeiro backend a testar, mas ressalta diferenças por GPU/jogo. Desativar readbacks pode ajudar em alguns casos e quebrar efeitos gráficos em outros; underclock/cycle skip também pode prejudicar compatibilidade. Fonte: [NetherSX2 FAQ](https://github.com/Trixarian/NetherSX2-patch/blob/main/assets/faq.html).
- **PPSSPP:** a documentação recomenda reduzir a resolução de renderização para 1x/2x em aparelhos limitados e deixar frameskip como último recurso, pois ele reduz a quantidade de quadros desenhados e pode causar flicker. É uma referência de interface e metodologia; as opções específicas de PSP não são transferidas automaticamente para PS2. Fontes: [PPSSPP — recomendações](https://www.ppsspp.org/docs/settings/recommended/), [PPSSPP — gráficos](https://www.ppsspp.org/docs/settings/graphics/).
- **Dolphin:** o guia de desempenho alerta que separar CPU e GPU em dual-core pode causar problemas de sincronização em alguns jogos. A lição aplicável é não ativar paralelismo indiscriminadamente sem teste de estabilidade. Fonte: [Dolphin — performance guide](https://dolphin-emu.org/docs/guides/performance-guide/).

## Decisões para o Droidsx2

1. Manter Vulkan como primeira opção de teste, mas preservar OpenGL como alternativa por jogo e aparelho. A captura enviada já usa Vulkan; isso não prova que ele seja o backend mais rápido no dispositivo em todas as cenas.
2. Comparar resolução interna nativa/1x e 2x antes de ativar filtros ou efeitos extras. Não reduzir a resolução do painel Android para mascarar um gargalo da emulação.
3. Não aplicar globalmente skip de readback, cycle skip, underclock do EE ou frameskip. Essas opções podem alterar efeitos, timing ou velocidade real do jogo. Qualquer futura exposição será por perfil de jogo, com reversão simples.
4. Usar o monitor já existente: FPS, velocidade, tempo médio de quadro, EE, IOP, VU, GS, GPU e estado térmico. O valor de FPS isolado não identifica o gargalo.
5. Manter ADPF e Sustained Performance opcionais e condicionados ao suporte/estado térmico do Android. Não forçar modo de desempenho quando o sistema indicar condição térmica severa.

## Estado técnico verificado no repositório

- O APK usa a biblioteca integrada `droids2-core`, que contém o runtime Android e o backend ARMSX2/PCSX2; a migração do núcleo próprio ainda não substituiu o caminho de gameplay.
- O submódulo está fixado no commit `e101b7feae6c0b0b55b8ef7121986691591e66af`. O código dessa revisão já contém diretórios `pcsx2/IopThread` e `pcsx2/AutoTune`; a existência do código não prova que as opções estejam expostas na interface Droidsx2 ou ativadas para cada título.
- A versão 3.0.5 está 121 commits à frente da revisão fixada. Não atualizar o submódulo inteiro às cegas: primeiro comparar o contrato JNI/host Android, as alterações CMake e os patches locais; depois integrar em etapas e deixar a CI validar. A atualização pode trazer correções importantes, mas o build depende de adaptações específicas do Droidsx2.
- A tela de diagnóstico enviada mostra uma amostra de aproximadamente 36,8 FPS, 25,3 ms e 61% de velocidade, com estado térmico normal. É um único instante, não um benchmark controlado nem prova de um gargalo específico.

## Matriz de jogos para teste

Use cópias de jogos obtidas legalmente. Registre aparelho, versão do Android, backend, resolução, cena e estado térmico em cada execução.

| Papel do teste | Jogos sugeridos | O que observar |
|---|---|---|
| Smoke test / inicialização | Scooby-Doo! First Frights | boot, tela inicial, transição para gameplay, áudio e controles |
| CPU/VU e cenas pesadas | Shadow of the Colossus, God of War II, Jak 3 | velocidade real, VU1, EE, IOP e consistência de frame time |
| GS/GPU e carga mista | Gran Turismo 4, Black, Zone of the Enders 2 | GPU/GS, artefatos, readbacks e queda em cenas de efeito |
| Carga mista adicional | Burnout 3 | streaming, IOP, CPU e estabilidade durante gameplay |

Procedimento recomendado: aquecer o jogo na mesma cena, medir três sessões de 60–90 segundos, comparar a mediana de FPS e velocidade, e repetir em Vulkan/OpenGL e 1x/2x sem alterar outras opções entre as rodadas. Separar resultados frios e após aquecimento; não comparar medições feitas em condições térmicas diferentes.

## Próximas integrações prioritárias

1. Expor configurações IOP Thread, VU1 AOT e AutoTune por jogo através de uma ponte nativa estável, somente depois de confirmar que o backend ativo aceita as opções e que o aparelho tem núcleos suficientes.
2. Avaliar Panel Sync e melhorias de pacing da revisão 3.0.5 sem importar o frame generation de desktop para Android.
3. Comparar leitura de disco normal com preload em jogos que sofrem com armazenamento lento; limitar uso de RAM e manter fallback.
4. Integrar o JIT ARM64 próprio ao caminho real apenas depois de testes diferenciais. Hoje ele não explica nem melhora os FPS de gameplay, pois permanece fora do dispatcher ativo.

A regra permanece: primeiro paridade e estabilidade; depois desempenho medido. Nenhuma otimização será considerada concluída apenas por compilar.


## Interface e otimizações — 24/12/2026

- O HUD da partida passa a iniciar compacto, com FPS e expansão sob toque. O detalhamento EE/IOP/VU, GS/GPU, frame time, velocidade e condição térmica aparece somente quando solicitado.
- A captura de clocks/temperaturas continua manual e fora do caminho quente.
- As opções Android de desempenho sustentado e ADPF foram movidas para uma categoria dedicada de Desempenho, separada da configuração do sistema/BIOS.
- A correção de build do arquivo de patches usa `Directory.file(...).asFile`; não usa `.get()` sobre o `RegularFile`. O CI atual em `fb62cb5` concluiu testes e build com sucesso.
- O núcleo próprio recebeu migração de helpers MMI para `PADDW/PSUBW`, `PCGTW/PMAXW`, `PADDH/PSUBH`, `PCGTH/PMAXH` e `PADDSW/PSUBSW`. Isso reduz duplicação da aritmética no runtime, mantendo GPR e dispatch no host; ainda requer validação diferencial com jogos.


## HUD de telemetria — amostragem seletiva (24/12/2026)

Quando o HUD está recolhido, a interface consulta somente o getter nativo de FPS (float) e não constrói nem converte o JSON completo de métricas. Ao expandir, volta a ler o snapshot EE/IOP/VU/GS/GPU e frame time uma vez por segundo. A mudança reduz JNI/string allocation e parsing enquanto o HUD está compacto; não altera o agendamento das threads de emulação nem promete aumento de FPS.


## Resolvedor de memória do EE — 24/12/2026

A resolução de regiões do núcleo próprio agora usa seleção direta por intervalo e offsets unsigned de 32 bits, seguida de uma única verificação da largura contra os bytes restantes. Foram removidos o cálculo genérico do endereço final em 64 bits e as verificações repetidas de início/fim por janela. Os aliases físicos, cached e uncached, scratchpad e BIOS continuam separados e preservam a mesma semântica. Testes cobrem o último byte e acessos que cruzariam os limites. Esta otimização afeta o interpretador Droidsx2 de diagnóstico; o gameplay Android ainda usa o backend ARMSX2/PCSX2, portanto não atribuir ganho de FPS ao emulador ativo sem integração e benchmark no aparelho.


## Estado da migração MMI

A etapa mais recente também redireciona os helpers `PMINW` e `PMINH` para a ALU própria, mantendo a camada de despacho e armazenamento de registradores do backend. A cobertura nativa verifica os limites signed e a seleção de mínimo em halfwords. Essa alteração reduz o conjunto de helpers MMI ainda mantidos diretamente no upstream, mas não deve ser interpretada como ganho medido no gameplay: a sessão Android continua executando o núcleo PCSX2/ARMSX2, e a comparação de desempenho precisa ocorrer em aparelho real.


## Próxima etapa MMI: PLZCW

O helper de contagem de bits de sinal de `PLZCW` passou a pertencer à ALU Droidsx2. A rotina tem um caso explícito para sequência normalizada zero e mantém o resultado entre 0 e 31. A cobertura nativa compara os resultados com um modelo independente em valores de fronteira, padrões one-hot e uma varredura pseudoaleatória determinística. A alteração reduz mais uma dependência aritmética do helper upstream, mas não altera por si só o backend de gameplay nem comprova ganho de FPS.


## Migração das operações lógicas MMI

Os quatro helpers de lógica packed `PAND`, `POR`, `PXOR` e `PNOR` agora chamam a ALU própria para cada metade de 64 bits do GPR de 128 bits. A estrutura externa da instrução permanece no backend de referência. A mudança melhora a propriedade do código aritmético/lógico, mas não é uma otimização de desempenho medida e não muda o backend que executa os jogos.


## Migração de permutações MMI

Os helpers `PEXCH` e `PEXEH` agora usam permutadores próprios de halfword por metade de 64 bits. A cópia de origem é preservada calculando low/high antes de escrever o destino, inclusive quando os registradores se sobrepõem. A cobertura compara cada posição de lane com uma implementação de referência e percorre 65.536 padrões de entrada. Isso consolida propriedade do código, não constitui ainda evidência de aceleração no gameplay.


## Permutações adicionais MMI

Os helpers próprios agora cobrem também `PREVH`, `PCPYH`, `PEXCW`, `PEXEW` e `PROT3W`. As operações de permutação leem a origem de 128 bits antes de escrever o destino; isso evita corrupção quando os registradores de origem e destino coincidem. Os testes comparam as lanes com modelos independentes em padrões de fronteira, bits isolados e 65.536 entradas determinísticas. Essas mudanças reduzem helpers executados diretamente pelo código upstream, mas não substituem o dispatcher/interpretador nem comprovam aumento de FPS.


## Cadência de exibição Android — 24/12/2026

A superfície de jogo solicita ao compositor a cadência nominal informada pela VM usando `Surface.FRAME_RATE_COMPATIBILITY_DEFAULT`. Essa é a classificação indicada pelo Android para conteúdo de jogos; `FRAME_RATE_COMPATIBILITY_FIXED_SOURCE` é voltada a conteúdo de vídeo. O pedido é consultivo: o sistema pode escolher uma taxa de atualização compatível quando o painel e as políticas do aparelho permitem, mas não muda a velocidade de execução da VM nem garante mais FPS. A superfície também evita repetir o pedido quando a taxa nova difere menos de 0,05 Hz da última solicitação aceita e limpa o pedido ao encerrar ou destruir a superfície. Fonte: [Android — Surface.setFrameRate](https://developer.android.com/reference/android/view/Surface#setFrameRate(float,int)).

## Ativação correta do desempenho sustentado — 24/12/2026

A preferência de desempenho sustentado é reavaliada quando `NativeSession.isRunning` muda dentro da tela de jogo e também quando a Activity retoma o primeiro plano. A solicitação exige simultaneamente sessão ativa, Activity em primeiro plano, opção habilitada, suporte declarado pelo aparelho e estado térmico abaixo de `THERMAL_STATUS_SEVERE`. Ao pausar, parar ou encerrar a Activity, o modo é desligado. Essa API é uma solicitação de política térmica/desempenho ao Android; não garante clocks mais altos nem aumento de FPS.

A tela de jogo registra `PowerManager.OnThermalStatusChangedListener` enquanto está visível. Mudanças térmicas reavaliam a solicitação; o listener é removido ao sair da tela. A API é compatível com o `minSdk 29` do projeto. Referência: [Android PowerManager — addThermalStatusListener](https://developer.android.com/reference/android/os/PowerManager#addThermalStatusListener(android.os.PowerManager.OnThermalStatusChangedListener)).

## Continuação da migração MMI: igualdade de lanes — 24/12/2026

Os helpers `PCEQW` e `PCEQH` agora delegam a comparação lane a lane à ALU própria `EeMmiAlu`, preservando os masks arquiteturais (32 bits ou 16 bits todos em 1 quando iguais, zero quando diferentes). O dispatch do opcode e o armazenamento do GPR de 128 bits permanecem no backend. A cobertura de `PCEQW` compara padrões de fronteira e 65.536 pares determinísticos; `PCEQH` já possui varredura de todos os valores de halfword contra casos iguais, diferentes e de fronteira. Esta migração melhora a propriedade e a cobertura do código, mas não é evidência de aumento de FPS no gameplay Android.

## Ajustes de CPU por jogo — 24/12/2026

A tela de desempenho da partida agora permite salvar, por serial, a escolha de IOP Thread (Auto/Ligado/Desligado), VU1 Thread/MTVU (Auto/Ligado/Desligado) e VU1 AOT. O serial é identificado lendo um descritor da imagem escolhida (ISO/CHD compatível), sem copiar a mídia. O registro fica nas preferências privadas do Droidsx2.

Na inicialização seguinte, o frontend prepara somente essas três chaves no INI `gamesettings/<serial>_<CRC>.ini`. A ponte nova é de mesclagem: carrega o INI existente e altera apenas as chaves enviadas, preservando patches, cheats e outras opções de usuário. Isso é separado do exportador completo do upstream, que regenera várias seções e não deve receber um conjunto parcial de chaves.

IOP Thread permanece em Auto por padrão. Mesmo quando o usuário escolhe Ligado, o `IopThread::ResolveMode` do núcleo pode recuar para Off em hosts que não sejam ARM64, jogos PS1/arcade, replay de GS dump, breakpoints de IOP ou aparelhos sem núcleos suficientes. A escolha VU1 Thread também continua sujeita ao posicionamento e às condições do núcleo. VU1 AOT usa o padrão upstream ligado. Fonte da política: [IopThreadMode.h do ARMSX2 fixado](https://github.com/ARMSX2/ARMSX2/blob/e101b7feae6c0b0b55b8ef7121986691591e66af/pcsx2/IopThread/IopThreadMode.h) e [Settings.kt](https://github.com/ARMSX2/ARMSX2/blob/e101b7feae6c0b0b55b8ef7121986691591e66af/platforms/android/app/src/main/java/com/armsx2/config/Settings.kt).

As alterações são aplicadas no próximo boot do jogo, não durante a partida atual. AutoTune continua desativado na interface Droidsx2 até que a sincronização completa dos seus registros de alterações e reversões seja integrada. Ainda não existe benchmark em aparelho físico para afirmar ganho de FPS dessas opções.
