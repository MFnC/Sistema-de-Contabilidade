#include "dinheiro.h"

#include <ctype.h>
#include <stdio.h>

#define MAX_DIGITOS_INTEIROS 13

bool dinheiro_ler(const char *s, Dinheiro *out) {
    if (s == NULL || out == NULL) return false;
    while (isspace((unsigned char)*s)) s++;

    bool negativo = false;
    if (*s == '-') { negativo = true; s++; }
    else if (*s == '+') { s++; }

    if (!isdigit((unsigned char)*s)) return false;

    int64_t inteiro = 0;
    int digitos = 0;
    while (isdigit((unsigned char)*s)) {
        if (++digitos > MAX_DIGITOS_INTEIROS) return false;
        inteiro = inteiro * 10 + (*s - '0');
        s++;
    }

    int64_t centavos = 0;
    if (*s == ',' || *s == '.') {
        s++;
        int casas = 0;
        while (isdigit((unsigned char)*s)) {
            if (++casas > 2) return false;
            centavos = centavos * 10 + (*s - '0');
            s++;
        }
        if (casas == 0) return false;
        if (casas == 1) centavos *= 10;
    }

    while (isspace((unsigned char)*s)) s++;
    if (*s != '\0') return false;

    int64_t total = inteiro * 100 + centavos;
    *out = negativo ? -total : total;
    return true;
}

void dinheiro_formatar(Dinheiro v, char *buf, size_t n) {
    bool negativo = v < 0;
    uint64_t a = negativo ? (uint64_t)(-(v + 1)) + 1u : (uint64_t)v;
    unsigned long long inteiro = a / 100u;
    unsigned centavos = (unsigned)(a % 100u);

    char tmp[32];
    int len = snprintf(tmp, sizeof tmp, "%llu", inteiro);

    char saida[64];
    size_t j = 0;
    if (negativo) saida[j++] = '-';
    for (int i = 0; i < len; i++) {
        if (i > 0 && (len - i) % 3 == 0) saida[j++] = '.';
        saida[j++] = tmp[i];
    }
    saida[j] = '\0';
    snprintf(buf, n, "%s,%02u", saida, centavos);
}
