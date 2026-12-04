#ifndef CODIGO_H
#define CODIGO_H

#include <stdbool.h>
#include <stddef.h>

/* Tamanho máximo (com '\0') de um código hierárquico como "1.1.2". */
#define COD_MAX 40
/* Com COD_MAX = 40 cabem no máximo 20 segmentos ("1.1.1....."). */
#define MAX_NIVEIS 20

/* Um código válido é uma sequência de inteiros positivos, sem zeros à esquerda,
 * separados por '.', ex.: "1", "1.1", "4.2.10". */
bool codigo_valido(const char *codigo);

/* Copia o código do pai ("1.1.2" -> "1.1"). Retorna false para código de
 * nível 1 (que não tem pai). */
bool codigo_pai(const char *codigo, char *pai, size_t n);

/* Compara segmento a segmento, numericamente: "1.2" < "1.10" < "2". */
int codigo_comparar(const char *a, const char *b);

/* Número de segmentos: "1" -> 1, "1.1.2" -> 3. */
int codigo_nivel(const char *codigo);

/* Verdadeiro se `codigo` é descendente ESTRITO de `ancestral`
 * ("1.1.2" é descendente de "1" e de "1.1", mas não de "1.1.2" nem de "1.10"). */
bool codigo_descendente(const char *codigo, const char *ancestral);

/* Converte o código em seus segmentos numéricos ("1.1.2" -> {1,1,2}).
 * Retorna a quantidade (0 se inválido). */
int codigo_segmentos(const char *codigo, long *segmentos, int max);

#endif
