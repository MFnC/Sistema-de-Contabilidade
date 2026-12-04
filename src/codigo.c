#include "codigo.h"

#include <ctype.h>
#include <string.h>

#define MAX_DIGITOS_SEGMENTO 9

bool codigo_valido(const char *codigo) {
    if (codigo == NULL) return false;
    size_t len = strlen(codigo);
    if (len == 0 || len >= COD_MAX) return false;

    const char *p = codigo;
    while (1) {
        if (*p < '1' || *p > '9') return false; /* sem zero à esquerda, não vazio */
        int digitos = 0;
        while (isdigit((unsigned char)*p)) {
            if (++digitos > MAX_DIGITOS_SEGMENTO) return false;
            p++;
        }
        if (*p == '\0') return true;
        if (*p != '.') return false;
        p++; /* depois do '.' precisa vir outro segmento */
    }
}

bool codigo_pai(const char *codigo, char *pai, size_t n) {
    const char *ponto = strrchr(codigo, '.');
    if (ponto == NULL) return false;
    size_t len = (size_t)(ponto - codigo);
    if (len + 1 > n) return false;
    memcpy(pai, codigo, len);
    pai[len] = '\0';
    return true;
}

static long proximo_segmento(const char **p) {
    long v = 0;
    while (isdigit((unsigned char)**p)) {
        v = v * 10 + (**p - '0');
        (*p)++;
    }
    if (**p == '.') (*p)++;
    return v;
}

int codigo_comparar(const char *a, const char *b) {
    while (*a && *b) {
        long x = proximo_segmento(&a);
        long y = proximo_segmento(&b);
        if (x != y) return x < y ? -1 : 1;
    }
    if (*a) return 1;
    if (*b) return -1;
    return 0;
}

int codigo_nivel(const char *codigo) {
    int n = 1;
    for (; *codigo; codigo++)
        if (*codigo == '.') n++;
    return n;
}

bool codigo_descendente(const char *codigo, const char *ancestral) {
    size_t la = strlen(ancestral);
    return strlen(codigo) > la && strncmp(codigo, ancestral, la) == 0 && codigo[la] == '.';
}

int codigo_segmentos(const char *codigo, long *segmentos, int max) {
    if (!codigo_valido(codigo)) return 0;
    int n = 0;
    const char *p = codigo;
    while (*p && n < max) segmentos[n++] = proximo_segmento(&p);
    return n;
}
