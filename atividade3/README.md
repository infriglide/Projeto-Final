# Atividade 3: Sincronismo, Detecção de Colisão e Integridade

Comunicação entre **duas placas FRDM-KL25Z** pela UART1, com sincronismo por botão, detecção de colisão (CSMA) e verificação de integridade (quadro com tamanho e CRC-8). Zephyr 4.2 via PlatformIO.

```
atividade3/
├── firmware/              # um firmware só, gravado nas duas placas
│   ├── src/main.c         # máquina de estados, UART1, botão, LED
│   ├── src/quadro.c/.h    # quadro 7E|TAM|dados|CRC-8 (sem Zephyr, testável no PC)
│   └── zephyr/app.overlay # cria a UART1 (o Zephyr não traz ela para a KL25Z)
├── testes/                # testes do quadro no computador (./roda_testes.sh)
├── docs/state-diagrams/   # diagramas de estado v1, v2, v3 (código .d2 + imagem)
└── results/               # fotos e capturas dos testes
```

## Montagem

| Ligação | Placa A | Placa B |
|---|---|---|
| UART1 TX → RX | J2-18 (PTE0) | J2-20 (PTE1) |
| UART1 RX ← TX | J2-20 (PTE1) | J2-18 (PTE0) |
| Terra comum | J2-14 (GND) | J2-14 (GND) |
| Botão | J2-9 (PTA16) → botão → GND | igual |

A UART0 (USB) fica livre para o log no computador (um monitor serial por placa). A UART1 não existe no devicetree da KL25Z no Zephyr 4.2; o `app.overlay` cria o nó (endereço 0x4006B000, IRQ 13, pinos PTE0/PTE1).

## Como o sistema funciona

O mesmo firmware roda nas duas placas. As duas começam em **AGUARDANDO**, escutando. Quem aperta o botão manda um byte de **SYNC (0x16)** e passa a **TRANSMITIR** por 5 s (uma mensagem por segundo). A outra recebe o SYNC e passa a **RECEBER**, com o relógio alinhado ao instante do SYNC. Depois de 5 s elas trocam de papel; quem vai transmitir manda um SYNC novo, que **realinha o relógio da outra a cada ciclo** (sincronismo periódico).

| LED | Estado / evento |
|---|---|
| apagado | AGUARDANDO |
| verde | TRANSMITINDO |
| azul | RECEBENDO |
| vermelho | ESPERA (back-off depois de colisão) |
| branco rápido | mensagem recebida OK |
| amarelo | mensagem descartada (erro de integridade) |

**Modos** (tecla no monitor serial), para testar cada requisito e fazer a regressão sem confundir os comportamentos: `1` só sincronismo, `2` + colisão, `3` + integridade (padrão). Outros comandos: `b` simula o botão, `e` estraga 1 bit da próxima mensagem, `t` trunca a próxima mensagem, `f` transmite sem escutar o canal (provoca colisão no teste T2), `p` volta para AGUARDANDO.

Versão final do firmware: **v5** (a mensagem de início mostra `INFO;Atividade 3 (v5)`). As versões anteriores e o motivo de cada mudança estão na seção "Problemas encontrados e corrigidos".

---

## Etapa 1: Modelagem e planejamento de testes

### 1.1 Sincronismo por botão

Diagrama de estados v1 ([`v1_sincronismo.d2`](docs/state-diagrams/v1_sincronismo.d2)):

![v1](docs/state-diagrams/v1_sincronismo.png)

**Teste T1 – Sincronismo por botão** (modo 1)

| | |
|---|---|
| Pré-condição | Duas placas gravadas, ligadas pela UART1 (fios cruzados + GND), cada uma com monitor serial aberto. Modo 1 nas duas. Ambas em AGUARDANDO (LED apagado) |
| Etapas | 1. Apertar o botão da placa A. 2. Observar os LEDs e os logs por 30 s |
| Pós-condição | A fica verde e B fica azul logo após o aperto (log de B: `RX;SYNC` e `ESTADO;RECEBENDO;SYNC_RECEBIDO`). A cada 5 s as cores se invertem, nunca as duas verdes ao mesmo tempo. B recebe `CASA 1` a `CASA 5` em cada janela (pisca branco) |

**Reflexão: o sincronismo por botão é perfeito?** Não. O botão só dá um instante zero comum. Cada placa conta o tempo com o próprio cristal; a diferença entre os relógios se acumula a cada ciclo e, depois de muitos ciclos, as janelas se desencontram. Além disso, o aperto tem trepidação e cada placa lê o botão em instantes diferentes. Por isso fizemos um **sincronismo periódico**: todo início de janela de transmissão tem um SYNC, e o receptor zera o relógio dele ao receber.

### 1.2 Detecção de colisão

