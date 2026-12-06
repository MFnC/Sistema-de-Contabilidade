#ifndef LANCAMENTO_H
#define LANCAMENTO_H

#include <stdbool.h>
#include <stddef.h>

#include "atributos.h"
#include "contas.h"
#include "data.h"
#include "dinheiro.h"

#define DESC_MAX 128

typedef struct {
    char conta[COD_MAX];
    Natureza natureza;
    Dinheiro valor; /* sempre > 0; o sentido vem da natureza */
} Partida;

/* Um lançamento não sabe quantas partidas terá: o vetor cresce sob demanda. */
typedef struct {
    unsigned long id;
    Data data;
    char descricao[DESC_MAX];
    Atributos atributos; /* máscara de bits: ver atributos.h */
    Partida *partidas;
    size_t n_partidas;
    size_t cap_partidas;
} Lancamento;

void lancamento_iniciar(Lancamento *l);
void lancamento_liberar(Lancamento *l);
bool lancamento_adicionar_partida(Lancamento *l, const char *conta, Natureza nat, Dinheiro valor);
/* Cópia profunda (as partidas também são duplicadas). */
bool lancamento_copiar(Lancamento *dst, const Lancamento *src);

Dinheiro lancamento_total(const Lancamento *l, Natureza nat);

/* Valida: descrição, ao menos 2 partidas, valores > 0, contas existentes e
 * soma dos débitos == soma dos créditos. Em caso de erro escreve a causa em `erro`. */
bool lancamento_validar(const Lancamento *l, const PlanoContas *plano, char *erro, size_t n);

#endif
