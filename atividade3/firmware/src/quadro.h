/* ====================================================
 * Quadro (pacote) usado na verificacao de integridade:
 *
 *   | 0x7E | TAM | dados (TAM bytes) | CRC-8 |
 *
 * - 0x7E marca o inicio ("a mensagem comeca aqui")
 * - TAM diz quantos bytes de dados vem (1 a 32)
 * - CRC-8 (polinomio 0x07) e calculado sobre TAM + dados, entao
 *   um TAM corrompido tambem e detectado
 *
 * Este arquivo nao usa nada do Zephyr: roda na placa e no PC
 * (os testes estao em testes/test_quadro.c).
 * ==================================================== */
#ifndef QUADRO_H
#define QUADRO_H

#include <stdint.h>

#define QUADRO_FLAG       0x7E
#define QUADRO_MAX_DADOS  32
#define QUADRO_MAX_TOTAL  (QUADRO_MAX_DADOS + 3)   /* flag + tam + dados + crc */
#define QUADRO_TIMEOUT_MS 50    /* tempo maximo entre bytes do mesmo quadro */

/* Resultado de cada byte recebido */
#define RX_INCOMPLETO   0
#define RX_OK           1
#define RX_ERRO_TAM     2
#define RX_ERRO_CRC     3
#define RX_ERRO_TIMEOUT 4

/* Estado do receptor de quadros */
typedef struct {
    int etapa;                        /* 0 flag, 1 tam, 2 dados, 3 crc */
    uint8_t tam;
    uint8_t dados[QUADRO_MAX_DADOS + 1];   /* +1 para o '\0' */
    int n;                            /* dados recebidos ate agora */
    uint32_t t_ultimo;                /* hora do ultimo byte (ms) */
} Receptor;

uint8_t crc8(const uint8_t *dados, int n);

/* Monta o quadro do texto em saida. Devolve quantos bytes tem o quadro. */
int monta_quadro(const char *texto, uint8_t *saida);

void receptor_inicia(Receptor *r);

/* Entrega um byte recebido no instante agora_ms. Devolve RX_... */
int receptor_byte(Receptor *r, uint8_t b, uint32_t agora_ms);

/* Chamar de tempos em tempos: descarta quadro parado no meio. */
int receptor_timeout(Receptor *r, uint32_t agora_ms);

/* 1 se o receptor esta no meio de um quadro */
int receptor_ocupado(const Receptor *r);

const char *nome_resultado(int res);

#endif
