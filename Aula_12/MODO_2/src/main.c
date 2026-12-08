/*
 * PSI-Microcontroladores2 - Aula12
 * Sincronismo por botão, detecção de colisão e verificação de integridade
 * FRDM-KL25Z, UART2 (PTD3 = TX no D12, PTD4 = RX no D2), só jumpers.
 *
 * Ligação (ECO_NO_BARRAMENTO = 0):
 *   2 placas: TX de uma no RX da outra (cruzado) + GND
 *   3 placas: anel 0 -> 1 -> 2 -> 0 (TX no RX da próxima) + GND
 *
 * "Botão": encostar um jumper do D3 (PTA12) no GND, em qualquer placa.
 * Essa placa envia SYN SYN <origem> pela UART; quem recebe repassa
 * (sem alterar a origem), então todas ficam sabendo quem apertou.
 *
 * Troca de vez: SÓ pelo botão. O primeiro toque dá a vez à placa 0 e
 * cada toque seguinte passa a vez para a próxima (0 -> 1 -> 2 -> 0).
 * Não existe troca automática por tempo.
 *
 * Colisão de botões: cada placa abre uma janela de COLISAO_JANELA_MS
 * quando ouve o primeiro aviso (ou aperta o próprio botão) e anota as
 * origens vistas. Ao fim da janela:
 *   1 origem        -> a vez avança normalmente
 *   2 ou 3 origens  -> COLISÃO (LED vermelho em todas), a vez NÃO avança
 * Cobre: 1+2, 2+3, 3+1 e 1+2+3 apertando juntas.
 *
 * Quadro (MODO 1 e 2): STX | origem | dados... | ETX
 * Quadro (MODO 3):     STX | origem | tamanho | dados[tamanho] | CRC-8 | ETX
 *
 * LEDs da própria placa:
 *   azul piscando  -> aguardando sincronismo
 *   branco         -> acabou de sincronizar
 *   verde          -> vez de transmissão desta placa
 *   pulso azul     -> quadro recebido OK
 *   amarelo        -> canal ocupado, transmissão adiada (MODO >= 2)
 *   vermelho       -> colisão detectada (MODO >= 2)
 *   magenta        -> falha de integridade (MODO 3)
 *
 * O Zephyr 2.7 do PlatformIO não tem a UART2 no devicetree da KL25Z,
 * então ela é acionada direto pelos registradores.
 */
#include <zephyr.h>
#include <device.h>
#include <drivers/gpio.h>
#include <sys/printk.h>
#include <soc.h>
#include <stdio.h>
#include <string.h>

#include "config.h"

#ifndef COLISAO_JANELA_MS
#define COLISAO_JANELA_MS 600   /* botões dentro dessa janela = colisão */
#endif

/* Montagem só com jumpers: sem eco no barramento */
#undef ECO_NO_BARRAMENTO
#define ECO_NO_BARRAMENTO 0

#define STX 0x02
#define ETX 0x03
#define SYN 0x16

/* ------------------------------------------------------------------ */
/* Hardware                                                             */
/* ------------------------------------------------------------------ */
static const struct gpio_dt_spec led_verde = GPIO_DT_SPEC_GET(DT_ALIAS(led0), gpios);
static const struct gpio_dt_spec led_azul  = GPIO_DT_SPEC_GET(DT_ALIAS(led1), gpios);
static const struct gpio_dt_spec led_verm  = GPIO_DT_SPEC_GET(DT_ALIAS(led2), gpios);
static const struct gpio_dt_spec botao     = GPIO_DT_SPEC_GET(DT_ALIAS(syncbtn), gpios);
static struct gpio_callback botao_cb;

#define CONFIGURA(s, f) gpio_pin_configure((s).port, (s).pin, (s).dt_flags | (f))
#define LIGA(s, v)      gpio_pin_set((s).port, (s).pin, (v))

K_MSGQ_DEFINE(rx_q, sizeof(uint8_t), 128, 1);

