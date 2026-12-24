

## Ativação correta do desempenho sustentado — 24/12/2026

A preferência de desempenho sustentado agora é reavaliada quando `NativeSession.isRunning` muda, além da verificação ao retomar a Activity. Isso cobre o caso em que o usuário abre o aplicativo primeiro e inicia o jogo depois. A solicitação exige simultaneamente sessão ativa, Activity em primeiro plano, opção habilitada, suporte declarado pelo aparelho e estado térmico abaixo de `THERMAL_STATUS_SEVERE`. Ao pausar, parar ou encerrar a Activity, o modo é desligado. Essa API é uma solicitação de política térmica/desempenho ao Android; não garante clocks mais altos nem aumento de FPS.
