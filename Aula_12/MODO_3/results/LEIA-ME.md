# Evidencias - Aula12, MODO 3 (verificacao de integridade)

Ingrid Beatriz Araujo de Oliveira - 14579120. FRDM-KL25Z, Zephyr, PlatformIO.
Placas: 0 = UID 68D6, 1 = UID 7F1D, 2 = UID 6861.

| Pasta | Conteudo | Resultado |
|---|---|---|
| 00_codigo | main.c e config.h usados | - |
| CT1_quadro_normal | prints e video: placa 0 -> placa 1 e placa 1 -> placa 2, so [RX] OK | Aprovado |
| CT2_conteudo_alterado | logs: OK nos pares, "CRC nao confere" nos impares, tamanho igual | Aprovado |
| CT3_caractere_removido | tentativa (firmware nao gravado) e instrucoes | Pendente |
| CT4_colisao_botoes | print MODO 3 (origens 0x03) e log MODO 2 com 3 placas (0x06, 0x07) | Aprovado |
| Colisao_real_quadro6 | quadro cortado rejeitado por timeout e retransmissao aceita | Evidencia extra |
| Outros_registros | prints auxiliares (reset da placa 0, config "de 2", MODO 1 da atividade anterior) | - |