/* Compartilhado com as ISRs */
static volatile uint32_t ultimo_rx_ms;
static volatile uint32_t rx_contador;
static volatile uint32_t ultimo_botao_ms;
static volatile bool botao_pendente;

/* Estado do protocolo (só a thread principal mexe) */
static int slot_atual;            /* de quem é a vez agora */
static bool sincronizado;
static int slot_anterior = -1;
static uint8_t syn_seguidos;
static bool esperando_origem;     /* depois de SYN SYN vem o byte de origem */

/* Janela de detecção de colisão de botões */
static bool janela_ativa;
static uint32_t janela_fim;
static uint8_t origens;           /* bit k = placa k apertou/avisou */

static uint32_t ate_ok, ate_colisao, ate_erro, ate_sync, ate_ocupado;
static uint16_t uid;

static inline bool ainda(uint32_t ate, uint32_t agora)
{
	return (int32_t)(ate - agora) > 0;
}

/* ------------------------------------------------------------------ */
/* CRC-8 (polinômio 0x07)                                               */
/* ------------------------------------------------------------------ */
static uint8_t crc8(const uint8_t *d, size_t n)
{
	uint8_t crc = 0;
	for (size_t i = 0; i < n; i++) {
		crc ^= d[i];
		for (int b = 0; b < 8; b++) {
			crc = (crc & 0x80) ? (uint8_t)((crc << 1) ^ 0x07) : (uint8_t)(crc << 1);
		}
	}
	return crc;
}

/* ------------------------------------------------------------------ */
/* UART2 por registradores                                              */
/* ------------------------------------------------------------------ */
static void uart2_isr(const void *arg)
{
	ARG_UNUSED(arg);
	uint8_t s1 = UART2->S1;

	if (s1 & (UART_S1_RDRF_MASK | UART_S1_OR_MASK | UART_S1_FE_MASK |
		  UART_S1_NF_MASK | UART_S1_PF_MASK)) {
		uint8_t c = UART2->D;          /* ler D limpa as flags */
		ultimo_rx_ms = k_uptime_get_32();
		rx_contador++;
		if (s1 & UART_S1_RDRF_MASK) {
			k_msgq_put(&rx_q, &c, K_NO_WAIT);
		}
	}
}

static void uart2_putc(uint8_t c)
{
	while (!(UART2->S1 & UART_S1_TDRE_MASK)) {
	}
	UART2->D = c;
}

static void uart2_init(uint32_t baud)
{
	SIM->SCGC4 |= SIM_SCGC4_UART2_MASK;
	SIM->SCGC5 |= SIM_SCGC5_PORTD_MASK;

	/* PTD3 = UART2_TX, PTD4 = UART2_RX (ALT3), pull-up no RX */
	PORTD->PCR[3] = PORT_PCR_MUX(3);
	PORTD->PCR[4] = PORT_PCR_MUX(3) | PORT_PCR_PE_MASK | PORT_PCR_PS_MASK;

	/* UART2 usa o bus clock = core / (OUTDIV4 + 1) */
	uint32_t div4 = ((SIM->CLKDIV1 & SIM_CLKDIV1_OUTDIV4_MASK) >>
			 SIM_CLKDIV1_OUTDIV4_SHIFT) + 1;
	uint32_t bus = CONFIG_SYS_CLOCK_HW_CYCLES_PER_SEC / div4;
	uint16_t sbr = (uint16_t)((bus + 8 * baud) / (16 * baud));

	UART2->C2 = 0;
	UART2->BDH = UART_BDH_SBR(sbr >> 8);
	UART2->BDL = UART_BDL_SBR(sbr & 0xFF);
	UART2->C1 = 0;                     /* 8N1 */

	IRQ_CONNECT(UART2_IRQn, 1, uart2_isr, NULL, 0);
	irq_enable(UART2_IRQn);

	UART2->C2 = UART_C2_TE_MASK | UART_C2_RE_MASK | UART_C2_RIE_MASK;

	printk("UART2: bus %u Hz, SBR %u (%u baud)\n",
	       (unsigned)bus, sbr, (unsigned)(bus / (16u * sbr)));
}

