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

/* Guarda uma CÓPIA profunda de `l` (o chamador continua dono de `l`).
 * O razão se mantém SEMPRE em ordem cronológica; datas iguais ficam na ordem
 * em que foram inseridas. */
bool razao_inserir(Razao *r, const Lancamento *l);

/* Remove o lançamento `id`. A posse passa ao chamador via `removido`, que deve
 * ser liberado com lancamento_liberar(). Retorna false se o id não existe. */
bool razao_remover(Razao *r, unsigned long id, Lancamento *removido);

/* Troca o lançamento de mesmo id por uma cópia de `novo` (a data pode mudar,
 * então a posição cronológica é recalculada). O antigo vai para `antigo`.
 * Atômica: se faltar memória, nada muda. */
bool razao_substituir(Razao *r, const Lancamento *novo, Lancamento *antigo);

const Lancamento *razao_buscar(const Razao *r, unsigned long id);
size_t razao_tamanho(const Razao *r);

/* Visita os lançamentos em ordem cronológica; se o visitante devolver false, para. */
typedef bool (*RazaoVisitante)(const Lancamento *l, void *ctx);
void razao_percorrer(const Razao *r, RazaoVisitante visitar, void *ctx);

#endif
