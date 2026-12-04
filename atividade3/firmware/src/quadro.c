#include "quadro.h"

/* CRC-8, polinomio x^8 + x^2 + x + 1 (0x07), valor inicial 0.
 * E a divisao modulo 2 do livro (Forouzan, Fig. 5.13) feita bit a bit. */
uint8_t crc8(const uint8_t *dados, int n)
{
    uint8_t crc = 0;
    for (int i = 0; i < n; i++) {
        crc ^= dados[i];
        for (int b = 0; b < 8; b++) {
            if (crc & 0x80) {
                crc = (crc << 1) ^ 0x07;
            } else {
                crc = crc << 1;
            }
        }
    }
    return crc;
}

int monta_quadro(const char *texto, uint8_t *saida)
{
    int tam = 0;
    while (texto[tam] != '\0' && tam < QUADRO_MAX_DADOS) {
        saida[2 + tam] = (uint8_t)texto[tam];
        tam++;
    }
    saida[0] = QUADRO_FLAG;
    saida[1] = (uint8_t)tam;
    saida[2 + tam] = crc8(&saida[1], tam + 1);   /* CRC de TAM + dados */
    return tam + 3;
}

void receptor_inicia(Receptor *r)
{
    r->etapa = 0;
    r->tam = 0;
    r->n = 0;
    r->t_ultimo = 0;
}

int receptor_ocupado(const Receptor *r)
{
    return r->etapa != 0;
}

int receptor_byte(Receptor *r, uint8_t b, uint32_t agora_ms)
{
    /* quadro parado no meio ha muito tempo: comeca de novo */
    if (r->etapa != 0 && agora_ms - r->t_ultimo > QUADRO_TIMEOUT_MS) {
        r->etapa = 0;
    }
    r->t_ultimo = agora_ms;

    switch (r->etapa) {
    case 0:                                 /* esperando o 0x7E */
        if (b == QUADRO_FLAG) {
            r->etapa = 1;
        }
        return RX_INCOMPLETO;               /* lixo antes do flag e ignorado */

    case 1:                                 /* TAM */
        if (b == 0 || b > QUADRO_MAX_DADOS) {
            r->etapa = 0;
            return RX_ERRO_TAM;
        }
        r->tam = b;
        r->n = 0;
        r->etapa = 2;
        return RX_INCOMPLETO;

    case 2:                                 /* dados */
        r->dados[r->n++] = b;
        if (r->n == r->tam) {
            r->etapa = 3;
        }
        return RX_INCOMPLETO;

    default: {                              /* CRC */
        uint8_t conta[QUADRO_MAX_DADOS + 1];
        conta[0] = r->tam;
        for (int i = 0; i < r->tam; i++) {
            conta[1 + i] = r->dados[i];
        }
        r->etapa = 0;
        r->dados[r->tam] = '\0';            /* para imprimir como texto */
        if (crc8(conta, r->tam + 1) != b) {
            return RX_ERRO_CRC;
        }
        return RX_OK;
    }
    }
}

int receptor_timeout(Receptor *r, uint32_t agora_ms)
{
    if (r->etapa != 0 && agora_ms - r->t_ultimo > QUADRO_TIMEOUT_MS) {
        r->etapa = 0;
        return RX_ERRO_TIMEOUT;
    }
    return RX_INCOMPLETO;
}

const char *nome_resultado(int res)
{
    switch (res) {
    case RX_OK:           return "OK";
    case RX_ERRO_TAM:     return "ERRO_TAM";
    case RX_ERRO_CRC:     return "ERRO_CRC";
    case RX_ERRO_TIMEOUT: return "ERRO_TIMEOUT";
    }
    return "INCOMPLETO";
}
