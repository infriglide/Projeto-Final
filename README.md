# Projeto Final: Comunicação UART, Sincronismo, Colisão e Integridade

**Disciplina:** PSI – Microcontroladores 2 (2026) | Aulas 10 a 13  
**Repositório:** https://github.com/infriglide/Projeto-Final  
**Ambiente:** FRDM-KL25Z, Zephyr RTOS via PlatformIO (VS Code)

| Integrante | Nº USP | GitHub |
| :--- | :--- | :--- |
| Ingrid Beatriz Araujo de Oliveira | 14579120 | [@infriglide](https://github.com/infriglide) |
| Giovanna Cristina de Santana | 17892651 | [@giovannasantt](https://github.com/giovannasantt) |
| Gean Santos Oliveira | 17930166 | [PREENCHER: @github] |
| Isaak [PREENCHER: Sobrenome] | [PREENCHER: NUSP] | [PREENCHER: @github] |

---

## Sobre o Projeto

Este repositório documenta o desenvolvimento incremental de uma rede de comunicação serial entre microcontroladores **FRDM-KL25Z**. Como o grupo possui 4 integrantes, a arquitetura final foi escalada para operar com **3 placas** utilizando a **UART2** configurada diretamente via registradores a 9600 bps, enquanto a UART0 permanece dedicada aos logs USB.

### Evolução das Atividades

1. **`atividade1/` — Controle de LEDs RGB via UART**
   Implementação de recepção serial por interrupção (`ISR`) e fila (`K_MSGQ`) utilizando quadros de 6 bytes (`ID`, `R`, `G`, `B`, `Ação`, `XOR`), reunindo e comparando as soluções desenvolvidas pelos integrantes antes da consolidação do grupo.
2. **`atividade2/` — Eco Serial e Multiplexação Temporal Básica**
   * `echo_bot/`: validação da comunicação por interrupção e fila com eco de caracteres.
   * `async_uart/`: emulação do comportamento da *Async API* (indisponível nativamente para a KL25Z no Zephyr) alternando janelas fixas de 5 s para recepção e 5 s para transmissão.
3. **`atividade3/` — Protocolo Completo (Aula 12)**
   Firmware unificado com compilação condicional (`-DMODO=1`, `2` ou `3`) para validar de forma incremental e regressiva:
   * **V1 (`MODO=1`):** Sincronismo distribuído via pulso externo e divisão de tempo em slots fixos (TDMA).
   * **V2 (`MODO=2`):** Detecção de canal ocupado antes do envio, monitoramento de colisão durante a transmissão e *backoff* pseudoaleatório.
   * **V3 (`MODO=3`):** Encapsulamento com campo de tamanho e verificação de integridade por **CRC-8** (polinômio `0x07`).

---

## Arquitetura do Protocolo (Atividade 3)

### 1. Sincronismo e Divisão de Tempo (TDMA)
* O tempo é dividido em slots de `5000 ms` (`SLOT_MS`), totalizando um ciclo de `15 s` para 3 placas (`Slot 0 -> Placa 0`, `Slot 1 -> Placa 1`, `Slot 2 -> Placa 2`).
* **Modo Jumpers (`ECO_NO_BARRAMENTO = 0`):** Encostar um jumper do pino `D3` (`PTA12`) ao `GND` em qualquer placa dispara o sincronismo (`t0_ms = agora`) e envia dois bytes `SYN` (`0x16 0x16`) pela UART2. As demais placas detectam `SYN SYN` na recepção, ajustam suas bases de tempo locais e repassam a sequência adiante, bloqueando re-disparos por `500 ms` (`SYNC_IGNORA_MS`) para evitar loops no anel.
* **Modo Barramento (`ECO_NO_BARRAMENTO = 1`):** Um único botão entre uma linha comum (ligada ao `PTA12` / `D3` das três placas com pull-up interno) e o `GND` sincroniza todas simultaneamente.
* Dentro do seu slot, cada placa transmite 1 quadro por segundo, respeitando uma guarda final de `300 ms` (`GUARDA_MS`).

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

### Topologias de Montagem

1. **Topologia em Barramento com Diodos (`ECO_NO_BARRAMENTO = 1`):**
   * Um fio de barramento comum com resistor de pull-up de `4,7 kΩ` para `3,3 V`.
   * Em cada placa: `PTD4` (`D2`) ligado direto no barramento; `PTD3` (`D12`) ligado por um diodo (`1N4148`) com o **cátodo no PTD3** e o **ânodo no barramento**.
   * Cada placa ouve o próprio eco, permitindo que todas as placas no barramento detectem colisão simultaneamente byte a byte.
2. **Topologia só com Jumpers (`ECO_NO_BARRAMENTO = 0`):**
   * *Anel unidirecional (3 placas — Testes T1 e T3):* `D12 (Placa 0) -> D2 (Placa 1)`, `D12 (Placa 1) -> D2 (Placa 2)`, `D12 (Placa 2) -> D2 (Placa 0)` + `GND` comum.
   * *Ponto a ponto cruzado (2 placas — Teste T2 de colisão):* `D12 (Placa A) <-> D2 (Placa B)` + `GND` comum, compilado com `-DNUM_PLACAS=2`.

> **Aviso de hardware:** Nunca ligue dois pinos `PTD3` (`D12`) diretamente entre si sem diodos de isolamento; quando duas placas transmitem bits diferentes, uma saída força nível alto contra outra em nível baixo, causando curto-circuito.

### Código de Cores dos LEDs RGB
* **Azul piscando:** aguardando pulso inicial de sincronismo (`D3 -> GND` ou `SYN SYN`).
* **Branco (300 ms):** sincronismo ou ressincronização concluída.
* **Verde contínuo:** slot ativo de transmissão da placa (`slot == PLACA_ID`).
* **Pulso azul (200 ms):** quadro recebido e aprovado nas verificações.
* **Vermelho (600 ms):** colisão detectada durante transmissão (`MODO >= 2`).
* **Magenta (800 ms):** falha de integridade — CRC-8 divergente, tamanho inválido, ETX ausente ou timeout (`MODO == 3`).

---

## Compilação e Execução (PlatformIO)

1. Abra a pasta `atividade3` no VS Code com a extensão PlatformIO.
2. Ajuste o modo de compilação em `platformio.ini` (`-DMODO=1`, `2` ou `3`).
3. Conecte **uma placa por vez** na porta USB e grave os ambientes correspondentes:
   ```bash
   pio run -e placa0 -t upload
   pio run -e placa1 -t upload
   pio run -e placa2 -t upload
