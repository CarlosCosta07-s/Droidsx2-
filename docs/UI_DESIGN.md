# Interface e abertura

Uma homenagem ao PlayStation 2 em formato de menu moderno: a organização do PS5
(abas, item em destaque, fileira de capas) com a atmosfera do console original
(vazio azul-marinho, torres translúcidas, ciano e branco-gelo).

Tudo é original: nome, paisagem, capas e trilha. Não há logotipos, arte ou áudio
da Sony no projeto.

## Fluxo

1. **Primeira execução:** abertura animada (`ui/intro`). Toque para pular.
2. **Início:** abas JOGOS e AJUSTES (`ui/home`).
3. **Jogo:** superfície nativa em tela cheia com menu de pausa (`ui/game`).

A abertura só aparece uma vez (`intro_seen` em SharedPreferences) e pode ser
revista em Ajustes. O som pode ser desligado lá também.

## Abertura (≈10,6 s)

| Tempo | Cena |
| --- | --- |
| 0,25 s | Faísca azul no escuro |
| 0,7 – 3,1 s | “Uma homenagem ao console que fez parte da nossa infância” |
| 2,7 s | Torres translúcidas sobem no vazio; a câmera atravessa o corredor entre elas |
| 4,8 – 6,6 s | Varredura de luz e sopro de ar crescentes |
| 6,6 s | Clarão, faixa de luz e wordmark DROIDSX2 |
| 9,9 – 10,6 s | Fade para o preto e entrada no menu |

A cena das torres é desenhada com `Canvas` (projeção 3D simples, algoritmo do
pintor, névoa por distância). A trilha é sintetizada em tempo de execução
(`BootSound`): pad em ré com nona, varredura, sino e reverberação. Os tempos de
imagem e som vêm do mesmo objeto, `IntroTimeline`, para ficarem sincronizados.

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
