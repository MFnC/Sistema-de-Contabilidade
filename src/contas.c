#include "contas.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

/* ---------- utilidades independentes da estrutura ---------- */

const char *tipo_nome(TipoConta tipo) {
    static const char *nomes[NUM_TIPOS] = {"Ativo", "Passivo", "Receita", "Despesa",
                                           "Patrimônio líquido"};
    return (tipo >= 0 && tipo < NUM_TIPOS) ? nomes[tipo] : "?";
}

static bool igual_sem_caixa(const char *a, const char *b) {
    while (*a && *b) {
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) return false;
        a++;
        b++;
    }
    return *a == *b;
}

bool tipo_ler(const char *texto, TipoConta *out) {
    static const char *nomes[NUM_TIPOS] = {"ativo", "passivo", "receita", "despesa",
                                           "patrimonio"};
    if (texto == NULL) return false;
    if (texto[0] >= '1' && texto[0] <= '5' && texto[1] == '\0') {
        *out = (TipoConta)(texto[0] - '1');
        return true;
    }
    for (int i = 0; i < NUM_TIPOS; i++) {
        if (igual_sem_caixa(texto, nomes[i])) {
            *out = (TipoConta)i;
            return true;
        }
    }
    return false;
}

const char *plano_status_msg(PlanoStatus st) {
    switch (st) {
    case PLANO_OK: return "ok";
    case PLANO_CODIGO_INVALIDO: return "código inválido (use números separados por ponto, ex.: 1.1.2)";
    case PLANO_NOME_INVALIDO: return "nome vazio ou longo demais";
    case PLANO_DUPLICADO: return "já existe uma conta com esse código";
    case PLANO_PAI_INEXISTENTE: return "a conta pai não existe";
    case PLANO_TIPO_DIFERENTE_DO_PAI: return "o tipo deve ser o mesmo da conta pai";
    case PLANO_SEM_MEMORIA: return "memória insuficiente";
    }
    return "erro desconhecido";
}

Dinheiro conta_saldo_proprio(const InfoConta *c) {
    if (c->tipo == CONTA_ATIVO || c->tipo == CONTA_DESPESA) return c->debitos - c->creditos;
    return c->creditos - c->debitos;
}

/* ---------- implementação: vetor dinâmico ordenado por código ---------- */

struct PlanoContas {
    InfoConta *v;
    size_t n;
    size_t cap;
};

PlanoContas *plano_criar(void) {
    return calloc(1, sizeof(PlanoContas));
}

void plano_destruir(PlanoContas *p) {
    if (p == NULL) return;
    free(p->v);
    free(p);
}

size_t plano_tamanho(const PlanoContas *p) {
    return p->n;
}

/* Busca binária. Retorna a posição do código, ou onde ele deve ser inserido. */
static size_t buscar(const PlanoContas *p, const char *codigo, bool *achou) {
    size_t lo = 0, hi = p->n;
    while (lo < hi) {
        size_t meio = lo + (hi - lo) / 2;
        int c = codigo_comparar(p->v[meio].codigo, codigo);
        if (c == 0) {
            *achou = true;
            return meio;
        }
        if (c < 0) lo = meio + 1;
        else hi = meio;
    }
    *achou = false;
    return lo;
}

PlanoStatus plano_adicionar(PlanoContas *p, const char *codigo, const char *nome, TipoConta tipo) {
    if (!codigo_valido(codigo)) return PLANO_CODIGO_INVALIDO;
    if (nome == NULL || nome[0] == '\0' || strlen(nome) >= NOME_MAX) return PLANO_NOME_INVALIDO;

    bool achou;
    size_t pos = buscar(p, codigo, &achou);
    if (achou) return PLANO_DUPLICADO;

    char pai[COD_MAX];
    if (codigo_pai(codigo, pai, sizeof pai)) {
        bool achou_pai;
        size_t ip = buscar(p, pai, &achou_pai);
        if (!achou_pai) return PLANO_PAI_INEXISTENTE;
        if (p->v[ip].tipo != tipo) return PLANO_TIPO_DIFERENTE_DO_PAI;
    }

    if (p->n == p->cap) {
        size_t nova = p->cap ? p->cap * 2 : 8;
        InfoConta *novo = realloc(p->v, nova * sizeof(InfoConta));
        if (novo == NULL) return PLANO_SEM_MEMORIA;
        p->v = novo;
        p->cap = nova;
    }
    memmove(&p->v[pos + 1], &p->v[pos], (p->n - pos) * sizeof(InfoConta));
    InfoConta *c = &p->v[pos];
    memset(c, 0, sizeof *c);
    strcpy(c->codigo, codigo);
    strcpy(c->nome, nome);
    c->tipo = tipo;
    p->n++;
    return PLANO_OK;
}

bool plano_obter(const PlanoContas *p, const char *codigo, InfoConta *out) {
    if (!codigo_valido(codigo)) return false;
    bool achou;
    size_t i = buscar(p, codigo, &achou);
    if (!achou) return false;
    *out = p->v[i];
    return true;
}

bool plano_movimentar(PlanoContas *p, const char *codigo, Natureza nat, Dinheiro delta) {
    if (!codigo_valido(codigo)) return false;
    bool achou;
    size_t i = buscar(p, codigo, &achou);
    if (!achou) return false;
    if (nat == NATUREZA_DEBITO) p->v[i].debitos += delta;
    else p->v[i].creditos += delta;
    return true;
}

/* Como o vetor está em pré-ordem, os descendentes de v[i] são os elementos
 * contíguos logo após i. */
static Dinheiro saldo_da_posicao(const PlanoContas *p, size_t i) {
    Dinheiro s = conta_saldo_proprio(&p->v[i]);
    for (size_t j = i + 1; j < p->n && codigo_descendente(p->v[j].codigo, p->v[i].codigo); j++)
        s += conta_saldo_proprio(&p->v[j]);
    return s;
}

bool plano_saldo(const PlanoContas *p, const char *codigo, Dinheiro *out) {
    if (!codigo_valido(codigo)) return false;
    bool achou;
    size_t i = buscar(p, codigo, &achou);
    if (!achou) return false;
    *out = saldo_da_posicao(p, i);
    return true;
}

void plano_percorrer(const PlanoContas *p, PlanoVisitante visitar, void *ctx) {
    for (size_t i = 0; i < p->n; i++)
        visitar(&p->v[i], codigo_nivel(p->v[i].codigo), saldo_da_posicao(p, i), ctx);
}
