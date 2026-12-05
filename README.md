# Projeto Final: Comunicação UART, Sincronismo, Colisão e Integridade

**PSI Microcontroladores 2 (2026), Aulas 10 a 13**

| Integrante | Nº USP | GitHub |
|---|---|---|
| Yara Joyce Moreno Rodrigues | 16905311 | [yjmoreno](https://github.com/yjmoreno) |
| Barbara dos Santos Silva | 16164201 | [dssbarbara](https://github.com/dssbarbara) |

**Repositório:** 
https://github.com/yjmoreno/Projeto-Final-Micro-2

Plataforma: FRDM-KL25Z, Zephyr 4.2 via PlatformIO (VS Code). Como somos uma dupla, usamos **duas placas ligadas ponto a ponto** pela UART1, sem barramento.

## Atividades

| # | Atividade | O que foi feito | Pasta |
|---|---|---|---|
| 1 | Controle de LEDs pela UART | Pacote de 6 bytes (ID, R, G, B, ação, XOR) recebido por interrupção e fila. Comparamos as duas versões feitas antes da dupla se formar. | [atividade1](atividade1/) |
| 2 | Comunicação UART e Sincronismo | Etapa 1: `echo_bot`. Etapa 2: comportamento do `async_api` com a API por interrupção, porque o Zephyr não tem a API assíncrona para a KL25Z. Casos de teste, diagramas de sequência e evidências. | [atividade2](atividade2/) |
| 3 | Sincronismo, Detecção de Colisão e Integridade | Duas placas pela UART1: sincronismo por botão (v1), detecção de colisão com CSMA e back-off aleatório (v2), quadro `7E,TAM,dados,CRC-8` (v3). Diagramas de estado, testes T1 a T3 e regressão. | [atividade3](atividade3/) |

Cada pasta tem um README próprio com a teoria usada, os casos de teste, os resultados, os problemas encontrados e como foram corrigidos.

## Estrutura do repositório

```
.
├── atividade1/
│   ├── versao-yara-giovanna/   # versão da Yara com a Giovanna
│   └── versao-barbara-ingrid/  # versão da Barbara com a Ingrid
├── atividade2/
│   ├── echo_bot/               # etapa 1
│   ├── async_uart/             # etapa 2
│   └── docs/                   # diagramas de sequência (.d2 + .png) e evidências
├── atividade3/
│   ├── firmware/               # um firmware só, gravado nas duas placas
│   ├── testes/                 # testes do quadro e do CRC no computador
│   ├── docs/state-diagrams/    # diagramas de estado v1, v2, v3
│   └── results/                # logs, fotos e vídeos dos testes
└── teste-uart1/                # teste de loopback que valida a UART1 criada pelo overlay
```

## Montagem (atividade 3)

| Ligação | Placa A | Placa B |
|---|---|---|
| TX da A → RX da B | J2-18 (PTE0) | J2-20 (PTE1) |
| RX da A ← TX da B | J2-20 (PTE1) | J2-18 (PTE0) |
| Terra comum | GND | GND |
| Botão (jumper encostado no GND) | J2-9 (PTA16) | J2-9 (PTA16) |

A UART0 fica livre para o log no monitor serial (USB do OpenSDA). A UART1 não vem habilitada no Zephyr para a KL25Z, então ela é criada por um *devicetree overlay* (`zephyr/app.overlay`).

## Como rodar

1. Abrir a pasta do projeto (`atividade2/echo_bot`, `atividade2/async_uart` ou `atividade3/firmware`) no VS Code com PlatformIO.
2. Gravar com **Upload**. Na atividade 3, grave com **só uma placa ligada no USB** de cada vez, para o upload não ir para a placa errada.
3. Abrir o monitor serial em 115200 bps (**Monitor**, ou `pio device monitor -b 115200`). Na atividade 3, abra um monitor para cada placa.
4. Testes do quadro no computador: `cd atividade3/testes && ./roda_testes.sh`.

## Resumo dos resultados

| Atividade | Resultado |
|---|---|
| 1 | Pacotes válidos acendem o LED, e pacotes com XOR errado ou truncados são descartados. As duas versões funcionam. |
| 2, echo_bot | Todos os casos passam depois da correção do tratamento de `\r\n` (antes, o Enter gerava uma linha vazia a mais). |
| 2, async | Rajadas a cada 5 s e RX alternando. **Limitação conhecida:** às vezes a primeira letra digitada na janela com RX desligado ainda aparece. Está explicada no README da atividade 2. |
| 3 | T1 (sincronismo), T2 (colisão e recuperação) e T3 (integridade: CRC errado e quadro truncado) passaram, com a regressão das versões anteriores. 12 de 12 testes do quadro passam no PC. |

## Uso de IA

Usamos o Claude (Anthropic) como apoio para escrever e revisar código, montar os diagramas e organizar a documentação. Gravamos, rodamos e testamos tudo nas nossas placas. Os logs, fotos e vídeos em `results/` e `docs/evidence/` são dos nossos testes.
