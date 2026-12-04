/* ====================================================
 * PSI Microcontroladores 2 - Atividade 3
 * Sincronismo, deteccao de colisao e integridade entre DUAS placas
 *
 * O MESMO firmware roda nas duas placas. Quem aperta o botao vira
 * transmissora; a outra recebe o byte de SYNC e vira receptora.
 * Depois elas alternam: 5 s transmitindo, 5 s recebendo.
 *
 * Ligacoes (as duas placas, GND com GND):
 *   UART1 TX = PTE0 (J2-18)  -> RX da outra placa
 *   UART1 RX = PTE1 (J2-20)  <- TX da outra placa
 *   Botao    = PTA16 (J2-9) ate o GND (pull-up interno)
 *
 * Modos (comando pela serial USB, para os testes de regressao):
 *   1 = so sincronismo
 *   2 = sincronismo + deteccao de colisao (CSMA)
 *   3 = sincronismo + colisao + integridade (quadro com TAM e CRC-8)
 * Outros comandos: b = botao, e = proxima mensagem com 1 bit errado,
 *   t = proxima mensagem truncada, p = parar (volta a AGUARDANDO),
 *   f = transmite sem escutar o canal (provoca colisao no teste T2)
 *
 * LED: apagado = AGUARDANDO, verde = TRANSMITINDO, azul = RECEBENDO,
 *      vermelho = ESPERA (back-off depois de colisao)
 *      branco rapido = mensagem recebida OK
 *      amarelo = mensagem descartada (erro de integridade)
 *
 * Log pela USB: <tempo_ms>;<evento>;...
 * ==================================================== */

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/random/random.h>
#include <zephyr/sys/printk.h>
#include <string.h>

#include "quadro.h"

#define SYNC            0x16    /* byte de sincronismo (SYN da tabela ASCII) */
#define JANELA_MS       5000    /* tempo transmitindo e tempo recebendo */
#define INTERVALO_MSG   1000    /* uma mensagem por segundo na janela de TX */
#define CANAL_LIVRE_MS  50      /* canal livre = nenhum byte nesse tempo */
#define GUARDA_MS       100     /* quem recebe espera um pouco mais que 5 s antes
                                   de transmitir, para a outra ja ter parado */
#define ESPERA_MIN_MS   100     /* back-off aleatorio entre 100 e 1000 ms */
#define ESPERA_MAX_MS   1000

enum { AGUARDANDO, TRANSMITINDO, RECEBENDO, ESPERA };
static const char *nome_estado[] = {"AGUARDANDO", "TRANSMITINDO", "RECEBENDO", "ESPERA"};

/* ---------- hardware ---------- */
static const struct device *uart1 = DEVICE_DT_GET(DT_NODELABEL(uart1));
static const struct device *usb = DEVICE_DT_GET(DT_CHOSEN(zephyr_console));
static const struct gpio_dt_spec led_r = GPIO_DT_SPEC_GET(DT_ALIAS(led2), gpios);
static const struct gpio_dt_spec led_g = GPIO_DT_SPEC_GET(DT_ALIAS(led0), gpios);
static const struct gpio_dt_spec led_b = GPIO_DT_SPEC_GET(DT_ALIAS(led1), gpios);
static const struct gpio_dt_spec botao = GPIO_DT_SPEC_GET(DT_ALIAS(sw0), gpios);

/* ---------- recepcao da UART1: interrupcao -> fila ---------- */
K_MSGQ_DEFINE(fila_rx, sizeof(uint8_t), 128, 1);
static volatile uint32_t t_ultimo_byte = 0;   /* para saber se o canal esta livre */

static void isr_uart1(const struct device *dev, void *user_data)
{
    uint8_t c;
    if (!uart_irq_update(dev) || !uart_irq_rx_ready(dev)) {
        return;
    }
    while (uart_fifo_read(dev, &c, 1) == 1) {
        t_ultimo_byte = k_uptime_get_32();
        k_msgq_put(&fila_rx, &c, K_NO_WAIT);
    }
}

