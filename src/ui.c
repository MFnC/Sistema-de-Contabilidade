#include "ui.h"

#include <stdio.h>
#include <string.h>

#include "entrada.h"

/* ---------- ações ---------- */

static void acao_criar_conta(Sistema *s) {
    char cod[LINHA_MAX], nome[LINHA_MAX], tipo_txt[LINHA_MAX];
    TipoConta tipo;

    if (!ler_linha("Código (ex.: 1.1.2): ", cod, sizeof cod)) return;
    if (!ler_linha("Nome: ", nome, sizeof nome)) return;
    if (!ler_linha("Tipo (1-Ativo 2-Passivo 3-Receita 4-Despesa 5-Patrimônio líquido): ", tipo_txt,
                   sizeof tipo_txt))
        return;
    if (!tipo_ler(tipo_txt, &tipo)) {
        puts("Tipo inválido. Conta não criada.");
        return;
    }
    PlanoStatus st = sistema_criar_conta(s, cod, nome, tipo);
    if (st == PLANO_OK) printf("Conta %s criada.\n", cod);
    else printf("Não foi possível criar a conta: %s.\n", plano_status_msg(st));
}

static void imprime_conta(const InfoConta *c, int nivel, Dinheiro saldo, void *ctx) {
    (void)saldo;
    (void)ctx;
    printf("%*s%s  %s  [%s]\n", 2 * (nivel - 1), "", c->codigo, c->nome, tipo_nome(c->tipo));
}

static void acao_listar_plano(Sistema *s) {
    if (plano_tamanho(sistema_plano(s)) == 0) {
        puts("Plano de contas vazio.");
        return;
    }
    puts("--- Plano de contas ---");
    plano_percorrer(sistema_plano(s), imprime_conta, NULL);
}

static void acao_saldo(Sistema *s) {
    char cod[LINHA_MAX];
    InfoConta info;
    Dinheiro saldo;
    char txt[64];

    if (!ler_linha("Código da conta: ", cod, sizeof cod)) return;
    if (!plano_obter(sistema_plano(s), cod, &info) || !plano_saldo(sistema_plano(s), cod, &saldo)) {
        puts("Conta inexistente.");
        return;
    }
    dinheiro_formatar(saldo, txt, sizeof txt);
    printf("Saldo de %s %s [%s]: R$ %s\n", info.codigo, info.nome, tipo_nome(info.tipo), txt);
}

/* ---------- menu ---------- */

typedef struct {
    const char *tecla;
    const char *rotulo;
    void (*acao)(Sistema *);
} ItemMenu;

static const ItemMenu MENU[] = {
    {"1", "Criar conta", acao_criar_conta},
    {"2", "Listar plano de contas", acao_listar_plano},
    {"5", "Saldo de uma conta", acao_saldo},
    {"0", "Sair", NULL},
};

#define N_MENU (sizeof MENU / sizeof MENU[0])

void ui_executar(Sistema *s) {
    char opcao[LINHA_MAX];
    for (;;) {
        puts("\n=== Contabilidade Pessoal ===");
        for (size_t i = 0; i < N_MENU; i++) printf("%s) %s\n", MENU[i].tecla, MENU[i].rotulo);
        if (!ler_linha("> ", opcao, sizeof opcao)) {
            puts("");
            return;
        }
        if (strcmp(opcao, "0") == 0) return;

        bool achou = false;
        for (size_t i = 0; i < N_MENU; i++) {
            if (MENU[i].acao != NULL && strcmp(opcao, MENU[i].tecla) == 0) {
                MENU[i].acao(s);
                achou = true;
                break;
            }
        }
        if (!achou) puts("Opção inválida.");
    }
}
