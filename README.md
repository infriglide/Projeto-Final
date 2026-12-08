# Aula12 – Sincronismo, Detecção de Colisão e Integridade (UART)

3 placas FRDM-KL25Z, Zephyr + PlatformIO, UART2 em **PTD3 (TX)** e **PTD4 (RX)**, GND comum.

## Montagem

**Barramento (recomendado, `ECO_NO_BARRAMENTO = 1`)**
- Um fio de barramento com resistor de pull-up de 4,7 kΩ para 3,3 V.
- Em cada placa: PTD4 direto no barramento; PTD3 ligado por um diodo (1N4148) com o **cátodo no PTD3** e o ânodo no barramento.
- Nunca ligue os PTD3 diretamente entre si: quando duas placas transmitem bits diferentes, uma saída força nível alto contra outra em nível baixo.
- Cada placa ouve o próprio eco, o que permite detectar colisão comparando byte a byte.

**Botão de sincronismo**: um único botão entre uma linha comum e o GND; a linha vai ao **PTA12** (D3) das três placas, que usam pull-up interno.

## LEDs

| LED | Significado |
|---|---|
| Azul piscando | aguardando botão |
| Branco (rápido) | acabou de sincronizar |
| Verde | slot de transmissão desta placa |
| Pulso azul | quadro recebido OK |
| Vermelho | colisão detectada |
| Magenta | falha de integridade |

## Protocolo

- Slots de 5 s: slot 0 → placa 0, slot 1 → placa 1, slot 2 → placa 2 (ciclo de 15 s). Uma mensagem por segundo no próprio slot.
- MODO 1/2: `STX | origem | dados | ETX`
- MODO 3: `STX | origem | tamanho | dados | CRC-8 | ETX`
- Colisão: ouvir o canal antes de transmitir (15 ms sem receber nada) e comparar o eco de cada caractere. Em colisão: para, espera um backoff aleatório e tenta de novo (até 3 vezes).

## Como gravar

Grave uma placa por vez:
```
pio run -e placa0 -t upload
pio run -e placa1 -t upload
pio run -e placa2 -t upload
pio device monitor        # logs pela USB (UART0, 115200)
```
O modo é escolhido em `[common] build_flags` no `platformio.ini` (`-DMODO=1`, `2` ou `3`).

## Testes planejados (TDD)

### T1 – Sincronismo por botão
- **Pré-condição:** MODO=1; placas gravadas com `placa0`, `placa1`, `placa2`; todas com azul piscando.
- **Etapas:** apertar o botão; observar por 30 s (dois ciclos); apertar de novo no meio de um ciclo.
- **Pós-condição:** nunca há duas placas verdes ao mesmo tempo; o verde passa 0 → 1 → 2 a cada 5 s; as placas em recepção dão pulso azul cerca de 1×/s; o segundo aperto reinicia o ciclo na placa 0 (flash branco em todas).

### T2 – Detecção de colisão
- **Pré-condição:** MODO=2; placa A com `placa0`, placa B com `placa1_como0` (mesmo slot, colisão forçada), placa C com `placa2`.
- **Etapas:** apertar o botão; observar o slot 0 e o monitor serial de A e B.
- **Pós-condição:** A e/ou B acendem vermelho e registram `COLISAO`/`canal ocupado`; após o backoff, as mensagens voltam a sair (verde) e C recebe quadros válidos (pulso azul). Com MODO=1 na mesma montagem, nada é detectado e os quadros chegam corrompidos, o que justifica o requisito.

### T3 – Verificação de integridade
- **Pré-condição:** MODO=3; placa 0 com `placa0_corrompe`, placas 1 e 2 normais.
- **Etapas:** apertar o botão; observar as placas 1 e 2 durante o slot 0.
- **Pós-condição:** os quadros alternam pulso azul (pares) e magenta (ímpares, `CRC nao confere`). Repetir com `placa0_trunca`: magenta com `quadro incompleto`/`ETX ausente`.
- **Reflexão:** no `placa0_corrompe` o tamanho continua correto e só o CRC detecta o erro; logo, a verificação por tamanho não garante integridade do conteúdo.

### Regressão
| Build | T1 | T2 | T3 |
|---|---|---|---|
| MODO=1 | ✔ | – | – |
| MODO=2 | ✔ | ✔ | – |
| MODO=3 | ✔ | ✔ | ✔ |

## Resultados

Evidências na pasta [`results/`](results/).

### 2.1 Sincronismo por botão
_(descrever e referenciar imagens)_

### 2.2 Detecção de colisão
_(descrever e referenciar imagens)_

### 2.3 Verificação de integridade
_(descrever e referenciar imagens)_

## Diagramas

`diagramas/v1_sincronismo.d2`, `v2_colisao.d2`, `v3_integridade.d2` (abrir em https://play.d2lang.com/).
