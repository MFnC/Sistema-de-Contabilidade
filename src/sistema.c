#include "sistema.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pilha.h"

/* Comando = o que é preciso guardar para desfazer/refazer uma operação:
 *   INCLUIR: `depois` é o lançamento incluído
 *   REMOVER: `antes`  é o lançamento removido
 *   EDITAR : `antes` e `depois` são as duas versões (mesmo id)             */
typedef enum { CMD_INCLUIR, CMD_REMOVER, CMD_EDITAR } TipoCmd;

typedef struct {
    TipoCmd tipo;
    Lancamento antes;
    Lancamento depois;
} Comando;

struct Sistema {
    PlanoContas *plano;
    Razao *razao;
    Pilha *desfazer; /* última operação no topo */
    Pilha *refazer;
};

static void liberar_comando(void *p) {
    Comando *c = p;
    lancamento_liberar(&c->antes);
    lancamento_liberar(&c->depois);
    free(c);
}

static Comando *novo_comando(TipoCmd tipo) {
    Comando *c = calloc(1, sizeof *c);
    if (c != NULL) c->tipo = tipo;
    return c;
}

Sistema *sistema_criar(void) {
    Sistema *s = calloc(1, sizeof *s);
    if (s == NULL) return NULL;
    s->plano = plano_criar();
    s->razao = razao_criar();
    s->desfazer = pilha_criar(liberar_comando);
    s->refazer = pilha_criar(liberar_comando);
    if (s->plano == NULL || s->razao == NULL || s->desfazer == NULL || s->refazer == NULL) {
        sistema_destruir(s);
        return NULL;
    }
    return s;
}