Diagrama de estados v2 ([`v2_colisao.d2`](docs/state-diagrams/v2_colisao.d2)):

![v2](docs/state-diagrams/v2_colisao.png)

Colisão aqui é **as duas placas transmitindo ao mesmo tempo**. Como cada TX tem o seu fio, não há dano elétrico; a colisão é lógica: ninguém está escutando e as mensagens se perdem. A detecção (modo 2) tem duas partes:
- **Antes de transmitir (CSMA):** só manda o SYNC se nenhum byte chegou nos últimos 50 ms; se o canal estiver ocupado, vai para ESPERA.
- **Durante a transmissão:** se chegar qualquer byte enquanto transmite, a outra placa também está transmitindo: para, vai para ESPERA.
- **ESPERA:** tempo **aleatório** entre 100 e 1000 ms (back-off), para as duas placas não tentarem de novo no mesmo instante. Se chegar um SYNC durante a espera, a placa vira receptora.

**Teste T2 – Detecção de colisão** (modo 2)

| | |
|---|---|
| Pré-condição | Como T1, mas modo 2 nas duas placas |
| Etapas | **T2a:** apertar os botões das duas placas ao mesmo tempo (jumper no GND ou `b` nos dois monitores), 5 vezes. **T2b:** com a placa A transmitindo (verde), digitar `f` na placa B, que passa a transmitir sem escutar. Observar 15 s |
| Pós-condição | **T2a:** nenhuma das duas fica transmitindo junto com a outra (o segundo botão é ignorado ou gera ESPERA). **T2b:** a placa A registra `COLISAO`, para de transmitir (vermelho) e, ao ouvir a placa B, passa a receber (`CANAL_EM_USO`, azul); o ciclo normal de 5 s volta, sem novas colisões |

### 1.3 Verificação de integridade

Diagrama de estados v3 ([`v3_integridade.d2`](docs/state-diagrams/v3_integridade.d2)):

![v3](docs/state-diagrams/v3_integridade.png)

Quadro: `| 0x7E | TAM | dados | CRC-8 |`. O 0x7E marca o início, o TAM diz quantos bytes vêm e o CRC-8 (polinômio 0x07, o mesmo da Tabela 5.4 do Forouzan) é calculado sobre TAM + dados. Um quadro parado no meio por mais de 50 ms é descartado (truncado).

**Reflexão: a verificação de tamanho garante a integridade do conteúdo?** Não. "CASA" e "KASA" têm o mesmo tamanho: um bit trocado no meio passa pela conferência de tamanho. O tamanho só pega byte faltando ou sobrando (mensagem truncada por colisão). Para o conteúdo é preciso um código de detecção: usamos o CRC-8, que detecta todo erro de 1 bit e toda rajada de até 8 bits.

**Teste T3 – Integridade** (modo 3)

| | |
|---|---|
| Pré-condição | Como T1, modo 3 nas duas placas, ciclo de sincronismo rodando |
| Etapas | 1. Observar uma janela normal. 2. Na placa que vai transmitir, digitar `e` (próxima mensagem com 1 bit trocado, CASA → KASA). 3. Digitar `t` (próxima mensagem truncada pela metade). 4. Observar a janela seguinte |
| Pós-condição | Mensagens normais: `RX;QUADRO_OK;CASA n` e pisca branco. Mensagem com `e`: `RX;QUADRO_DESCARTADO;ERRO_CRC` e amarelo. Mensagem com `t`: `RX;QUADRO_DESCARTADO;ERRO_TIMEOUT` e amarelo. A mensagem seguinte é aceita normalmente (o receptor não trava) |

Testes do quadro no computador (`testes/roda_testes.sh`, sem placa): 12 de 12 passaram, incluindo CASA → KASA detectado, TAM inválido, TAM corrompido, truncado com timeout e lixo antes do flag. Saída em [`results/testes_pc.txt`](results/testes_pc.txt).

---

## Etapa 2: Desenvolvimento e resultados

O mesmo firmware foi gravado nas duas placas ("Yara" e "Barbara"). Cada placa tem o seu relógio, então os tempos dos logs das duas não coincidem; comparamos pelos eventos (o SYNC enviado por uma aparece como `RX;SYNC` na outra no mesmo instante).

### 2.1 Sincronismo por botão (T1)

| Execução | Resultado | Evidência |
|---|---|---|
| Modo 3 (primeira execução) | A placa que apertou ficou verde, a outra azul; trocaram a cada ~5 s, sempre com SYNC novo. 15 mensagens trocadas, todas `QUADRO_OK` | [logs](results/t1_modo3_logs.png) |
| Modo 1 (v2) | Botão às 13200 ms; `CASA 1` a `CASA 25` recebidas sem perda, alternância a cada 5 s | [logs 1](results/t1_modo1_logs_1.png), [logs 2](results/t1_modo1_logs_2.png), [vídeo](results/t1_modo1_video.mp4) |