/* ------------------------------------------------------------------ */
/* Botão (jumper D3 -> GND)                                             */
/* ------------------------------------------------------------------ */
static void botao_isr(const struct device *dev, struct gpio_callback *cb, uint32_t pins)
{
	uint32_t agora = k_uptime_get_32();
	ARG_UNUSED(dev); ARG_UNUSED(cb); ARG_UNUSED(pins);

	if ((agora - ultimo_botao_ms) < DEBOUNCE_MS) {
		return;
	}
	ultimo_botao_ms = agora;
	botao_pendente = true;
}

/* ------------------------------------------------------------------ */
/* LEDs                                                                 */
/* ------------------------------------------------------------------ */
static void atualizar_leds(bool meu_slot, uint32_t agora)
{
	bool r = false, g = false, b = false;

	if (ainda(ate_colisao, agora)) {
		r = true;                         /* vermelho: colisão */
	} else if (!sincronizado) {
		b = ((agora / 500) % 2) == 0;
	} else if (ainda(ate_sync, agora)) {
		r = g = b = true;                 /* branco: sincronizou */
	} else if (ainda(ate_erro, agora)) {
		r = b = true;                     /* magenta: integridade */
	} else if (ainda(ate_ocupado, agora)) {
		r = g = true;                     /* amarelo: canal ocupado */
	} else {
		g = meu_slot;
#if MODO == 1
		/* MODO 1: verde = minha vez, azul fixo = esperando a minha vez */
		b = !meu_slot;
#else
		b = ainda(ate_ok, agora);         /* pulso azul: quadro recebido OK */
#endif
	}

	LIGA(led_verm, r);
	LIGA(led_verde, g);
	LIGA(led_azul, b);
}

/* ------------------------------------------------------------------ */
/* Transmissão                                                          */
/* ------------------------------------------------------------------ */
static size_t montar_quadro(uint8_t *q, uint32_t seq)
{
	char texto[MAX_PAYLOAD + 1];
	int n = snprintf(texto, sizeof(texto), "P%d #%u %04X",
			 PLACA_ID, (unsigned)seq, uid);
	size_t i = 0;

	if (n < 0) {
		n = 0;
	}
	if (n > MAX_PAYLOAD) {
		n = MAX_PAYLOAD;
	}

	q[i++] = STX;
	q[i++] = (uint8_t)('0' + PLACA_ID);
#if MODO >= 3
	q[i++] = (uint8_t)n;
	size_t ini = i;
	memcpy(&q[i], texto, n);
	i += n;
	q[i] = crc8(&q[1], i - 1);   /* origem + tamanho + dados */
	i++;
	q[i++] = ETX;

#if TESTE_CORROMPER == 1
	if (seq % 2) {
		q[ini] ^= 0x01;          /* muda conteúdo, tamanho continua certo */
	}
#elif TESTE_CORROMPER == 2
	if (seq % 2) {
		memmove(&q[ini], &q[ini + 1], i - ini - 1);   /* some 1 byte */
		i--;
	}
#else
	ARG_UNUSED(ini);
#endif
#else
	memcpy(&q[i], texto, n);
	i += n;
	q[i++] = ETX;
#endif
	return i;
}