/* ---------- variaveis da maquina de estados ---------- */
static int modo = 3;
static int estado = AGUARDANDO;
static uint32_t t_inicio;          /* quando entrou no estado atual */
static uint32_t t_espera;          /* duracao do back-off sorteado */
static uint32_t t_proxima_msg;
static int num_msg = 0;            /* contador das mensagens enviadas */
static int colisoes = 0;
static bool estragar_proxima = false;
static bool truncar_proxima = false;
static uint32_t t_fim_pisca = 0;   /* LED branco/amarelo por pouco tempo */
static int cor_pisca = 0;          /* 1 = branco, 2 = amarelo */

static Receptor rx;                /* modo 3: receptor de quadros */
static char linha[40];             /* modos 1 e 2: texto ate o '\n' */
static int n_linha = 0;
static bool pula_linha = false;    /* descarta uma mensagem pega pela metade */

/* ---------- LED ---------- */
static void acende(int r, int g, int b)
{
    gpio_pin_set_dt(&led_r, r);
    gpio_pin_set_dt(&led_g, g);
    gpio_pin_set_dt(&led_b, b);
}

static void atualiza_led(uint32_t agora)
{
    if (agora < t_fim_pisca) {
        if (cor_pisca == 1) acende(1, 1, 1);   /* branco */
        else                acende(1, 1, 0);   /* amarelo */
        return;
    }
    switch (estado) {
    case AGUARDANDO:   acende(0, 0, 0); break;
    case TRANSMITINDO: acende(0, 1, 0); break;
    case RECEBENDO:    acende(0, 0, 1); break;
    case ESPERA:       acende(1, 0, 0); break;
    }
}

static void pisca(int cor, uint32_t agora)
{
    cor_pisca = cor;
    t_fim_pisca = agora + 300;
}

/* ---------- troca de estado ---------- */
static void muda_estado(int novo, uint32_t agora, const char *motivo)
{
    estado = novo;
    t_inicio = agora;
    printk("%u;ESTADO;%s;%s\n", agora, nome_estado[novo], motivo);
}

static void envia_bytes(const uint8_t *b, int n)
{
    for (int i = 0; i < n; i++) {
        uart_poll_out(uart1, b[i]);
    }
}

static void inicia_espera(uint32_t agora, const char *motivo)
{
    /* sys_rand32_get sozinho da a MESMA sequencia nas duas placas (mesmo
     * firmware): as duas sorteariam o mesmo tempo e colidiriam de novo.
     * Misturamos com o contador de ciclos da CPU, que e diferente em cada
     * placa no instante da colisao (cristais e resets diferentes). */
    uint32_t sorteio = sys_rand32_get() ^ k_cycle_get_32();
    t_espera = ESPERA_MIN_MS + sorteio % (ESPERA_MAX_MS - ESPERA_MIN_MS);
    colisoes++;
    printk("%u;COLISAO;%s;espera=%u ms;total=%d\n", agora, motivo, t_espera, colisoes);
    muda_estado(ESPERA, agora, motivo);
}

/* Quer comecar a transmitir: no modo 2 e 3 escuta o canal antes (CSMA) */
static void quer_transmitir(uint32_t agora, const char *motivo)
{
    if (modo >= 2 && t_ultimo_byte != 0 && agora - t_ultimo_byte < CANAL_LIVRE_MS) {
        inicia_espera(agora, "CANAL_OCUPADO");
        return;
    }
    uint8_t s = SYNC;
    envia_bytes(&s, 1);
    printk("%u;TX;SYNC\n", agora);
    muda_estado(TRANSMITINDO, agora, motivo);
    t_proxima_msg = agora + 100;   /* primeira mensagem logo depois do SYNC */
}

