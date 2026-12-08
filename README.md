# Projeto Final: Comunicação UART, Sincronismo, Colisão e Integridade

**Disciplina:** PSI – Microcontroladores 2 (2026) | Aulas 10 a 13  
**Repositório:** https://github.com/infriglide/Projeto-Final  
**Ambiente:** FRDM-KL25Z, Zephyr RTOS via PlatformIO (VS Code)

| Integrante | Nº USP | GitHub |
| :--- | :--- | :--- |
| Ingrid Beatriz Araujo de Oliveira | 14579120 | [@infriglide](https://github.com/infriglide) |
| Giovanna Cristina de Santana | 17892651 | [@giovannasantt](https://github.com/giovannasantt) |
| Gean Santos Oliveira | 17930166 | [@geanoliveira07_ux](https://github.com/geanoliveira07_ux) |
| Isaak Enrick Nunes Guimarães da Silva | 17837954 | [@isaak-nunes](https://github.com/isaak-nunes) |

---

## Sobre o Projeto

Este repositório documenta o desenvolvimento incremental de uma rede de comunicação serial entre microcontroladores **FRDM-KL25Z**. Como o grupo possui 4 integrantes, a arquitetura final foi escalada para operar com **3 placas** utilizando a **UART2** configurada diretamente via registradores a 9600 bps, enquanto a UART0 permanece dedicada aos logs USB.


## Estrutura do Repositório

```
Projeto-Final/
├── README.md                  # visão geral do projeto
├── atividade1/                # Aula 10: controle de LEDs RGB via UART
│   ├── README.md
│   └── versao-barbara-ingrid/
│       ├── src/main.c
│       ├── zephyr/            # prj.conf, CMakeLists.txt
│       ├── platformio.ini
│       └── teste.py
└── Aula_12/                   # sincronismo, colisão e integridade (3 placas)
    ├── diagramas/             # diagramas de estados em D2
    │   ├── v1_sincronismo.d2
    │   ├── v2_colisao.d2
    │   └── v3_integridade.d2
    ├── MODO_1/                # sincronismo por botão
    │   ├── README.md
    │   ├── platformio.ini
    │   ├── src/               # main.c, config.h
    │   ├── zephyr/            # prj.conf, app.overlay, CMakeLists.txt
    │   └── results/           # vídeo e print do serial monitor
    ├── MODO_2/                # + detecção de colisão
    │   └── (mesma estrutura do MODO_1)
    └── MODO_3/                # + verificação de integridade (CRC-8)
        └── (mesma estrutura do MODO_1)
```

| Pasta | O que contém |
|---|---|
| `atividade1/` | Recepção serial por interrupção e fila, com quadros de 6 bytes para controlar os LEDs RGB |
| `Aula_12/MODO_1/` | Sincronismo por botão e divisão de tempo em slots (TDMA) |
| `Aula_12/MODO_2/` | MODO 1 + carrier sense e detecção de colisão com backoff |
| `Aula_12/MODO_3/` | MODO 2 + verificação de integridade com tamanho e CRC-8 |


## Arquitetura do Protocolo (Aula_12)

### 1. Sincronismo e Divisão de Tempo (TDMA)
* O tempo é dividido em slots de `5000 ms` (`SLOT_MS`), totalizando um ciclo de `15 s` para 3 placas (`Slot 0 -> Placa 0`, `Slot 1 -> Placa 1`, `Slot 2 -> Placa 2`).
* **Modo Jumpers (`ECO_NO_BARRAMENTO = 0`):** Encostar um jumper do pino `D3` (`PTA12`) ao `GND` em qualquer placa dispara o sincronismo (`t0_ms = agora`) e envia dois bytes `SYN` (`0x16 0x16`) pela UART2. As demais placas detectam `SYN SYN` na recepção, ajustam suas bases de tempo locais e repassam a sequência adiante, bloqueando re-disparos por `500 ms` (`SYNC_IGNORA_MS`) para evitar loops no anel.
* **Modo Barramento (`ECO_NO_BARRAMENTO = 1`):** Um único botão entre uma linha comum (ligada ao `PTA12` / `D3` das três placas com pull-up interno) e o `GND` sincroniza todas simultaneamente.
* Dentro do nosso slot, cada placa transmite 1 quadro por segundo, respeitando uma guarda final de `300 ms` (`GUARDA_MS`).

### 2. Escuta de Canal e Detecção de Colisão (`MODO >= 2`)
* **Antes de transmitir:** a placa verifica se a linha RX permaneceu ociosa nos últimos `15 ms` (`CANAL_LIVRE_MS`).
* **Durante a transmissão:**
  * *Com jumpers diretos (`ECO_NO_BARRAMENTO = 0`):* a cada byte enviado em `uart2_putc()`, verifica se `rx_contador` sofreu incremento (indicando recepção simultânea na linha RX).
  * *Com barramento de diodos (`ECO_NO_BARRAMENTO = 1`):* cada placa lê o próprio eco no barramento e compara byte a byte com o caractere transmitido.
* **Recuperação:** caso o canal esteja ocupado ou ocorra colisão, o envio é abortado e a placa aguarda um atraso aleatório entre `20 ms` e `150 ms` (calculado via `k_cycle_get_32()` e o `UID` único da MCU), realizando até 3 tentativas antes de descartar o quadro.

### 3. Formato dos Quadros e Integridade (`MODO == 3`)
* **Quadro V1 / V2:** `STX (0x02) | ORIGEM | DADOS (até 32B) | ETX (0x03)`
* **Quadro V3:** `STX (0x02) | ORIGEM | TAMANHO (1..32) | DADOS[TAMANHO] | CRC-8 | ETX (0x03)`
* No receptor, a máquina de estados valida a faixa do campo `TAMANHO`, aplica timeout de `30 ms` entre bytes (`INTERBYTE_TIMEOUT_MS`) para capturar quadros truncados, exige o delimitador `ETX` ao final e confere o **CRC-8** calculado sobre `ORIGEM + TAMANHO + DADOS`.

---

## Montagem Física e Pinagem

Como o Zephyr 2.7 do PlatformIO não expõe a **UART2** no *devicetree* da KL25Z, a inicialização dos clocks (`SIM->SCGC4`), multiplexação de pinos (`PORTD->PCR`) e baud rate (`9600 bps`, 8N1) é feita diretamente nos registradores.

### Mapeamento de Pinos (por placa)
* **TX (UART2_TX):** `PTD3` (Header `D12`)
* **RX (UART2_RX):** `PTD4` (Header `D2`, com pull-up interno habilitado)
* **Sincronismo:** `PTA12` (Header `D3`, com pull-up e filtro passivo; acionado ao encostar no `GND`)
* **Referência:** `GND` comum interligado entre todas as placas

### Topologias de Montagem Escolhida

. **Topologia só com Jumpers (`ECO_NO_BARRAMENTO = 0`):**
   * *Anel unidirecional (3 placas — Testes T1 e T3):* `D12 (Placa 0) -> D2 (Placa 1)`, `D12 (Placa 1) -> D2 (Placa 2)`, `D12 (Placa 2) -> D2 (Placa 0)` + `GND` comum.
   * *Ponto a ponto cruzado (2 placas — Teste T2 de colisão):* `D12 (Placa A) <-> D2 (Placa B)` + `GND` comum, compilado com `-DNUM_PLACAS=2`.


### Código de Cores dos LEDs RGB
* **Azul piscando:** aguardando pulso inicial de sincronismo (`D3 -> GND` ou `SYN SYN`).
* **Branco (300 ms):** sincronismo ou ressincronização concluída.
* **Verde contínuo:** slot ativo de transmissão da placa (`slot == PLACA_ID`).
* **Pulso azul (200 ms):** quadro recebido e aprovado nas verificações.
* **Vermelho (600 ms):** colisão detectada durante transmissão (`MODO >= 2`).
* **Magenta (800 ms):** falha de integridade — CRC-8 divergente, tamanho inválido, ETX ausente ou timeout (`MODO == 3`).

---

## Compilação e Execução (PlatformIO)

1. Pasta `Aula_12` no VS Code com a extensão PlatformIO.
2. Ajuste de modo de compilação em `platformio.ini` (`-DMODO=1`, `2` ou `3`).
3. Conexão de **uma placa por vez** na porta USB e grave os ambientes correspondentes:
   ```bash
   pio run -e placa0 -t upload
   pio run -e placa1 -t upload
   pio run -e placa2 -t upload


## Evidências de funcionamento

### Placas Funcionando em Sincronismo
- Durante cada etapa de teste, foram sendo corrigidos erros para que as placas funcionassem na sincronia correta.

**PRIMEIRO TESTE**
- Mudanças de LEDs porém automáticas, ainda em esboço.

https://github.com/user-attachments/assets/16fa41f0-ea9d-4a49-93a6-b434fcdb4da7

**SEGUNDO TESTE**
- Acionamento com botão, porém funcionamento é automático e as duas placas que estão sem uso não aparece nada.

https://github.com/user-attachments/assets/89cf1d94-6386-47e7-97f4-8534e4f55577

https://github.com/user-attachments/assets/e131f974-5479-4709-acff-0d4efdc6de70 


**TERCEIRO TESTE**
- Oficial. Funcionamento pleno para cada acionamento de botão.

https://github.com/user-attachments/assets/257fd929-bdc5-4aaf-9f98-12e1ccbf82a5

### Colisão nos Sinais das placas
- Depois de executarmos a tarefa anterior e verificarmos que tudo estava funcionando conforme o planejado, iniciamos a etapa de colisão entre os sinais das placas, corrigindo erros durante os testes.

**PRIMEIRO TESTE**
- Teste de Colisões com duas placas, acionamento simultânea dos botões das placas.

https://github.com/user-attachments/assets/115ea4f0-daa7-420e-b8ba-73a9fe6d2aa9

**SEGUNDO TESTE**
- Uso com três placas de colisões. (Visual não está muito nitido).

https://github.com/user-attachments/assets/fc85b0af-5cd6-4ff7-9c51-f69e5cbbfa70

 
Integridade


Provas e detalhamento maior podem ser encontradas em Results do Modo 3 da pasta Aula 12:


Comunicação entre placas FRDM-KL25Z pela UART2, com troca de vez por botão,
detecção de colisão e verificação de integridade das mensagens. Zephyr + PlatformIO.

## Hardware

| Sinal | Pino KL25Z | Conector |
|---|---|---|
| UART2 TX | PTD3 | D12 |
| UART2 RX | PTD4 | D2 |
| Botão (jumper para o GND) | PTA12 | D3 |

- UART entre as placas: 9600 baud. Monitor serial (USB): 115200 baud.
- 2 placas: TX de uma no RX da outra (cruzado) + GND comum.
- 3 placas, em anel: D12 da placa 0 → D2 da placa 1, D12 da placa 1 → D2 da placa 2,
  D12 da placa 2 → D2 da placa 0, + GND comum.
- "Apertar o botão" = encostar o jumper do D3 no GND.

## Modos (`MODO` em `config.h`)

| Modo | O que faz |
|---|---|
| 1 | Sincronismo por botão: cada toque passa a vez para a próxima placa |
| 2 | + detecção de colisão (botões quase simultâneos e canal ocupado com backoff) |
| 3 | + verificação de integridade (tamanho + CRC-8 + timeout entre bytes) |

Cada modo tem seu README com diagrama de estados, testes e resultados.

## Configuração (`config.h`)

| Parâmetro | Valor | Função |
|---|---|---|
| `PLACA_ID` | 0, 1 ou 2 | Slot da placa |
| `NUM_PLACAS` | 2 ou 3 | Número de placas no rodízio |
| `MODO` | 1, 2 ou 3 | Funcionalidades ativas |
| `TESTE_CORROMPER` | 0, 1 ou 2 | Normal, altera conteúdo, remove um byte (só MODO 3) |
| `TESTE_COLISAO` | 0 ou 1 | 1 = transmite sem ouvir o canal (demonstração) |
| `COLISAO_JANELA_MS` | 600 | Toques dentro dessa janela contam como colisão |
| `TX_PERIODO_MS` | 1000 | Intervalo entre quadros |

Valores passados por `build_flags` no `platformio.ini` têm prioridade sobre o `config.h`.


## LEDs

| Cor | Significado |
|---|---|
| Azul piscando | Aguardando sincronismo ou a própria vez |
| Branco rápido | Troca de vez |
| Verde | Minha vez (transmitindo) |
| Pulso azul | Quadro recebido OK |
| Amarelo | Canal ocupado, transmissão adiada (MODO ≥ 2) |
| Vermelho | Colisão detectada (MODO ≥ 2) |
| Magenta | Falha de integridade (MODO 3) |