/* 0 = enviado, -1 = colisão, -2 = canal ocupado */
static int transmitir(const uint8_t *q, size_t n)
{
#if MODO >= 2 && !TESTE_COLISAO
	/* Ouvir antes de falar */
	if ((k_uptime_get_32() - ultimo_rx_ms) < CANAL_LIVRE_MS) {
		return -2;
	}
#endif

#if ECO_NO_BARRAMENTO
	k_msgq_purge(&rx_q);
#endif
	uint32_t contador_antes = rx_contador;

	for (size_t i = 0; i < n; i++) {
		uart2_putc(q[i]);
#if MODO >= 2 && ECO_NO_BARRAMENTO
		/* barramento: o eco tem que ser igual ao byte enviado */
		uint8_t eco;
		if (k_msgq_get(&rx_q, &eco, K_MSEC(ECO_TIMEOUT_MS)) != 0 || eco != q[i]) {
			return -1;
		}
#elif MODO >= 2
		/* jumpers: espera o byte sair de verdade e dá tempo de um byte
		 * da outra placa chegar. Se chegou algo enquanto transmito, a
		 * outra placa também está transmitindo -> colisão */
		while (!(UART2->S1 & UART_S1_TC_MASK)) {
		}
		k_busy_wait(300);
		if (rx_contador != contador_antes) {
			return -1;
		}
#endif
	}

#if MODO >= 2 && !ECO_NO_BARRAMENTO
	/* cobre o último byte: espera um pouco e confere de novo */
	k_busy_wait(2000);
	if (rx_contador != contador_antes) {
		return -1;
	}
#endif

#if ECO_NO_BARRAMENTO && MODO < 2
	k_msleep(5);
	k_msgq_purge(&rx_q);      /* descarta o eco da própria mensagem */
#endif
	ARG_UNUSED(contador_antes);
	return 0;
}

static uint32_t backoff(void)
{
	uint32_t x = k_cycle_get_32() ^ ((uint32_t)uid * 2654435761u);
	return BACKOFF_MIN_MS + (x % (BACKOFF_MAX_MS - BACKOFF_MIN_MS));
}

/* ------------------------------------------------------------------ */
/* Recepção (máquina de estados por byte)                               */
/* ------------------------------------------------------------------ */
typedef enum { P_STX, P_ORIGEM, P_TAM, P_DADOS, P_CRC, P_ETX } estado_rx_t;

static estado_rx_t est = P_STX;
static uint8_t rx_dados[MAX_PAYLOAD + 1];
static uint8_t rx_n, rx_tam, rx_origem, rx_crc;
static uint32_t ultimo_byte_ms;

static void rx_reset(void)
{
	est = P_STX;
	rx_n = 0;
}

static void quadro_ok(uint32_t agora)
{
	rx_dados[rx_n] = '\0';
	printk("[RX] OK de %c: \"%s\"\n", rx_origem, rx_dados);
	ate_ok = agora + LED_OK_MS;
	rx_reset();
}

static void quadro_erro(const char *motivo, uint32_t agora)
{
	printk("[RX] ERRO de integridade: %s\n", motivo);
	ate_erro = agora + LED_ERRO_MS;
	rx_reset();
}

static void rx_byte(uint8_t c, uint32_t agora)
{
	switch (est) {
	case P_STX:
		if (c == STX) {
			est = P_ORIGEM;
			rx_n = 0;
		}
		break;

	case P_ORIGEM:
		rx_origem = c;
		est = (MODO >= 3) ? P_TAM : P_DADOS;
		break;

	case P_TAM:
		if (c == 0 || c > MAX_PAYLOAD) {
			quadro_erro("tamanho invalido", agora);
		} else {
			rx_tam = c;
			est = P_DADOS;
		}
		break;

	case P_DADOS:
		if (MODO >= 3) {
			rx_dados[rx_n++] = c;
			if (rx_n == rx_tam) {
				est = P_CRC;
			}
		} else if (c == ETX) {
			quadro_ok(agora);
		} else if (c == STX) {
			est = P_ORIGEM;          /* quadro anterior cortado */
			rx_n = 0;
		} else if (rx_n < MAX_PAYLOAD) {
			rx_dados[rx_n++] = c;
		} else {
			rx_reset();
		}
		break;

	case P_CRC:
		rx_crc = c;
		est = P_ETX;
		break;

	case P_ETX: {
		if (c != ETX) {
			quadro_erro("ETX ausente (bytes a mais ou a menos)", agora);
			break;
		}
		uint8_t tmp[MAX_PAYLOAD + 2];
		tmp[0] = rx_origem;
		tmp[1] = rx_tam;
		memcpy(&tmp[2], rx_dados, rx_n);
		uint8_t calc = crc8(tmp, rx_n + 2);

		if (calc != rx_crc) {
			printk("[RX] CRC recebido %02X, calculado %02X\n", rx_crc, calc);
			quadro_erro("CRC nao confere (conteudo alterado)", agora);
		} else {
			quadro_ok(agora);
		}
		break;
	}
	}
}

