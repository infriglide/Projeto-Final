# Atividade 2: Comunicação UART e Sincronismo (Echo Bot + Async API)

Objetivo: implementar, testar e documentar aplicações de comunicação UART baseadas nos exemplos oficiais `echo_bot` e `async_api` do Zephyr, com casos de teste escritos antes (TDD), diagramas de sequência D2 e evidências.

Placa: FRDM-KL25Z, Zephyr 4.2 via PlatformIO. UART usada: UART0 (USB do OpenSDA), 115200 8N1.

```
atividade2/
├── echo_bot/            # etapa 1: exemplo oficial
├── async_uart/          # etapa 2: comportamento do async_api com a API por interrupção
└── docs/
    ├── evidence/echo_bot/      # capturas do monitor serial
    ├── evidence/async_uart/
    └── sequence-diagrams/      # código .d2 e imagem de cada diagrama
```

Como rodar: abrir a pasta do projeto no VS Code com PlatformIO e usar **Upload and Monitor**.

---

## 3. Etapa 1: Echo Bot (interrupção)

### 3.1 Descrição do funcionamento

Referência: https://docs.zephyrproject.org/latest/samples/drivers/uart/echo_bot/README.html

A placa envia uma saudação e espera linhas de texto. A interrupção de recepção (`serial_cb`) lê cada caractere e vai juntando em `rx_buf`. Quando chega `\r` ou `\n`, a linha inteira vai para uma fila (`uart_msgq`, 10 mensagens de 32 bytes). A thread `main` fica bloqueada na fila (`K_FOREVER`) e, quando recebe uma linha, responde `Echo: <linha>` com `uart_poll_out`.

Regras que saem do código:
- Linha vazia (Enter sozinho) é ignorada, por causa do teste `rx_buf_pos > 0`.
- O buffer tem 32 bytes, e o último é reservado para o `\0`: uma linha longa é cortada em **31 caracteres**.
- Se a fila estiver cheia, a linha é descartada (a ISR usa `K_NO_WAIT`).

### 3.2 Casos de teste planejados (escritos antes de rodar)

| Caso | Entrada | Saída esperada | Critério de aceitação |
|---|---|---|---|
| CT1 – Eco básico | `Hello World!` + Enter | `Echo: Hello World!` | Texto idêntico ao enviado |
| CT2 – Linha vazia | Só Enter | Nada | Nenhuma linha `Echo:` aparece |
| CT3 – Linha longa | `0123456789012345678901234567890123456789` (40 caracteres) + Enter | `Echo: 0123456789012345678901234567890` | Exatamente os 31 primeiros caracteres; a placa não trava (CT1 funciona depois) |
| CT4 – Fim de linha CR+LF | `abc` + Enter (o monitor manda `\r\n`) | Um único `Echo: abc` | O `\n` que sobra é uma linha vazia, ignorada |

### 3.3 Implementação

- Arquivo modificado: `echo_bot/src/main.c` (exemplo oficial com **uma** mudança na ISR, explicada abaixo).
- `zephyr/prj.conf`: `CONFIG_SERIAL` e `CONFIG_UART_INTERRUPT_DRIVEN` (recepção por interrupção).
- `platformio.ini`: `monitor_echo = yes`, para o monitor mostrar o que digitamos (facilita ler as evidências).

**Erro encontrado pelos testes (exemplo oficial sem mudança):**

| Falha | Causa | Correção | Depois |
|---|---|---|---|
| CT2: Enter sozinho gerava `Echo:` vazio. CT4: `abc` virava `Echo:` com o texto na linha de baixo | O monitor do PlatformIO manda o Enter como `\r\n`. O `\r` fecha a linha, mas o `\n` chega com o buffer vazio e o exemplo, nesse caso, **guarda o `\n` como se fosse uma letra**. A linha seguinte vira `\nabc` | Na ISR, `\r` ou `\n` com o buffer vazio agora é ignorado (só fecha a linha se houver texto) | CT1 a CT4 passam |

Evidência da falha: [ct_antes_da_correcao.png](docs/evidence/echo_bot/ct_antes_da_correcao.png).

### 3.4 Evidências

| Caso | Exemplo original | Depois da correção | Evidência |
|---|---|---|---|
| CT1 | — | ✅ `barbara&yara` → `Echo: barbara&yara` | [ct1_ct2_ct4](docs/evidence/echo_bot/ct1_ct2_ct4.png) |
| CT2 | ❌ `Echo:` vazio | ✅ Enter sozinho não gera resposta (linhas em branco) | [ct1_ct2_ct4](docs/evidence/echo_bot/ct1_ct2_ct4.png) |
| CT3 | ✅ 31 caracteres | ✅ 40 enviados, 31 ecoados (`...4567890`) | [ct3](docs/evidence/echo_bot/ct3.png) |
| CT4 | ❌ texto na linha de baixo | ✅ `abc` → `Echo: abc` na mesma linha | [ct1_ct2_ct4](docs/evidence/echo_bot/ct1_ct2_ct4.png) |

### 3.5 Diagrama de sequência

Código em [`docs/sequence-diagrams/echo_bot.d2`](docs/sequence-diagrams/echo_bot.d2), gerado no https://play.d2lang.com.

