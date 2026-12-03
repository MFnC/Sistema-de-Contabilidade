#ifndef ENTRADA_H
#define ENTRADA_H

#include <stdbool.h>
#include <stddef.h>

/* Tamanho do buffer recomendado para qualquer campo digitado. Todos os limites
 * de campos do sistema (código, nome, descrição) são menores que isto, então uma
 * linha truncada continua sendo rejeitada pela validação do módulo dono do campo. */
#define LINHA_MAX 256

/* Mostra `prompt` e lê uma linha de stdin sem '\n' e sem espaços nas pontas.
 * Linhas maiores que o buffer são descartadas até o fim. Retorna false em EOF. */
bool ler_linha(const char *prompt, char *buf, size_t n);

#endif
