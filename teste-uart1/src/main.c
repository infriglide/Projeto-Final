/* Teste da UART1 (loopback)
 * Ligue um jumper entre J2-18 (PTE0, TX) e J2-20 (PTE1, RX) da MESMA placa.
 * A placa manda 'U' pela UART1 a cada segundo e mostra no monitor (UART0/USB)
 * cada byte que chegou de volta. Tirando o jumper, as linhas "RX" param. */
#include <zephyr/kernel.h>
#include <zephyr/drivers/uart.h>

static const struct device *uart1 = DEVICE_DT_GET(DT_NODELABEL(uart1));
static volatile int recebidos = 0;

static void isr_uart1(const struct device *dev, void *user_data)
{
    uint8_t c;
    if (!uart_irq_update(dev) || !uart_irq_rx_ready(dev)) return;
    while (uart_fifo_read(dev, &c, 1) == 1) {
        recebidos++;
        printk("%u;RX;%c;total=%d\n", k_uptime_get_32(), c, recebidos);
    }
}

int main(void)
{
    printk("Teste UART1 (PTE0 TX, PTE1 RX). Pronta: %s\n",
           device_is_ready(uart1) ? "sim" : "NAO");
    uart_irq_callback_set(uart1, isr_uart1);
    uart_irq_rx_enable(uart1);

    while (1) {
        uart_poll_out(uart1, 'U');
        printk("%u;TX;U\n", k_uptime_get_32());
        k_msleep(1000);
    }
    return 0;
}
