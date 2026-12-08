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

## Testes

### 2.A Operação normal
- Esperado: branco em todas; verde 0 -> 1 -> 2; pulso azul nas receptoras; sem vermelho.

### 2.B Canal ocupado
- Esperado: amarelo curto; sem vermelho.

### 2.C Colisão forçada
- Pré-condição: duas placas com `placa1_modo2_colisao`, ligadas direto.
- Esperado: as duas verdes juntas e depois vermelho por 600 ms.

### 2.D Regressão do sincronismo
- Esperado: sincronismo igual ao MODO 1.

## Evidências

Arquivos em `results/`.

### Vídeo



https://github.com/user-attachments/assets/27f57570-a1f9-4fcf-9b93-4c9a9dc3e94a



### Print do serial monitor


<img width="1783" height="584" alt="image (3)" src="https://github.com/user-attachments/assets/ee860008-62c3-4050-a3eb-844cb53a2b7f" />
<img width="702" height="471" alt="image (1)" src="https://github.com/user-attachments/assets/c7916050-53e9-416a-ae4c-688264d990e9" />
<img width="782" height="476" alt="image (2)" src="https://github.com/user-attachments/assets/b0446d74-d166-49fb-b7f1-5807e2e3433c" />




