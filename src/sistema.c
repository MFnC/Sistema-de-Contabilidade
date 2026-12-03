#include "sistema.h"

#include <stdio.h>
#include <stdlib.h>

struct Sistema {
    PlanoContas *plano;
    Razao *razao;
};

Sistema *sistema_criar(void) {
    Sistema *s = calloc(1, sizeof *s);
    if (s == NULL) return NULL;
    s->plano = plano_criar();
    s->razao = razao_criar();
    if (s->plano == NULL || s->razao == NULL) {
        sistema_destruir(s);
        return NULL;
    }
    return s;
}

void sistema_destruir(Sistema *s) {
    if (s == NULL) return;
    plano_destruir(s->plano);
    razao_destruir(s->razao);
    free(s);
}

const PlanoContas *sistema_plano(const Sistema *s) {
    return s->plano;
}

const Razao *sistema_razao(const Sistema *s) {
    return s->razao;
}

PlanoStatus sistema_criar_conta(Sistema *s, const char *codigo, const char *nome, TipoConta tipo) {
    return plano_adicionar(s->plano, codigo, nome, tipo);
}

/* Soma (sinal = +1) ou desfaz (sinal = -1) o efeito do lançamento nos saldos.
 * Só é chamada com lançamentos já validados, então as contas existem. */
static void aplicar(Sistema *s, const Lancamento *l, int sinal) {
    for (size_t i = 0; i < l->n_partidas; i++) {
        const Partida *p = &l->partidas[i];
        plano_movimentar(s->plano, p->conta, p->natureza, sinal * p->valor);
    }
}

bool sistema_registrar(Sistema *s, const Lancamento *l, char *erro, size_t n) {
    if (!lancamento_validar(l, s->plano, erro, n)) return false;

    Lancamento copia = *l; /* cópia rasa só para receber o id */
    copia.id = razao_gerar_id(s->razao);
    if (!razao_inserir(s->razao, &copia)) {
        if (erro != NULL && n > 0) snprintf(erro, n, "memória insuficiente");
        return false;
    }
    aplicar(s, &copia, +1);
    return true;
}
