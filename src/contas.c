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

/* ---------- implementação (Fase 2): árvore filho-primeiro/irmão-seguinte ----------
 * Cada nó guarda uma conta, o último segmento do seu código e dois ponteiros:
 * `filho` (primeira subconta) e `irmao` (próxima conta do mesmo pai). Os filhos
 * de um nó ficam ordenados pelo segmento. A raiz é um nó virtual sem conta. */

typedef struct No {
    InfoConta info;
    long seg;
    struct No *filho;
    struct No *irmao;
} No;

struct PlanoContas {
    No raiz; /* virtual: só usa `filho` */
    size_t n;
};

PlanoContas *plano_criar(void) {
    return calloc(1, sizeof(PlanoContas));
}

static void destruir_filhos(No *pai) {
    No *f = pai->filho;
    while (f != NULL) {
        No *prox = f->irmao;
        destruir_filhos(f);
        free(f);
        f = prox;
    }
    pai->filho = NULL;
}

void plano_destruir(PlanoContas *p) {
    if (p == NULL) return;
    destruir_filhos(&p->raiz);
    free(p);
}

size_t plano_tamanho(const PlanoContas *p) {
    return p->n;
}

/* Desce pela árvore seguindo os segmentos do código. */
static No *achar_no(const PlanoContas *p, const char *codigo) {
    long seg[MAX_NIVEIS];
    int k = codigo_segmentos(codigo, seg, MAX_NIVEIS);
    if (k == 0) return NULL;
    No *atual = (No *)&p->raiz;
    for (int i = 0; i < k; i++) {
        No *f = atual->filho;
        while (f != NULL && f->seg < seg[i]) f = f->irmao;
        if (f == NULL || f->seg != seg[i]) return NULL;
        atual = f;
    }
    return atual;
}

PlanoStatus plano_adicionar(PlanoContas *p, const char *codigo, const char *nome, TipoConta tipo) {
    if (!codigo_valido(codigo)) return PLANO_CODIGO_INVALIDO;
    if (nome == NULL || nome[0] == '\0' || strlen(nome) >= NOME_MAX) return PLANO_NOME_INVALIDO;

    char pai_cod[COD_MAX];
    No *pai = &p->raiz;
    if (codigo_pai(codigo, pai_cod, sizeof pai_cod)) {
        pai = achar_no(p, pai_cod);
        if (pai == NULL) return PLANO_PAI_INEXISTENTE;
        if (pai->info.tipo != tipo) return PLANO_TIPO_DIFERENTE_DO_PAI;
    }

    long seg[MAX_NIVEIS];
    int k = codigo_segmentos(codigo, seg, MAX_NIVEIS);
    long meu = seg[k - 1];

    /* posição ordenada entre os irmãos */
    No **ligacao = &pai->filho;
    while (*ligacao != NULL && (*ligacao)->seg < meu) ligacao = &(*ligacao)->irmao;
    if (*ligacao != NULL && (*ligacao)->seg == meu) return PLANO_DUPLICADO;

    No *novo = calloc(1, sizeof *novo);
    if (novo == NULL) return PLANO_SEM_MEMORIA;
    strcpy(novo->info.codigo, codigo);
    strcpy(novo->info.nome, nome);
    novo->info.tipo = tipo;
    novo->seg = meu;
    novo->irmao = *ligacao;
    *ligacao = novo;
    p->n++;
    return PLANO_OK;
}

bool plano_obter(const PlanoContas *p, const char *codigo, InfoConta *out) {
    No *no = achar_no(p, codigo);
    if (no == NULL) return false;
    *out = no->info;
    return true;
}

bool plano_movimentar(PlanoContas *p, const char *codigo, Natureza nat, Dinheiro delta) {
    No *no = achar_no(p, codigo);
    if (no == NULL) return false;
    if (nat == NATUREZA_DEBITO) no->info.debitos += delta;
    else no->info.creditos += delta;
    return true;
}

/* RECURSIVO: saldo do nó = saldo próprio + soma recursiva dos saldos dos filhos,
 * em qualquer profundidade. */
static Dinheiro saldo_recursivo(const No *no) {
    Dinheiro total = conta_saldo_proprio(&no->info);
    for (const No *f = no->filho; f != NULL; f = f->irmao) total += saldo_recursivo(f);
    return total;
}

bool plano_saldo(const PlanoContas *p, const char *codigo, Dinheiro *out) {
    const No *no = achar_no(p, codigo);
    if (no == NULL) return false;
    *out = saldo_recursivo(no);
    return true;
}

/* RECURSIVO: pré-ordem (o nó, depois cada subárvore filha). */
static void percorrer_recursivo(const No *no, int nivel, PlanoVisitante visitar, void *ctx) {
    visitar(&no->info, nivel, saldo_recursivo(no), ctx);
    for (const No *f = no->filho; f != NULL; f = f->irmao)
        percorrer_recursivo(f, nivel + 1, visitar, ctx);
}

void plano_percorrer(const PlanoContas *p, PlanoVisitante visitar, void *ctx) {
    for (const No *f = p->raiz.filho; f != NULL; f = f->irmao)
        percorrer_recursivo(f, 1, visitar, ctx);
}
