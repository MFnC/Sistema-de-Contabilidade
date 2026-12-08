#ifndef IMPORTACAO_H
#define IMPORTACAO_H

#include <stdbool.h>
#include <stdio.h>

#include "sistema.h"

/* Importação de extrato bancário simplificado em CSV:
 *
 *     data;descricao;valor
 *     05/03/2026;Salario;3000,00
 *     2026-03-06;Mercado;-120,50
 *
 *  - data: dd/mm/aaaa (também aceita aaaa-mm-dd); valor: decimal com vírgula ou ponto.
 *  - A primeira linha é ignorada se for um cabeçalho (começa com "data").
 *  - Convenção do sinal: valor POSITIVO = débito na conta do extrato (e crédito na
 *    contrapartida); NEGATIVO = crédito na conta do extrato (e débito na contrapartida).
 *    Para um banco (ativo) isso significa entrada/saída de dinheiro.
 *  - Cada linha válida vira um lançamento marcado como IMPORTADO.
 *  - Linhas malformadas ou recusadas são relatadas e puladas; as outras seguem. */

typedef enum {
    CONTRAP_OK,       /* `conta` foi preenchida */
    CONTRAP_PULAR,    /* não importar esta linha */
    CONTRAP_CANCELAR  /* parar a importação aqui */
} RespostaContrapartida;

/* Chamada para cada linha válida quando não há contrapartida fixa. */
typedef RespostaContrapartida (*PerguntarContrapartida)(void *ctx, size_t linha, Data data,
                                                        const char *descricao, Dinheiro valor,
                                                        char *conta, size_t n);

typedef struct {
    const char *conta_extrato;      /* conta a que o extrato se refere (ex.: o banco) */
    const char *contrapartida_fixa; /* usada em TODAS as linhas; NULL = perguntar a cada uma */
    PerguntarContrapartida perguntar;
    void *ctx;
    FILE *relatorio; /* onde relatar linhas problemáticas (pode ser NULL) */
} OpcoesImportacao;

typedef struct {
    size_t linhas;      /* linhas de dados lidas (sem cabeçalho nem linhas em branco) */
    size_t importadas;  /* viraram lançamentos */
    size_t malformadas; /* formato inválido (data, valor, nº de campos, ...) */
    size_t rejeitadas;  /* formato ok, mas o sistema recusou (conta inexistente, ...) */
    size_t puladas;     /* o usuário escolheu não importar */
    bool cancelada;     /* o usuário cancelou no meio */
} ResumoImportacao;

/* Retorna false só se não der para começar (conta do extrato/contrapartida fixa
 * inexistente); nesse caso `erro` diz o motivo. Linhas ruins NÃO fazem retornar false. */
bool importar_csv(Sistema *s, FILE *entrada, const OpcoesImportacao *op, ResumoImportacao *resumo,
                  char *erro, size_t n);

#endif
