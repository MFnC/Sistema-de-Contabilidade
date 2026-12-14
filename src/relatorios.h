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

#endif
