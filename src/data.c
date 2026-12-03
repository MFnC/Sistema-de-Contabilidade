#include "data.h"

#include <stdio.h>
#include <time.h>

#define ANO_MIN 1900
#define ANO_MAX 2200

static bool bissexto(int ano) {
    return (ano % 4 == 0 && ano % 100 != 0) || ano % 400 == 0;
}

bool data_valida(int ano, int mes, int dia) {
    static const int dias_mes[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (ano < ANO_MIN || ano > ANO_MAX) return false;
    if (mes < 1 || mes > 12) return false;
    int max = dias_mes[mes - 1];
    if (mes == 2 && bissexto(ano)) max = 29;
    return dia >= 1 && dia <= max;
}

bool data_ler(const char *texto, Data *out) {
    if (texto == NULL || out == NULL) return false;
    int d, m, a, consumidos = 0;
    if (sscanf(texto, " %d/%d/%d %n", &d, &m, &a, &consumidos) != 3) return false;
    if (texto[consumidos] != '\0') return false;
    if (!data_valida(a, m, d)) return false;
    out->ano = a;
    out->mes = m;
    out->dia = d;
    return true;
}

int data_comparar(Data a, Data b) {
    if (a.ano != b.ano) return a.ano - b.ano;
    if (a.mes != b.mes) return a.mes - b.mes;
    return a.dia - b.dia;
}

void data_formatar(Data d, char *buf, size_t n) {
    snprintf(buf, n, "%02d/%02d/%04d", d.dia, d.mes, d.ano);
}

Data data_hoje(void) {
    time_t t = time(NULL);
    struct tm *tm = localtime(&t);
    Data d = {2026, 1, 1};
    if (tm != NULL) {
        d.ano = tm->tm_year + 1900;
        d.mes = tm->tm_mon + 1;
        d.dia = tm->tm_mday;
    }
    return d;
}
