#include "razao.h"

#include <stdlib.h>

/* Implementação da Fase 2: lista duplamente encadeada mantida em ordem de data.
 * Inserir um lançamento retroativo é só religar ponteiros: nenhum registro
 * existente é copiado ou deslocado. A busca da posição começa pela CAUDA, pois a
 * maioria dos lançamentos é recente (custo O(k), k = quantos têm data posterior). */

typedef struct No {
    Lancamento lanc;
    struct No *ant;
    struct No *prox;
} No;

struct Razao {
    No *cabeca;
    No *cauda;
    size_t n;
    unsigned long prox_id;
};

Razao *razao_criar(void) {
    Razao *r = calloc(1, sizeof *r);
    if (r != NULL) r->prox_id = 1;
    return r;
}

void razao_destruir(Razao *r) {
    if (r == NULL) return;
    No *no = r->cabeca;
    while (no != NULL) {
        No *prox = no->prox;
        lancamento_liberar(&no->lanc);
        free(no);
        no = prox;
    }
    free(r);
}

unsigned long razao_gerar_id(Razao *r) {
    return r->prox_id++;
}

unsigned long razao_proximo_id(const Razao *r) {
    return r->prox_id;
}

void razao_restaurar_proximo_id(Razao *r, unsigned long proximo) {
    r->prox_id = proximo;
}

size_t razao_tamanho(const Razao *r) {
    return r->n;
}

/* Liga `no` logo depois do último nó com data <= a sua. */
static void encadear(Razao *r, No *no) {
    No *p = r->cauda;
    while (p != NULL && data_comparar(p->lanc.data, no->lanc.data) > 0) p = p->ant;

    no->ant = p;
    no->prox = (p != NULL) ? p->prox : r->cabeca;
    if (no->prox != NULL) no->prox->ant = no;
    else r->cauda = no;
    if (p != NULL) p->prox = no;
    else r->cabeca = no;
    r->n++;
}

static void desencadear(Razao *r, No *no) {
    if (no->ant != NULL) no->ant->prox = no->prox;
    else r->cabeca = no->prox;
    if (no->prox != NULL) no->prox->ant = no->ant;
    else r->cauda = no->ant;
    no->ant = no->prox = NULL;
    r->n--;
}

static No *achar(const Razao *r, unsigned long id) {
    for (No *no = r->cauda; no != NULL; no = no->ant) /* recentes primeiro */
        if (no->lanc.id == id) return no;
    return NULL;
}

static No *novo_no(const Lancamento *l) {
    No *no = malloc(sizeof *no);
    if (no == NULL) return NULL;
    if (!lancamento_copiar(&no->lanc, l)) {
        free(no);
        return NULL;
    }
    return no;
}

bool razao_inserir(Razao *r, const Lancamento *l) {
    No *no = novo_no(l);
    if (no == NULL) return false;
    encadear(r, no);
    return true;
}

bool razao_remover(Razao *r, unsigned long id, Lancamento *removido) {
    No *no = achar(r, id);
    if (no == NULL) return false;
    desencadear(r, no);
    *removido = no->lanc; /* a posse das partidas passa ao chamador */
    free(no);
    return true;
}

bool razao_substituir(Razao *r, const Lancamento *novo, Lancamento *antigo) {
    No *velho = achar(r, novo->id);
    if (velho == NULL) return false;
    No *no = novo_no(novo); /* aloca ANTES de mexer em qualquer coisa */
    if (no == NULL) return false;
    desencadear(r, velho);
    *antigo = velho->lanc;
    free(velho);
    encadear(r, no);
    return true;
}

const Lancamento *razao_buscar(const Razao *r, unsigned long id) {
    No *no = achar(r, id);
    return no ? &no->lanc : NULL;
}

void razao_percorrer(const Razao *r, RazaoVisitante visitar, void *ctx) {
    for (const No *no = r->cabeca; no != NULL; no = no->prox)
        if (!visitar(&no->lanc, ctx)) return;
}

/* ---------- cursor ---------- */

struct RazaoIter {
    const Razao *razao;
    const No *atual;
};

RazaoIter *razao_iter_criar(const Razao *r) {
    RazaoIter *it = malloc(sizeof *it);
    if (it == NULL) return NULL;
    it->razao = r;
    it->atual = r->cauda;
    return it;
}

void razao_iter_destruir(RazaoIter *it) {
    free(it);
}

void razao_iter_atribuir(RazaoIter *destino, const RazaoIter *origem) {
    *destino = *origem;
}

void razao_iter_ir_inicio(RazaoIter *it) {
    it->atual = it->razao->cabeca;
}

void razao_iter_ir_fim(RazaoIter *it) {
    it->atual = it->razao->cauda;
}

bool razao_iter_ir_data(RazaoIter *it, Data d) {
    for (const No *no = it->razao->cabeca; no != NULL; no = no->prox) {
        if (data_comparar(no->lanc.data, d) >= 0) {
            it->atual = no;
            return true;
        }
    }
    it->atual = it->razao->cauda;
    return false;
}

const Lancamento *razao_iter_atual(const RazaoIter *it) {
    return it->atual ? &it->atual->lanc : NULL;
}

bool razao_iter_proximo(RazaoIter *it) {
    if (it->atual == NULL || it->atual->prox == NULL) return false;
    it->atual = it->atual->prox;
    return true;
}

bool razao_iter_anterior(RazaoIter *it) {
    if (it->atual == NULL || it->atual->ant == NULL) return false;
    it->atual = it->atual->ant;
    return true;
}
