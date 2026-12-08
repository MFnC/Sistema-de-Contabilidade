#ifndef UI_H
#define UI_H

#include <stdbool.h>

#include "sistema.h"

/* Laço principal do menu de terminal. Retorna ao escolher "Sair" ou em EOF.
 * `arquivo`: caminho de persistência (NULL = persistência desativada, opção -n).
 * Ao sair os dados são gravados em `arquivo`, exceto se `protegido` for true, o que
 * indica que o arquivo existente NÃO pôde ser lido (corrompido) e não deve ser
 * sobrescrito sem confirmação explícita do usuário. */
void ui_executar(Sistema *s, const char *arquivo, bool protegido);

#endif
