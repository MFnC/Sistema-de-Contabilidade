#include "atributos.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

static const char *NOMES[NUM_ATRIBUTOS] = {"conciliado", "estornado", "agendado", "importado",
                                           "revisao"};

const char *atr_nome(Atributos bit) {
    for (int i = 0; i < NUM_ATRIBUTOS; i++)
        if (bit == (1u << i)) return NOMES[i];
    return "?";
}

void atr_descrever(Atributos a, char *buf, size_t n) {
    size_t len = 0;
    if (n == 0) return;
    buf[0] = '\0';
    for (int i = 0; i < NUM_ATRIBUTOS; i++) {
        if ((a & (1u << i)) == 0) continue;
        int w = snprintf(buf + len, n - len, "%s%s", len ? ", " : "", NOMES[i]);
        if (w < 0 || (size_t)w >= n - len) return;
        len += (size_t)w;
    }
    if (len == 0) snprintf(buf, n, "-");
}

static bool prefixo_sem_caixa(const char *token, size_t len, const char *nome) {
    if (len > strlen(nome)) return false;
    for (size_t i = 0; i < len; i++)
        if (tolower((unsigned char)token[i]) != nome[i]) return false;
    return true;
}

/* Acha o único atributo cujo nome começa com o token (>= 3 letras). */
static bool achar_atributo(const char *token, size_t len, Atributos *bit) {
    int achados = 0;
    if (len < 3) return false;
    for (int i = 0; i < NUM_ATRIBUTOS; i++) {
        if (prefixo_sem_caixa(token, len, NOMES[i])) {
            *bit = 1u << i;
            achados++;
        }
    }
    return achados == 1;
}

static void erro_msg(char *erro, size_t n, const char *prefixo, const char *token, size_t len) {
    if (erro != NULL && n > 0) snprintf(erro, n, "%s '%.*s'", prefixo, (int)len, token);
}

bool atr_ler_expressao(const char *texto, Atributos *ligar, Atributos *desligar,
                       Atributos *alternar, char *erro, size_t n) {
    *ligar = *desligar = *alternar = 0;
    const char *p = texto;
    while (*p) {
        while (*p && (isspace((unsigned char)*p) || *p == ',')) p++;
        if (*p == '\0') break;
        const char *ini = p;
        while (*p && !isspace((unsigned char)*p) && *p != ',') p++;
        size_t len = (size_t)(p - ini);

        char sinal = ini[0];
        if (sinal != '+' && sinal != '-' && sinal != '^') {
            erro_msg(erro, n, "use +nome, -nome ou ^nome; recebido", ini, len);
            return false;
        }
        Atributos bit;
        if (!achar_atributo(ini + 1, len - 1, &bit)) {
            erro_msg(erro, n, "atributo desconhecido ou ambíguo", ini + 1, len - 1);
            return false;
        }
        if (sinal == '+') *ligar |= bit;
        else if (sinal == '-') *desligar |= bit;
        else *alternar |= bit;
    }
    if (((*ligar & *desligar) | (*ligar & *alternar) | (*desligar & *alternar)) != 0) {
        if (erro != NULL && n > 0) snprintf(erro, n, "o mesmo atributo aparece em operações conflitantes");
        return false;
    }
    return true;
}
