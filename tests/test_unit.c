/* Testes unitários simples. Execute com: make test */
#include <stdio.h>
#include <string.h>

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

int main(void) {
    teste_dinheiro();
    printf("%d verificações, %d falhas\n", total, falhas);
    return falhas ? 1 : 0;
}
