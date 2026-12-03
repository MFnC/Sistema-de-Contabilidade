#include <stdio.h>

#include "sistema.h"
#include "ui.h"

int main(void) {
    Sistema *s = sistema_criar();
    if (s == NULL) {
        fputs("Erro: memória insuficiente.\n", stderr);
        return 1;
    }
    ui_executar(s);
    sistema_destruir(s);
    return 0;
}
