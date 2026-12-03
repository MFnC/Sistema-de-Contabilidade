/* Testes unitários simples. Execute com: make test */
#include <stdio.h>
#include <string.h>

#include "codigo.h"
#include "data.h"
#include "dinheiro.h"

static int total = 0, falhas = 0;

#define CHECK(cond)                                                      \
    do {                                                                 \
        total++;                                                         \
        if (!(cond)) {                                                   \
            falhas++;                                                    \
            printf("FALHOU: %s (%s:%d)\n", #cond, __FILE__, __LINE__);   \
        }                                                                \
    } while (0)

static void teste_dinheiro(void) {
    Dinheiro v;
    char buf[64];
    CHECK(dinheiro_ler("120", &v) && v == 12000);
    CHECK(dinheiro_ler("120,5", &v) && v == 12050);
    CHECK(dinheiro_ler("0.07", &v) && v == 7);
    CHECK(dinheiro_ler("-3,00", &v) && v == -300);
    CHECK(!dinheiro_ler("", &v));
    CHECK(!dinheiro_ler("abc", &v));
    CHECK(!dinheiro_ler("1,234", &v));
    CHECK(!dinheiro_ler("1,", &v));
    CHECK(!dinheiro_ler("12 34", &v));
    CHECK(!dinheiro_ler("99999999999999", &v));
    dinheiro_formatar(123456789, buf, sizeof buf);
    CHECK(strcmp(buf, "1.234.567,89") == 0);
    dinheiro_formatar(-5, buf, sizeof buf);
    CHECK(strcmp(buf, "-0,05") == 0);
    dinheiro_formatar(0, buf, sizeof buf);
    CHECK(strcmp(buf, "0,00") == 0);
    /* soma de 100000 x 0,10 deve ser exatamente 10.000,00 */
    Dinheiro soma = 0;
    for (int i = 0; i < 100000; i++) soma += 10;
    CHECK(soma == 1000000);
}

static void teste_data(void) {
    Data d, e;
    char buf[16];
    CHECK(data_ler("29/02/2028", &d) && d.dia == 29 && d.mes == 2 && d.ano == 2028);
    CHECK(!data_ler("29/02/2027", &d));
    CHECK(!data_ler("31/04/2026", &d));
    CHECK(!data_ler("32/01/2026", &d));
    CHECK(!data_ler("01/13/2026", &d));
    CHECK(!data_ler("01-01-2026", &d));
    CHECK(!data_ler("01/01/2026x", &d));
    CHECK(!data_ler("", &d));
    CHECK(data_ler("5/3/2026", &d));
    data_formatar(d, buf, sizeof buf);
    CHECK(strcmp(buf, "05/03/2026") == 0);
    data_ler("01/03/2026", &e);
    CHECK(data_comparar(d, e) > 0 && data_comparar(e, d) < 0 && data_comparar(d, d) == 0);
}

static void teste_codigo(void) {
    char pai[COD_MAX];
    CHECK(codigo_valido("1") && codigo_valido("1.1.2") && codigo_valido("4.2.10"));
    CHECK(!codigo_valido("") && !codigo_valido("0") && !codigo_valido("01"));
    CHECK(!codigo_valido("1..2") && !codigo_valido("1.") && !codigo_valido(".1"));
    CHECK(!codigo_valido("1.a") && !codigo_valido("1 .2") && !codigo_valido("-1"));
    CHECK(!codigo_valido("1.1.1.1.1.1.1.1.1.1.1.1.1.1.1.1.1.1.1.1.1"));
    CHECK(codigo_pai("1.1.2", pai, sizeof pai) && strcmp(pai, "1.1") == 0);
    CHECK(!codigo_pai("1", pai, sizeof pai));
    CHECK(codigo_comparar("1.2", "1.10") < 0);
    CHECK(codigo_comparar("1", "1.1") < 0 && codigo_comparar("2", "1.9") > 0);
    CHECK(codigo_comparar("1.1", "1.1") == 0);
    CHECK(codigo_nivel("1") == 1 && codigo_nivel("1.1.2") == 3);
    CHECK(codigo_descendente("1.1.2", "1") && codigo_descendente("1.1.2", "1.1"));
    CHECK(!codigo_descendente("1.1.2", "1.1.2") && !codigo_descendente("1.10", "1.1"));
}

int main(void) {
    teste_dinheiro();
    teste_codigo();
    teste_data();
    printf("%d verificações, %d falhas\n", total, falhas);
    return falhas ? 1 : 0;
}