![Echo bot](docs/sequence-diagrams/echo_bot.png)

---

## 4. Etapa 2: Async API

### 4.1 Descrição do funcionamento

Referência: https://docs.zephyrproject.org/latest/samples/drivers/uart/async_api/README.html

O exemplo oficial, a cada 5 s, envia de 1 a 4 pacotes (`Loop N: Packet: i`) sem travar o programa e alterna a recepção entre ligada e desligada. Com a recepção ligada, mostra os bytes recebidos em hexadecimal quando chega o evento `UART_RX_RDY` (bloco cheio ou 100 ms de silêncio).

**Por que não usamos o exemplo oficial direto:** a API assíncrona (`CONFIG_UART_ASYNC_API`) não existe para a FRDM-KL25Z no Zephyr 4.2. Os dois drivers de UART da placa (`uart_mcux_lpsci` para a UART0 e `uart_mcux` para a UART1/2) só declaram suporte a interrupção (`SERIAL_SUPPORT_INTERRUPT`), e o exemplo exige `SERIAL_SUPPORT_ASYNC`. Por isso reproduzimos o **mesmo comportamento com a API por interrupção**:

| Exemplo oficial (assíncrono) | Nossa versão (interrupção) |
|---|---|
| `uart_tx()` devolve na hora e o hardware transmite | `uart_irq_tx_enable()`; a ISR enche o FIFO com `uart_fifo_fill()` |
| Evento `UART_TX_DONE` | A ISR libera o semáforo `tx_terminou` quando acabou |
| `uart_rx_enable()` / `uart_rx_disable()` | Interrupção de RX sempre ligada; a variável `rx_ligado` decide se o byte vai para a fila ou é descartado |
| Evento `UART_RX_RDY` (bloco de 32 B ou 100 ms de silêncio) | Thread `rx` junta os bytes da fila e mostra quando enche 32 B ou passa 100 ms sem byte |
| `sys_rand32_get() % 4 + 1` pacotes | Igual |

### 4.2 Casos de teste planejados (escritos antes de rodar)

| Caso | Procedimento | Resultado esperado | Critério |
|---|---|---|---|
| CT1 – Rajada a cada 5 s | Observar o monitor por 30 s | Linhas `Loop N: Sending k packets`, seguidas de exatamente k linhas `Loop N: Packet: i` (i de 0 a k−1) e `TX_DONE` | 1 ≤ k ≤ 4 e a contagem bate em todos os ciclos |
| CT2 – Recepção | Depois de `RX is now enabled`, **colar** `Hello` no monitor (colar envia tudo de uma vez) | `RX_RDY;5 bytes`, `Data (HEX): 48 65 6C 6C 6F`, `Data (ASCII): Hello` | HEX e ASCII corretos |
| CT2b – Recepção desligada | Depois de `RX is now disabled`, colar `Hello` | Nenhum `RX_RDY` | Nada é mostrado |
| CT3 – Tempo de 5 s | Comparar os carimbos de tempo de dois `Sending` seguidos | Diferença ≈ 5000 ms | Entre 5000 e 5050 ms |

### 4.3 Implementação

- Arquivo: `async_uart/src/main.c`.
- `prj.conf`: `CONFIG_UART_INTERRUPT_DRIVEN` e `CONFIG_TEST_RANDOM_GENERATOR` (para o sorteio, como no exemplo).
- Um mutex (`mutex_uart`) impede que o `printk` da thread `rx` se misture com a transmissão da `main`, porque as duas usam a mesma UART.
- O RX nunca é desligado no hardware: "desligar" é só a variável `rx_ligado` ficar falsa, e a ISR descarta o byte (veja o erro 2 abaixo).
- O período real é 5 s **mais** o tempo de transmitir (alguns ms), porque o `k_msleep(5000)` começa depois do envio. O CT3 aceita essa diferença.

**Erros encontrados pelos testes:**

| # | Falha | Causa | Correção | Depois |
|---|---|---|---|---|
| 1 | CT2: depois de digitar com o RX desligado, nada mais era recebido, nem com o RX ligado | A primeira versão desligava a interrupção de RX (`uart_irq_rx_disable`). Os bytes ficavam no hardware e, do segundo em diante, a UART0 da KL25Z marcava **overrun** (flag OR). Com OR ligado ela **para de receber** | Primeira tentativa: limpar o erro (`uart_err_check`) e descartar o lixo antes de religar | Melhorou (CT2 passou várias vezes), mas a recepção ainda travou depois de digitar no período desligado ([print](docs/evidence/async_uart/ct2b_rx_travado_antes.png)) |
| 2 | (mesma) | O problema era desligar a interrupção | A interrupção de RX fica **sempre ligada**; a ISR sempre lê o byte (sem overrun) e só o coloca na fila se `rx_ligado` for verdadeiro | A recepção volta a funcionar em todas as janelas ligadas. Sobrou uma limitação (abaixo) |

### 4.4 Evidências

