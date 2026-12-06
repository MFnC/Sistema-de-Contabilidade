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

/* Remove o lançamento `id` (desfazível). */
bool sistema_remover(Sistema *s, unsigned long id, char *erro, size_t n);

/* Troca o conteúdo do lançamento `id` por `novo` (data, descrição e partidas),
 * mantendo o id (desfazível). `novo` é validado antes; nada muda se falhar. */
bool sistema_editar(Sistema *s, unsigned long id, const Lancamento *novo, char *erro, size_t n);

/* Desfaz a última inclusão/edição/remoção. Em `descricao` vai o que foi desfeito
 * (ou o motivo de não haver o que desfazer). Qualquer nova operação do usuário
 * descarta o histórico de "refazer". */
bool sistema_desfazer(Sistema *s, char *descricao, size_t n);
bool sistema_refazer(Sistema *s, char *descricao, size_t n);

#endif
