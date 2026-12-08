# Projeto Final: Comunicação UART, Sincronismo, Colisão e Integridade

**PSI Microcontroladores 2 (2026), Aulas 10 a 13**

| Integrante | Nº USP | GitHub |
| :--- | :--- | :--- |
| Ingrid Beatriz Araujo de Oliveira | 14579120 | [@infriglide](https://github.com/infriglide) |
| Giovanna Cristina de Santana | 17892651 | [@giovannasantt](https://github.com/giovannasantt) |
| Gean Santos Oliveira | 17930166 | [PREENCHER: @github] |
| Isaak [PREENCHER: Sobrenome] | [PREENCHER: NUSP] | [PREENCHER: @github] |

**Repositório:** https://github.com/infriglide/Projeto-Final

**Plataforma:** FRDM-KL25Z, Zephyr via PlatformIO (VS Code). Como somos um grupo de 4 integrantes, montamos a comunicação entre 3 placas ligadas em anel (e 2 placas cruzadas ponto a ponto nos testes de colisão) utilizando a UART2 (PTD3 / PTD4) e GND comum.

---

## Atividades

| # | Atividade | O que foi feito | Pasta |
| :--- | :--- | :--- | :--- |
| 1 | Controle de LEDs pela UART | Pacote de 6 bytes (`ID, R, G, B, ação, XOR`) recebido por interrupção e fila (`K_MSGQ`). Comparamos as versões feitas pelos integrantes antes da unificação do grupo. | [atividade1](atividade1/) |
| 2 | Comunicação UART e Sincronismo | Etapa 1: `echo_bot`. Etapa 2: comportamento do `async_api` implementado com a API por interrupção e filas, já que o Zephyr não suporta a API assíncrona nativa na KL25Z. Casos de teste, diagramas de sequência e evidências. | [atividade2](atividade2/) |
| 3 | Sincronismo, Detecção de Colisão e Integridade | Comunicação TDMA entre até 3 placas pela UART2 (configurada direto pelos registradores): sincronismo por botão no pino D3 (`v1`), detecção de colisão com escuta de canal e backoff aleatório (`v2`), e quadro `STX \| origem \| tamanho \| dados \| CRC-8 \| ETX` (`v3`). Diagramas de estado, testes T1 a T3 e regressão por flags de compilação (`MODO=1, 2, 3`). | [atividade3](atividade3/) |

Cada pasta contém um README próprio com a teoria usada, os casos de teste, os resultados obtidos, os problemas encontrados na bancada e as correções feitas.

---

## Estrutura do repositório

```text
.
├── atividade1/
│   └── [PREENCHER: pastas das versões do grupo]
├── atividade2/
│   ├── echo_bot/               # etapa 1
│   ├── async_uart/             # etapa 2
│   └── docs/                   # diagramas de sequência (.d2 + .png) e evidências
└── atividade3/
    ├── .vscode/                # configurações do PlatformIO no VS Code
    ├── diagramas/              # diagramas de estado v1_sincronismo.d2, v2_colisao.d2, v3_integridade.d2
    ├── results/                # logs do monitor serial, fotos e vídeos dos testes
    ├── src/
    │   ├── config.h            # tempos (SLOT_MS, GUARDA_MS, BACKOFF) e macros de modo
    │   └── main.c              # firmware único gravado nas placas
    ├── zephyr/
    │   ├── app.overlay         # mapeamento dos LEDs RGB e do pino de sincronismo (PTA12 / D3)
    │   └── prj.conf            # configurações do Zephyr
    └── platformio.ini          # ambientes: placa0, placa1, placa2, placa1_como0, placa0_corrompe, placa0_truncae evidências. | [atividade2](atividade2/) |
| 3 | Sincronismo, Detecção de Colisão e Integridade | Duas placas pela UART1: sincronismo por botão (v1), detecção de colisão com CSMA e back-off aleatório (v2), quadro `7E,TAM,dados,CRC-8` (v3). Diagramas de estado, testes T1 a T3 e regressão. | [atividade3](atividade3/) |

Cada pasta tem um README próprio com a teoria usada, os casos de teste, os resultados, os problemas encontrados e como foram corrigidos.



