/* Gerador de massa de dados para demonstração.
 *
 * Monta, usando a API do próprio sistema, seis meses (jun a nov de 2026) de vida
 * financeira de uma pessoa: salário com descontos, aluguel, mercado, cartão de
 * crédito (com fatura paga todo mês), financiamento, poupança com rendimento,
 * freelas, lançamentos retroativos ("nota esquecida"), atributos (conciliado,
 * importado, revisão) e agendamentos para os meses seguintes. Grava o resultado em
 * um arquivo de dados que o programa principal abre normalmente.
 *
 * Determinístico: a mesma semente gera sempre os mesmos dados.
 * Uso: make demo   (gera demo.dat)   e depois   ./contabil demo.dat            */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "persistencia.h"
#include "relatorios.h"
#include "sistema.h"

#define ANO 2026
#define MES_INICIAL 6
#define MES_FINAL 11

static unsigned long semente = 20260614UL;

static int aleatorio(int minimo, int maximo) {
    semente = semente * 1103515245UL + 12345UL;
    return minimo + (int)((semente >> 16) % (unsigned long)(maximo - minimo + 1));
}

static const char *sorteia(const char **lista, int n) {
    return lista[aleatorio(0, n - 1)];
}

static Sistema *sis;
static Dinheiro cartao_aberto = 0; /* compras no cartão ainda não pagas */
static Dinheiro poupanca = 0;

static void falha(const char *o_que, const char *motivo) {
    fprintf(stderr, "Erro ao gerar dados (%s): %s\n", o_que, motivo);
    exit(1);
}

typedef struct {
    const char *conta;
    Natureza nat;
    Dinheiro valor;
} Pdef;

/* Atributos "realistas": tudo o que passa pelo Nubank veio de extrato importado; os meses
 * antigos já foram conciliados (com algumas pendências); despesas altas em restaurante
 * ficam marcadas para revisão. */
static Atributos atributos_para(int mes, const Pdef *p, int n, int revisar) {
    Atributos a = ATR_NENHUM;
    for (int i = 0; i < n; i++)
        if (strcmp(p[i].conta, "1.1.2") == 0) a = atr_ligar(a, ATR_IMPORTADO);
    if (mes < MES_FINAL && aleatorio(1, 100) <= 92) a = atr_ligar(a, ATR_CONCILIADO);
    if (mes == MES_FINAL && (a & ATR_IMPORTADO) && aleatorio(1, 100) <= 40) a = atr_ligar(a, ATR_CONCILIADO);
    if (revisar) a = atr_ligar(a, ATR_REVISAO);
    return a;
}

static void registra(int mes, int dia, const char *desc, const Pdef *p, int n, int revisar) {
    Lancamento l;
    char erro[160];
    lancamento_iniciar(&l);
    l.data.ano = ANO;
    l.data.mes = mes;
    l.data.dia = dia;
    snprintf(l.descricao, sizeof l.descricao, "%s", desc);
    l.atributos = atributos_para(mes, p, n, revisar);
    for (int i = 0; i < n; i++)
        if (!lancamento_adicionar_partida(&l, p[i].conta, p[i].nat, p[i].valor)) falha(desc, "memória");
    if (!sistema_registrar(sis, &l, erro, sizeof erro)) falha(desc, erro);
    lancamento_liberar(&l);
}

static void registra2(int mes, int dia, const char *desc, const char *deb, const char *cred, Dinheiro v,
                      int revisar) {
    Pdef p[2] = {{deb, NATUREZA_DEBITO, v}, {cred, NATUREZA_CREDITO, v}};
    registra(mes, dia, desc, p, 2, revisar);
    if (strcmp(cred, "2.1") == 0) cartao_aberto += v;
    if (strcmp(deb, "1.3") == 0) poupanca += v;
}

static void conta(const char *codigo, const char *nome, TipoConta tipo) {
    PlanoStatus st = sistema_criar_conta(sis, codigo, nome, tipo);
    if (st != PLANO_OK) falha(codigo, plano_status_msg(st));
}