/* ---------- envio de uma mensagem ---------- */
static void envia_mensagem(uint32_t agora)
{
    char texto[16];
    num_msg++;
    snprintk(texto, sizeof(texto), "CASA %d", num_msg);

    if (modo < 3) {                              /* modos 1 e 2: texto puro */
        envia_bytes((const uint8_t *)texto, strlen(texto));
        envia_bytes((const uint8_t *)"\n", 1);
        printk("%u;TX;MSG;%s\n", agora, texto);
        return;
    }

    uint8_t q[QUADRO_MAX_TOTAL];                 /* modo 3: quadro com CRC */
    int n = monta_quadro(texto, q);
    if (estragar_proxima) {
        q[2] ^= 0x08;                            /* 'C' vira 'K': CASA -> KASA */
        estragar_proxima = false;
        printk("%u;TX;QUADRO_ESTRAGADO;KASA %d\n", agora, num_msg);
    } else if (truncar_proxima) {
        n = n / 2;                               /* manda so metade */
        truncar_proxima = false;
        printk("%u;TX;QUADRO_TRUNCADO;%d bytes\n", agora, n);
    } else {
        printk("%u;TX;QUADRO;%s\n", agora, texto);
    }
    envia_bytes(q, n);
}

/* ---------- um byte chegou pela UART1 ---------- */
static void trata_byte(uint8_t b, uint32_t agora)
{
    if (estado == TRANSMITINDO) {
        if (modo >= 2) {
            /* so uma placa deve falar por vez: se chegou byte, a outra
             * tambem esta transmitindo -> colisao */
            inicia_espera(agora, "BYTE_DURANTE_TX");
        } else {
            printk("%u;RX;IGNORADO_EM_TX;0x%02X\n", agora, b);
        }
        return;
    }

    /* SYNC fora de um quadro/linha: a outra placa comecou a transmitir */
    if (b == SYNC && !receptor_ocupado(&rx) && n_linha == 0) {
        printk("%u;RX;SYNC\n", agora);
        muda_estado(RECEBENDO, agora, "SYNC_RECEBIDO");   /* realinha o relogio */
        return;
    }

    /* Em ESPERA, qualquer byte que chega quer dizer que a OUTRA placa ganhou
     * o canal e esta transmitindo. Entao paramos de esperar e passamos a
     * receber. Sem isso, as duas ficavam se revezando na ESPERA e colidindo
     * para sempre (bug achado no teste T2b com a v4). */
    if (estado == ESPERA) {
        printk("%u;RX;CANAL_EM_USO\n", agora);
        muda_estado(RECEBENDO, agora, "OUTRA_PLACA_TRANSMITINDO");
        n_linha = 0;
        pula_linha = true;     /* modos 1 e 2: o resto desta mensagem e descartado */
    }

    if (estado != RECEBENDO) {
        return;
    }

    if (modo < 3) {                              /* modos 1 e 2: junta a linha */
        if (b == '\n' && pula_linha) {          /* fim da mensagem pela metade */
            pula_linha = false;
            n_linha = 0;
        } else if (pula_linha) {
            /* ignora os bytes ate o fim da mensagem pela metade */
        } else if (b == '\n') {
            linha[n_linha] = '\0';
            printk("%u;RX;MSG;%s\n", agora, linha);
            pisca(1, agora);
            n_linha = 0;
        } else if (n_linha < (int)sizeof(linha) - 1) {
            linha[n_linha++] = b;
        }
        return;
    }

    int res = receptor_byte(&rx, b, agora);      /* modo 3: quadro */
    if (res == RX_OK) {
        printk("%u;RX;QUADRO_OK;%s\n", agora, (char *)rx.dados);
        pisca(1, agora);
    } else if (res != RX_INCOMPLETO) {
        printk("%u;RX;QUADRO_DESCARTADO;%s\n", agora, nome_resultado(res));
        pisca(2, agora);
    }
}

/* ---------- comandos pela USB ---------- */
static bool botao_serial = false;

