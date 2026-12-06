#include "agenda.h"

#include <stdlib.h>

/* Implementação: heap binário de mínimo em vetor dinâmico.
 * Chave = (data de vencimento, número de sequência). O número de sequência
 * garante a ordem FIFO entre vencimentos iguais. */

typedef struct {
    unsigned long seq;
    Lancamento lanc;
} Entrada;

struct Agenda {
    Entrada *v;
    size_t n;
    size_t cap;
    unsigned long prox_seq;
};

/* <0 se `a` deve sair antes de `b`. */
static int comparar(const Entrada *a, const Entrada *b) {
    int c = data_comparar(a->lanc.data, b->lanc.data);
    if (c != 0) return c;
    return (a->seq < b->seq) ? -1 : (a->seq > b->seq);
}

Agenda *agenda_criar(void) {
    return calloc(1, sizeof(Agenda));
}

void agenda_destruir(Agenda *a) {
    if (a == NULL) return;
    for (size_t i = 0; i < a->n; i++) lancamento_liberar(&a->v[i].lanc);
    free(a->v);
    free(a);
}

size_t agenda_tamanho(const Agenda *a) {
    return a->n;
}

bool agenda_vazia(const Agenda *a) {
    return a->n == 0;
}

static void trocar(Entrada *x, Entrada *y) {
    Entrada t = *x;
    *x = *y;
    *y = t;
}

static void subir(Agenda *a, size_t i) {
    while (i > 0) {
        size_t pai = (i - 1) / 2;
        if (comparar(&a->v[i], &a->v[pai]) >= 0) break;
        trocar(&a->v[i], &a->v[pai]);
        i = pai;
    }
}

static void descer(Agenda *a, size_t i) {
    for (;;) {
        size_t esq = 2 * i + 1, dir = esq + 1, menor = i;
        if (esq < a->n && comparar(&a->v[esq], &a->v[menor]) < 0) menor = esq;
        if (dir < a->n && comparar(&a->v[dir], &a->v[menor]) < 0) menor = dir;
        if (menor == i) return;
        trocar(&a->v[i], &a->v[menor]);
        i = menor;
    }
}

bool agenda_inserir(Agenda *a, const Lancamento *l) {
    if (a->n == a->cap) {
        size_t nova = a->cap ? a->cap * 2 : 16;
        Entrada *novo = realloc(a->v, nova * sizeof(Entrada));
        if (novo == NULL) return false;
        a->v = novo;
        a->cap = nova;
    }
    Entrada *e = &a->v[a->n];
    if (!lancamento_copiar(&e->lanc, l)) return false;
    e->seq = a->prox_seq++;
    a->n++;
    subir(a, a->n - 1);
    return true;
}

const Lancamento *agenda_primeiro(const Agenda *a) {
    return a->n ? &a->v[0].lanc : NULL;
}

bool agenda_retirar(Agenda *a, Lancamento *saida) {
    if (a->n == 0) return false;
    *saida = a->v[0].lanc;
    a->n--;
    if (a->n > 0) {
        a->v[0] = a->v[a->n];
        descer(a, 0);
    }
    return true;
}

static int comparar_ponteiros(const void *x, const void *y) {
    return comparar(*(const Entrada *const *)x, *(const Entrada *const *)y);
}

void agenda_percorrer(const Agenda *a, AgendaVisitante visitar, void *ctx) {
    if (a->n == 0) return;
    const Entrada **ordem = malloc(a->n * sizeof *ordem);
    if (ordem == NULL) return;
    for (size_t i = 0; i < a->n; i++) ordem[i] = &a->v[i];
    qsort(ordem, a->n, sizeof *ordem, comparar_ponteiros);
    for (size_t i = 0; i < a->n; i++)
        if (!visitar(&ordem[i]->lanc, ctx)) break;
    free(ordem);
}
