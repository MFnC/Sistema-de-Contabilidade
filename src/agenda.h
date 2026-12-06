#ifndef AGENDA_H
#define AGENDA_H

#include <stdbool.h>
#include <stddef.h>

#include "lancamento.h"

/* TAD opaco: fila de prioridade de lançamentos agendados.
 * Prioridade = data de vencimento (a do próprio lançamento); em caso de empate,
 * vale a ordem de agendamento (FIFO). */
typedef struct Agenda Agenda;

Agenda *agenda_criar(void);
void agenda_destruir(Agenda *a);

/* Guarda uma cópia profunda de `l`. */
bool agenda_inserir(Agenda *a, const Lancamento *l);

size_t agenda_tamanho(const Agenda *a);
bool agenda_vazia(const Agenda *a);

/* Lançamento com o vencimento mais próximo (sem retirar), ou NULL se vazia. */
const Lancamento *agenda_primeiro(const Agenda *a);

/* Retira o mais próximo do vencimento; a posse vai para `saida`
 * (liberar com lancamento_liberar). Retorna false se vazia. */
bool agenda_retirar(Agenda *a, Lancamento *saida);

/* Visita todos os agendados em ordem de vencimento (não altera a agenda). */
typedef bool (*AgendaVisitante)(const Lancamento *l, void *ctx);
void agenda_percorrer(const Agenda *a, AgendaVisitante visitar, void *ctx);

#endif
