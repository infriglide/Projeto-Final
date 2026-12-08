# MODO 3 - Sincronismo + Detecção de Colisão + Verificação de Integridade

Firmware da FRDM-KL25Z (Zephyr 2.7, PlatformIO, UART2 por registradores a 9600 bps) com `MODO=3` por padrão.
Inclui tudo do MODO 1 (sincronismo por botão) e do MODO 2 (carrier sense e detecção de colisão), mais verificação de integridade do quadro.

## Formato do quadro

    STX | origem | tamanho | dados[tamanho] | CRC-8 | ETX

- O CRC-8 (polinômio 0x07) cobre `origem + tamanho + dados`.
- O receptor valida tamanho, ETX e CRC. Qualquer falha descarta o quadro e acende magenta.
- Timeout entre bytes de 30 ms: quadro incompleto também é erro.

### Só o tamanho basta para verificar integridade?

Não. O tamanho detecta bytes a mais ou a menos, mas não detecta conteúdo alterado com o mesmo número de bytes (por exemplo, um bit trocado). Por isso o quadro leva também o CRC-8. Os dois testes de corrupção abaixo mostram a diferença.

## Ligação (3 placas, anel)

- Placa 0: D12 (TX) -> D2 (RX) da placa 1
- Placa 1: D12 (TX) -> D2 (RX) da placa 2
- Placa 2: D12 (TX) -> D2 (RX) da placa 0
- GND comum. Sincronismo: encostar o D3 no GND de qualquer placa.

## Gravar (uma placa por vez)

    pio run -e placa0 -t upload
    pio run -e placa1 -t upload
    pio run -e placa2 -t upload

Envs de teste:

| Env | Para que serve |
|---|---|
| `placa1_corrompe_conteudo` | placa 1 inverte 1 bit do conteúdo nos quadros ímpares |
| `placa1_corrompe_tamanho` | placa 1 remove 1 byte nos quadros ímpares |
| `placa1_modo3_colisao` | colisão forçada (gravar nas DUAS placas que colidem) |

## LEDs

| LED | Significado |
|---|---|
| Azul piscando | aguardando sincronismo |
| Branco (300 ms) | sincronizou |
| Verde | slot de transmissão da placa |
| Pulso azul | quadro recebido íntegro |
| Amarelo (300 ms) | canal ocupado, adiou |
| Vermelho (600 ms) | colisão detectada (tem prioridade sobre o magenta) |
| Magenta (800 ms) | falha de integridade |

## Testes

### 3.A Operação normal
- Pré-condição: 3 placas em anel com `placa0`, `placa1`, `placa2`.
- Passos: sincronizar com D3; observar um ciclo (15 s).
- Esperado: pulso azul nas receptoras; sem magenta e sem vermelho.
- Resultado observado: (preencher)
- Evidências: (arquivos em results/)

### 3.B Conteúdo alterado (CRC)
- Pré-condição: emissora com `placa1_corrompe_conteudo`; receptora é a placa seguinte no anel (placa 2) com `placa2`.
- Esperado: pulso azul nos quadros pares; magenta nos ímpares.
- Resultado observado: (preencher)
- Evidências: (arquivos em results/)

### 3.C Byte faltando (tamanho/ETX)
- Pré-condição: emissora com `placa1_corrompe_tamanho`; receptora `placa2`.
- Esperado: magenta nos quadros ímpares.
- Resultado observado: (preencher)
- Evidências: (arquivos em results/)

### 3.D Colisão em MODO 3
- Pré-condição: duas placas com `placa1_modo3_colisao`, ligadas direto (TX/RX cruzado + GND).
- Esperado: vermelho por 600 ms nas duas, sem magenta em seguida.
- Resultado observado: (preencher)
- Evidências: (arquivos em results/)

### 3.E Regressão (sincronismo e colisão continuam funcionando)
- Esperado: sincronismo por botão e carrier sense iguais aos MODOS 1 e 2.
- Resultado observado: (preencher)
- Evidências: (arquivos em results/)

Resultados e imagens do sincronismo já registrados: `results/LEIA.md`.
