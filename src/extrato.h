#ifndef EXTRATO_H
#define EXTRATO_H

#include <stdbool.h>

#include "sistema.h"

/* Extrato navegável de uma conta: percorre apenas os lançamentos que movimentam
 * a conta (ou alguma de suas subcontas), avançando/retrocedendo no tempo. */
typedef struct Extrato Extrato;

/* Abre o extrato posicionado no primeiro lançamento com data >= `a_partir_de`
 * (se `usar_data` for false, no mais recente). Retorna NULL se a conta não existe
 * ou falta memória. */
Extrato *extrato_abrir(const Sistema *s, const char *conta, bool usar_data, Data a_partir_de);
void extrato_fechar(Extrato *e);

/* Lançamento atual, ou NULL se a conta não tem movimento. */
const Lancamento *extrato_atual(const Extrato *e);
bool extrato_avancar(Extrato *e);    /* rumo ao futuro; false se já é o último */
bool extrato_retroceder(Extrato *e); /* rumo ao passado; false se já é o primeiro */
void extrato_ir_inicio(Extrato *e);
void extrato_ir_fim(Extrato *e);

/* Efeito do lançamento sobre a conta (e subcontas), no sentido natural da conta. */
Dinheiro extrato_efeito(const Extrato *e, const Lancamento *l);

bool lancamento_toca_conta(const Lancamento *l, const char *conta);

#endif