/* ------------------------------------------------------------------ */
/* Sincronismo                                                          */
/* ------------------------------------------------------------------ */
static void avancar_vez(uint32_t agora)
{
	if (!sincronizado) {
		sincronizado = true;
		slot_atual = 0;                               /* primeiro toque: vez da placa 0 */
	} else {
		slot_atual = (slot_atual + 1) % NUM_PLACAS;   /* cada toque avança a vez */
	}

	slot_anterior = -1;               /* força o tratamento da troca no main */
	rx_reset();
	ate_sync = agora + LED_SYNC_MS;

	printk("[SYNC] vez da placa %d\n", slot_atual);
}

/* Anota que a placa 'origem' apertou o botão. Se for novidade, repassa
 * o aviso para a próxima placa. A decisão (avançar ou colisão) sai no
 * fim da janela, no main. */
static void registrar_sync(uint8_t origem, uint32_t agora)
{
	if (origens & BIT(origem)) {
		return;                       /* já sei dessa origem */
	}

	if (!janela_ativa) {
		janela_ativa = true;
		janela_fim = agora + COLISAO_JANELA_MS;
		origens = 0;
	}
	origens |= BIT(origem);

	uart2_putc(SYN);
	uart2_putc(SYN);
	uart2_putc((uint8_t)('0' + origem));

	printk("[SYNC] aviso da placa %d\n", origem);
}

static void fechar_janela(uint32_t agora)
{
	janela_ativa = false;

	if (__builtin_popcount(origens) >= 2) {
		ate_colisao = agora + LED_COLISAO_MS;
		printk("[SYNC] COLISAO de botoes (origens 0x%02X), vez nao muda\n",
		       origens);
	} else {
		avancar_vez(agora);
	}
	origens = 0;
}

static void processar_byte(uint8_t c, uint32_t agora)
{
	if (esperando_origem) {
		esperando_origem = false;
		syn_seguidos = 0;
		if (c >= '0' && c < (uint8_t)('0' + NUM_PLACAS) &&
		    (c - '0') != PLACA_ID) {   /* origem == eu: eco, ignora */
			registrar_sync((uint8_t)(c - '0'), agora);
		}
		return;
	}

	/* SYN SYN vale mesmo no meio de um quadro cortado */
	if (c == SYN) {
		if (++syn_seguidos >= 2) {
			syn_seguidos = 0;
			rx_reset();
			esperando_origem = true;
			return;
		}
	} else {
		syn_seguidos = 0;
	}

	if (sincronizado) {
		rx_byte(c, agora);
	}
}

