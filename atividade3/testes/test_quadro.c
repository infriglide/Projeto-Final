/* Testes do quadro (integridade) no computador, sem placa.
 * Rodar:  cd testes && ./roda_testes.sh
 * (escritos antes de implementar o quadro.c, como pede o TDD) */
#include <stdio.h>
#include <string.h>
#include "../firmware/src/quadro.h"

static int falhas = 0, total = 0;

static void confere(int ok, const char *nome)
{
    total++;
    if (ok) {
        printf("  ok    %s\n", nome);
    } else {
        printf("  FALHA %s\n", nome);
        falhas++;
    }
}

/* entrega n bytes ao receptor, 1 ms entre eles; devolve o ultimo resultado
 * diferente de INCOMPLETO (ou INCOMPLETO se nao houve) */
static int entrega(Receptor *r, const uint8_t *b, int n, uint32_t *t)
{
    int ultimo = RX_INCOMPLETO;
    for (int i = 0; i < n; i++) {
        int res = receptor_byte(r, b[i], (*t)++);
        if (res != RX_INCOMPLETO) {
            ultimo = res;
        }
    }
    return ultimo;
}

int main(void)
{
    uint8_t q[QUADRO_MAX_TOTAL];
    Receptor r;
    uint32_t t = 1000;
    int n;

    printf("Testes do quadro | 0x7E | TAM | dados | CRC-8 |\n");

    /* Q1: CRC-8 do texto padrao "123456789" (valor de referencia 0xF4) */
    confere(crc8((const uint8_t *)"123456789", 9) == 0xF4, "Q1 crc8 de referencia = 0xF4");

    /* Q2: formato do quadro */
    n = monta_quadro("CASA 1", q);
    confere(n == 9 && q[0] == 0x7E && q[1] == 6 && memcmp(&q[2], "CASA 1", 6) == 0,
            "Q2 monta_quadro: 7E 06 'CASA 1' CRC");

    /* Q3: quadro valido e aceito e o texto chega certo */
    receptor_inicia(&r);
    confere(entrega(&r, q, n, &t) == RX_OK && strcmp((char *)r.dados, "CASA 1") == 0,
            "Q3 quadro valido aceito");

    /* Q4: CASA vira KASA (1 bit trocado): mesmo tamanho, CRC pega */
    n = monta_quadro("CASA 1", q);
    q[2] ^= 0x08;                                    /* 'C' (0x43) -> 'K' (0x4B) */
    receptor_inicia(&r);
    confere(entrega(&r, q, n, &t) == RX_ERRO_CRC, "Q4 CASA->KASA detectado pelo CRC");

    /* Q5: TAM invalido (0 e 40) */
    uint8_t zero[] = {0x7E, 0};
    uint8_t grande[] = {0x7E, 40};
    receptor_inicia(&r);
    confere(entrega(&r, zero, 2, &t) == RX_ERRO_TAM, "Q5a TAM = 0 rejeitado");
    confere(entrega(&r, grande, 2, &t) == RX_ERRO_TAM, "Q5b TAM = 40 rejeitado");

    /* Q6: TAM corrompido (6 -> 5): o CRC cobre o TAM, entao e detectado */
    n = monta_quadro("CASA 1", q);
    q[1] = 5;
    receptor_inicia(&r);
    confere(entrega(&r, q, n, &t) != RX_OK, "Q6 TAM corrompido nao e aceito");

    /* Q7: quadro truncado: timeout descarta, e o proximo quadro e aceito */
    n = monta_quadro("CASA 2", q);
    receptor_inicia(&r);
    entrega(&r, q, 5, &t);                           /* so 5 de 9 bytes */
    t += 100;                                        /* 100 ms de silencio */
    confere(receptor_timeout(&r, t) == RX_ERRO_TIMEOUT, "Q7a truncado descartado por timeout");
    confere(entrega(&r, q, n, &t) == RX_OK, "Q7b quadro seguinte aceito");

    /* Q8: lixo antes do 0x7E e ignorado */
    uint8_t lixo[] = {0x11, 0x22, 0x33};
    receptor_inicia(&r);
    entrega(&r, lixo, 3, &t);
    n = monta_quadro("CASA 3", q);
    confere(entrega(&r, q, n, &t) == RX_OK, "Q8 lixo antes do flag ignorado");

    /* Q9: dois quadros seguidos */
    receptor_inicia(&r);
    n = monta_quadro("CASA 4", q);
    int a = entrega(&r, q, n, &t);
    n = monta_quadro("CASA 5", q);
    int b = entrega(&r, q, n, &t);
    confere(a == RX_OK && b == RX_OK && strcmp((char *)r.dados, "CASA 5") == 0,
            "Q9 dois quadros seguidos");

    /* Q10: so o tamanho nao bastaria: CASA e KASA tem o mesmo TAM */
    confere(strlen("CASA 1") == strlen("KASA 1"), "Q10 CASA e KASA tem o mesmo tamanho");

    printf("\n%d de %d testes passaram\n", total - falhas, total);
    return falhas == 0 ? 0 : 1;
}
