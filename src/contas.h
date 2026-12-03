#ifndef CONTAS_H
#define CONTAS_H

#include <stdbool.h>
#include <stddef.h>

#include "codigo.h"
#include "dinheiro.h"

#define NOME_MAX 64

typedef enum {
    CONTA_ATIVO,
    CONTA_PASSIVO,
    CONTA_RECEITA,
    CONTA_DESPESA,
    CONTA_PATRIMONIO
} TipoConta;

#define NUM_TIPOS 5

typedef enum { NATUREZA_DEBITO, NATUREZA_CREDITO } Natureza;

/* Cópia "somente leitura" dos dados de uma conta (o TAD não expõe seus nós). */
typedef struct {
    char codigo[COD_MAX];
    char nome[NOME_MAX];
    TipoConta tipo;
    Dinheiro debitos;  /* total debitado nesta conta (sem subcontas) */
    Dinheiro creditos; /* total creditado nesta conta (sem subcontas) */
} InfoConta;

typedef enum {
    PLANO_OK,
    PLANO_CODIGO_INVALIDO,
    PLANO_NOME_INVALIDO,
    PLANO_DUPLICADO,
    PLANO_PAI_INEXISTENTE,
    PLANO_TIPO_DIFERENTE_DO_PAI,
    PLANO_SEM_MEMORIA
} PlanoStatus;

const char *tipo_nome(TipoConta tipo);
/* Aceita "1".."5" ou o nome (ativo, passivo, receita, despesa, patrimonio). */
bool tipo_ler(const char *texto, TipoConta *out);
const char *plano_status_msg(PlanoStatus st);

/* Saldo "natural" da conta (só dela): débitos - créditos para ativo/despesa,
 * créditos - débitos para passivo/receita/patrimônio líquido. */
Dinheiro conta_saldo_proprio(const InfoConta *c);

/* TAD opaco: a struct é definida em contas.c. */
typedef struct PlanoContas PlanoContas;

PlanoContas *plano_criar(void);
void plano_destruir(PlanoContas *p);

PlanoStatus plano_adicionar(PlanoContas *p, const char *codigo, const char *nome, TipoConta tipo);
bool plano_obter(const PlanoContas *p, const char *codigo, InfoConta *out);
size_t plano_tamanho(const PlanoContas *p);

/* Acumula `delta` (pode ser negativo, para desfazer) no débito ou crédito da conta. */
bool plano_movimentar(PlanoContas *p, const char *codigo, Natureza nat, Dinheiro delta);

/* Saldo agregado: saldo próprio + saldo de todas as subcontas. */
bool plano_saldo(const PlanoContas *p, const char *codigo, Dinheiro *out);

/* Percorre o plano em pré-ordem (pai antes dos filhos, irmãos por código).
 * `nivel` começa em 1; `saldo` é o saldo agregado da conta. */
typedef void (*PlanoVisitante)(const InfoConta *conta, int nivel, Dinheiro saldo, void *ctx);
void plano_percorrer(const PlanoContas *p, PlanoVisitante visitar, void *ctx);

#endif