| Caso | Resultado | Evidência |
|---|---|---|
| CT1 | ✅ 9 ciclos (Loop 0 a 8) com 4, 4, 4, 3, 4, 4, 2, 1 e 1 pacotes; em todos, o número de linhas `Packet` bate com o `Sending k packets`, seguido de `TX_DONE` | [ct1_ct3](docs/evidence/async_uart/ct1_ct3.png) |
| CT2 | ✅ `Hello` colado com o RX ligado: `RX_RDY;5 bytes`, `48 65 6C 6C 6F`, `Hello` (duas vezes). Digitado letra a letra: um bloco por letra, como esperado | [ct2_hello_colado](docs/evidence/async_uart/ct2_hello_colado.png) |
| CT2b | ✅ nada aparece durante a janela desligada, e a recepção volta nas janelas ligadas seguintes. ⚠️ **Limitação:** às vezes a **primeira letra** digitada na janela desligada aparece sozinha ~93 ms depois do `RX is now enabled` (ver abaixo) | [antes da correção](docs/evidence/async_uart/ct2b_rx_travado_antes.png), [limitação 1](docs/evidence/async_uart/ct2b_limitacao_1.png), [limitação 2](docs/evidence/async_uart/ct2b_limitacao_2.png) |
| CT3 | ✅ intervalos entre `Sending` seguidos: 5014, 5013, 5014, 5012, 5014, 5014, 5010 e 5009 ms (todos entre 5000 e 5050) | [ct1_ct3](docs/evidence/async_uart/ct1_ct3.png) |

Sobre o CT3: o intervalo é 5000 ms **mais** o tempo de transmitir e escrever o log. Isso aparece nos números: nos ciclos com 4 pacotes (76 bytes) o intervalo seguinte foi de 5012 a 5014 ms, e com 1 pacote (19 bytes) caiu para 5009 ms. A 115200 bps, 76 bytes levam ~6,6 ms só no fio.

#### Limitação conhecida: a primeira letra da janela desligada

**O que acontece:** se digitamos `hello` com o RX desligado, nada aparece (correto). Mas, no começo da janela ligada seguinte, às vezes aparece um bloco com **uma letra só**, a primeira que foi digitada (`h`), sempre **~93 ms** depois do `RX is now enabled`. As outras letras não aparecem.

| `RX is now enabled` (ms) | Letra sobrando (ms) | Diferença |
|---|---|---|
| 105241 | 105334 `H` | 93 ms |
| 115263 | 115358 `H` | 95 ms |
| 125289 | 125380 `h` | 91 ms |

**O que os números dizem:** os ~93 ms são quase exatamente o "silêncio de 100 ms" da thread `rx`. Ou seja, a letra entra na fila **no instante em que o RX é ligado**, e não quando foi digitada.

**Causa provável:** a primeira letra fica **retida em algum ponto antes da fila** durante a janela desligada e só é entregue quando a recepção volta. Na primeira versão (com `uart_irq_rx_disable`) isso tinha explicação direta: o primeiro byte ficava parado no registrador de dados da UART0 (que guarda 1 byte) e os seguintes eram perdidos por overrun; ao religar a interrupção, esse byte "velho" era lido. Na versão final a interrupção nunca é desligada e a ISR descarta todo byte da janela desligada, então esse caminho não deveria existir. As hipóteses que sobram:
1. **A placa continuou com o firmware antigo.** No fim dos testes o upload parou de atualizar a placa, então não conseguimos confirmar que a versão final (com o contador `descartados`) estava gravada.
2. **O byte fica guardado no conversor USB-serial (OpenSDA)**, o chip que liga a UART0 à USB do computador, e não no nosso código.

**Como confirmar (não concluído por falta de tempo):** a versão final mostra `RX is now enabled;descartados=N`. Digitando 5 letras na janela desligada: `N = 5` e nenhuma letra sobrando confirma a hipótese 1 (problema resolvido); `N = 4` com o `h` sobrando confirma a hipótese 2 (o byte chega atrasado de fora da placa).

**Impacto:** pequeno. O comportamento pedido pela atividade (rajada a cada 5 s, RX alternando, bloco mostrado em HEX/ASCII) funciona; o efeito é uma letra "atrasada" entregue no começo da janela seguinte.

### 4.5 Diagrama de sequência

Código em [`docs/sequence-diagrams/async_uart.d2`](docs/sequence-diagrams/async_uart.d2).

![Async por interrupção](docs/sequence-diagrams/async_uart.png)

---

## 5. Conclusões da dupla

- O que deu certo: o echo bot passou nos 4 casos de teste depois de corrigirmos o tratamento do `\r\n`; o "async" por interrupção passou no envio a cada 5 s (CT1), na recepção (CT2) e no tempo (CT3: 5009 a 5014 ms).
- O que aprendemos com os testes: os casos escritos antes (TDD) acharam dois defeitos que não aparecem rodando "normal": o `\n` guardado como letra no exemplo oficial e o overrun da UART0 quando a interrupção de RX é desligada.
- O que foi mais desafiador: descobrir que a API assíncrona não existe para a KL25Z e reproduzir o comportamento com interrupção, semáforo e uma thread de recepção; e depurar o RX alternado, que ficou com a limitação da primeira letra descrita na seção 4.3.
