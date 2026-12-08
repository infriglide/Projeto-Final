# MODO 3 – Verificação de integridade

## Quadro

```
STX | origem | tamanho | dados[tamanho] | CRC-8 | ETX
```

- `tamanho`: número de caracteres de dados (máximo 32).
- `CRC-8` (polinômio 0x07): calculado sobre origem, tamanho e dados.
- Timeout de 30 ms entre bytes: quadro incompleto é descartado.

O receptor aceita o quadro só se o tamanho, o CRC e o ETX conferirem e nenhum byte
atrasar. Senão, registra `[RX] ERRO de integridade` e acende o LED magenta.

## Tamanho x conteúdo

A verificação de tamanho detecta bytes perdidos ou a mais, mas não um caractere trocado
por outro, porque a contagem continua igual. Por isso o MODO 3 usa também o CRC.
O teste com `TESTE_CORROMPER = 1` mostra isso: o tamanho chega certo e só o CRC acusa o erro.

## Diagrama de estados (versão 3)

Código D2 no relatório (gerar em https://play.d2lang.com/).

![Diagrama de estados](diagrama_v3.png)

## Montagem dos testes

- Três placas em anel, GND comum, `NUM_PLACAS 2`.
- Placa 1 (UID 7F1D) transmite e é regravada em cada caso.
- Placa 2 (UID 6861) recebe: é onde se leem os resultados.
- Placa 0 (UID 68D6) participa do sincronismo.
- Para passar a vez à placa 1: encostar o D3 no GND duas vezes, com 2 s entre os toques.

## Testes e resultados

| Caso | Ambiente da placa 1 | Esperado na placa 2 | Resultado |
|---|---|---|---|
| CT1, normal | `placa1` | Só `[RX] OK`, pulso azul | Aprovado |
| CT2, conteúdo alterado | `placa1_corrompe_conteudo` | Alterna OK e `CRC nao confere` (magenta) | Aprovado |
| CT3, caractere removido | `placa1_corrompe_tamanho` | Alterna OK e `quadro incompleto` ou `CRC nao confere` | Pendente |
| CT4, colisão de botões | qualquer | Vermelho, `COLISAO de botoes (origens 0x03)`, vez não muda | Aprovado |

Exemplo do CT2 na placa 2:

```
[RX] OK de 1: "P1 #0 7F1D"
[RX] CRC recebido A2, calculado CA
[RX] ERRO de integridade: CRC nao confere (conteudo alterado)
[RX] OK de 1: "P1 #2 7F1D"
```

## Colisão real

Um toque no botão cortou o quadro 6 da placa 0. A placa 0 registrou
`[TX] COLISAO no quadro 6 (tentativa 1)` e retransmitiu. A placa 1 rejeitou o quadro cortado
(`quadro incompleto (timeout)`) e aceitou a retransmissão (`OK de 0: "P0 #6 68D6"`).

**Limitação:** um quadro perdido inteiro, sem nenhum byte chegar, não gera erro no receptor.

## Evidências

Estão em /results

Video do teste CT1 PLACA 0:
https://drive.google.com/file/d/1W3pgalTM3pe8kXsMrBTcIIvFNUmrsAQs/view?usp=drive_link


VÍdeo do teste CT3 Caractere removido:
https://drive.google.com/file/d/1t9DBETtiSPFNUYWCGRu63_X76EoRTaK_/view?usp=drive_link

Vídeo CT3 Caractere removido:
https://drive.google.com/file/d/1Pg-zFUB3alTmKrTetpkoiX8pDL9IWtRi/view?usp=drive_link