**T1 passou.**

### 2.2 Detecção de colisão (T2) + regressão de T1

#### T2a: colisão pelo botão (jumper) e pela tecla `b`

Fizemos várias tentativas de apertar o botão das duas placas ao mesmo tempo. **Nenhuma gerou colisão.** Logs: [placa Yara](results/t2_tentativas_placa_yara.txt), [placa Barbara](results/t2_tentativas_placa_barbara.txt), [vídeo](results/t2_tentativa_video.mp4).

| Tentativa | 1º botão (ms) | 2º botão (ms) | Diferença | O 2º botão |
|---|---|---|---|---|
| 1 | Yara 33264 | Barbara 33309 | 45 ms | ignorado: a Barbara já tinha recebido o SYNC (33269) e estava em RECEBENDO |
| 2 | Barbara 227087 | Yara 227113 | 26 ms | ignorado |
| 3 | Yara 642654 | Barbara 642986 | 332 ms | ignorado |
| 4 | Yara 728573 | Barbara 728708 | 135 ms | ignorado |
| 5 (tecla `b`) | Yara 834764 | Barbara 835456 | 692 ms | ignorado |

**Por que não conseguimos colisão pelo botão:**
1. Quem aperta primeiro manda o SYNC na hora. O SYNC é 1 byte: a 115200 bps leva **~87 µs** para chegar.
2. A outra placa trata os bytes recebidos a cada volta do laço principal (**5 ms**) e vai para RECEBENDO.
3. O botão só tem efeito no estado **AGUARDANDO** (`if (estado == AGUARDANDO) quer_transmitir(...)`); em RECEBENDO ele é ignorado.
4. Logo, só haveria colisão se os dois apertos caíssem na **mesma volta de 5 ms**. Uma pessoa não sincroniza dois apertos com essa precisão: o mais perto que chegamos foi 26 ms.

Isso mostra que o SYNC já funciona como o "escutar antes de falar" (CSMA): a colisão é **evitada**. Mas não testa se ela é **detectada** quando acontece.

#### T2b: colisão provocada com o comando `f`

O comando de teste **`f`** faz a placa transmitir **sem escutar o canal**, como uma placa que perdeu o SYNC da outra (por ruído, por exemplo). Ele não muda a detecção: quem detecta é o mesmo código de sempre (`trata_byte`: chegou byte durante TX → `COLISAO` → back-off). É a mesma ideia dos comandos `e` e `t` do T3: para testar se um erro é detectado, é preciso provocar o erro.

**Com a v4 (falhou, livelock).** As duas placas detectavam a colisão, com esperas sempre diferentes (ex.: 214 × 308 ms, 295 × 479 ms), mas ficaram colidindo a cada ~0,5 s (37 colisões) até o comando `p`. Logs: [Yara](results/t2b_v4_livelock_placa_yara.txt), [Barbara](results/t2b_v4_livelock_placa_barbara.txt); vídeos: [1](results/t2b_v4_livelock_video_1.mp4), [2](results/t2b_v4_livelock_video_2.mp4), [3](results/t2b_v4_livelock_video_3.mp4).

Causa: a placa em ESPERA ignorava os bytes que chegavam (só tratava bytes em RECEBENDO). Quando a espera acabava, ela fazia o CSMA ("chegou byte nos últimos 50 ms?"), mas a outra manda uma mensagem por segundo, então o fio parecia livre; ela transmitia por cima da outra, que agora detectava colisão, e os papéis se invertiam para sempre. As duas estavam "vivas", mas nunca progrediam: **livelock**.

**Com a v5 (passou).** Na ESPERA, qualquer byte recebido significa que a outra placa ganhou o canal: a placa para de esperar e passa a receber. Logs: [Yara](results/t2b_v5_placa_yara.txt), [Barbara](results/t2b_v5_placa_barbara.txt), [print](results/t2b_v5_logs.png), [vídeo](results/t2b_v5_video.mp4).

| Tempo (relógio Yara) | Evento |
|---|---|
| 106531 | Yara transmite (`f`); a Barbara recebe o SYNC e vira receptora |
| ~106955 | Barbara transmite sem escutar (`f`), por cima da Yara |
| 106968 | Yara: `COLISAO;BYTE_DURANTE_TX;espera=867 ms` (vermelho) |
| 107068 | Yara ouve a Barbara: `RX;CANAL_EM_USO` → RECEBENDO (azul), sem esperar os 867 ms |
| depois | Ciclo normal de 5 s, **sem nenhuma outra colisão** |

