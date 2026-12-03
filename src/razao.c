#include "razao.h"

#include <stdlib.h>

/* Implementação da Fase 1: vetor dinâmico, em ordem de registro. */
struct Razao {
    Lancamento *v;
    size_t n;
    size_t cap;
    unsigned long prox_id;
};

Razao *razao_criar(void) {
    Razao *r = calloc(1, sizeof *r);
    if (r != NULL) r->prox_id = 1;
    return r;
}

void razao_destruir(Razao *r) {
    if (r == NULL) return;
    for (size_t i = 0; i < r->n; i++) lancamento_liberar(&r->v[i]);
    free(r->v);
    free(r);
}

unsigned long razao_gerar_id(Razao *r) {
    return r->prox_id++;
}

bool razao_inserir(Razao *r, const Lancamento *l) {
    if (r->n == r->cap) {
        size_t nova = r->cap ? r->cap * 2 : 16;
        Lancamento *novo = realloc(r->v, nova * sizeof(Lancamento));
        if (novo == NULL) return false;
        r->v = novo;
        r->cap = nova;
    }
    if (!lancamento_copiar(&r->v[r->n], l)) return false;
    r->n++;
    return true;
}

const Lancamento *razao_buscar(const Razao *r, unsigned long id) {
    for (size_t i = 0; i < r->n; i++)
        if (r->v[i].id == id) return &r->v[i];
    return NULL;
}

size_t razao_tamanho(const Razao *r) {
    return r->n;
}

void razao_percorrer(const Razao *r, RazaoVisitante visitar, void *ctx) {
    for (size_t i = 0; i < r->n; i++)
        if (!visitar(&r->v[i], ctx)) return;
}
