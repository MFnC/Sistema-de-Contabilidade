#ifndef DATA_H
#define DATA_H

#include <stdbool.h>
#include <stddef.h>

typedef struct {
    int ano, mes, dia;
} Data;

/* Verdadeiro se ano/mes/dia formam uma data real do calendário gregoriano. */
bool data_valida(int ano, int mes, int dia);

/* Lê "dd/mm/aaaa". Retorna false se malformada ou inexistente (ex.: 31/02). */
bool data_ler(const char *texto, Data *out);

/* <0, 0, >0 conforme a < b, a == b, a > b. */
int data_comparar(Data a, Data b);

/* Escreve "dd/mm/aaaa" (buf com pelo menos 11 bytes). */
void data_formatar(Data d, char *buf, size_t n);

/* Data de hoje segundo o relógio do sistema. */
Data data_hoje(void);

#endif
