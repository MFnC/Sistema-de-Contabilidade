#include "entrada.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

static void aparar(char *s) {
    size_t len = strlen(s);
    while (len > 0 && isspace((unsigned char)s[len - 1])) s[--len] = '\0';
    size_t ini = 0;
    while (s[ini] != '\0' && isspace((unsigned char)s[ini])) ini++;
    if (ini > 0) memmove(s, s + ini, strlen(s + ini) + 1);
}

bool ler_linha(const char *prompt, char *buf, size_t n) {
    if (prompt != NULL) {
        fputs(prompt, stdout);
        fflush(stdout);
    }
    if (fgets(buf, (int)n, stdin) == NULL) {
        buf[0] = '\0';
        return false;
    }
    if (strchr(buf, '\n') == NULL && !feof(stdin)) {
        int c;
        while ((c = getchar()) != '\n' && c != EOF) { /* descarta o excedente */ }
    }
    aparar(buf);
    return true;
}
