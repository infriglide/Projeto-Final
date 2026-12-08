# MODO 2 - Sincronismo + Detecção de Colisão

Código do projeto (FRDM-KL25Z, Zephyr 2.7 via PlatformIO, UART2 por registradores).
O `MODO` é escolhido na compilação (1 = sync, 2 = +colisão, 3 = +integridade).
Esta pasta documenta e testa o **MODO 2**.

## Ligação (3 placas, anel)

- Placa 0: D12 (TX) -> D2 (RX) da placa 1
- Placa 1: D12 (TX) -> D2 (RX) da placa 2
- Placa 2: D12 (TX) -> D2 (RX) da placa 0
- GND comum. Sincronismo: encostar o D3 no GND de qualquer placa.

## Como gravar (uma placa por vez)

    pio run -e placa0_modo2 -t upload
    pio run -e placa1_modo2 -t upload
    pio run -e placa2_modo2 -t upload

Teste de colisão (mesmo env nas duas placas que vão colidir, ligadas direto uma na outra):

    pio run -e placa1_modo2_colisao -t upload

## LEDs

| LED | Significado |
|---|---|
| Azul piscando | aguardando sincronismo |
| Branco (300 ms) | sincronizou |
| Verde | slot de transmissão da placa |
| Pulso azul | quadro recebido OK |
| Amarelo (300 ms) | canal ocupado, transmissão adiada |
| Vermelho (600 ms) | colisão detectada |

## Como a colisão é tratada

1. Ouvir antes de falar: se chegou byte nos últimos 15 ms, adia com backoff aleatório (amarelo).
2. Ouvir enquanto fala: após cada byte enviado, confere se chegou algo; se sim, aborta (vermelho).
3. Após o último byte, confere de novo por 2 ms.
4. Máximo de 3 tentativas por quadro.

`-DTESTE_COLISAO=1` desliga o passo 1 para forçar a colisão na demonstração.

## Evidências do MODO 2

Arquivos em `results/fotos`, `results/videos` e `results/prints`.

### 2.A Operação normal
- Pré-condição: 3 placas em anel com `placaN_modo2`.
- Passos: encostar D3 no GND; observar um ciclo (15 s).
- Esperado: branco em todas; verde passa 0 -> 1 -> 2; pulso azul nas receptoras; sem vermelho.
- Resultado observado: (preencher)
- Evidências: `results/videos/modo2_normal.mp4`, `results/fotos/modo2_branco.jpg`

### 2.B Canal ocupado
- Esperado: amarelo curto numa placa que encontra o canal em uso; sem vermelho.
- Resultado observado: (preencher)
- Evidências: `results/fotos/modo2_amarelo.jpg`

### 2.C Colisão forçada
- Pré-condição: duas placas com `placa1_modo2_colisao`, ligadas direto (TX/RX cruzado + GND).
- Passos: sincronizar com D3; esperar o slot 1.
- Esperado: as duas verdes juntas e depois vermelho por 600 ms.
- Resultado observado: (preencher)
- Evidências: `results/fotos/modo2_vermelho.jpg`, `results/videos/modo2_colisao.mp4`

### 2.D Regressão do sincronismo (MODO 1 -> MODO 2)
- Esperado: sincronismo por botão igual ao MODO 1.
- Resultado observado: (preencher)
- Evidências: `results/videos/modo2_regressao_sync.mp4`

| Teste | Esperado | Passou? | Evidência |
|---|---|---|---|
| 2.A normal | sem vermelho, verde 0->1->2 | | |
| 2.B canal ocupado | amarelo curto | | |
| 2.C colisão | vermelho 600 ms | | |
| 2.D regressão sync | igual ao MODO 1 | | |