void sistema_destruir(Sistema *s) {
    if (s == NULL) return;
    plano_destruir(s->plano);
    razao_destruir(s->razao);
    pilha_destruir(s->desfazer);
    pilha_destruir(s->refazer);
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

/* ---- operações "efetivas": mexem no razão e nos saldos, sem tocar no histórico ---- */

static bool incluir_efetivo(Sistema *s, const Lancamento *l) {
    if (!razao_inserir(s->razao, l)) return false;
    aplicar(s, l, +1);
    return true;
}

/* `removido` passa a pertencer ao chamador. */
static bool remover_efetivo(Sistema *s, unsigned long id, Lancamento *removido) {
    if (!razao_remover(s->razao, id, removido)) return false;
    aplicar(s, removido, -1);
    return true;
}

/* `antigo` passa a pertencer ao chamador. */
static bool substituir_efetivo(Sistema *s, const Lancamento *novo, Lancamento *antigo) {
    if (!razao_substituir(s->razao, novo, antigo)) return false;
    aplicar(s, antigo, -1);
    aplicar(s, novo, +1);
    return true;
}

static void msg(char *buf, size_t n, const char *texto) {
    if (buf != NULL && n > 0) snprintf(buf, n, "%s", texto);
}

/* Empilha o comando no histórico; qualquer operação nova invalida o "refazer".
 * Em caso de falha o chamador desfaz a operação e libera o comando. */
static bool registrar_historico(Sistema *s, Comando *c) {
    if (!pilha_empilhar(s->desfazer, c)) return false;
    pilha_limpar(s->refazer);
    return true;
}

bool sistema_registrar(Sistema *s, const Lancamento *l, char *erro, size_t n) {
    if (!lancamento_validar(l, s->plano, erro, n)) return false;

    Lancamento copia = *l; /* cópia rasa só para receber o id */
    copia.id = razao_gerar_id(s->razao);

    Comando *c = novo_comando(CMD_INCLUIR);
    if (c == NULL || !lancamento_copiar(&c->depois, &copia)) {
        if (c != NULL) liberar_comando(c);
        msg(erro, n, "memória insuficiente");
        return false;
    }
    if (!incluir_efetivo(s, &copia)) {
        liberar_comando(c);
        msg(erro, n, "memória insuficiente");
        return false;
    }
    if (!registrar_historico(s, c)) {
        Lancamento tmp;
        if (remover_efetivo(s, copia.id, &tmp)) lancamento_liberar(&tmp);
        liberar_comando(c);
        msg(erro, n, "memória insuficiente");
        return false;
    }
    return true;
}

bool sistema_remover(Sistema *s, unsigned long id, char *erro, size_t n) {
    if (razao_buscar(s->razao, id) == NULL) {
        if (erro != NULL && n > 0) snprintf(erro, n, "lançamento #%lu não existe", id);
        return false;
    }
    Comando *c = novo_comando(CMD_REMOVER);
    if (c == NULL) {
        msg(erro, n, "memória insuficiente");
        return false;
    }
    remover_efetivo(s, id, &c->antes);
    if (!registrar_historico(s, c)) {
        incluir_efetivo(s, &c->antes);
        liberar_comando(c);
        msg(erro, n, "memória insuficiente");
        return false;
    }
    return true;
}

bool sistema_editar(Sistema *s, unsigned long id, const Lancamento *novo, char *erro, size_t n) {
    if (razao_buscar(s->razao, id) == NULL) {
        if (erro != NULL && n > 0) snprintf(erro, n, "lançamento #%lu não existe", id);
        return false;
    }
    if (!lancamento_validar(novo, s->plano, erro, n)) return false;

    Lancamento nova_versao = *novo; /* cópia rasa para fixar o id */
    nova_versao.id = id;

    Comando *c = novo_comando(CMD_EDITAR);
    if (c == NULL || !lancamento_copiar(&c->depois, &nova_versao)) {
        if (c != NULL) liberar_comando(c);
        msg(erro, n, "memória insuficiente");
        return false;
    }
    if (!substituir_efetivo(s, &nova_versao, &c->antes)) {
        liberar_comando(c);
        msg(erro, n, "memória insuficiente");
        return false;
    }
    if (!registrar_historico(s, c)) {
        Lancamento descartado;
        if (substituir_efetivo(s, &c->antes, &descartado)) lancamento_liberar(&descartado);
        liberar_comando(c);
        msg(erro, n, "memória insuficiente");
        return false;
    }
    return true;
}

/* ---- desfazer / refazer ---- */

static void descrever(const Comando *c, bool desfazendo, char *buf, size_t n) {
    static const char *nomes[] = {"inclusão", "remoção", "edição"};
    unsigned long id = (c->tipo == CMD_REMOVER) ? c->antes.id : c->depois.id;
    if (buf != NULL && n > 0)
        snprintf(buf, n, "%s %s do lançamento #%lu", desfazendo ? "Desfeita a" : "Refeita a",
                 nomes[c->tipo], id);
}

/* Aplica o inverso (desfazendo=true) ou o próprio efeito do comando. */
static bool executar(Sistema *s, const Comando *c, bool desfazendo) {
    Lancamento tmp;
    bool ok;
    switch (c->tipo) {
    case CMD_INCLUIR:
        if (desfazendo) {
            ok = remover_efetivo(s, c->depois.id, &tmp);
            if (ok) lancamento_liberar(&tmp);
            return ok;
        }
        return incluir_efetivo(s, &c->depois);
    case CMD_REMOVER:
        if (desfazendo) return incluir_efetivo(s, &c->antes);
        ok = remover_efetivo(s, c->antes.id, &tmp);
        if (ok) lancamento_liberar(&tmp);
        return ok;
    case CMD_EDITAR:
        ok = substituir_efetivo(s, desfazendo ? &c->antes : &c->depois, &tmp);
        if (ok) lancamento_liberar(&tmp);
        return ok;
    }
    return false;
}

static bool mover_comando(Sistema *s, Pilha *origem, Pilha *destino, bool desfazendo, char *descricao,
                          size_t n) {
    Comando *c = pilha_desempilhar(origem);
    if (c == NULL) {
        msg(descricao, n, desfazendo ? "Nada para desfazer." : "Nada para refazer.");
        return false;
    }
    if (!executar(s, c, desfazendo)) {
        pilha_empilhar(origem, c); /* não conseguiu: o comando continua onde estava */
        msg(descricao, n, "Não foi possível executar a operação (memória insuficiente).");
        return false;
    }
    descrever(c, desfazendo, descricao, n);
    if (!pilha_empilhar(destino, c)) liberar_comando(c); /* só perde a possibilidade de inverter de volta */
    return true;
}

bool sistema_desfazer(Sistema *s, char *descricao, size_t n) {
    return mover_comando(s, s->desfazer, s->refazer, true, descricao, n);
}

bool sistema_refazer(Sistema *s, char *descricao, size_t n) {
    return mover_comando(s, s->refazer, s->desfazer, false, descricao, n);
}
