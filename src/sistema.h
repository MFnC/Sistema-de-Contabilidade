#ifndef SISTEMA_H
#define SISTEMA_H

#include <stdbool.h>
#include <stddef.h>

#include "contas.h"
#include "lancamento.h"
#include "razao.h"

/* Fachada: junta plano de contas + razão e garante que os saldos sempre
 * correspondam aos lançamentos registrados. A interface só fala com este módulo. */
typedef struct Sistema Sistema;

Sistema *sistema_criar(void);
void sistema_destruir(Sistema *s);

const PlanoContas *sistema_plano(const Sistema *s);
const Razao *sistema_razao(const Sistema *s);

PlanoStatus sistema_criar_conta(Sistema *s, const char *codigo, const char *nome, TipoConta tipo);

/* Valida e registra uma CÓPIA de `l` (que não precisa ter id). Nada é alterado
 * se a validação falhar. */
bool sistema_registrar(Sistema *s, const Lancamento *l, char *erro, size_t n);

#endif
