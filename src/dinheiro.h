#ifndef DINHEIRO_H
#define DINHEIRO_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Dinheiro é sempre um inteiro de 64 bits em CENTAVOS (ver DECISOES.md).
 * Nunca usamos float/double: somas são exatas. */
typedef int64_t Dinheiro;

/* Lê "1234", "1234,5", "1234.56", "-10,00". Sem separador de milhar.
 * Retorna false para texto malformado. */
bool dinheiro_ler(const char *texto, Dinheiro *out);

/* Formata como "1.234,56" (com sinal '-' se negativo). */
void dinheiro_formatar(Dinheiro v, char *buf, size_t n);

#endif
