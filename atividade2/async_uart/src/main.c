/* ====================================================
 * PSI Microcontroladores 2 - Atividade 2, etapa 2
 * Comportamento do exemplo "async_api" do Zephyr, feito com a API
 * POR INTERRUPCAO, porque a FRDM-KL25Z nao tem a API assincrona
 * (os drivers de UART dela so suportam interrupcao).
 *
 * O que o exemplo oficial faz, e o que este codigo repete:
 *  - a cada 5 s envia de 1 a 4 pacotes "Loop N: Packet: i"
 *  - a transmissao nao trava o programa: a interrupcao de TX enche
 *    o FIFO da UART e avisa quando acabou (como o evento UART_TX_DONE)
 *  - a cada ciclo a recepcao alterna entre ligada e desligada
 *    (com a interrupcao de RX sempre ligada; "desligado" = descarta)
 *  - com a recepcao ligada, os bytes recebidos sao mostrados em
 *    hexadecimal e ASCII quando a linha fica 100 ms em silencio
 *    (como o evento UART_RX_RDY com timeout de 100 ms)
 *
 * UART usada: UART0 (USB do OpenSDA), 115200 8N1.
 * Log: <tempo_ms>;<evento>;...
 * ==================================================== */

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/random/random.h>
#include <zephyr/sys/printk.h>

#define PERIODO_MS     5000   /* intervalo entre rajadas */
#define MAX_PACOTES    4      /* 1 a 4 pacotes por ciclo */
#define TAM_TX         128    /* cabe 4 pacotes de ~22 bytes */
#define TAM_RX         32     /* mesmo tamanho de bloco do exemplo (RX_CHUNK_LEN) */
#define RX_SILENCIO_MS 100    /* mesmo timeout do uart_rx_enable do exemplo */

static const struct device *uart = DEVICE_DT_GET(DT_CHOSEN(zephyr_shell_uart));

/* ---------- transmissao por interrupcao ---------- */
static char tx_buf[TAM_TX];
static int tx_tam = 0;          /* quantos bytes enviar */
static int tx_pos = 0;          /* quantos ja foram para o FIFO */
K_SEM_DEFINE(tx_terminou, 0, 1);  /* a ISR "da" quando acaba: TX_DONE */

/* ---------- recepcao por interrupcao ---------- */
K_MSGQ_DEFINE(fila_rx, sizeof(uint8_t), 64, 1);
/* "RX ligado" e so uma variavel: a interrupcao de RX fica SEMPRE ligada
 * (ver liga/desliga no main). volatile: e lida pela ISR e escrita pela main. */
static volatile bool rx_ligado = false;
static volatile int descartados = 0;   /* bytes jogados fora com o RX desligado */

/* printk e a transmissao usam a mesma UART: o mutex evita misturar */
K_MUTEX_DEFINE(mutex_uart);

static void uart_isr(const struct device *dev, void *user_data)
{
    if (!uart_irq_update(dev)) {
        return;
    }

    /* chegou byte: SEMPRE le do hardware (assim a UART nunca entra em
     * overrun), mas so coloca na fila se o RX estiver "ligado" */
    if (uart_irq_rx_ready(dev)) {
        uint8_t c;
        while (uart_fifo_read(dev, &c, 1) == 1) {
            if (rx_ligado) {
                k_msgq_put(&fila_rx, &c, K_NO_WAIT);
            } else {
                descartados++;   /* o byte e descartado, como no uart_rx_disable */
            }
        }
    }

    /* FIFO de TX com espaco: manda o proximo pedaco */
    if (uart_irq_tx_ready(dev)) {
        if (tx_pos < tx_tam) {
            tx_pos += uart_fifo_fill(dev, (uint8_t *)&tx_buf[tx_pos], tx_tam - tx_pos);
        } else {
            uart_irq_tx_disable(dev);   /* acabou: desliga a interrupcao de TX */
            k_sem_give(&tx_terminou);
        }
    }
}

/* ---------- thread de recepcao: junta os bytes e mostra ---------- */
static void mostra_rx(const uint8_t *dados, int n)
{
    k_mutex_lock(&mutex_uart, K_FOREVER);
    printk("%u;RX_RDY;%d bytes\n", k_uptime_get_32(), n);
    printk("Data (HEX):");
    for (int i = 0; i < n; i++) {
        printk(" %02X", dados[i]);
    }
    printk("\nData (ASCII): ");
    for (int i = 0; i < n; i++) {
        printk("%c", (dados[i] >= 32 && dados[i] < 127) ? dados[i] : '.');
    }
    printk("\n");
    k_mutex_unlock(&mutex_uart);
}

static void thread_rx(void *a, void *b, void *c)
{
    uint8_t bloco[TAM_RX];
    int n = 0;
    uint8_t byte;

    while (1) {
        if (k_msgq_get(&fila_rx, &byte, K_MSEC(RX_SILENCIO_MS)) == 0) {
            bloco[n++] = byte;
            if (n == TAM_RX) {          /* bloco cheio: mostra ja */
                mostra_rx(bloco, n);
                n = 0;
            }
        } else if (n > 0) {             /* 100 ms de silencio: mostra o que tem */
            mostra_rx(bloco, n);
            n = 0;
        }
    }
}

K_THREAD_DEFINE(t_rx, 1024, thread_rx, NULL, NULL, NULL, 5, 0, 0);

/* ---------- main: rajada a cada 5 s e alterna o RX ---------- */
int main(void)
{
    int ciclo = 0;

    if (!device_is_ready(uart)) {
        printk("UART nao esta pronta\n");
        return 0;
    }
    uart_irq_callback_set(uart, uart_isr);
    uart_irq_rx_enable(uart);   /* liga a interrupcao de RX uma vez so */
    printk("%u;INFO;async por interrupcao (v3: RX sempre ligado), rajada a cada %d ms\n",
           k_uptime_get_32(), PERIODO_MS);

    while (1) {
        k_msleep(PERIODO_MS);

        int num = (sys_rand32_get() % MAX_PACOTES) + 1;

        k_mutex_lock(&mutex_uart, K_FOREVER);
        printk("%u;Loop %d: Sending %d packets\n", k_uptime_get_32(), ciclo, num);

        /* monta todos os pacotes num buffer so */
        tx_tam = 0;
        for (int i = 0; i < num; i++) {
            tx_tam += snprintk(&tx_buf[tx_tam], TAM_TX - tx_tam,
                               "Loop %d: Packet: %d\r\n", ciclo, i);
        }
        tx_pos = 0;
        uart_irq_tx_enable(uart);                 /* a ISR faz o resto */
        k_sem_take(&tx_terminou, K_FOREVER);      /* espera o "TX_DONE" */
        printk("%u;TX_DONE;%d bytes\n", k_uptime_get_32(), tx_tam);

        /* alterna a recepcao, como o exemplo oficial. Nao desligamos a
         * interrupcao de RX: na UART0 da KL25Z, com a interrupcao desligada
         * os bytes ficam parados no hardware, da overrun e a UART para de
         * receber (bug que encontramos no CT2b). */
        rx_ligado = !rx_ligado;
        printk("%u;RX is now %s;descartados=%d\n", k_uptime_get_32(),
               rx_ligado ? "enabled" : "disabled", descartados);
        k_mutex_unlock(&mutex_uart);

        ciclo++;
    }
    return 0;
}
