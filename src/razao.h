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

/* Próximo id que será gerado (para gravar em arquivo) e sua restauração ao carregar. */
unsigned long razao_proximo_id(const Razao *r);
void razao_restaurar_proximo_id(Razao *r, unsigned long proximo);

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

/* ---- Cursor (iterador) bidirecional ----
 * Permite navegar no tempo a partir de qualquer ponto: avançar e retroceder são
 * O(1), pois cada nó conhece seu anterior e seu próximo. O cursor fica inválido
 * se o lançamento onde ele está for removido: reposicione-o após alterações. */
typedef struct RazaoIter RazaoIter;

RazaoIter *razao_iter_criar(const Razao *r); /* começa no último lançamento */
void razao_iter_destruir(RazaoIter *it);
void razao_iter_atribuir(RazaoIter *destino, const RazaoIter *origem);

void razao_iter_ir_inicio(RazaoIter *it);
void razao_iter_ir_fim(RazaoIter *it);
/* Posiciona no primeiro lançamento com data >= `d`. Se todos forem anteriores,
 * fica no último e retorna false. */
bool razao_iter_ir_data(RazaoIter *it, Data d);

/* Lançamento sob o cursor, ou NULL se o razão está vazio. */
const Lancamento *razao_iter_atual(const RazaoIter *it);
/* Move o cursor; retorna false (sem mover) se não há vizinho nessa direção. */
bool razao_iter_proximo(RazaoIter *it);
bool razao_iter_anterior(RazaoIter *it);

#endif
