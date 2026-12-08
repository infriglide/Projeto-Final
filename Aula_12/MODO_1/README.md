# MODO 1 - Sincronismo por Botão

Firmware da FRDM-KL25Z (Zephyr 2.7, PlatformIO, UART2 por registradores a 9600 bps) com `MODO=1` por padrão.
Só o sincronismo por botão e a divisão de tempo em slots (TDMA). Não há detecção de colisão nem verificação de integridade.

## Como funciona

- **Botão:** encostar um jumper do D3 (PTA12) no GND, em qualquer placa.
- Essa placa sincroniza, envia `SYN SYN` pela UART e as demais, ao receber, sincronizam e repassam. Todas partem do mesmo instante.
- **TDMA:** slots de 5 s; o slot k pertence à placa com `PLACA_ID == k`. Ciclo de 15 s com 3 placas.
- Na placa do slot, um quadro é enviado a cada 1 s: `STX | origem | dados | ETX`.
- Fora do seu slot, a placa só recebe.

## Ligação (3 placas, anel)

- Placa 0: D12 (TX) -> D2 (RX) da placa 1
- Placa 1: D12 (TX) -> D2 (RX) da placa 2
- Placa 2: D12 (TX) -> D2 (RX) da placa 0
- GND comum.

## Gravar (uma placa por vez)

    pio run -e placa0_modo1 -t upload
    pio run -e placa1_modo1 -t upload
    pio run -e placa2_modo1 -t upload

## LEDs

| LED | Significado |
|---|---|
| Azul piscando | aguardando sincronismo |
| Branco (300 ms) | sincronizou |
| Verde | slot de transmissão da placa |
| Pulso azul | quadro recebido |

## Testes planejados

### 1.A Sincronismo por botão
- Pré-condição: 3 placas em anel, todas com azul piscando.
- Passos: encostar o D3 de uma placa no GND.
- Esperado: as três ficam brancas quase ao mesmo tempo e o azul para de piscar.

### 1.B Divisão de slots
- Pré-condição: placas sincronizadas.
- Passos: observar um ciclo de 15 s.
- Esperado: verde passa por 0, 1 e 2, 5 s em cada; pulso azul nas receptoras durante o slot da vizinha anterior.

### 1.C Sincronismo vindo de outra placa
- Passos: repetir o 1.A encostando o D3 em placas diferentes.
- Esperado: qualquer placa inicia o sincronismo; as demais seguem.

## Evidências

Arquivos em `results/`.

### Vídeo


https://github.com/user-attachments/assets/94db5ab3-e1ec-4812-a920-a7635cd5e93e




### Print do serial monitor

<img width="1309" height="553" alt="placa1_2_modo1 (1)" src="https://github.com/user-attachments/assets/fc261259-c322-451e-904c-fb261c3da7ef" />
<img width="642" height="404" alt="placa1_modo1 (1)" src="https://github.com/user-attachments/assets/f961c104-42e1-42d4-b859-4759052b9ca6" />
