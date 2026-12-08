#ifndef CONFIG_AULA12_H
#define CONFIG_AULA12_H

#ifndef PLACA_ID
#define PLACA_ID 0             /* PRIMEIRA placa: 0  |  SEGUNDA placa: 1 */
#endif

#ifndef NUM_PLACAS
#define NUM_PLACAS 2
#endif

#ifndef MODO
#define MODO 3                 /* 1 = sync, 2 = +colisão, 3 = +integridade */
#endif

#ifndef TESTE_CORROMPER
#define TESTE_CORROMPER 0      /* 0 = normal, 1 = altera conteúdo, 2 = remove byte */
#endif

/* 1 = não ouve o canal antes de falar (só para demonstrar a colisão).
 * Gravar nas DUAS placas que vão transmitir no mesmo slot. */
#ifndef TESTE_COLISAO
#define TESTE_COLISAO 0
#endif

/* 0 = só jumpers (TX de uma no RX da próxima)
 * 1 = barramento com diodos (placa ouve o próprio eco) */
#ifndef ECO_NO_BARRAMENTO
#define ECO_NO_BARRAMENTO 0
#endif

#ifndef DESVIO_MS
#define DESVIO_MS 0
#endif

#define COLISAO_JANELA_MS    600   /* botões dentro dessa janela = colisão */

#define SLOT_MS              5000
#define TX_PERIODO_MS        1000
#define GUARDA_MS            300
#define CANAL_LIVRE_MS       15
#define ECO_TIMEOUT_MS       5
#define INTERBYTE_TIMEOUT_MS 30
#define MAX_TENTATIVAS       3
#define BACKOFF_MIN_MS       20
#define BACKOFF_MAX_MS       150
#define MAX_PAYLOAD          32
#define DEBOUNCE_MS          300
#define SYNC_IGNORA_MS       500

#define LED_OK_MS            200
#define LED_ERRO_MS          800
#define LED_COLISAO_MS       600
#define LED_SYNC_MS          300
#define LED_OCUPADO_MS       300

#endif
