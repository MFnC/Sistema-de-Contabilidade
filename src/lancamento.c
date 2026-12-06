#include "lancamento.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void lancamento_iniciar(Lancamento *l) {
    memset(l, 0, sizeof *l);
}

void lancamento_liberar(Lancamento *l) {
    free(l->partidas);
    l->partidas = NULL;
    l->n_partidas = l->cap_partidas = 0;
}

bool lancamento_adicionar_partida(Lancamento *l, const char *conta, Natureza nat, Dinheiro valor) {
    if (strlen(conta) >= COD_MAX) return false;
    if (l->n_partidas == l->cap_partidas) {
        size_t nova = l->cap_partidas ? l->cap_partidas * 2 : 4;
        Partida *novo = realloc(l->partidas, nova * sizeof(Partida));
        if (novo == NULL) return false;
        l->partidas = novo;
        l->cap_partidas = nova;
    }
    Partida *p = &l->partidas[l->n_partidas++];
    strcpy(p->conta, conta);
    p->natureza = nat;
    p->valor = valor;
    return true;
}

bool lancamento_copiar(Lancamento *dst, const Lancamento *src) {
    *dst = *src;
    dst->partidas = NULL;
    dst->n_partidas = dst->cap_partidas = 0;
    if (src->n_partidas == 0) return true;
    dst->partidas = malloc(src->n_partidas * sizeof(Partida));
    if (dst->partidas == NULL) return false;
    memcpy(dst->partidas, src->partidas, src->n_partidas * sizeof(Partida));
    dst->n_partidas = dst->cap_partidas = src->n_partidas;
    return true;
}

Dinheiro lancamento_total(const Lancamento *l, Natureza nat) {
    Dinheiro t = 0;
    for (size_t i = 0; i < l->n_partidas; i++)
        if (l->partidas[i].natureza == nat) t += l->partidas[i].valor;
    return t;
}

static void erro_msg(char *erro, size_t n, const char *fmt, const char *arg) {
    if (erro != NULL && n > 0) snprintf(erro, n, fmt, arg);
}

bool lancamento_validar(const Lancamento *l, const PlanoContas *plano, char *erro, size_t n) {
    if (!data_valida(l->data.ano, l->data.mes, l->data.dia)) {
        erro_msg(erro, n, "%s", "data inválida");
        return false;
    }
    if ((l->atributos & ~ATR_TODOS) != 0) {
        erro_msg(erro, n, "%s", "atributos inválidos");
        return false;
    }
    if (l->descricao[0] == '\0') {
        erro_msg(erro, n, "%s", "descrição vazia");
        return false;
    }
    if (l->n_partidas < 2) {
        erro_msg(erro, n, "%s", "um lançamento precisa de pelo menos duas partidas");
        return false;
    }
    Dinheiro deb = 0, cred = 0;
    for (size_t i = 0; i < l->n_partidas; i++) {
        const Partida *p = &l->partidas[i];
        InfoConta info;
        if (p->valor <= 0) {
            erro_msg(erro, n, "valor da partida na conta %s deve ser positivo", p->conta);
            return false;
        }
        if (!plano_obter(plano, p->conta, &info)) {
            erro_msg(erro, n, "conta %s não existe", p->conta);
            return false;
        }
        Dinheiro *acum = (p->natureza == NATUREZA_DEBITO) ? &deb : &cred;
        if (*acum > INT64_MAX - p->valor) {
            erro_msg(erro, n, "%s", "valor total excessivo");
            return false;
        }
        *acum += p->valor;
    }
    if (deb != cred) {
        if (erro != NULL && n > 0) {
            char a[32], b[32];
            dinheiro_formatar(deb, a, sizeof a);
            dinheiro_formatar(cred, b, sizeof b);
            snprintf(erro, n, "lançamento não balanceia: débitos %s != créditos %s", a, b);
        }
        return false;
    }
    return true;
}