static void plano_de_contas(void) {
    conta("1", "Ativo", CONTA_ATIVO);
    conta("1.1", "Bancos", CONTA_ATIVO);
    conta("1.1.1", "Banco do Brasil", CONTA_ATIVO);
    conta("1.1.2", "Nubank", CONTA_ATIVO);
    conta("1.2", "Carteira", CONTA_ATIVO);
    conta("1.3", "Poupança", CONTA_ATIVO);
    conta("2", "Passivo", CONTA_PASSIVO);
    conta("2.1", "Cartão Visa", CONTA_PASSIVO);
    conta("2.2", "Financiamento do notebook", CONTA_PASSIVO);
    conta("3", "Receita", CONTA_RECEITA);
    conta("3.1", "Salário", CONTA_RECEITA);
    conta("3.2", "Freelas", CONTA_RECEITA);
    conta("3.3", "Rendimentos", CONTA_RECEITA);
    conta("4", "Despesa", CONTA_DESPESA);
    conta("4.1", "Moradia", CONTA_DESPESA);
    conta("4.1.1", "Aluguel", CONTA_DESPESA);
    conta("4.1.2", "Condomínio", CONTA_DESPESA);
    conta("4.1.3", "Energia", CONTA_DESPESA);
    conta("4.1.4", "Internet", CONTA_DESPESA);
    conta("4.2", "Alimentação", CONTA_DESPESA);
    conta("4.2.1", "Mercado", CONTA_DESPESA);
    conta("4.2.2", "Restaurantes", CONTA_DESPESA);
    conta("4.3", "Transporte", CONTA_DESPESA);
    conta("4.3.1", "Combustível", CONTA_DESPESA);
    conta("4.3.2", "Aplicativos de transporte", CONTA_DESPESA);
    conta("4.4", "Saúde", CONTA_DESPESA);
    conta("4.4.1", "Farmácia", CONTA_DESPESA);
    conta("4.4.2", "Plano de saúde", CONTA_DESPESA);
    conta("4.5", "Lazer", CONTA_DESPESA);
    conta("4.5.1", "Streaming", CONTA_DESPESA);
    conta("4.5.2", "Cinema e passeios", CONTA_DESPESA);
    conta("4.6", "Educação", CONTA_DESPESA);
    conta("4.7", "Impostos", CONTA_DESPESA);
    conta("4.7.1", "INSS", CONTA_DESPESA);
    conta("4.7.2", "IRRF", CONTA_DESPESA);
    conta("4.8", "Juros e tarifas", CONTA_DESPESA);
    conta("5", "Patrimônio líquido", CONTA_PATRIMONIO);
    conta("5.1", "Saldos iniciais", CONTA_PATRIMONIO);
}

static void saldos_iniciais(void) {
    Pdef p[] = {{"1.1.1", NATUREZA_DEBITO, 350000},  {"1.1.2", NATUREZA_DEBITO, 150000},
                {"1.2", NATUREZA_DEBITO, 40000},     {"1.3", NATUREZA_DEBITO, 500000},
                {"2.1", NATUREZA_CREDITO, 120000},   {"2.2", NATUREZA_CREDITO, 300000},
                {"5.1", NATUREZA_CREDITO, 620000}};
    /* 31/05: um dia ANTES do primeiro mês, para que o que a pessoa já tinha não apareça
     * como "lucro" de junho nos relatórios de período. */
    registra(MES_INICIAL - 1, 31, "Saldos iniciais", p, 7, 0);
    cartao_aberto = 120000;
    poupanca = 500000;
}

/* ---- eventos de um mês, ordenados por dia antes de lançar ---- */

#define MAX_EVENTOS 64
enum { NORMAL, FATURA, RENDIMENTO };

typedef struct {
    int dia, seq, especial, revisar;
    char desc[64];
    const char *deb, *cred;
    Dinheiro valor;
} Evento;

static Evento eventos[MAX_EVENTOS];
static int n_eventos;

static void ev(int dia, const char *desc, const char *deb, const char *cred, Dinheiro v) {
    if (n_eventos >= MAX_EVENTOS) falha(desc, "eventos demais");
    Evento *e = &eventos[n_eventos];
    memset(e, 0, sizeof *e);
    e->dia = dia;
    e->seq = n_eventos++;
    snprintf(e->desc, sizeof e->desc, "%s", desc);
    e->deb = deb;
    e->cred = cred;
    e->valor = v;
}

static int comparar_eventos(const void *a, const void *b) {
    const Evento *x = a, *y = b;
    if (x->dia != y->dia) return x->dia - y->dia;
    return x->seq - y->seq;
}

static const char *MERCADOS[] = {"Supermercado Bom Preço", "Atacadão", "Mercadinho da esquina", "Hortifruti Verde"};
static const char *RESTAURANTES[] = {"Restaurante do Zé", "Pizzaria Napoli", "Lanchonete Central", "Sushi Yamada",
                                     "Padaria Pão Quente"};
