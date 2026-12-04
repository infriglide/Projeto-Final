#!/bin/sh
# compila e roda os testes do quadro no computador
gcc -Wall -o test_quadro test_quadro.c ../firmware/src/quadro.c && ./test_quadro
