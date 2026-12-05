#include "pilha.h"

#include <stdlib.h>

typedef struct NoPilha {
    void *elemento;
    struct NoPilha *abaixo;
} NoPilha;

struct Pilha {
    NoPilha *topo;
    size_t n;
    void (*liberar)(void *);
};

Pilha *pilha_criar(void (*liberar)(void *)) {
    Pilha *p = calloc(1, sizeof *p);
    if (p != NULL) p->liberar = liberar;
    return p;
}

void pilha_limpar(Pilha *p) {
    while (p->topo != NULL) {
        NoPilha *no = p->topo;
        p->topo = no->abaixo;
        if (p->liberar != NULL) p->liberar(no->elemento);
        free(no);
    }
    p->n = 0;
}

void pilha_destruir(Pilha *p) {
    if (p == NULL) return;
    pilha_limpar(p);
    free(p);
}

bool pilha_empilhar(Pilha *p, void *elemento) {
    NoPilha *no = malloc(sizeof *no);
    if (no == NULL) return false;
    no->elemento = elemento;
    no->abaixo = p->topo;
    p->topo = no;
    p->n++;
    return true;
}

void *pilha_desempilhar(Pilha *p) {
    if (p->topo == NULL) return NULL;
    NoPilha *no = p->topo;
    void *e = no->elemento;
    p->topo = no->abaixo;
    free(no);
    p->n--;
    return e;
}

void *pilha_topo(const Pilha *p) {
    return p->topo ? p->topo->elemento : NULL;
}

bool pilha_vazia(const Pilha *p) {
    return p->topo == NULL;
}

size_t pilha_tamanho(const Pilha *p) {
    return p->n;
}