static const char *POSTOS[] = {"Posto Ipiranga", "Posto Shell", "Posto BR"};
static const char *APPS[] = {"Corrida de aplicativo", "Corrida de aplicativo (volta)", "Moto-táxi"};
static const char *FARMACIAS[] = {"Drogaria Pacheco", "Farmácia Popular", "Drogasil"};
static const char *LAZER[] = {"Cinema", "Show no teatro", "Passeio no parque aquático", "Boliche com amigos"};

static const char *meio_pagamento(int pct_cartao, int pct_nubank) {
    int r = aleatorio(1, 100);
    if (r <= pct_cartao) return "2.1";
    if (r <= pct_cartao + pct_nubank) return "1.1.2";
    return "1.2";
}

static void gera_mes(int mes) {
    n_eventos = 0;

    /* despesas fixas */
    ev(6, "Aluguel", "4.1.1", "1.1.1", 150000);
    ev(7, "Plano de saúde", "4.4.2", "1.1.1", 48000);
    ev(8, "Condomínio", "4.1.2", "1.1.1", 42000);
    ev(10, "Internet fibra", "4.1.4", "2.1", 11990);
    ev(12, "Conta de energia", "4.1.3", "1.1.1", aleatorio(14000, 23000));
    ev(15, "Assinaturas de streaming", "4.5.1", "2.1", 5590);
    ev(20, "Curso de inglês", "4.6", "2.1", 15000);

    /* poupança, saque e transferência para o Nubank */
    ev(7, "Transferência para a poupança", "1.3", "1.1.1", 30000);
    ev(9, "Saque para a carteira", "1.2", "1.1.1", 25000);
    ev(9, "Transferência para o Nubank", "1.1.2", "1.1.1", 50000);

    /* mercado semanal */
    for (int d = 3; d <= 24; d += 7)
        ev(d, sorteia(MERCADOS, 4), "4.2.1", meio_pagamento(60, 40), aleatorio(15000, 42000));
    /* restaurantes */
    for (int i = 0, n = aleatorio(4, 6); i < n; i++) {
        Dinheiro v = aleatorio(4500, 18500);
        ev(aleatorio(1, 28), sorteia(RESTAURANTES, 5), "4.2.2", meio_pagamento(50, 30), v);
        eventos[n_eventos - 1].revisar = v > 15000;
    }
    /* transporte */
    for (int i = 0; i < 2; i++) ev(aleatorio(5, 25), sorteia(POSTOS, 3), "4.3.1", "2.1", aleatorio(18000, 26000));
    for (int i = 0, n = aleatorio(4, 7); i < n; i++)
        ev(aleatorio(1, 28), sorteia(APPS, 3), "4.3.2", "1.1.2", aleatorio(1800, 6000));
    /* saúde e lazer */
    for (int i = 0, n = aleatorio(1, 2); i < n; i++)
        ev(aleatorio(1, 28), sorteia(FARMACIAS, 3), "4.4.1", aleatorio(0, 1) ? "1.2" : "1.1.2", aleatorio(3000, 14000));
    for (int i = 0, n = aleatorio(1, 2); i < n; i++)
        ev(aleatorio(1, 28), sorteia(LAZER, 4), "4.5.2", "2.1", aleatorio(6000, 22000));

    /* extras de alguns meses */
    if (mes == 7) ev(18, "Freela: site de uma loja", "1.1.2", "3.2", 120000);
    if (mes == 9) ev(14, "Freela: identidade visual", "1.1.2", "3.2", 90000);
    if (mes == 11) ev(20, "Freela: sistema de estoque", "1.1.2", "3.2", 150000);

    /* eventos calculados na hora: fatura do cartão e rendimento da poupança */
    ev(25, "Pagamento da fatura do cartão", "2.1", "1.1.1", 0);
    eventos[n_eventos - 1].especial = FATURA;
    ev(28, "Rendimento da poupança", "1.3", "3.3", 0);
    eventos[n_eventos - 1].especial = RENDIMENTO;

    qsort(eventos, (size_t)n_eventos, sizeof(Evento), comparar_eventos);

    /* salário (com descontos) no dia 5 e parcela do financiamento no dia 10 */
    Pdef salario[] = {{"1.1.1", NATUREZA_DEBITO, 588000}, {"4.7.1", NATUREZA_DEBITO, 80000},
                      {"4.7.2", NATUREZA_DEBITO, 52000},  {"3.1", NATUREZA_CREDITO, 720000}};
    registra(mes, 5, "Salário", salario, 4, 0);
    Pdef parcela[] = {{"2.2", NATUREZA_DEBITO, 45000}, {"4.8", NATUREZA_DEBITO, 5000},
                      {"1.1.1", NATUREZA_CREDITO, 50000}};
    registra(mes, 10, "Parcela do financiamento do notebook", parcela, 3, 0);

    for (int i = 0; i < n_eventos; i++) {
        Evento *e = &eventos[i];
        Dinheiro v = e->valor;
        if (e->especial == FATURA) v = cartao_aberto;
        if (e->especial == RENDIMENTO) v = poupanca * 6 / 1000; /* 0,6% ao mês */
        if (v <= 0) continue;
        registra2(mes, e->dia, e->desc, e->deb, e->cred, v, e->revisar);
        if (e->especial == FATURA) cartao_aberto = 0;
    }

    /* "nota fiscal esquecida": lançada DEPOIS dos demais, com data anterior (retroativa) */
    registra2(mes, aleatorio(1, 4), "Farmácia (nota esquecida no bolso)", "4.4.1", "1.2", aleatorio(2500, 9000), 1);
}

