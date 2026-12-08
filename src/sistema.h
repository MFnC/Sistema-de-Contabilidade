#ifndef SISTEMA_H
#define SISTEMA_H

#include <stdbool.h>
#include <stddef.h>

#include "agenda.h"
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

/* ---- Data atual e lançamentos agendados ---- */

/* "Hoje" do sistema: começa na data do relógio e só avança (por sistema_avancar_data). */
Data sistema_data_atual(const Sistema *s);
const Agenda *sistema_agenda(const Sistema *s);

/* Agenda um lançamento futuro (a data do lançamento é o vencimento e precisa ser
 * posterior à data atual). Validado como qualquer lançamento. */
bool sistema_agendar(Sistema *s, const Lancamento *l, char *erro, size_t n);

/* Avança a data atual para `nova` (>= data atual) e efetiva, na ordem de
 * vencimento, todos os agendamentos com vencimento <= `nova`. Cada efetivado vira
 * um lançamento normal na data de vencimento. `efetivados` recebe a quantidade.
 * As efetivações NÃO entram no histórico de desfazer (são consequência do tempo);
 * para reverter uma, remova o lançamento criado (a remoção é desfazível). */
bool sistema_avancar_data(Sistema *s, Data nova, size_t *efetivados, char *erro, size_t n);

/* ---- Uso interno do módulo de persistência (carregar do arquivo) ---- */

/* Restaura a data atual e o próximo id de lançamento. */
void sistema_restaurar(Sistema *s, Data hoje, unsigned long proximo_id);
/* Insere um lançamento já com id (validado como qualquer outro), sem passar pelo
 * histórico de desfazer. O chamador garante que o id é único. */
bool sistema_carregar_lancamento(Sistema *s, const Lancamento *l, char *erro, size_t n);
/* Insere um lançamento diretamente na agenda (validado), sem exigir vencimento futuro. */
bool sistema_carregar_agendado(Sistema *s, const Lancamento *l, char *erro, size_t n);
/* Troca todo o conteúdo de `destino` pelo de `novo`, que é consumido (destruído). */
void sistema_substituir(Sistema *destino, Sistema *novo);

/* Remove o lançamento `id` (desfazível). */
bool sistema_remover(Sistema *s, unsigned long id, char *erro, size_t n);

/* Troca o conteúdo do lançamento `id` por `novo` (data, descrição e partidas),
 * mantendo o id e os atributos que ele já tinha (desfazível). `novo` é validado antes; nada muda se falhar. */
bool sistema_editar(Sistema *s, unsigned long id, const Lancamento *novo, char *erro, size_t n);

/* Liga/desliga/alterna atributos do lançamento `id` com operações bit-a-bit:
 * novo = ((atual | ligar) & ~desligar) ^ alternar. Desfazível (é uma edição).
 * Retorna false se o id não existe, se houver bits inválidos ou se nada mudar. */
bool sistema_alterar_atributos(Sistema *s, unsigned long id, Atributos ligar, Atributos desligar,
                               Atributos alternar, char *erro, size_t n);

/* Desfaz a última inclusão/edição/remoção. Em `descricao` vai o que foi desfeito
 * (ou o motivo de não haver o que desfazer). Qualquer nova operação do usuário
 * descarta o histórico de "refazer". */
bool sistema_desfazer(Sistema *s, char *descricao, size_t n);
bool sistema_refazer(Sistema *s, char *descricao, size_t n);

#endif
