#include <stdio.h>
#include <string.h>

#include "persistencia.h"
#include "sistema.h"
#include "ui.h"

#define ARQUIVO_PADRAO "contabil.dat"

static void ajuda(const char *prog) {
    printf("Uso: %s [arquivo]    usa/cria o arquivo de dados indicado (padrão: %s)\n", prog, ARQUIVO_PADRAO);
    printf("     %s -n           não carrega nem grava arquivo (sessão descartável)\n", prog);
    printf("     %s -h           esta ajuda\n", prog);
}

int main(int argc, char **argv) {
    const char *arquivo = ARQUIVO_PADRAO;
    bool persistir = true;

    if (argc > 2) {
        ajuda(argv[0]);
        return 1;
    }
    if (argc == 2) {
        if (strcmp(argv[1], "-h") == 0 || strcmp(argv[1], "--ajuda") == 0) {
            ajuda(argv[0]);
            return 0;
        }
        if (strcmp(argv[1], "-n") == 0) persistir = false;
        else arquivo = argv[1];
    }

    Sistema *s = NULL;
    bool protegido = false;
    if (persistir) {
        PersistStatus st;
        char detalhe[256];
        s = persistencia_carregar(arquivo, &st, detalhe, sizeof detalhe);
        if (s != NULL) {
            printf("Dados carregados de '%s': %zu conta(s), %zu lançamento(s), %zu agendamento(s).\n", arquivo,
                   plano_tamanho(sistema_plano(s)), razao_tamanho(sistema_razao(s)),
                   agenda_tamanho(sistema_agenda(s)));
        } else if (st == PERSIST_ARQUIVO_INEXISTENTE) {
            printf("O arquivo '%s' ainda não existe: começando com dados vazios (será criado ao sair).\n", arquivo);
        } else {
            printf("ATENÇÃO: não foi possível carregar '%s': %s%s%s.\n", arquivo, persistencia_status_msg(st),
                   detalhe[0] ? " — " : "", detalhe);
            puts("O programa começará VAZIO e NÃO sobrescreverá esse arquivo automaticamente.");
            protegido = true;
        }
    }
    if (s == NULL) s = sistema_criar();
    if (s == NULL) {
        fputs("Erro: memória insuficiente.\n", stderr);
        return 1;
    }

    ui_executar(s, persistir ? arquivo : NULL, protegido);
    sistema_destruir(s);
    return 0;
}
