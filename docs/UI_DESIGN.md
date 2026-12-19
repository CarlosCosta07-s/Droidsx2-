# Interface e abertura

Uma homenagem ao PlayStation 2 em formato de menu moderno: a organização do PS5
(abas, item em destaque, fileira de capas) com a atmosfera do console original
(vazio azul-marinho, torres translúcidas, ciano e branco-gelo).

Tudo é original: nome, paisagem, capas e trilha. Não há logotipos, arte ou áudio
da Sony no projeto.

## Fluxo

1. **Primeira execução:** abertura animada (`ui/intro`). Para pular, é preciso segurar a tela por 3 s (com uma barra de progresso na base da tela, onde quer que o toque aconteça), para não pular sem querer.
2. **Início:** abas JOGOS e AJUSTES (`ui/home`).
3. **Jogo:** superfície nativa em tela cheia com menu de pausa (`ui/game`).

A abertura só aparece uma vez (`intro_seen` em SharedPreferences) e pode ser
revista em Ajustes. O som pode ser desligado lá também.

## Abertura (≈12 s)

Três atos, com os símbolos dos botões (quadrado, triângulo, X e círculo) como fio condutor:

| Tempo | Cena |
| --- | --- |
| 0,6 – 5,0 s | Texto de homenagem na tela. Em 1,2 s, 1,9 s, 2,6 s e 3,3 s aparecem e acendem, nesta ordem, o quadrado (rosa), o triângulo (verde), o X (azul) e o círculo (vermelho), cada um com o brilho da cor do botão e uma nota própria |
| 4,2 s | Torres translúcidas sobem no vazio azul; a câmera atravessa o corredor entre elas |
| 4,7 – 8,3 s | Os símbolos decolam em sequência, orbitam a tela com rastro de luz colorida (iluminando as torres) e espiralam até o seu lugar |
| 6,4 – 8,4 s | Varredura de luz e sopro de ar crescentes |
| 8,4 s | Os símbolos já formam a marca (o losango dos botões de ação); clarão, onda de choque, anel tracejado e wordmark DROIDSX2 |
| 11,4 – 12,2 s | Fade para o preto e entrada no menu |

Os símbolos são geometria simples (`ui/components/PsSymbols.kt`), a mesma usada
na marca do topo do menu e na barra de atalhos. A cena das torres é desenhada com
`Canvas` (projeção 3D simples, algoritmo do pintor, névoa por distância). A trilha
é sintetizada em tempo de execução (`BootSound`): pad em ré com nona, uma nota
por símbolo, varredura, sino e reverberação. Os tempos de imagem e som vêm do
mesmo objeto, `IntroTimeline`, para ficarem sincronizados.

## Menu

- **Topo:** marca (os quatro símbolos), abas JOGOS e AJUSTES, estado da BIOS e do núcleo e relógio.
- **Destaque:** texto e ações do item em foco à esquerda e arte 16:9 à direita.
- **Capas:** fileira horizontal; a capa em foco cresce, ganha anel e brilho no “chão”, e entram em sequência quando o menu abre.
- **Barra de atalhos:** X (selecionar), círculo (voltar) e triângulo (ajustes), todos tocáveis.
- **Ajustes:** dois painéis, com categorias à esquerda e itens à direita.

## Fontes

- **Michroma** (títulos e wordmark): larga e geométrica, na linha do logotipo do console.
- **Rajdhani** (interface): técnica e legível em telas pequenas.

Ambas sob SIL Open Font License; as licenças estão em `docs/licenses`. As fontes
originais do console são proprietárias e não são distribuídas.

## Orientação

A atividade usa `sensorLandscape`: a interface e o próprio console são pensados
para tela larga. `configChanges` evita recriar a atividade e perder a superfície
de vídeo ao girar.

## Limitações atuais

- Ainda não há controles de toque na tela de jogo.
- O véu de carregamento não sabe quando o primeiro frame saiu; ele se dissolve
  1,4 s depois que a sessão passa a rodar.
- A interface não foi compilada nem testada em dispositivo.
