# Atividade 1: Controle de LEDs pela UART

Esta atividade foi feita antes da formação da dupla final, em duas duplas diferentes. As duas versões estão aqui, com os créditos, e comparamos as escolhas de projeto de cada uma. ATENÇÃO: ESTA IGUAL DA YARA E BARABARA DEVIDO AO FATO DAS DUPLAS TEREM SIDO TROCADAS E PERMANECIDO COM O MESMO ATIVIDADE 10.

| Pasta | Autoria | Repositório original |
|---|---|---|
| [`versao-yara-giovanna/`](versao-yara-giovanna/) | Yara Joyce Moreno Rodrigues e Giovanna Cristina de Santana | https://github.com/yjmoreno/Aula-10---Atividade-controle-de-LEDs-pela-UART |
| [`versao-barbara-ingrid/`](versao-barbara-ingrid/) | Barbara dos Santos Silva e Ingrid | https://github.com/dssbarbara/led-uart |

## O problema

A placa FRDM-KL25Z recebe pela UART0 (USB, 115200 bps, 8N1) pacotes de 6 bytes e controla o LED RGB:

| Byte | 0 | 1 | 2 | 3 | 4 | 5 |
|---|---|---|---|---|---|---|
| Campo | ID | R | G | B | AÇÃO | CHECK |

AÇÃO: 0x01 liga, 0x02 desliga, 0x03 toggle, 0x04 pisca 1 s, 0x05 pisca 2 s. CHECK = XOR dos 5 primeiros bytes. Pacote inválido ou pela metade é descartado sem travar o sistema.

## O que as duas versões têm em comum

- Recepção por **interrupção**: a ISR só tira o byte do hardware e coloca numa **fila** (`k_msgq`). A 115200 bps chega um byte a cada ~87 µs, então a ISR precisa ser curta.
- A thread principal tira os bytes da fila, monta o pacote e valida ID, CHECK e ação.
- **Timeout** entre bytes para descartar pacote truncado.
- LED RGB digital (sem PWM): cada cor acende se o valor for maior que zero.

## Onde as versões diferem

| Decisão | Yara / Giovanna | Barbara / Ingrid | Comentário |
|---|---|---|---|
| Linguagem | C++ com classes (`Receptor`, `EstadoLed`) | C, um arquivo | As classes separam a lógica do Zephyr e permitem testar no PC |
| ID da placa | 0x01 | 0xA5 | Escolha livre |
| Timeout entre bytes | 50 ms | 100 ms | Os dois são muito maiores que o tempo de 1 byte (87 µs) |
| Leitura da fila | Laço a cada 5 ms, sem bloquear (`K_NO_WAIT`) | Bloqueia: `K_FOREVER` sem pacote em andamento, 100 ms no meio do pacote | A versão Barbara/Ingrid gasta menos CPU; a Yara/Giovanna precisa do laço porque o pisca também está nele |
| Pisca | Conferido no laço principal (`EstadoLed::atualiza`) | `k_work_delayable`, que se reagenda sozinho | O `k_work_delayable` não depende do laço e não bloqueia a recepção |
| Proteção do estado do LED | Não precisa: só uma thread mexe no LED | Mutex, porque o pisca roda na workqueue (outra thread) | Duas threads no mesmo dado exigem exclusão mútua |
| Ressincronização | Agrupa sempre 6 bytes (mesmo de outro ID) e realinha pelo silêncio | Ignora bytes até aparecer o ID | Na segunda, um byte igual ao ID no meio de lixo pode iniciar um pacote falso (o CHECK quase sempre o descarta) |
| Log | Sim, na mesma serial (`printk`), com carimbo de tempo | Não: console desligado para não misturar com o protocolo | O log virou evidência em texto e permitiu o roteiro automático |
| Testes | 26 testes no PC (TDD) + 12 casos automáticos na placa | Script com casos válidos e inválidos + vídeo | |
| Bônus | CRC-8 pronto (`USA_CRC8`) | Não feito | |
| Fila | 512 bytes (64 estourou na rajada de 50 pacotes) | 64 bytes | |

## Resultados

- **Yara / Giovanna:** 26 de 26 testes no PC, 12 de 12 na placa falsa e 12 de 12 na placa real. Evidências em `versao-yara-giovanna/docs/evidence/`.
- **Barbara / Ingrid:** todos os casos do `teste.py` com o comportamento esperado; vídeo no README da versão.

## O que levamos para as atividades 2 e 3

- ISR curta + fila: usado de novo na UART1.
- Receptor com timeout e validação: base do quadro com CRC-8 da atividade 3.
- `k_work_delayable` (da versão Barbara/Ingrid): usado para as janelas de tempo da atividade 3.
