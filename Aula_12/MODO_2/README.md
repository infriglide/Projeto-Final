# MODO 2 - Sincronismo + Detecção de Colisão

Firmware da FRDM-KL25Z (Zephyr 2.7, PlatformIO) com `MODO=2` por padrão.
Sincronismo por botão (D3 no GND) + carrier sense + detecção de colisão durante a transmissão.

## Ligação (3 placas, anel)
- Placa 0: D12 (TX) -> D2 (RX) da placa 1
- Placa 1: D12 (TX) -> D2 (RX) da placa 2
- Placa 2: D12 (TX) -> D2 (RX) da placa 0
- GND comum.

## Gravar (uma placa por vez)
    pio run -e placa0_modo2 -t upload
    pio run -e placa1_modo2 -t upload
    pio run -e placa2_modo2 -t upload

Teste de colisão (mesmo env nas duas placas, ligadas direto uma na outra):

    pio run -e placa1_modo2_colisao -t upload

## LEDs
| LED | Significado |
|---|---|
| Azul piscando | aguardando sincronismo |
| Branco (300 ms) | sincronizou |
| Verde | slot de transmissão da placa |
| Pulso azul | quadro recebido OK |
| Amarelo (300 ms) | canal ocupado, adiou |
| Vermelho (600 ms) | colisão detectada |

## Evidências (pasta results/)

### 2.A Operação normal
- Esperado: branco em todas; verde 0 -> 1 -> 2; pulso azul nas receptoras; sem vermelho.
- Resultado observado: (preencher)
- Evidências: results/videos/modo2_normal.mp4, results/fotos/modo2_branco.jpg

### 2.B Canal ocupado
- Esperado: amarelo curto; sem vermelho.
- Resultado observado: (preencher)
- Evidências: results/fotos/modo2_amarelo.jpg

### 2.C Colisão forçada
- Pré-condição: duas placas com `placa1_modo2_colisao`, ligadas direto.
- Esperado: as duas verdes juntas e depois vermelho por 600 ms.
- Resultado observado: (preencher)
- Evidências: results/fotos/modo2_vermelho.jpg, results/videos/modo2_colisao.mp4

### 2.D Regressão do sincronismo
- Esperado: sincronismo igual ao MODO 1.
- Resultado observado: (preencher)
- Evidências: results/videos/modo2_regressao_sync.mp4
