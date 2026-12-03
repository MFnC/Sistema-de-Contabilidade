#ifndef RAZAO_H
#define RAZAO_H

#include <stdbool.h>
#include <stddef.h>

#include "lancamento.h"

/* TAD opaco: coleção de lançamentos registrados. */
typedef struct Razao Razao;

Razao *razao_criar(void);
void razao_destruir(Razao *r);

/* Gera um identificador único e crescente para um novo lançamento. */
unsigned long razao_gerar_id(Razao *r);

/* Guarda uma CÓPIA profunda de `l` (o chamador continua dono de `l`). */
bool razao_inserir(Razao *r, const Lancamento *l);

const Lancamento *razao_buscar(const Razao *r, unsigned long id);
size_t razao_tamanho(const Razao *r);

/* Visita os lançamentos em ordem; se o visitante devolver false, para. */
typedef bool (*RazaoVisitante)(const Lancamento *l, void *ctx);
void razao_percorrer(const Razao *r, RazaoVisitante visitar, void *ctx);

#endif
