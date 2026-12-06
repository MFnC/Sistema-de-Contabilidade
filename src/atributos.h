#ifndef ATRIBUTOS_H
#define ATRIBUTOS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Atributos independentes e combináveis de um lançamento, guardados em UM único
 * campo inteiro (um bit por atributo). Toda manipulação usa só operadores
 * bit-a-bit: máscaras, |, &, ~ e ^. */
typedef uint32_t Atributos;

#define ATR_NENHUM     0u
#define ATR_CONCILIADO (1u << 0) /* conferido com o extrato do banco */
#define ATR_ESTORNADO  (1u << 1) /* marcado como estornado (informativo) */
#define ATR_AGENDADO   (1u << 2) /* nasceu de um agendamento */
#define ATR_IMPORTADO  (1u << 3) /* veio de um arquivo CSV */
#define ATR_REVISAO    (1u << 4) /* marcado para revisão */

#define NUM_ATRIBUTOS 5
/* Todos os bits válidos. Qualquer outro bit ligado indica dado inválido. */
#define ATR_TODOS (ATR_CONCILIADO | ATR_ESTORNADO | ATR_AGENDADO | ATR_IMPORTADO | ATR_REVISAO)

static inline Atributos atr_ligar(Atributos a, Atributos mascara) { return a | mascara; }
static inline Atributos atr_desligar(Atributos a, Atributos mascara) { return a & ~mascara; }
static inline Atributos atr_alternar(Atributos a, Atributos mascara) { return a ^ mascara; }
/* Verdadeiro se TODOS os bits da máscara estão ligados em `a`. */
static inline bool atr_tem(Atributos a, Atributos mascara) { return (a & mascara) == mascara; }
/* Filtro: precisa ter todos os `exigidos` e nenhum dos `proibidos`. */
static inline bool atr_casa(Atributos a, Atributos exigidos, Atributos proibidos) {
    return (a & exigidos) == exigidos && (a & proibidos) == 0;
}

/* Nome do atributo de um único bit ("conciliado", ...); "?" se não for um bit válido. */
const char *atr_nome(Atributos bit);

/* Escreve a lista dos atributos ligados ("conciliado, importado"; "-" se nenhum). */
void atr_descrever(Atributos a, char *buf, size_t n);

/* Interpreta uma expressão como "+importado -conciliado ^revisao":
 *   +nome  -> ligar (ou "exigir", em filtros)
 *   -nome  -> desligar (ou "proibir", em filtros)
 *   ^nome  -> alternar
 * O nome pode ser abreviado (mínimo 3 letras, sem ambiguidade): "imp", "conc", "rev".
 * Texto vazio é válido (todas as máscaras ficam 0). Retorna false e escreve a causa
 * em `erro` se houver sinal/nome inválido ou conflito entre as máscaras. */
bool atr_ler_expressao(const char *texto, Atributos *ligar, Atributos *desligar,
                       Atributos *alternar, char *erro, size_t n);

#endif