Só a placa Yara registrou colisão, e isso é o comportamento certo: com a correção ela se cala assim que percebe a colisão, então a Barbara nunca ouve nada enquanto transmite (ela "ganhou" o canal). No vídeo dá para ver as duas verdes ao mesmo tempo (colisão) e logo uma azul (recuperação); o vermelho durou só 100 ms e não aparece na gravação.

**Regressão de T1 no modo 2:** nos logs do T2a as placas alternaram normalmente por vários minutos (`CASA 1` a `CASA 117`). **T2 passou.**

### 2.3 Verificação de integridade (T3) + regressão de T1 e T2

Modo 3, v5. Logs: [Yara](results/t3_placa_yara.txt), [Barbara](results/t3_placa_barbara.txt), prints [1](results/t3_logs_1.png) [2](results/t3_logs_2.png) [3](results/t3_logs_3.png) [4](results/t3_logs_4.png) [5](results/t3_logs_5.png).

| Caso | Placa Yara (envia) | Placa Barbara (recebe) | Mensagem seguinte |
|---|---|---|---|
| 1 bit trocado (`e`) | `QUADRO_ESTRAGADO;KASA 32` | `QUADRO_DESCARTADO;ERRO_CRC` | `CASA 33` OK |
| 1 bit trocado (`e`) | `KASA 36` | `ERRO_CRC` | `CASA 37` OK |
| 1 bit trocado (`e`) | `KASA 47` | `ERRO_CRC` | `CASA 48` OK |
| 1 bit trocado (`e`) | `KASA 81` | `ERRO_CRC` | `CASA 82` OK |
| 1 bit trocado (`e`) | `KASA 94` | `ERRO_CRC` | `CASA 95` OK |
| Truncada (`t`) | `QUADRO_TRUNCADO;5 bytes` (CASA 59) | `ERRO_TIMEOUT`, ~51 ms depois | `CASA 60` OK |
| Truncada (`t`) | `QUADRO_TRUNCADO;5 bytes` (CASA 104) | `ERRO_TIMEOUT`, ~53 ms depois | `CASA 105` OK |

Em todos os casos a mensagem errada foi descartada (LED amarelo) e a seguinte foi aceita (LED branco): o receptor não trava. O timeout aparece ~50 ms depois do último byte, como definido (`QUADRO_TIMEOUT_MS`).

**Regressão no modo 3:**
- T1: o sincronismo alternou normalmente por mais de 2 minutos.
- T2: com a Yara transmitindo, `f` na Barbara (1395247 no relógio dela) → Yara `COLISAO;BYTE_DURANTE_TX` 12 ms depois → `CANAL_EM_USO` 100 ms depois → recebe `CASA 122` OK → ciclo normal.

**T3 passou.**

### Regressão

| Firmware / modo | T1 | T2 | T3 |
|---|---|---|---|
| Modo 1 | ✅ | — | — |
| Modo 2 (v5) | ✅ | ✅ | — |
| Modo 3 (v5) | ✅ | ✅ | ✅ |

### Problemas encontrados e corrigidos

| Versão | Falha observada no teste | Causa | Correção |
|---|---|---|---|
| v1 → v2 | `COLISAO;CANAL_OCUPADO` aos 31 ms do reset, sem nenhum byte recebido | `t_ultimo_byte` começa em 0; nos primeiros 50 ms a conta `agora - 0 < 50` dizia "ocupado" | Só considera o canal ocupado se já chegou byte: `t_ultimo_byte != 0` |
| v1 → v2 | As duas placas sortearam o **mesmo** back-off (245 ms) | `sys_rand32_get()` com `CONFIG_TEST_RANDOM_GENERATOR` dá a mesma sequência nas duas placas (mesmo firmware); numa colisão real, esperariam o mesmo tempo e colidiriam de novo | `sys_rand32_get() ^ k_cycle_get_32()`: mistura com o contador de ciclos da CPU, diferente em cada placa |
| v2 → v3 | `RX;IGNORADO_EM_TX;0x16`: o SYNC da outra placa chegou no último instante da janela de TX | Quem recebe começa a contar os 5 s ~8 ms depois de quem transmite; a folga era menor que uma volta do laço (5 ms) | **Tempo de guarda** de 100 ms: quem recebe espera 5,1 s antes de transmitir (`GUARDA_MS`) |
| v3 → v4 | Não dava para provocar colisão pela mão (T2a) | Ver T2a | Comando de teste `f` |
| v4 → v5 | **Livelock**: 37 colisões seguidas, as placas nunca voltavam ao ciclo | A placa em ESPERA ignorava os bytes da outra | Byte recebido em ESPERA → RECEBENDO (`OUTRA_PLACA_TRANSMITINDO`); o resto da mensagem pega pela metade é descartado |
