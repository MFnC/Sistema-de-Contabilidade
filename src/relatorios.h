#ifndef RELATORIOS_H
#define RELATORIOS_H

#include <stdbool.h>
#include <stdio.h>

#include "sistema.h"

/* Todos os relatórios escrevem em um FILE* (tela, arquivo...) e podem sair em
 * texto formatado para leitura ou em CSV (separador ';', decimal com vírgula e
 * sem separador de milhar, para abrir direto em planilhas em português). */
typedef enum { FORMATO_TEXTO, FORMATO_CSV } FormatoRelatorio;

/* Datas do primeiro e do último lançamento; false se o razão está vazio. */
bool relatorio_limites(const Sistema *s, Data *primeira, Data *ultima);

/* ---- Balancete de verificação ---- */
typedef struct {
    Dinheiro total_debitos;   /* soma dos débitos do período (todas as contas) */
    Dinheiro total_creditos;  /* soma dos créditos do período */
    Dinheiro total_devedor;   /* soma dos saldos finais devedores */
    Dinheiro total_credor;    /* soma dos saldos finais credores */
    bool fecha;               /* débitos == créditos E devedores == credores */
} ResumoBalancete;

/* Todas as contas, em hierarquia (subcontas somadas nas contas-pai), com saldo
 * inicial (antes de `ini`), débitos e créditos de [ini, fim] e saldo final
 * (acumulado até `fim`) em colunas devedor/credor. Contas sem movimento e sem saldo
 * são omitidas. Os totais usam só as contas de nível 1 (para não contar duas vezes). */
bool relatorio_balancete(const Sistema *s, Data ini, Data fim, FormatoRelatorio fmt, FILE *out,
                         ResumoBalancete *resumo, char *erro, size_t n);

/* ---- Extrato de conta por período ---- */

/* Lançamentos que movimentam `conta` (e suas subcontas) entre `ini` e `fim`, com o
 * valor debitado/creditado e o SALDO ACUMULADO linha a linha. O saldo segue o sentido
 * natural da conta (ativo/despesa: débitos aumentam; demais: créditos aumentam) e
 * começa pelo saldo anterior a `ini`. */
bool relatorio_extrato(const Sistema *s, const char *conta, Data ini, Data fim, FormatoRelatorio fmt,
                       FILE *out, char *erro, size_t n);

/* ---- Relatórios livres do grupo ---- */

/* Fluxo de caixa mês a mês de uma conta de ATIVO (ex.: bancos, carteira). Para cada
 * lançamento conta-se a variação LÍQUIDA sobre a conta e suas subcontas: positiva =
 * entrada, negativa = saída (transferências entre subcontas se anulam). Mostra
 * entradas, saídas, líquido e saldo acumulado por mês, começando do saldo anterior. */
bool relatorio_fluxo_caixa(const Sistema *s, const char *conta, Data ini, Data fim, FormatoRelatorio fmt,
                           FILE *out, char *erro, size_t n);

/* Despesas (ou receitas) por categoria no período, com gráfico de barras em ASCII.
 * `raiz` é uma conta de despesa ou receita; as categorias são suas subcontas diretas
 * (cada uma soma toda a sua subárvore). Ordem decrescente de valor, com percentual
 * sobre o total. Movimento lançado direto na própria raiz aparece como uma categoria
 * à parte. */
bool relatorio_categorias(const Sistema *s, const char *raiz, Data ini, Data fim, FormatoRelatorio fmt,
                          FILE *out, char *erro, size_t n);

/* Evolução do patrimônio líquido mês a mês: patrimônio = ativos - passivos ao final de
 * cada mês, com a variação em relação ao mês anterior, o resultado do mês (receitas -
 * despesas) e um gráfico de barras em ASCII. Começa pelo patrimônio anterior a `ini`. */
bool relatorio_patrimonio(const Sistema *s, Data ini, Data fim, FormatoRelatorio fmt, FILE *out, char *erro,
                          size_t n);

#endif
