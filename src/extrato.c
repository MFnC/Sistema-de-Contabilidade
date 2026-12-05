#include "extrato.h"

#include <stdlib.h>
#include <string.h>

struct Extrato {
    const Sistema *sistema;
    char conta[COD_MAX];
    TipoConta tipo;
    RazaoIter *it;  /* posição atual */
    RazaoIter *aux; /* cursor de busca (para não perder a posição se não achar) */
};

bool lancamento_toca_conta(const Lancamento *l, const char *conta) {
    for (size_t i = 0; i < l->n_partidas; i++) {
        const char *c = l->partidas[i].conta;
        if (strcmp(c, conta) == 0 || codigo_descendente(c, conta)) return true;
    }
    return false;
}

static bool casa(const Extrato *e, const Lancamento *l) {
    return l != NULL && lancamento_toca_conta(l, e->conta);
}

/* Se o cursor não está sobre um lançamento da conta, procura o mais próximo
 * (primeiro para frente; se não houver, para trás). */
static void ajustar(Extrato *e) {
    if (casa(e, razao_iter_atual(e->it))) return;
    razao_iter_atribuir(e->aux, e->it);
    while (razao_iter_proximo(e->aux))
        if (casa(e, razao_iter_atual(e->aux))) {
            razao_iter_atribuir(e->it, e->aux);
            return;
        }
    while (razao_iter_anterior(e->it))
        if (casa(e, razao_iter_atual(e->it))) return;
}

Extrato *extrato_abrir(const Sistema *s, const char *conta, bool usar_data, Data a_partir_de) {
    InfoConta info;
    if (!plano_obter(sistema_plano(s), conta, &info)) return NULL;
    Extrato *e = calloc(1, sizeof *e);
    if (e == NULL) return NULL;
    e->sistema = s;
    strcpy(e->conta, info.codigo);
    e->tipo = info.tipo;
    e->it = razao_iter_criar(sistema_razao(s));
    e->aux = razao_iter_criar(sistema_razao(s));
    if (e->it == NULL || e->aux == NULL) {
        extrato_fechar(e);
        return NULL;
    }
    if (usar_data) razao_iter_ir_data(e->it, a_partir_de);
    ajustar(e);
    return e;
}

void extrato_fechar(Extrato *e) {
    if (e == NULL) return;
    razao_iter_destruir(e->it);
    razao_iter_destruir(e->aux);
    free(e);
}

const Lancamento *extrato_atual(const Extrato *e) {
    const Lancamento *l = razao_iter_atual(e->it);
    return casa(e, l) ? l : NULL;
}

bool extrato_avancar(Extrato *e) {
    razao_iter_atribuir(e->aux, e->it);
    while (razao_iter_proximo(e->aux)) {
        if (casa(e, razao_iter_atual(e->aux))) {
            razao_iter_atribuir(e->it, e->aux);
            return true;
        }
    }
    return false;
}

bool extrato_retroceder(Extrato *e) {
    razao_iter_atribuir(e->aux, e->it);
    while (razao_iter_anterior(e->aux)) {
        if (casa(e, razao_iter_atual(e->aux))) {
            razao_iter_atribuir(e->it, e->aux);
            return true;
        }
    }
    return false;
}

void extrato_ir_inicio(Extrato *e) {
    razao_iter_ir_inicio(e->it);
    ajustar(e);
}

void extrato_ir_fim(Extrato *e) {
    razao_iter_ir_fim(e->it);
    ajustar(e);
}

Dinheiro extrato_efeito(const Extrato *e, const Lancamento *l) {
    bool devedora = (e->tipo == CONTA_ATIVO || e->tipo == CONTA_DESPESA);
    Dinheiro total = 0;
    for (size_t i = 0; i < l->n_partidas; i++) {
        const Partida *p = &l->partidas[i];
        if (strcmp(p->conta, e->conta) != 0 && !codigo_descendente(p->conta, e->conta)) continue;
        bool aumenta = devedora ? (p->natureza == NATUREZA_DEBITO) : (p->natureza == NATUREZA_CREDITO);
        total += aumenta ? p->valor : -p->valor;
    }
    return total;
}
