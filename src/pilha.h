#ifndef PILHA_H
#define PILHA_H

#include <stdbool.h>
#include <stddef.h>

/* TAD opaco: pilha (LIFO) de ponteiros genéricos. A pilha é dona dos elementos:
 * ao destruir/limpar, chama `liberar` em cada um (se fornecida). */
typedef struct Pilha Pilha;

Pilha *pilha_criar(void (*liberar)(void *elemento));
void pilha_destruir(Pilha *p);
void pilha_limpar(Pilha *p);

bool pilha_empilhar(Pilha *p, void *elemento);
/* Retira e devolve o topo (a posse passa ao chamador); NULL se vazia. */
void *pilha_desempilhar(Pilha *p);
void *pilha_topo(const Pilha *p);
bool pilha_vazia(const Pilha *p);
size_t pilha_tamanho(const Pilha *p);

#endif