/* ------------------------------------------------------------------ */
/* main                                                                 */
/* ------------------------------------------------------------------ */
void main(void)
{
	if (!device_is_ready(led_verde.port) ||
	    !device_is_ready(led_azul.port) || !device_is_ready(led_verm.port) ||
	    !device_is_ready(botao.port)) {
		printk("Erro: dispositivo nao pronto\n");
		return;
	}

	CONFIGURA(led_verde, GPIO_OUTPUT_INACTIVE);
	CONFIGURA(led_azul, GPIO_OUTPUT_INACTIVE);
	CONFIGURA(led_verm, GPIO_OUTPUT_INACTIVE);

	CONFIGURA(botao, GPIO_INPUT);
	gpio_pin_interrupt_configure(botao.port, botao.pin, GPIO_INT_EDGE_TO_ACTIVE);
	gpio_init_callback(&botao_cb, botao_isr, BIT(botao.pin));
	gpio_add_callback(botao.port, &botao_cb);

	/* garante pull-up interno + filtro no PTA12 (sem isso o dedo dispara) */
	PORTA->PCR[12] |= PORT_PCR_PE_MASK | PORT_PCR_PS_MASK | PORT_PCR_PFE_MASK;

	uid = (uint16_t)(SIM->UIDL ^ (SIM->UIDL >> 16));

	uart2_init(9600);

	printk("\n=== Aula12 | placa %d de %d | MODO %d | UID %04X%s ===\n",
	       PLACA_ID, NUM_PLACAS, MODO, uid,
	       TESTE_COLISAO ? " | TESTE_COLISAO" : "");
	printk("Encoste o jumper do D3 no GND para sincronizar...\n");

	uint32_t seq = 0, proximo_tx = 0;
	int tentativas = 0;

	while (1) {
		uint32_t agora = k_uptime_get_32();
		bool meu_slot = false;

		if (botao_pendente) {
			botao_pendente = false;
			/* só aceita se o D3 continuar no GND depois de 30 ms */
			k_msleep(30);
			if (gpio_pin_get(botao.port, botao.pin) == 1) {
				agora = k_uptime_get_32();
				printk("[BOTAO] D3 no GND\n");
				registrar_sync(PLACA_ID, agora);
			}
		}

		/* fim da janela: avança a vez ou acusa colisão */
		if (janela_ativa && !ainda(janela_fim, agora)) {
			fechar_janela(agora);
		}

		if (sincronizado) {
			int slot = slot_atual;
			meu_slot = (slot == PLACA_ID);

			if (slot != slot_anterior) {
				slot_anterior = slot;
				rx_reset();
				tentativas = 0;
				proximo_tx = agora;
				if (meu_slot) {
					printk("[SLOT %d] TRANSMISSAO\n", slot);
				} else {
					printk("[SLOT %d] recepcao\n", slot);
				}
			}

			if (meu_slot && (int32_t)(agora - proximo_tx) >= 0) {
				uint8_t q[MAX_PAYLOAD + 6];
				size_t n = montar_quadro(q, seq);
				int r = transmitir(q, n);

				agora = k_uptime_get_32();
				if (r == 0) {
					printk("[TX] quadro %u enviado (%u bytes)\n",
					       (unsigned)seq, (unsigned)n);
					seq++;
					tentativas = 0;
					proximo_tx = agora + TX_PERIODO_MS;
				} else {
					tentativas++;
					if (r == -1) {
						ate_colisao = agora + LED_COLISAO_MS;
						printk("[TX] COLISAO no quadro %u (tentativa %d)\n",
						       (unsigned)seq, tentativas);
					} else {
						ate_ocupado = agora + LED_OCUPADO_MS;
						printk("[TX] canal ocupado, quadro %u (tentativa %d)\n",
						       (unsigned)seq, tentativas);
					}
					if (tentativas >= MAX_TENTATIVAS) {
						printk("[TX] desistiu do quadro %u\n", (unsigned)seq);
						seq++;
						tentativas = 0;
						proximo_tx = agora + TX_PERIODO_MS;
					} else {
						proximo_tx = agora + backoff();
					}
				}
			}
		}

		/* recepção */
		uint8_t c;
		if (k_msgq_get(&rx_q, &c, K_MSEC(10)) == 0) {
			ultimo_byte_ms = k_uptime_get_32();
			processar_byte(c, ultimo_byte_ms);
		} else if (est != P_STX &&
			   (k_uptime_get_32() - ultimo_byte_ms) > INTERBYTE_TIMEOUT_MS) {
			if (MODO >= 3) {
				quadro_erro("quadro incompleto (timeout)", k_uptime_get_32());
			} else {
				rx_reset();
			}
		}

		atualizar_leds(meu_slot, k_uptime_get_32());
	}
}