static void le_comandos(uint32_t agora)
{
    unsigned char c;
    while (uart_poll_in(usb, &c) == 0) {
        if (c >= '1' && c <= '3') {
            modo = c - '0';
            printk("%u;MODO;%d\n", agora, modo);
        } else if (c == 'b') {
            botao_serial = true;
        } else if (c == 'e') {
            estragar_proxima = true;
            printk("%u;CMD;proxima mensagem com erro\n", agora);
        } else if (c == 't') {
            truncar_proxima = true;
            printk("%u;CMD;proxima mensagem truncada\n", agora);
        } else if (c == 'f') {
            /* teste de colisao: transmite SEM escutar o canal, como uma placa
             * que perdeu o SYNC da outra. Serve para provocar a colisao no T2. */
            printk("%u;CMD;forca transmissao sem escutar\n", agora);
            uint8_t s = SYNC;
            envia_bytes(&s, 1);
            muda_estado(TRANSMITINDO, agora, "FORCADO");
            t_proxima_msg = agora + 100;
        } else if (c == 'p') {
            muda_estado(AGUARDANDO, agora, "PARAR");
        }
    }
}

/* ---------- botao com anti-trepidacao ---------- */
static bool botao_apertado(void)
{
    static int ultimo = 0, estavel = 0;
    int agora = gpio_pin_get_dt(&botao);   /* 1 = apertado (ativo em nivel baixo) */

    if (agora == ultimo) {
        estavel++;
    } else {
        estavel = 0;
    }
    ultimo = agora;
    return (agora == 1 && estavel == 4);   /* 4 leituras iguais = 20 ms firme */
}

int main(void)
{
    gpio_pin_configure_dt(&led_r, GPIO_OUTPUT_INACTIVE);
    gpio_pin_configure_dt(&led_g, GPIO_OUTPUT_INACTIVE);
    gpio_pin_configure_dt(&led_b, GPIO_OUTPUT_INACTIVE);
    gpio_pin_configure_dt(&botao, GPIO_INPUT | GPIO_PULL_UP);

    if (!device_is_ready(uart1)) {
        printk("UART1 nao esta pronta\n");
        return 0;
    }
    uart_irq_callback_set(uart1, isr_uart1);
    uart_irq_rx_enable(uart1);
    receptor_inicia(&rx);

    printk("%u;INFO;Atividade 3 (v5), modo %d. Comandos: 1 2 3 b e t p f\n", k_uptime_get_32(), modo);
    muda_estado(AGUARDANDO, k_uptime_get_32(), "INICIO");

    while (1) {
        uint32_t agora = k_uptime_get_32();
        uint8_t b;

        le_comandos(agora);

        /* botao (fisico ou 'b' pela serial) so vale em AGUARDANDO */
        if (botao_apertado() || botao_serial) {
            botao_serial = false;
            printk("%u;BOTAO\n", agora);
            if (estado == AGUARDANDO) {
                quer_transmitir(agora, "BOTAO");
            }
        }

        while (k_msgq_get(&fila_rx, &b, K_NO_WAIT) == 0) {
            trata_byte(b, agora);
        }

        if (modo == 3) {
            int res = receptor_timeout(&rx, agora);
            if (res == RX_ERRO_TIMEOUT) {
                printk("%u;RX;QUADRO_DESCARTADO;%s\n", agora, nome_resultado(res));
                pisca(2, agora);
            }
        }

        /* tempos de cada estado */
        switch (estado) {
        case TRANSMITINDO:
            if (agora - t_inicio >= JANELA_MS) {
                muda_estado(RECEBENDO, agora, "FIM_DA_JANELA_TX");
            } else if ((int32_t)(agora - t_proxima_msg) >= 0) {
                envia_mensagem(agora);
                t_proxima_msg += INTERVALO_MSG;
            }
            break;
        case RECEBENDO:
            if (agora - t_inicio >= JANELA_MS + GUARDA_MS) {
                quer_transmitir(agora, "FIM_DA_JANELA_RX");
            }
            break;
        case ESPERA:
            if (agora - t_inicio >= t_espera) {
                quer_transmitir(agora, "FIM_DA_ESPERA");
            }
            break;
        default:
            break;
        }

        atualiza_led(agora);
        k_msleep(5);
    }
    return 0;
}
