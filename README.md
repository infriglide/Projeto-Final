# Projeto Final: Comunicação UART, Sincronismo, Colisão e Integridade

**PSI Microcontroladores 2 (2026), Aulas 10 a 13**

|---|---|---|
| INGRID BEATRIZ ARAUJO DE OLIVEIRA| 14579120 | [infriglide](https://github.com/infriglide) |
|GIOVANNA  |  NUSP|USUARIO GIT  |
|GEAN  |  NUSP|USUARIO GIT  |
|ISAAK  |  NUSP|USUARIO GIT  |


**Repositório:** 
https://github.com/infriglide/Projeto-Final

Plataforma: FRDM-KL25Z, Zephyr 4.2 via PlatformIO (VS Code). Como somos uma dupla, usamos **duas placas ligadas ponto a ponto** pela UART1, sem barramento.

## Atividades

| # | Atividade | O que foi feito | Pasta |
|---|---|---|---|
| 1 | Controle de LEDs pela UART | Pacote de 6 bytes (ID, R, G, B, ação, XOR) recebido por interrupção e fila. Comparamos as duas versões feitas antes da dupla se formar. | [atividade1](atividade1/) |
| 2 | Comunicação UART e Sincronismo | Etapa 1: `echo_bot`. Etapa 2: comportamento do `async_api` com a API por interrupção, porque o Zephyr não tem a API assíncrona para a KL25Z. Casos de teste, diagramas de sequência e evidências. | [atividade2](atividade2/) |
| 3 | Sincronismo, Detecção de Colisão e Integridade | Duas placas pela UART1: sincronismo por botão (v1), detecção de colisão com CSMA e back-off aleatório (v2), quadro `7E,TAM,dados,CRC-8` (v3). Diagramas de estado, testes T1 a T3 e regressão. | [atividade3](atividade3/) |

Cada pasta tem um README próprio com a teoria usada, os casos de teste, os resultados, os problemas encontrados e como foram corrigidos.