static void agendamentos(void) {
    Data hoje = sistema_data_atual(sis);
    for (int k = 1; k <= 3; k++) {
        int mes = hoje.mes + k, ano = hoje.ano;
        if (mes > 12) {
            mes -= 12;
            ano++;
        }
        struct {
            int dia;
            const char *desc, *deb, *cred;
            Dinheiro v;
        } itens[] = {{6, "Aluguel (agendado)", "4.1.1", "1.1.1", 150000},
                     {7, "Plano de saúde (agendado)", "4.4.2", "1.1.1", 48000},
                     {10, "Parcela do notebook (agendada)", "2.2", "1.1.1", 45000}};
        for (int i = 0; i < 3; i++) {
            Lancamento l;
            char erro[160];
            lancamento_iniciar(&l);
            l.data.ano = ano;
            l.data.mes = mes;
            l.data.dia = itens[i].dia;
            snprintf(l.descricao, sizeof l.descricao, "%s", itens[i].desc);
            lancamento_adicionar_partida(&l, itens[i].deb, NATUREZA_DEBITO, itens[i].v);
            lancamento_adicionar_partida(&l, itens[i].cred, NATUREZA_CREDITO, itens[i].v);
            if (!sistema_agendar(sis, &l, erro, sizeof erro)) falha(itens[i].desc, erro);
            lancamento_liberar(&l);
        }
    }
}

static void mostra_saldo(const char *codigo) {
    InfoConta info;
    Dinheiro saldo;
    char txt[48];
    if (!plano_obter(sistema_plano(sis), codigo, &info) || !plano_saldo(sistema_plano(sis), codigo, &saldo)) return;
    dinheiro_formatar(saldo, txt, sizeof txt);
    printf("  %-6s %-28s R$ %14s\n", codigo, info.nome, txt);
}

int main(int argc, char **argv) {
    const char *arquivo = argc > 1 ? argv[1] : "demo.dat";
    sis = sistema_criar();
    if (sis == NULL) falha("sistema", "memória insuficiente");

    plano_de_contas();
    saldos_iniciais();
    for (int mes = MES_INICIAL; mes <= MES_FINAL; mes++) gera_mes(mes);

    /* "hoje" fixo, para a demonstração ser sempre igual: fim de novembro de 2026 */
    Data hoje = {ANO, MES_FINAL, 30};
    sistema_restaurar(sis, hoje, razao_proximo_id(sistema_razao(sis)));
    agendamentos();

    Data ini = {ANO, MES_INICIAL, 1}, fim = {ANO, MES_FINAL, 30};
    ResumoBalancete r;
    char erro[160];
    FILE *descarte = tmpfile();
    if (descarte == NULL || !relatorio_balancete(sis, ini, fim, FORMATO_CSV, descarte, &r, erro, sizeof erro))
        falha("balancete", erro);
    fclose(descarte);

    PersistStatus st = persistencia_salvar(sis, arquivo);
    if (st != PERSIST_OK) falha(arquivo, persistencia_status_msg(st));

    printf("Dados de demonstração gravados em '%s':\n", arquivo);
    printf("  %zu contas, %zu lançamentos (31/05 a 30/11/2026), %zu agendamentos, data atual 30/11/2026\n",
           plano_tamanho(sistema_plano(sis)), razao_tamanho(sistema_razao(sis)), agenda_tamanho(sistema_agenda(sis)));
    printf("  balancete do período: %s\n", r.fecha ? "fecha (débitos = créditos)" : "NÃO FECHA!");
    puts("Saldos ao final:");
    const char *principais[] = {"1.1.1", "1.1.2", "1.2", "1.3", "2.1", "2.2"};
    for (int i = 0; i < 6; i++) mostra_saldo(principais[i]);
    sistema_destruir(sis);
    return r.fecha ? 0 : 1;
}
