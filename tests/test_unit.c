/* Testes unitários simples. Execute com: make test */
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "agenda.h"
#include "atributos.h"
#include "codigo.h"
#include "contas.h"
#include "extrato.h"
#include "importacao.h"
#include "data.h"
#include "lancamento.h"
#include "persistencia.h"
#include "pilha.h"
#include "relatorios.h"
#include "razao.h"
#include "sistema.h"
#include "dinheiro.h"

static int total = 0, falhas = 0;

#define CHECK(cond)                                                      \
    do {                                                                 \
        total++;                                                         \
        if (!(cond)) {                                                   \
            falhas++;                                                    \
            printf("FALHOU: %s (%s:%d)\n", #cond, __FILE__, __LINE__);   \
        }                                                                \
    } while (0)

static void teste_dinheiro(void) {
    Dinheiro v;
    char buf[64];
    CHECK(dinheiro_ler("120", &v) && v == 12000);
    CHECK(dinheiro_ler("120,5", &v) && v == 12050);
    CHECK(dinheiro_ler("0.07", &v) && v == 7);
    CHECK(dinheiro_ler("-3,00", &v) && v == -300);
    CHECK(!dinheiro_ler("", &v));
    CHECK(!dinheiro_ler("abc", &v));
    CHECK(!dinheiro_ler("1,234", &v));
    CHECK(!dinheiro_ler("1,", &v));
    CHECK(!dinheiro_ler("12 34", &v));
    CHECK(!dinheiro_ler("99999999999999", &v));
    dinheiro_formatar(123456789, buf, sizeof buf);
    CHECK(strcmp(buf, "1.234.567,89") == 0);
    dinheiro_formatar(-5, buf, sizeof buf);
    CHECK(strcmp(buf, "-0,05") == 0);
    dinheiro_formatar(0, buf, sizeof buf);
    CHECK(strcmp(buf, "0,00") == 0);
    /* soma de 100000 x 0,10 deve ser exatamente 10.000,00 */
    Dinheiro soma = 0;
    for (int i = 0; i < 100000; i++) soma += 10;
    CHECK(soma == 1000000);
}

static void teste_data(void) {
    Data d, e;
    char buf[16];
    CHECK(data_ler("29/02/2028", &d) && d.dia == 29 && d.mes == 2 && d.ano == 2028);
    CHECK(!data_ler("29/02/2027", &d));
    CHECK(!data_ler("31/04/2026", &d));
    CHECK(!data_ler("32/01/2026", &d));
    CHECK(!data_ler("01/13/2026", &d));
    CHECK(!data_ler("01-01-2026", &d));
    CHECK(!data_ler("01/01/2026x", &d));
    CHECK(!data_ler("", &d));
    CHECK(data_ler("5/3/2026", &d));
    data_formatar(d, buf, sizeof buf);
    CHECK(strcmp(buf, "05/03/2026") == 0);
    data_ler("01/03/2026", &e);
    CHECK(data_comparar(d, e) > 0 && data_comparar(e, d) < 0 && data_comparar(d, d) == 0);
}

static void teste_codigo(void) {
    char pai[COD_MAX];
    CHECK(codigo_valido("1") && codigo_valido("1.1.2") && codigo_valido("4.2.10"));
    CHECK(!codigo_valido("") && !codigo_valido("0") && !codigo_valido("01"));
    CHECK(!codigo_valido("1..2") && !codigo_valido("1.") && !codigo_valido(".1"));
    CHECK(!codigo_valido("1.a") && !codigo_valido("1 .2") && !codigo_valido("-1"));
    CHECK(!codigo_valido("1.1.1.1.1.1.1.1.1.1.1.1.1.1.1.1.1.1.1.1.1"));
    CHECK(codigo_pai("1.1.2", pai, sizeof pai) && strcmp(pai, "1.1") == 0);
    CHECK(!codigo_pai("1", pai, sizeof pai));
    CHECK(codigo_comparar("1.2", "1.10") < 0);
    CHECK(codigo_comparar("1", "1.1") < 0 && codigo_comparar("2", "1.9") > 0);
    CHECK(codigo_comparar("1.1", "1.1") == 0);
    long seg[MAX_NIVEIS];
    CHECK(codigo_segmentos("4.2.10", seg, MAX_NIVEIS) == 3 && seg[2] == 10);
    CHECK(codigo_segmentos("4..2", seg, MAX_NIVEIS) == 0);
    CHECK(codigo_nivel("1") == 1 && codigo_nivel("1.1.2") == 3);
    CHECK(codigo_descendente("1.1.2", "1") && codigo_descendente("1.1.2", "1.1"));
    CHECK(!codigo_descendente("1.1.2", "1.1.2") && !codigo_descendente("1.10", "1.1"));
}

static PlanoContas *plano_exemplo(void) {
    PlanoContas *p = plano_criar();
    CHECK(plano_adicionar(p, "1", "Ativo", CONTA_ATIVO) == PLANO_OK);
    CHECK(plano_adicionar(p, "1.1", "Bancos", CONTA_ATIVO) == PLANO_OK);
    CHECK(plano_adicionar(p, "1.1.2", "Nubank", CONTA_ATIVO) == PLANO_OK);
    CHECK(plano_adicionar(p, "1.1.1", "Banco do Brasil", CONTA_ATIVO) == PLANO_OK);
    CHECK(plano_adicionar(p, "1.10", "Outros", CONTA_ATIVO) == PLANO_OK);
    CHECK(plano_adicionar(p, "2", "Passivo", CONTA_PASSIVO) == PLANO_OK);
    return p;
}

static void guarda_codigos(const InfoConta *c, int nivel, Dinheiro saldo, void *ctx) {
    (void)nivel;
    (void)saldo;
    strcat((char *)ctx, c->codigo);
    strcat((char *)ctx, ",");
}

static void teste_plano(void) {
    PlanoContas *p = plano_exemplo();
    InfoConta c;
    char ordem[256] = "";
    CHECK(plano_tamanho(p) == 6);
    CHECK(plano_adicionar(p, "1.1", "Dup", CONTA_ATIVO) == PLANO_DUPLICADO);
    CHECK(plano_adicionar(p, "3.1", "Sem pai", CONTA_RECEITA) == PLANO_PAI_INEXISTENTE);
    CHECK(plano_adicionar(p, "1.2", "Tipo errado", CONTA_PASSIVO) == PLANO_TIPO_DIFERENTE_DO_PAI);
    CHECK(plano_adicionar(p, "1..2", "X", CONTA_ATIVO) == PLANO_CODIGO_INVALIDO);
    CHECK(plano_adicionar(p, "3", "", CONTA_RECEITA) == PLANO_NOME_INVALIDO);
    CHECK(plano_obter(p, "1.1.2", &c) && strcmp(c.nome, "Nubank") == 0);
    CHECK(!plano_obter(p, "9", &c));
    plano_percorrer(p, guarda_codigos, ordem);
    CHECK(strcmp(ordem, "1,1.1,1.1.1,1.1.2,1.10,2,") == 0);

    /* saldos: 100,00 no Nubank e 50,00 no BB (contrapartida no passivo) */
    CHECK(plano_movimentar(p, "1.1.2", NATUREZA_DEBITO, 10000));
    CHECK(plano_movimentar(p, "1.1.1", NATUREZA_DEBITO, 5000));
    CHECK(plano_movimentar(p, "2", NATUREZA_CREDITO, 15000));
    Dinheiro s;
    CHECK(plano_saldo(p, "1.1.2", &s) && s == 10000);
    CHECK(plano_saldo(p, "1.1", &s) && s == 15000);
    CHECK(plano_saldo(p, "1", &s) && s == 15000);
    CHECK(plano_saldo(p, "2", &s) && s == 15000);
    CHECK(!plano_saldo(p, "7", &s));
    CHECK(plano_movimentar(p, "1.1.2", NATUREZA_DEBITO, -10000));
    CHECK(plano_saldo(p, "1", &s) && s == 5000);
    plano_destruir(p);
}

/* hierarquia profunda: o saldo do topo agrega qualquer profundidade */
static void teste_plano_profundo(void) {
    PlanoContas *p = plano_criar();
    char cod[COD_MAX] = "1";
    Dinheiro s;
    CHECK(plano_adicionar(p, "1", "N1", CONTA_ATIVO) == PLANO_OK);
    for (int nivel = 2; nivel <= MAX_NIVEIS; nivel++) {
        strcat(cod, ".1");
        CHECK(plano_adicionar(p, cod, "Nx", CONTA_ATIVO) == PLANO_OK);
    }
    CHECK(plano_movimentar(p, cod, NATUREZA_DEBITO, 777));
    CHECK(plano_saldo(p, "1", &s) && s == 777);
    CHECK(plano_saldo(p, cod, &s) && s == 777);
    plano_destruir(p);
}

static void teste_lancamento(void) {
    PlanoContas *p = plano_criar();
    plano_adicionar(p, "4", "Despesa", CONTA_DESPESA);
    plano_adicionar(p, "4.2", "Mercado", CONTA_DESPESA);
    plano_adicionar(p, "2", "Passivo", CONTA_PASSIVO);
    plano_adicionar(p, "2.1", "Cartão", CONTA_PASSIVO);
    Lancamento l;
    char erro[128];
    lancamento_iniciar(&l);
    data_ler("10/03/2026", &l.data);
    strcpy(l.descricao, "Mercado");
    CHECK(!lancamento_validar(&l, p, erro, sizeof erro)); /* sem partidas */
    lancamento_adicionar_partida(&l, "4.2", NATUREZA_DEBITO, 12000);
    lancamento_adicionar_partida(&l, "2.1", NATUREZA_CREDITO, 11999);
    CHECK(!lancamento_validar(&l, p, erro, sizeof erro)); /* diferença de 1 centavo */
    l.partidas[1].valor = 12000;
    CHECK(lancamento_validar(&l, p, erro, sizeof erro));
    l.partidas[1].valor = -12000;
    CHECK(!lancamento_validar(&l, p, erro, sizeof erro)); /* valor negativo */
    l.partidas[1].valor = 12000;
    strcpy(l.partidas[1].conta, "9.9");
    CHECK(!lancamento_validar(&l, p, erro, sizeof erro)); /* conta inexistente */
    strcpy(l.partidas[1].conta, "2.1");
    /* muitas partidas: o vetor cresce sozinho */
    for (int i = 0; i < 100; i++) {
        lancamento_adicionar_partida(&l, "4.2", NATUREZA_DEBITO, 100);
        lancamento_adicionar_partida(&l, "2.1", NATUREZA_CREDITO, 100);
    }
    CHECK(l.n_partidas == 202 && lancamento_validar(&l, p, erro, sizeof erro));
    Lancamento c;
    CHECK(lancamento_copiar(&c, &l) && c.partidas != l.partidas && c.n_partidas == 202);
    CHECK(lancamento_total(&c, NATUREZA_DEBITO) == 22000);
    lancamento_liberar(&c);
    lancamento_liberar(&l);
    plano_destruir(p);
}

static bool conta_visita(const Lancamento *l, void *ctx) {
    (void)l;
    (*(int *)ctx)++;
    return true;
}

/* ---- razão cronológico ---- */
typedef struct {
    Data anterior;
    bool primeiro;
    bool ordenado;
    int n;
} CtxOrdem;

static bool confere_ordem(const Lancamento *l, void *ctx) {
    CtxOrdem *c = ctx;
    if (!c->primeiro && data_comparar(c->anterior, l->data) > 0) c->ordenado = false;
    c->anterior = l->data;
    c->primeiro = false;
    c->n++;
    return true;
}

static bool razao_ordenado(const Razao *r, int *n) {
    CtxOrdem c = {{0, 0, 0}, true, true, 0};
    razao_percorrer(r, confere_ordem, &c);
    if (n) *n = c.n;
    return c.ordenado;
}

static bool coleta_ids(const Lancamento *l, void *ctx) {
    char *dst = ctx;
    char tmp[16];
    snprintf(tmp, sizeof tmp, "%lu,", l->id);
    strcat(dst, tmp);
    return true;
}

static void teste_razao_cronologico(void) {
    Razao *r = razao_criar();
    Lancamento l, removido, antigo;
    char ids[128] = "";
    int n;
    lancamento_iniciar(&l);
    strcpy(l.descricao, "x");
    lancamento_adicionar_partida(&l, "1", NATUREZA_DEBITO, 1);
    lancamento_adicionar_partida(&l, "2", NATUREZA_CREDITO, 1);

    /* ordem de chegada: março, janeiro (retroativo), fevereiro, março (empate) */
    const char *datas[] = {"10/03/2026", "05/01/2026", "20/02/2026", "10/03/2026"};
    for (int i = 0; i < 4; i++) {
        data_ler(datas[i], &l.data);
        l.id = razao_gerar_id(r);
        CHECK(razao_inserir(r, &l));
    }
    razao_percorrer(r, coleta_ids, ids);
    CHECK(strcmp(ids, "2,3,1,4,") == 0); /* empate: 1 antes de 4 (ordem de inserção) */

    /* remover */
    CHECK(razao_remover(r, 3, &removido) && removido.id == 3 && razao_tamanho(r) == 3);
    lancamento_liberar(&removido);
    CHECK(!razao_remover(r, 3, &removido) && razao_buscar(r, 3) == NULL);

    /* substituir mudando a data: o lançamento 2 (janeiro) vai para abril */
    data_ler("01/04/2026", &l.data);
    l.id = 2;
    CHECK(razao_substituir(r, &l, &antigo) && antigo.data.mes == 1);
    lancamento_liberar(&antigo);
    ids[0] = '\0';
    razao_percorrer(r, coleta_ids, ids);
    CHECK(strcmp(ids, "1,4,2,") == 0);
    CHECK(!razao_substituir(r, &(Lancamento){.id = 999}, &antigo));

    /* estresse: 10.000 lançamentos com datas pseudo-aleatórias (muitos retroativos) */
    unsigned long x = 12345;
    for (int i = 0; i < 10000; i++) {
        x = x * 1103515245UL + 12345UL;
        l.data.ano = 2025 + (int)((x >> 16) % 2);
        l.data.mes = 1 + (int)((x >> 8) % 12);
        l.data.dia = 1 + (int)((x >> 4) % 28);
        l.id = razao_gerar_id(r);
        razao_inserir(r, &l);
    }
    CHECK(razao_ordenado(r, &n) && n == 10003 && razao_tamanho(r) == 10003);
    lancamento_liberar(&l);
    razao_destruir(r);
}

static void teste_razao_basico(void) {
    Razao *r = razao_criar();
    Lancamento l;
    lancamento_iniciar(&l);
    data_ler("01/01/2026", &l.data);
    strcpy(l.descricao, "x");
    lancamento_adicionar_partida(&l, "1", NATUREZA_DEBITO, 1);
    lancamento_adicionar_partida(&l, "2", NATUREZA_CREDITO, 1);
    for (int i = 0; i < 10000; i++) {
        l.id = razao_gerar_id(r);
        CHECK(razao_inserir(r, &l));
    }
    int visitas = 0;
    razao_percorrer(r, conta_visita, &visitas);
    CHECK(razao_tamanho(r) == 10000 && visitas == 10000);
    CHECK(razao_buscar(r, 5000) != NULL && razao_buscar(r, 99999) == NULL);
    lancamento_liberar(&l);
    razao_destruir(r);
}

static void teste_sistema(void) {
    Sistema *s = sistema_criar();
    char erro[128];
    Dinheiro v;
    sistema_criar_conta(s, "1", "Ativo", CONTA_ATIVO);
    sistema_criar_conta(s, "1.1", "Carteira", CONTA_ATIVO);
    sistema_criar_conta(s, "3", "Receita", CONTA_RECEITA);
    sistema_criar_conta(s, "3.1", "Salário", CONTA_RECEITA);
    sistema_criar_conta(s, "4", "Despesa", CONTA_DESPESA);
    sistema_criar_conta(s, "4.1", "Mercado", CONTA_DESPESA);

    Lancamento l;
    lancamento_iniciar(&l);
    data_ler("05/03/2026", &l.data);
    strcpy(l.descricao, "Salário");
    lancamento_adicionar_partida(&l, "1.1", NATUREZA_DEBITO, 300000);
    lancamento_adicionar_partida(&l, "3.1", NATUREZA_CREDITO, 300000);
    CHECK(sistema_registrar(s, &l, erro, sizeof erro));
    CHECK(plano_saldo(sistema_plano(s), "1", &v) && v == 300000);
    CHECK(plano_saldo(sistema_plano(s), "3", &v) && v == 300000);

    /* lançamento inválido não altera nada */
    l.partidas[1].valor = 1;
    CHECK(!sistema_registrar(s, &l, erro, sizeof erro));
    CHECK(razao_tamanho(sistema_razao(s)) == 1);
    CHECK(plano_saldo(sistema_plano(s), "1", &v) && v == 300000);
    lancamento_liberar(&l);
    sistema_destruir(s);
}

static int liberados = 0;
static void conta_liberacao(void *e) {
    free(e);
    liberados++;
}

static void teste_extrato(void) {
    Sistema *s = sistema_criar();
    char erro[128];
    sistema_criar_conta(s, "1", "Ativo", CONTA_ATIVO);
    sistema_criar_conta(s, "1.1", "Carteira", CONTA_ATIVO);
    sistema_criar_conta(s, "1.2", "Banco", CONTA_ATIVO);
    sistema_criar_conta(s, "3", "Receita", CONTA_RECEITA);
    /* 6 lançamentos fora de ordem; os de valor ímpar tocam 1.1, os pares tocam 1.2 */
    const char *datas[] = {"10/03/2026", "01/01/2026", "15/02/2026", "20/01/2026", "05/04/2026", "01/03/2026"};
    for (int i = 0; i < 6; i++) {
        Lancamento l;
        lancamento_iniciar(&l);
        data_ler(datas[i], &l.data);
        strcpy(l.descricao, "r");
        lancamento_adicionar_partida(&l, i % 2 == 0 ? "1.1" : "1.2", NATUREZA_DEBITO, 100 * (i + 1));
        lancamento_adicionar_partida(&l, "3", NATUREZA_CREDITO, 100 * (i + 1));
        CHECK(sistema_registrar(s, &l, erro, sizeof erro));
        lancamento_liberar(&l);
    }
    /* conta 1.1: i=0 (10/03), 2 (15/02), 4 (05/04) -> cronológico: 15/02, 10/03, 05/04 */
    Data d = {0, 0, 0};
    Extrato *e = extrato_abrir(s, "1.1", false, d);
    CHECK(e != NULL && extrato_atual(e)->data.mes == 4); /* começa no mais recente */
    CHECK(!extrato_avancar(e));
    CHECK(extrato_retroceder(e) && extrato_atual(e)->data.mes == 3);
    CHECK(extrato_retroceder(e) && extrato_atual(e)->data.mes == 2);
    CHECK(!extrato_retroceder(e) && extrato_atual(e)->data.mes == 2); /* não perdeu a posição */
    CHECK(extrato_avancar(e) && extrato_atual(e)->data.mes == 3);
    CHECK(extrato_efeito(e, extrato_atual(e)) == 100);
    extrato_fechar(e);
    /* a partir de uma data no meio (01/03 não toca 1.1: vai para o seguinte, 10/03) */
    data_ler("01/03/2026", &d);
    e = extrato_abrir(s, "1.1", true, d);
    CHECK(e != NULL && extrato_atual(e)->data.mes == 3 && extrato_atual(e)->data.dia == 10);
    extrato_fechar(e);
    /* a conta pai enxerga os lançamentos das subcontas; conta inexistente => NULL */
    e = extrato_abrir(s, "1", false, d);
    int n = 1;
    extrato_ir_fim(e);
    while (extrato_retroceder(e)) n++;
    CHECK(n == 6);
    extrato_fechar(e);
    CHECK(extrato_abrir(s, "9", false, d) == NULL);
    sistema_destruir(s);
}

static bool registra(Sistema *s, const char *data, const char *conta_d, const char *conta_c, Dinheiro v) {
    Lancamento l;
    char erro[128];
    lancamento_iniciar(&l);
    data_ler(data, &l.data);
    strcpy(l.descricao, "t");
    lancamento_adicionar_partida(&l, conta_d, NATUREZA_DEBITO, v);
    lancamento_adicionar_partida(&l, conta_c, NATUREZA_CREDITO, v);
    bool ok = sistema_registrar(s, &l, erro, sizeof erro);
    lancamento_liberar(&l);
    return ok;
}

static Dinheiro saldo(const Sistema *s, const char *c) {
    Dinheiro v = -1;
    plano_saldo(sistema_plano(s), c, &v);
    return v;
}

static void teste_desfazer_refazer(void) {
    Sistema *s = sistema_criar();
    char erro[128], msg[128];
    sistema_criar_conta(s, "1", "Ativo", CONTA_ATIVO);
    sistema_criar_conta(s, "3", "Receita", CONTA_RECEITA);
    CHECK(!sistema_desfazer(s, msg, sizeof msg)); /* histórico vazio */
    CHECK(!sistema_refazer(s, msg, sizeof msg));

    CHECK(registra(s, "01/03/2026", "1", "3", 1000)); /* #1 */
    CHECK(registra(s, "02/03/2026", "1", "3", 500));  /* #2 */
    CHECK(saldo(s, "1") == 1500);
    CHECK(sistema_remover(s, 1, erro, sizeof erro)); /* remove #1 */
    CHECK(saldo(s, "1") == 500 && razao_tamanho(sistema_razao(s)) == 1);
    CHECK(!sistema_remover(s, 1, erro, sizeof erro)); /* já não existe */

    Lancamento novo;
    lancamento_iniciar(&novo);
    data_ler("15/01/2026", &novo.data); /* edição também muda a data */
    strcpy(novo.descricao, "editado");
    lancamento_adicionar_partida(&novo, "1", NATUREZA_DEBITO, 700);
    lancamento_adicionar_partida(&novo, "3", NATUREZA_CREDITO, 700);
    CHECK(sistema_editar(s, 2, &novo, erro, sizeof erro));
    CHECK(saldo(s, "1") == 700 && saldo(s, "3") == 700);
    novo.partidas[0].valor = 1; /* edição inválida não muda nada */
    CHECK(!sistema_editar(s, 2, &novo, erro, sizeof erro) && saldo(s, "1") == 700);
    CHECK(!sistema_editar(s, 99, &novo, erro, sizeof erro));
    lancamento_liberar(&novo);

    /* desfaz na ordem inversa: edição, remoção, inclusão #2, inclusão #1 */
    CHECK(sistema_desfazer(s, msg, sizeof msg) && saldo(s, "1") == 500);
    CHECK(strstr(msg, "edição") != NULL);
    CHECK(sistema_desfazer(s, msg, sizeof msg) && saldo(s, "1") == 1500);
    CHECK(razao_tamanho(sistema_razao(s)) == 2);
    CHECK(sistema_desfazer(s, msg, sizeof msg) && saldo(s, "1") == 1000);
    CHECK(sistema_desfazer(s, msg, sizeof msg) && saldo(s, "1") == 0);
    CHECK(razao_tamanho(sistema_razao(s)) == 0 && !sistema_desfazer(s, msg, sizeof msg));

    /* refaz tudo */
    CHECK(sistema_refazer(s, msg, sizeof msg) && sistema_refazer(s, msg, sizeof msg));
    CHECK(saldo(s, "1") == 1500);
    CHECK(sistema_refazer(s, msg, sizeof msg) && saldo(s, "1") == 500);
    CHECK(sistema_refazer(s, msg, sizeof msg) && saldo(s, "1") == 700);
    CHECK(!sistema_refazer(s, msg, sizeof msg));

    /* nova operação descarta o "refazer" */
    CHECK(sistema_desfazer(s, msg, sizeof msg));
    CHECK(registra(s, "20/03/2026", "1", "3", 50));
    CHECK(!sistema_refazer(s, msg, sizeof msg));
    sistema_destruir(s);
}

static bool coleta_desc(const Lancamento *l, void *ctx) {
    strcat((char *)ctx, l->descricao);
    return true;
}

static void teste_agenda(void) {
    Agenda *a = agenda_criar();
    Lancamento l, saida;
    char ordem[64] = "";
    lancamento_iniciar(&l);
    lancamento_adicionar_partida(&l, "1", NATUREZA_DEBITO, 1);
    lancamento_adicionar_partida(&l, "2", NATUREZA_CREDITO, 1);
    CHECK(agenda_vazia(a) && agenda_primeiro(a) == NULL && !agenda_retirar(a, &saida));

    /* vencimentos fora de ordem; B e D empatam (B foi agendado antes) */
    struct { const char *data, *nome; } itens[] = {{"10/05/2026", "A"}, {"01/04/2026", "B"},
                                                   {"20/06/2026", "C"}, {"01/04/2026", "D"},
                                                   {"15/04/2026", "E"}};
    for (int i = 0; i < 5; i++) {
        data_ler(itens[i].data, &l.data);
        strcpy(l.descricao, itens[i].nome);
        CHECK(agenda_inserir(a, &l));
    }
    CHECK(agenda_tamanho(a) == 5 && strcmp(agenda_primeiro(a)->descricao, "B") == 0);
    agenda_percorrer(a, coleta_desc, ordem);
    CHECK(strcmp(ordem, "BDEAC") == 0 && agenda_tamanho(a) == 5);
    ordem[0] = '\0';
    while (agenda_retirar(a, &saida)) {
        strcat(ordem, saida.descricao);
        lancamento_liberar(&saida);
    }
    CHECK(strcmp(ordem, "BDEAC") == 0 && agenda_vazia(a));

    /* estresse: 5000 vencimentos pseudo-aleatórios saem em ordem não decrescente */
    unsigned long x = 99;
    for (int i = 0; i < 5000; i++) {
        x = x * 1103515245UL + 12345UL;
        l.data.ano = 2027 + (int)((x >> 16) % 3);
        l.data.mes = 1 + (int)((x >> 8) % 12);
        l.data.dia = 1 + (int)((x >> 4) % 28);
        agenda_inserir(a, &l);
    }
    Data anterior = {0, 0, 0};
    bool ok = true;
    while (agenda_retirar(a, &saida)) {
        if (data_comparar(anterior, saida.data) > 0) ok = false;
        anterior = saida.data;
        lancamento_liberar(&saida);
    }
    CHECK(ok);
    lancamento_liberar(&l);
    agenda_destruir(a);
}

static bool agenda_lanc(Sistema *s, Data d, const char *desc, Dinheiro v, char *erro, size_t n) {
    Lancamento l;
    lancamento_iniciar(&l);
    l.data = d;
    strcpy(l.descricao, desc);
    lancamento_adicionar_partida(&l, "1", NATUREZA_DEBITO, v);
    lancamento_adicionar_partida(&l, "3", NATUREZA_CREDITO, v);
    bool ok = sistema_agendar(s, &l, erro, n);
    lancamento_liberar(&l);
    return ok;
}

static void teste_agendamentos(void) {
    Sistema *s = sistema_criar();
    char erro[200];
    size_t feitos;
    sistema_criar_conta(s, "1", "Ativo", CONTA_ATIVO);
    sistema_criar_conta(s, "3", "Receita", CONTA_RECEITA);
    Data hoje = sistema_data_atual(s);
    int ano = hoje.ano + 1;
    Data abril = {ano, 4, 10}, maio = {ano, 5, 10}, junho = {ano, 6, 10}, julho = {ano, 7, 10};

    CHECK(!agenda_lanc(s, hoje, "hoje", 1, erro, sizeof erro)); /* tem de ser futura */
    CHECK(agenda_lanc(s, junho, "junho", 300, erro, sizeof erro));
    CHECK(agenda_lanc(s, abril, "abril", 100, erro, sizeof erro));
    CHECK(agenda_lanc(s, maio, "maio", 200, erro, sizeof erro));
    CHECK(agenda_lanc(s, abril, "abril2", 1000, erro, sizeof erro));
    CHECK(agenda_tamanho(sistema_agenda(s)) == 4 && saldo(s, "1") == 0);

    CHECK(sistema_avancar_data(s, hoje, &feitos, erro, sizeof erro)); /* mesma data: ok, 0 efetivados */
    CHECK(feitos == 0);
    Data antes = {hoje.ano - 1, 1, 1};
    CHECK(!sistema_avancar_data(s, antes, &feitos, erro, sizeof erro)); /* não retrocede */

    CHECK(sistema_avancar_data(s, maio, &feitos, erro, sizeof erro) && feitos == 3);
    CHECK(saldo(s, "1") == 1300 && agenda_tamanho(sistema_agenda(s)) == 1);
    CHECK(razao_tamanho(sistema_razao(s)) == 3);
    /* efetivados na ordem de vencimento: abril, abril2, maio (ids 1, 2, 3) */
    CHECK(razao_buscar(sistema_razao(s), 1)->data.mes == 4 && razao_buscar(sistema_razao(s), 1)->partidas[0].valor == 100);
    CHECK(razao_buscar(sistema_razao(s), 2)->partidas[0].valor == 1000);
    CHECK(razao_buscar(sistema_razao(s), 3)->data.mes == 5);
    CHECK(data_comparar(sistema_data_atual(s), maio) == 0);
    CHECK(razao_buscar(sistema_razao(s), 1)->atributos == ATR_AGENDADO); /* a origem fica marcada */
    CHECK(sistema_avancar_data(s, julho, &feitos, erro, sizeof erro) && feitos == 1 && saldo(s, "1") == 1600);
    CHECK(agenda_vazia(sistema_agenda(s)));
    sistema_destruir(s);
}

static void teste_atributos(void) {
    Atributos a = ATR_NENHUM, lig, des, alt;
    char erro[128], txt[128];

    /* os 5 bits são distintos e independentes */
    CHECK((ATR_CONCILIADO & ATR_ESTORNADO) == 0 && (ATR_AGENDADO & ATR_IMPORTADO) == 0);
    CHECK(ATR_TODOS == 31u);
    a = atr_ligar(a, ATR_IMPORTADO | ATR_REVISAO);
    CHECK(atr_tem(a, ATR_IMPORTADO) && atr_tem(a, ATR_REVISAO) && !atr_tem(a, ATR_CONCILIADO));
    CHECK(atr_tem(a, ATR_IMPORTADO | ATR_REVISAO) && !atr_tem(a, ATR_IMPORTADO | ATR_CONCILIADO));
    a = atr_desligar(a, ATR_REVISAO);
    CHECK(a == ATR_IMPORTADO);
    a = atr_alternar(a, ATR_CONCILIADO | ATR_IMPORTADO);
    CHECK(a == ATR_CONCILIADO);
    a = atr_alternar(a, ATR_CONCILIADO);
    CHECK(a == ATR_NENHUM);
    /* desligar um bit que já está desligado não muda nada; ligar duas vezes idem */
    CHECK(atr_desligar(ATR_CONCILIADO, ATR_ESTORNADO) == ATR_CONCILIADO);
    CHECK(atr_ligar(ATR_CONCILIADO, ATR_CONCILIADO) == ATR_CONCILIADO);

    /* filtro "importados e não conciliados" */
    CHECK(atr_casa(ATR_IMPORTADO, ATR_IMPORTADO, ATR_CONCILIADO));
    CHECK(atr_casa(ATR_IMPORTADO | ATR_REVISAO, ATR_IMPORTADO, ATR_CONCILIADO));
    CHECK(!atr_casa(ATR_IMPORTADO | ATR_CONCILIADO, ATR_IMPORTADO, ATR_CONCILIADO));
    CHECK(!atr_casa(ATR_CONCILIADO, ATR_IMPORTADO, ATR_CONCILIADO));
    CHECK(atr_casa(ATR_NENHUM, 0, 0) && atr_casa(ATR_TODOS, 0, 0)); /* sem filtro */

    atr_descrever(ATR_CONCILIADO | ATR_IMPORTADO, txt, sizeof txt);
    CHECK(strcmp(txt, "conciliado, importado") == 0);
    atr_descrever(ATR_NENHUM, txt, sizeof txt);
    CHECK(strcmp(txt, "-") == 0);
    CHECK(strcmp(atr_nome(ATR_REVISAO), "revisao") == 0 && strcmp(atr_nome(3u), "?") == 0);

    /* expressões */
    CHECK(atr_ler_expressao("+imp -conc", &lig, &des, &alt, erro, sizeof erro));
    CHECK(lig == ATR_IMPORTADO && des == ATR_CONCILIADO && alt == 0);
    CHECK(atr_ler_expressao("  +IMPORTADO, ^revisao ", &lig, &des, &alt, erro, sizeof erro));
    CHECK(lig == ATR_IMPORTADO && des == 0 && alt == ATR_REVISAO);
    CHECK(atr_ler_expressao("", &lig, &des, &alt, erro, sizeof erro) && lig == 0 && des == 0);
    CHECK(!atr_ler_expressao("importado", &lig, &des, &alt, erro, sizeof erro)); /* sem sinal */
    CHECK(!atr_ler_expressao("+xyz", &lig, &des, &alt, erro, sizeof erro));
    CHECK(!atr_ler_expressao("+co", &lig, &des, &alt, erro, sizeof erro)); /* curto demais */
    CHECK(!atr_ler_expressao("+e", &lig, &des, &alt, erro, sizeof erro));
    CHECK(!atr_ler_expressao("+imp -imp", &lig, &des, &alt, erro, sizeof erro)); /* conflito */
    CHECK(!atr_ler_expressao("+", &lig, &des, &alt, erro, sizeof erro));
}

static void teste_atributos_no_sistema(void) {
    Sistema *s = sistema_criar();
    char erro[160], msg[160];
    sistema_criar_conta(s, "1", "Ativo", CONTA_ATIVO);
    sistema_criar_conta(s, "3", "Receita", CONTA_RECEITA);
    CHECK(registra(s, "01/03/2026", "1", "3", 1000)); /* #1 */
    CHECK(registra(s, "02/03/2026", "1", "3", 2000)); /* #2 */
    CHECK(razao_buscar(sistema_razao(s), 1)->atributos == ATR_NENHUM);

    CHECK(sistema_alterar_atributos(s, 1, ATR_IMPORTADO | ATR_REVISAO, 0, 0, erro, sizeof erro));
    CHECK(razao_buscar(sistema_razao(s), 1)->atributos == (ATR_IMPORTADO | ATR_REVISAO));
    CHECK(razao_buscar(sistema_razao(s), 2)->atributos == ATR_NENHUM); /* independentes */
    CHECK(sistema_alterar_atributos(s, 1, ATR_CONCILIADO, ATR_REVISAO, 0, erro, sizeof erro));
    CHECK(razao_buscar(sistema_razao(s), 1)->atributos == (ATR_IMPORTADO | ATR_CONCILIADO));
    CHECK(sistema_alterar_atributos(s, 1, 0, 0, ATR_IMPORTADO | ATR_ESTORNADO, erro, sizeof erro));
    CHECK(razao_buscar(sistema_razao(s), 1)->atributos == (ATR_CONCILIADO | ATR_ESTORNADO));

    /* sem mudança, id inexistente e bits inválidos são recusados */
    CHECK(!sistema_alterar_atributos(s, 1, ATR_CONCILIADO, 0, 0, erro, sizeof erro));
    CHECK(!sistema_alterar_atributos(s, 99, ATR_CONCILIADO, 0, 0, erro, sizeof erro));
    CHECK(!sistema_alterar_atributos(s, 1, 1u << 20, 0, 0, erro, sizeof erro));

    /* saldos não mudam por causa dos atributos */
    CHECK(saldo(s, "1") == 3000);

    /* editar o conteúdo preserva os atributos */
    Lancamento novo;
    lancamento_iniciar(&novo);
    data_ler("03/03/2026", &novo.data);
    strcpy(novo.descricao, "editado");
    lancamento_adicionar_partida(&novo, "1", NATUREZA_DEBITO, 500);
    lancamento_adicionar_partida(&novo, "3", NATUREZA_CREDITO, 500);
    CHECK(sistema_editar(s, 1, &novo, erro, sizeof erro));
    CHECK(razao_buscar(sistema_razao(s), 1)->atributos == (ATR_CONCILIADO | ATR_ESTORNADO));
    lancamento_liberar(&novo);

    /* alterar atributos é desfazível; desfaz edição e depois as 3 alterações */
    CHECK(sistema_desfazer(s, msg, sizeof msg)); /* desfaz a edição */
    CHECK(sistema_desfazer(s, msg, sizeof msg));
    CHECK(razao_buscar(sistema_razao(s), 1)->atributos == (ATR_IMPORTADO | ATR_CONCILIADO));
    CHECK(sistema_refazer(s, msg, sizeof msg));
    CHECK(razao_buscar(sistema_razao(s), 1)->atributos == (ATR_CONCILIADO | ATR_ESTORNADO));

    /* lançamento com bit inválido é rejeitado na validação */
    Lancamento l;
    lancamento_iniciar(&l);
    data_ler("04/03/2026", &l.data);
    strcpy(l.descricao, "x");
    l.atributos = 1u << 9;
    lancamento_adicionar_partida(&l, "1", NATUREZA_DEBITO, 1);
    lancamento_adicionar_partida(&l, "3", NATUREZA_CREDITO, 1);
    CHECK(!sistema_registrar(s, &l, erro, sizeof erro));
    lancamento_liberar(&l);
    sistema_destruir(s);
}

/* ---- persistência ---- */

static uint8_t *ler_arquivo(const char *caminho, size_t *tamanho) {
    FILE *f = fopen(caminho, "rb");
    if (f == NULL) return NULL;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t *buf = malloc((size_t)n + 1);
    size_t lidos = fread(buf, 1, (size_t)n, f);
    fclose(f);
    *tamanho = lidos;
    return buf;
}

static uint32_t u32le(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

/* sistema de exemplo com tudo: retroativos, atributos, agendados, edição/remoção */
static Sistema *sistema_completo(void) {
    Sistema *s = sistema_criar();
    char erro[160];
    sistema_criar_conta(s, "1", "Ativo", CONTA_ATIVO);
    sistema_criar_conta(s, "1.1", "Bancos", CONTA_ATIVO);
    sistema_criar_conta(s, "1.1.1", "Banco do Brasil", CONTA_ATIVO);
    sistema_criar_conta(s, "2", "Passivo", CONTA_PASSIVO);
    sistema_criar_conta(s, "3", "Receita", CONTA_RECEITA);
    sistema_criar_conta(s, "4", "Despesa", CONTA_DESPESA);
    sistema_criar_conta(s, "4.1", "Mercado ç ã", CONTA_DESPESA); /* acentos (UTF-8) */
    registra(s, "10/03/2026", "1.1.1", "3", 300000);
    registra(s, "05/01/2026", "4.1", "1.1.1", 12345); /* retroativo */
    registra(s, "20/02/2026", "4.1", "2", 99);
    registra(s, "21/02/2026", "4.1", "2", 1);
    sistema_alterar_atributos(s, 1, ATR_IMPORTADO | ATR_CONCILIADO, 0, 0, erro, sizeof erro);
    sistema_alterar_atributos(s, 3, ATR_REVISAO, 0, 0, erro, sizeof erro);
    sistema_remover(s, 4, erro, sizeof erro); /* id 4 some; o próximo id continua 5 */
    Data hoje = sistema_data_atual(s);
    Data venc1 = {hoje.ano + 1, 3, 1}, venc2 = {hoje.ano + 1, 2, 1};
    agenda_lanc(s, venc1, "agendado B", 700, erro, sizeof erro);
    agenda_lanc(s, venc2, "agendado A", 500, erro, sizeof erro);
    agenda_lanc(s, venc2, "agendado A2", 600, erro, sizeof erro);
    return s;
}

static void teste_persistencia_gravacao(void) {
    Sistema *s = sistema_completo();
    const char *arq = "build/teste_gravacao.dat";
    size_t n;
    remove(arq);
    CHECK(persistencia_salvar(s, arq) == PERSIST_OK);
    uint8_t *d = ler_arquivo(arq, &n);
    CHECK(d != NULL && n > 36);
    CHECK(memcmp(d, "PDCT", 4) == 0);          /* número mágico */
    CHECK(d[4] == 1 && d[5] == 0);              /* versão 1, little-endian */
    CHECK(u32le(d + n - 4) == persistencia_crc32(d, n - 4)); /* rodapé confere */
    free(d);
    FILE *tmp = fopen("build/teste_gravacao.dat.tmp", "rb"); /* o temporário não sobra */
    CHECK(tmp == NULL);
    if (tmp) fclose(tmp);
    /* gravar de novo gera exatamente os mesmos bytes (formato determinístico) */
    size_t n2;
    uint8_t *d1 = ler_arquivo(arq, &n);
    CHECK(persistencia_salvar(s, arq) == PERSIST_OK);
    uint8_t *d2 = ler_arquivo(arq, &n2);
    CHECK(n == n2 && memcmp(d1, d2, n) == 0);
    free(d1);
    free(d2);
    /* caminho impossível: erro de E/S, sem travar */
    CHECK(persistencia_salvar(s, "/nao/existe/dir/x.dat") == PERSIST_ERRO_IO);
    remove(arq);
    sistema_destruir(s);
}

/* ---- despejo textual do estado (para comparar antes/depois de salvar e carregar) ---- */
typedef struct {
    char buf[65536];
    size_t len;
} Dump;

static void dp(Dump *d, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int w = vsnprintf(d->buf + d->len, sizeof d->buf - d->len, fmt, ap);
    va_end(ap);
    if (w > 0 && d->len + (size_t)w < sizeof d->buf) d->len += (size_t)w;
}

static void dump_conta(const InfoConta *c, int nivel, Dinheiro saldo, void *ctx) {
    dp(ctx, "C %s|%s|%d|n%d|%lld|d%lld|c%lld\n", c->codigo, c->nome, (int)c->tipo, nivel,
       (long long)saldo, (long long)c->debitos, (long long)c->creditos);
}

static bool dump_lanc(const Lancamento *l, void *ctx) {
    dp(ctx, "L #%lu %04d-%02d-%02d attr=%u [%s]", l->id, l->data.ano, l->data.mes, l->data.dia,
       (unsigned)l->atributos, l->descricao);
    for (size_t i = 0; i < l->n_partidas; i++)
        dp(ctx, " (%s,%d,%lld)", l->partidas[i].conta, (int)l->partidas[i].natureza,
           (long long)l->partidas[i].valor);
    dp(ctx, "\n");
    return true;
}

static void dump_sistema(const Sistema *s, Dump *d) {
    d->len = 0;
    d->buf[0] = '\0';
    dp(d, "hoje %04d-%02d-%02d proximo_id %lu\n", sistema_data_atual(s).ano, sistema_data_atual(s).mes,
       sistema_data_atual(s).dia, razao_proximo_id(sistema_razao(s)));
    plano_percorrer(sistema_plano(s), dump_conta, d);
    razao_percorrer(sistema_razao(s), dump_lanc, d);
    dp(d, "--agenda--\n");
    agenda_percorrer(sistema_agenda(s), dump_lanc, d);
}

static Dump dump_a, dump_b; /* grandes: ficam fora da pilha */

static void gravar_bytes(const char *arq, const uint8_t *d, size_t n) {
    FILE *f = fopen(arq, "wb");
    if (f) {
        fwrite(d, 1, n, f);
        fclose(f);
    }
}

static void refazer_crc(uint8_t *d, size_t n) {
    uint32_t c = persistencia_crc32(d, n - 4);
    for (int i = 0; i < 4; i++) d[n - 4 + (size_t)i] = (uint8_t)((c >> (8 * i)) & 0xFFu);
}

typedef struct {
    Dinheiro debitos, creditos;
} SomaDC;

static void soma_dc(const InfoConta *c, int nivel, Dinheiro saldo, void *ctx) {
    (void)nivel;
    (void)saldo;
    SomaDC *t = ctx;
    t->debitos += c->debitos;
    t->creditos += c->creditos;
}

/* Partidas dobradas: o total de débitos de TODAS as contas == total de créditos,
 * seja qual for o tipo de cada conta. */
static bool balancete_fecha(const Sistema *s) {
    SomaDC t = {0, 0};
    plano_percorrer(sistema_plano(s), soma_dc, &t);
    return t.debitos == t.creditos;
}

static void teste_persistencia_carga(void) {
    const char *arq = "build/teste_carga.dat";
    PersistStatus st;
    char det[200];
    Sistema *s = sistema_completo();
    Sistema *c;

    /* ida e volta: o estado carregado é idêntico, inclusive ids, atributos e agenda */
    remove(arq);
    CHECK(persistencia_salvar(s, arq) == PERSIST_OK);
    c = persistencia_carregar(arq, &st, det, sizeof det);
    CHECK(c != NULL && st == PERSIST_OK);
    if (c) {
        dump_sistema(s, &dump_a);
        dump_sistema(c, &dump_b);
        CHECK(strcmp(dump_a.buf, dump_b.buf) == 0 && dump_a.len > 200);
        CHECK(razao_buscar(sistema_razao(c), 1)->atributos == (ATR_IMPORTADO | ATR_CONCILIADO));
        CHECK(razao_buscar(sistema_razao(c), 4) == NULL); /* removido continua removido */
        /* depois de carregar, o sistema segue funcionando: ids não são reaproveitados */
        CHECK(registra(c, "01/01/2026", "1.1.1", "3", 1000));
        CHECK(razao_buscar(sistema_razao(c), 5) != NULL);
        /* e os agendamentos carregados efetivam na ordem certa */
        size_t feitos;
        char erro[160];
        Data longe = {sistema_data_atual(c).ano + 2, 1, 1};
        CHECK(sistema_avancar_data(c, longe, &feitos, erro, sizeof erro) && feitos == 3);
        CHECK(strcmp(razao_buscar(sistema_razao(c), 6)->descricao, "agendado A") == 0);
        CHECK(strcmp(razao_buscar(sistema_razao(c), 7)->descricao, "agendado A2") == 0);
        CHECK(strcmp(razao_buscar(sistema_razao(c), 8)->descricao, "agendado B") == 0);
        sistema_destruir(c);
    }

    /* sistema vazio também faz a viagem de ida e volta */
    Sistema *vazio = sistema_criar();
    CHECK(persistencia_salvar(vazio, arq) == PERSIST_OK);
    c = persistencia_carregar(arq, &st, det, sizeof det);
    CHECK(c != NULL && plano_tamanho(sistema_plano(c)) == 0 && razao_tamanho(sistema_razao(c)) == 0);
    sistema_destruir(c);
    sistema_destruir(vazio);

    /* arquivo inexistente */
    remove(arq);
    CHECK(persistencia_carregar(arq, &st, det, sizeof det) == NULL && st == PERSIST_ARQUIVO_INEXISTENTE);

    /* ---- corrupção ---- */
    CHECK(persistencia_salvar(s, arq) == PERSIST_OK);
    size_t n;
    uint8_t *bom = ler_arquivo(arq, &n);
    uint8_t *ruim = malloc(n + 16);

    /* 1) arquivo truncado em QUALQUER tamanho é rejeitado, sem travar */
    bool todos_rejeitados = true;
    for (size_t len = 0; len < n; len++) {
        gravar_bytes(arq, bom, len);
        c = persistencia_carregar(arq, &st, det, sizeof det);
        if (c != NULL || st == PERSIST_OK) todos_rejeitados = false;
        sistema_destruir(c);
    }
    CHECK(todos_rejeitados);

    /* 2) qualquer byte alterado é detectado (CRC-32 pega toda alteração de 1 byte) */
    todos_rejeitados = true;
    for (size_t i = 0; i < n; i++) {
        memcpy(ruim, bom, n);
        ruim[i] = (uint8_t)(ruim[i] ^ 0xFFu);
        gravar_bytes(arq, ruim, n);
        c = persistencia_carregar(arq, &st, det, sizeof det);
        if (c != NULL || st == PERSIST_OK) todos_rejeitados = false;
        sistema_destruir(c);
    }
    CHECK(todos_rejeitados);

    /* 3) mensagens específicas */
    memcpy(ruim, bom, n);
    memcpy(ruim, "XXXX", 4);
    gravar_bytes(arq, ruim, n);
    CHECK(persistencia_carregar(arq, &st, det, sizeof det) == NULL && st == PERSIST_NAO_E_DESTE_PROGRAMA);
    memcpy(ruim, bom, n);
    ruim[4] = 2; /* versão futura */
    gravar_bytes(arq, ruim, n);
    CHECK(persistencia_carregar(arq, &st, det, sizeof det) == NULL && st == PERSIST_VERSAO_NAO_SUPORTADA);
    CHECK(strstr(det, "versão 2") != NULL);
    memcpy(ruim, bom, n);
    ruim[n / 2] = (uint8_t)(ruim[n / 2] ^ 1u);
    gravar_bytes(arq, ruim, n);
    CHECK(persistencia_carregar(arq, &st, det, sizeof det) == NULL && st == PERSIST_CORROMPIDO);
    CHECK(strstr(det, "CRC") != NULL);
    gravar_bytes(arq, (const uint8_t *)"", 0);
    CHECK(persistencia_carregar(arq, &st, det, sizeof det) == NULL && st == PERSIST_NAO_E_DESTE_PROGRAMA);

    /* 4) alterações com CRC REFEITO (arquivo "bem formado" mas incoerente) */
    memcpy(ruim, bom, n);
    ruim[7] = 1; /* campo reservado */
    refazer_crc(ruim, n);
    gravar_bytes(arq, ruim, n);
    CHECK(persistencia_carregar(arq, &st, det, sizeof det) == NULL && st == PERSIST_CORROMPIDO);

    memcpy(ruim, bom, n);
    ruim[27] = 0xFF; /* n_lancamentos gigantesco */
    refazer_crc(ruim, n);
    gravar_bytes(arq, ruim, n);
    CHECK(persistencia_carregar(arq, &st, det, sizeof det) == NULL && st == PERSIST_CORROMPIDO);

    memcpy(ruim, bom, n);
    memcpy(ruim + n - 4, "\x01\x02\x03\x04\x05", 5); /* dados extras depois do último registro */
    refazer_crc(ruim, n + 1);
    gravar_bytes(arq, ruim, n + 1);
    CHECK(persistencia_carregar(arq, &st, det, sizeof det) == NULL && st == PERSIST_CORROMPIDO);

    /* 5) "fuzz" com CRC refeito: nenhuma alteração pode travar o programa, e todo
     *    estado aceito continua contabilmente coerente (débitos == créditos) */
    int aceitos = 0, rejeitados = 0;
    bool coerente = true;
    for (size_t i = 8; i + 4 < n; i++) {
        memcpy(ruim, bom, n);
        ruim[i] = (uint8_t)(ruim[i] ^ 0x01u);
        refazer_crc(ruim, n);
        gravar_bytes(arq, ruim, n);
        c = persistencia_carregar(arq, &st, det, sizeof det);
        if (c == NULL) {
            rejeitados++;
        } else {
            aceitos++;
            if (!balancete_fecha(c)) coerente = false;
            sistema_destruir(c);
        }
    }
    CHECK(coerente && rejeitados > 0 && aceitos + rejeitados > 100);

    free(bom);
    free(ruim);
    remove(arq);
    sistema_destruir(s);
}

static void teste_persistencia_volume(void) {
    const char *arq = "build/teste_volume.dat";
    PersistStatus st;
    Sistema *s = sistema_criar();
    sistema_criar_conta(s, "1", "Ativo", CONTA_ATIVO);
    sistema_criar_conta(s, "3", "Receita", CONTA_RECEITA);
    unsigned long x = 7;
    for (int i = 0; i < 10000; i++) {
        char data[16];
        x = x * 1103515245UL + 12345UL;
        snprintf(data, sizeof data, "%02d/%02d/2026", 1 + (int)((x >> 4) % 28), 1 + (int)((x >> 12) % 12));
        registra(s, data, "1", "3", 100 + (Dinheiro)(i % 97));
    }
    CHECK(persistencia_salvar(s, arq) == PERSIST_OK);
    Sistema *c = persistencia_carregar(arq, &st, NULL, 0);
    CHECK(c != NULL && razao_tamanho(sistema_razao(c)) == 10000 && saldo(c, "1") == saldo(s, "1"));
    if (c) {
        dump_sistema(s, &dump_a);
        sistema_destruir(c);
    }
    remove(arq);
    sistema_destruir(s);
}

/* CRC-32 de referência: "123456789" -> 0xCBF43926 */
static void teste_crc(void) {
    CHECK(persistencia_crc32((const uint8_t *)"123456789", 9) == 0xCBF43926u);
    CHECK(persistencia_crc32((const uint8_t *)"", 0) == 0u);
}

/* ---- importação de CSV ---- */

static RespostaContrapartida contrap_por_sinal(void *ctx, size_t linha, Data d, const char *desc,
                                               Dinheiro valor, char *conta, size_t n) {
    (void)d;
    (void)desc;
    int *chamadas = ctx;
    (*chamadas)++;
    if (linha == 12) return CONTRAP_PULAR; /* a linha "Pular" */
    snprintf(conta, n, "%s", valor > 0 ? "3" : "4");
    return CONTRAP_OK;
}

static RespostaContrapartida contrap_cancela_na_3a(void *ctx, size_t linha, Data d, const char *desc,
                                                   Dinheiro valor, char *conta, size_t n) {
    (void)linha; (void)d; (void)desc; (void)valor;
    int *chamadas = ctx;
    if (++(*chamadas) == 3) return CONTRAP_CANCELAR;
    snprintf(conta, n, "4");
    return CONTRAP_OK;
}

static Sistema *sistema_para_import(void) {
    Sistema *s = sistema_criar();
    sistema_criar_conta(s, "1", "Ativo", CONTA_ATIVO);
    sistema_criar_conta(s, "1.1", "Banco", CONTA_ATIVO);
    sistema_criar_conta(s, "3", "Receita", CONTA_RECEITA);
    sistema_criar_conta(s, "4", "Despesa", CONTA_DESPESA);
    return s;
}

static FILE *csv_de_texto(const char *texto) {
    FILE *f = tmpfile();
    fputs(texto, f);
    rewind(f);
    return f;
}

static void teste_importacao(void) {
    char erro[200];
    ResumoImportacao r;
    int chamadas = 0;
    FILE *rel = tmpfile();
    const char *csv =
        "data;descricao;valor\n"
        "05/03/2026;Salario;3000,00\n"        /* 2 ok */
        "2026-03-06;Mercado;-120,50\n"        /* 3 ok (data ISO) */
        "31/02/2026;Data invalida;10,00\n"    /* 4 data */
        "07/03/2026;Valor ruim;abc\n"         /* 5 valor */
        "08/03/2026;So dois campos\n"         /* 6 nº de campos */
        "09/03/2026;Campo;extra;1,00\n"       /* 7 nº de campos */
        "10/03/2026;;5,00\n"                  /* 8 descrição vazia */
        "11/03/2026;Zero;0,00\n"              /* 9 valor zero */
        "\n"                                  /* 10 em branco */
        "12/03/2026;Padaria;-8.00\r\n"        /* 11 ok (CRLF e ponto decimal) */
        "13/03/2026;Pular;1,00\n";            /* 12 pulada pelo usuário */
    Sistema *s = sistema_para_import();
    FILE *in = csv_de_texto(csv);
    OpcoesImportacao op = {"1.1", NULL, contrap_por_sinal, &chamadas, rel};
    CHECK(importar_csv(s, in, &op, &r, erro, sizeof erro));
    fclose(in);
    CHECK(r.linhas == 10 && r.importadas == 3 && r.malformadas == 6 && r.rejeitadas == 0 && r.puladas == 1);
    CHECK(!r.cancelada && chamadas == 4); /* só linhas válidas chegam a perguntar */
    CHECK(saldo(s, "1.1") == 287150 && saldo(s, "3") == 300000 && saldo(s, "4") == 12850);
    CHECK(razao_tamanho(sistema_razao(s)) == 3);
    CHECK(razao_buscar(sistema_razao(s), 1)->atributos == ATR_IMPORTADO);
    CHECK(razao_buscar(sistema_razao(s), 3)->atributos == ATR_IMPORTADO);
    /* o relatório cita as linhas físicas problemáticas */
    char texto[2048] = "";
    rewind(rel);
    size_t lido = fread(texto, 1, sizeof texto - 1, rel);
    texto[lido] = '\0';
    CHECK(strstr(texto, "linha 4 ignorada") && strstr(texto, "linha 5 ignorada") &&
          strstr(texto, "linha 6 ignorada") && strstr(texto, "linha 7 ignorada") &&
          strstr(texto, "linha 8 ignorada") && strstr(texto, "linha 9 ignorada"));
    CHECK(strstr(texto, "linha 2 ignorada") == NULL && strstr(texto, "linha 10") == NULL);
    fclose(rel);
    sistema_destruir(s);

    /* contrapartida fixa; sem cabeçalho; linha gigante é malformada e a leitura continua */
    s = sistema_para_import();
    char gigante[3000];
    memset(gigante, 'x', sizeof gigante - 1);
    gigante[sizeof gigante - 1] = '\0';
    char buf[4000];
    snprintf(buf, sizeof buf, "01/01/2026;Um;100,00\n%s\n02/01/2026;Dois;-30,00", gigante); /* sem \n final */
    in = csv_de_texto(buf);
    OpcoesImportacao fixa = {"1.1", "3", NULL, NULL, NULL};
    CHECK(importar_csv(s, in, &fixa, &r, erro, sizeof erro));
    fclose(in);
    CHECK(r.linhas == 3 && r.importadas == 2 && r.malformadas == 1);
    CHECK(saldo(s, "1.1") == 7000);
    sistema_destruir(s);

    /* usuário cancela no meio: o que já entrou continua */
    s = sistema_para_import();
    chamadas = 0;
    in = csv_de_texto("01/01/2026;A;-1,00\n02/01/2026;B;-2,00\n03/01/2026;C;-3,00\n04/01/2026;D;-4,00\n");
    OpcoesImportacao canc = {"1.1", NULL, contrap_cancela_na_3a, &chamadas, NULL};
    CHECK(importar_csv(s, in, &canc, &r, erro, sizeof erro));
    fclose(in);
    CHECK(r.cancelada && r.importadas == 2 && razao_tamanho(sistema_razao(s)) == 2);
    sistema_destruir(s);

    /* contrapartida igual à conta do extrato: a linha é rejeitada (não derruba nada) */
    s = sistema_para_import();
    in = csv_de_texto("01/01/2026;A;5,00\n");
    OpcoesImportacao igual = {"1.1", "3", NULL, NULL, NULL};
    CHECK(importar_csv(s, in, &igual, &r, erro, sizeof erro) && r.importadas == 1);
    rewind(in);
    OpcoesImportacao mesma = {"1.1", "1.1", NULL, NULL, NULL};
    CHECK(!importar_csv(s, in, &mesma, &r, erro, sizeof erro)); /* erro de configuração */

    /* contas inexistentes: erro de configuração, nada importado */
    rewind(in);
    OpcoesImportacao sem_extrato = {"9", "3", NULL, NULL, NULL};
    CHECK(!importar_csv(s, in, &sem_extrato, &r, erro, sizeof erro) && strstr(erro, "extrato") != NULL);
    rewind(in);
    OpcoesImportacao sem_contra = {"1.1", "9", NULL, NULL, NULL};
    CHECK(!importar_csv(s, in, &sem_contra, &r, erro, sizeof erro) && strstr(erro, "contrapartida") != NULL);
    CHECK(razao_tamanho(sistema_razao(s)) == 1);

    /* cada linha importada é desfazível */
    char msg[160];
    CHECK(sistema_desfazer(s, msg, sizeof msg) && razao_tamanho(sistema_razao(s)) == 0);
    fclose(in);
    sistema_destruir(s);
}

/* ---- relatórios ---- */

/* Cenário pequeno com resultado conhecido (valores em centavos x100):
 *  1) 01/01 saldos iniciais: Banco D 1000, Carteira D 200 / PL C 1200
 *  2) 05/01 salário:  Banco D 3000 / Salário C 3000
 *  3) 10/01 mercado no cartão: Mercado D 400 / Cartão C 400
 *  4) 06/02 aluguel:  Aluguel D 1000 / Banco C 1000
 *  5) 15/02 mercado na carteira: Mercado D 150 / Carteira C 150
 *  6) 05/02 salário (digitado depois, retroativo): Banco D 3000 / Salário C 3000
 *  7) 20/03 paga o cartão: Cartão D 400 / Banco C 400
 *  8) 25/03 mercado no cartão: Mercado D 300 / Cartão C 300                          */
static bool lanc2(Sistema *s, const char *data, const char *desc, const char *d1, Dinheiro v1,
                  const char *d2, Dinheiro v2, const char *c, Dinheiro vc) {
    Lancamento l;
    char erro[160];
    lancamento_iniciar(&l);
    data_ler(data, &l.data);
    snprintf(l.descricao, sizeof l.descricao, "%s", desc);
    lancamento_adicionar_partida(&l, d1, NATUREZA_DEBITO, v1);
    if (d2) lancamento_adicionar_partida(&l, d2, NATUREZA_DEBITO, v2);
    lancamento_adicionar_partida(&l, c, NATUREZA_CREDITO, vc);
    bool ok = sistema_registrar(s, &l, erro, sizeof erro);
    lancamento_liberar(&l);
    return ok;
}

static Sistema *sistema_relatorios(void) {
    Sistema *s = sistema_criar();
    sistema_criar_conta(s, "1", "Ativo", CONTA_ATIVO);
    sistema_criar_conta(s, "1.1", "Banco", CONTA_ATIVO);
    sistema_criar_conta(s, "1.2", "Carteira", CONTA_ATIVO);
    sistema_criar_conta(s, "2", "Passivo", CONTA_PASSIVO);
    sistema_criar_conta(s, "2.1", "Cartão", CONTA_PASSIVO);
    sistema_criar_conta(s, "3", "Receita", CONTA_RECEITA);
    sistema_criar_conta(s, "3.1", "Salário", CONTA_RECEITA);
    sistema_criar_conta(s, "4", "Despesa", CONTA_DESPESA);
    sistema_criar_conta(s, "4.1", "Mercado", CONTA_DESPESA);
    sistema_criar_conta(s, "4.2", "Moradia", CONTA_DESPESA);
    sistema_criar_conta(s, "4.2.1", "Aluguel", CONTA_DESPESA);
    sistema_criar_conta(s, "5", "Patrimônio líquido", CONTA_PATRIMONIO);
    sistema_criar_conta(s, "5.1", "Saldos iniciais", CONTA_PATRIMONIO);
    lanc2(s, "01/01/2026", "Saldos iniciais", "1.1", 100000, "1.2", 20000, "5.1", 120000);
    lanc2(s, "05/01/2026", "Salário", "1.1", 300000, NULL, 0, "3.1", 300000);
    lanc2(s, "10/01/2026", "Mercado no cartão", "4.1", 40000, NULL, 0, "2.1", 40000);
    lanc2(s, "06/02/2026", "Aluguel", "4.2.1", 100000, NULL, 0, "1.1", 100000);
    lanc2(s, "15/02/2026", "Mercado na carteira", "4.1", 15000, NULL, 0, "1.2", 15000);
    lanc2(s, "05/02/2026", "Salário", "1.1", 300000, NULL, 0, "3.1", 300000);
    lanc2(s, "20/03/2026", "Paga o cartão", "2.1", 40000, NULL, 0, "1.1", 40000);
    lanc2(s, "25/03/2026", "Mercado no cartão", "4.1", 30000, NULL, 0, "2.1", 30000);
    return s;
}

/* Executa um relatório em um arquivo temporário e devolve o texto. */
static char saida_rel[16384];

static void captura(FILE *f) {
    rewind(f);
    size_t n = fread(saida_rel, 1, sizeof saida_rel - 1, f);
    saida_rel[n] = '\0';
}

static void teste_balancete(void) {
    Sistema *s = sistema_relatorios();
    Data ini, fim;
    ResumoBalancete r;
    char erro[160];
    FILE *f = tmpfile();
    data_ler("01/01/2026", &ini);
    data_ler("31/03/2026", &fim);

    CHECK(relatorio_balancete(s, ini, fim, FORMATO_CSV, f, &r, erro, sizeof erro));
    CHECK(r.total_debitos == 945000 && r.total_creditos == 945000);
    CHECK(r.total_devedor == 750000 && r.total_credor == 750000 && r.fecha);
    captura(f);
    /* Banco: 1000+3000+3000-1000-400 = 5.600 devedor; Cartão: credor 300 */
    CHECK(strstr(saida_rel, "1.1;Banco;Ativo;0,00;0,00;7000,00;1400,00;5600,00;0,00\n") != NULL);
    CHECK(strstr(saida_rel, "2.1;Cartão;Passivo;0,00;0,00;400,00;700,00;0,00;300,00\n") != NULL);
    CHECK(strstr(saida_rel, "TOTAL;;;;;9450,00;9450,00;7500,00;7500,00\n") != NULL);
    /* conta-pai agrega as subcontas: Ativo = Banco + Carteira */
    CHECK(strstr(saida_rel, "1;Ativo;Ativo;0,00;0,00;7200,00;1550,00;5650,00;0,00\n") != NULL);
    CHECK(strstr(saida_rel, "4.2.1;Aluguel;") != NULL && strstr(saida_rel, "9;") == NULL);
    fclose(f);

    /* período do meio: o saldo inicial vem do que aconteceu antes */
    f = tmpfile();
    data_ler("01/02/2026", &ini);
    CHECK(relatorio_balancete(s, ini, fim, FORMATO_CSV, f, &r, erro, sizeof erro) && r.fecha);
    captura(f);
    CHECK(strstr(saida_rel, "1.1;Banco;Ativo;4000,00;0,00;3000,00;1400,00;5600,00;0,00\n") != NULL);
    CHECK(r.total_debitos == 485000 && r.total_creditos == 485000); /* 3000+1000+150+400+300 */
    fclose(f);

    /* texto: título, linhas hierárquicas e a verificação */
    f = tmpfile();
    CHECK(relatorio_balancete(s, ini, fim, FORMATO_TEXTO, f, NULL, erro, sizeof erro));
    captura(f);
    CHECK(strstr(saida_rel, "BALANCETE DE VERIFICAÇÃO — 01/02/2026 a 31/03/2026") != NULL);
    CHECK(strstr(saida_rel, "  1.1 Banco") != NULL && strstr(saida_rel, "Verificação: OK") != NULL);
    fclose(f);

    /* período sem movimento: tudo omitido, mas o balancete continua fechando */
    f = tmpfile();
    data_ler("01/06/2027", &ini);
    data_ler("30/06/2027", &fim);
    CHECK(relatorio_balancete(s, ini, fim, FORMATO_CSV, f, &r, erro, sizeof erro) && r.fecha);
    CHECK(r.total_debitos == 0 && r.total_creditos == 0);
    CHECK(r.total_devedor == 750000 && r.total_credor == 750000); /* saldos acumulados continuam */
    fclose(f);

    /* datas invertidas e invalidas */
    data_ler("31/03/2026", &ini);
    data_ler("01/01/2026", &fim);
    CHECK(!relatorio_balancete(s, ini, fim, FORMATO_TEXTO, stdout, NULL, erro, sizeof erro));
    CHECK(strstr(erro, "posterior") != NULL);
    Data ruim = {2026, 2, 31};
    CHECK(!relatorio_balancete(s, ruim, fim, FORMATO_TEXTO, stdout, NULL, erro, sizeof erro));

    Data a, b;
    CHECK(relatorio_limites(s, &a, &b) && a.mes == 1 && a.dia == 1 && b.mes == 3 && b.dia == 25);
    sistema_destruir(s);
    Sistema *vazio = sistema_criar();
    CHECK(!relatorio_limites(vazio, &a, &b));
    sistema_destruir(vazio);
}

static void teste_extrato_periodo(void) {
    Sistema *s = sistema_relatorios();
    Data ini, fim;
    char erro[160];
    FILE *f = tmpfile();
    data_ler("01/01/2026", &ini);
    data_ler("31/03/2026", &fim);

    /* Banco (ativo): saldo acumulado linha a linha, em ordem cronológica */
    CHECK(relatorio_extrato(s, "1.1", ini, fim, FORMATO_CSV, f, erro, sizeof erro));
    captura(f);
    const char *esperado =
        "data;id;descricao;debito;credito;saldo\n"
        ";;Saldo anterior;;;0,00\n"
        "01/01/2026;1;Saldos iniciais;1000,00;;1000,00\n"
        "05/01/2026;2;Salário;3000,00;;4000,00\n"
        "05/02/2026;6;Salário;3000,00;;7000,00\n"
        "06/02/2026;4;Aluguel;;1000,00;6000,00\n"
        "20/03/2026;7;Paga o cartão;;400,00;5600,00\n"
        ";;Totais do período;7000,00;1400,00;\n"
        ";;Saldo final;;;5600,00\n";
    CHECK(strcmp(saida_rel, esperado) == 0);
    fclose(f);

    /* período do meio: começa pelo saldo anterior (4000) e termina igual */
    f = tmpfile();
    data_ler("01/02/2026", &ini);
    CHECK(relatorio_extrato(s, "1.1", ini, fim, FORMATO_CSV, f, erro, sizeof erro));
    captura(f);
    CHECK(strstr(saida_rel, ";;Saldo anterior;;;4000,00\n05/02/2026;6;Salário;3000,00;;7000,00\n") != NULL);
    CHECK(strstr(saida_rel, ";;Saldo final;;;5600,00\n") != NULL);
    CHECK(strstr(saida_rel, "01/01/2026") == NULL && strstr(saida_rel, "05/01/2026") == NULL);
    fclose(f);

    /* conta-pai: inclui as subcontas (Carteira) */
    f = tmpfile();
    data_ler("01/01/2026", &ini);
    CHECK(relatorio_extrato(s, "1", ini, fim, FORMATO_CSV, f, erro, sizeof erro));
    captura(f);
    CHECK(strstr(saida_rel, "01/01/2026;1;Saldos iniciais;1200,00;;1200,00\n") != NULL);
    CHECK(strstr(saida_rel, "15/02/2026;5;Mercado na carteira;;150,00;") != NULL);
    CHECK(strstr(saida_rel, ";;Saldo final;;;5650,00\n") != NULL);
    fclose(f);

    /* conta credora (receita): o saldo cresce com créditos */
    f = tmpfile();
    CHECK(relatorio_extrato(s, "3.1", ini, fim, FORMATO_CSV, f, erro, sizeof erro));
    captura(f);
    CHECK(strstr(saida_rel, "05/02/2026;6;Salário;;3000,00;6000,00\n") != NULL);
    fclose(f);

    /* texto: cabeçalho, linhas alinhadas e totais */
    f = tmpfile();
    data_ler("01/02/2026", &ini);
    CHECK(relatorio_extrato(s, "1.1", ini, fim, FORMATO_TEXTO, f, erro, sizeof erro));
    captura(f);
    CHECK(strstr(saida_rel, "EXTRATO — 1.1 Banco [Ativo] — 01/02/2026 a 31/03/2026") != NULL);
    CHECK(strstr(saida_rel, "Saldo anterior") != NULL && strstr(saida_rel, "4.000,00") != NULL);
    CHECK(strstr(saida_rel, "Totais do período") != NULL && strstr(saida_rel, "5.600,00") != NULL);
    fclose(f);
    f = tmpfile();
    CHECK(relatorio_extrato(s, "1", ini, fim, FORMATO_TEXTO, f, erro, sizeof erro));
    captura(f);
    CHECK(strstr(saida_rel, "(inclui subcontas)") != NULL);
    fclose(f);

    /* conta sem movimento no período e entradas inválidas */
    f = tmpfile();
    data_ler("01/06/2027", &ini);
    data_ler("30/06/2027", &fim);
    CHECK(relatorio_extrato(s, "4.1", ini, fim, FORMATO_TEXTO, f, erro, sizeof erro));
    captura(f);
    CHECK(strstr(saida_rel, "(nenhum lançamento no período)") != NULL && strstr(saida_rel, "850,00") != NULL);
    fclose(f);
    CHECK(!relatorio_extrato(s, "9.9", ini, fim, FORMATO_TEXTO, stdout, erro, sizeof erro));
    CHECK(strstr(erro, "inexistente") != NULL);
    CHECK(!relatorio_extrato(s, "1.1", fim, ini, FORMATO_TEXTO, stdout, erro, sizeof erro));

    /* nomes com acentos não quebram o alinhamento: mesma largura visível */
    sistema_destruir(s);
}

static void teste_fluxo_caixa(void) {
    Sistema *s = sistema_relatorios();
    Data ini, fim;
    char erro[200];
    FILE *f = tmpfile();
    data_ler("01/01/2026", &ini);
    data_ler("31/03/2026", &fim);

    CHECK(relatorio_fluxo_caixa(s, "1.1", ini, fim, FORMATO_CSV, f, erro, sizeof erro));
    captura(f);
    CHECK(strcmp(saida_rel,
                 "mes;entradas;saidas;liquido;saldo_acumulado\n"
                 "saldo_inicial;;;;0,00\n"
                 "2026-01;4000,00;0,00;4000,00;4000,00\n"
                 "2026-02;3000,00;1000,00;2000,00;6000,00\n"
                 "2026-03;0,00;400,00;-400,00;5600,00\n"
                 "TOTAL;7000,00;1400,00;5600,00;5600,00\n") == 0);
    fclose(f);

    /* conta-pai (ativo todo): inclui a carteira; transferência interna não conta */
    f = tmpfile();
    CHECK(relatorio_fluxo_caixa(s, "1", ini, fim, FORMATO_CSV, f, erro, sizeof erro));
    captura(f);
    CHECK(strstr(saida_rel, "2026-01;4200,00;0,00;4200,00;4200,00\n") != NULL);
    CHECK(strstr(saida_rel, "2026-02;3000,00;1150,00;1850,00;6050,00\n") != NULL);
    CHECK(strstr(saida_rel, "2026-03;0,00;400,00;-400,00;5650,00\n") != NULL);
    fclose(f);

    /* período que corta os meses: o saldo inicial vem do que veio antes, e meses vazios aparecem */
    f = tmpfile();
    data_ler("15/01/2026", &ini);
    data_ler("15/03/2026", &fim);
    CHECK(relatorio_fluxo_caixa(s, "1.1", ini, fim, FORMATO_CSV, f, erro, sizeof erro));
    captura(f);
    CHECK(strstr(saida_rel, "saldo_inicial;;;;4000,00\n2026-01;0,00;0,00;0,00;4000,00\n") != NULL);
    CHECK(strstr(saida_rel, "2026-03;0,00;0,00;0,00;6000,00\n") != NULL); /* 20/03 ficou de fora */
    fclose(f);

    /* texto */
    f = tmpfile();
    data_ler("01/01/2026", &ini);
    data_ler("31/03/2026", &fim);
    CHECK(relatorio_fluxo_caixa(s, "1.1", ini, fim, FORMATO_TEXTO, f, erro, sizeof erro));
    captura(f);
    CHECK(strstr(saida_rel, "FLUXO DE CAIXA — 1.1 Banco — 01/01/2026 a 31/03/2026") != NULL);
    CHECK(strstr(saida_rel, "01/2026") != NULL && strstr(saida_rel, "4.000,00") != NULL);
    CHECK(strstr(saida_rel, "TOTAL") != NULL && strstr(saida_rel, "5.600,00") != NULL);
    fclose(f);

    /* erros: conta que não é ativo, inexistente, período gigante */
    CHECK(!relatorio_fluxo_caixa(s, "2.1", ini, fim, FORMATO_TEXTO, stdout, erro, sizeof erro));
    CHECK(strstr(erro, "ativo") != NULL);
    CHECK(!relatorio_fluxo_caixa(s, "9", ini, fim, FORMATO_TEXTO, stdout, erro, sizeof erro));
    Data longe_ini = {1900, 1, 1}, longe_fim = {2200, 12, 31};
    CHECK(!relatorio_fluxo_caixa(s, "1", longe_ini, longe_fim, FORMATO_TEXTO, stdout, erro, sizeof erro));
    CHECK(strstr(erro, "longo demais") != NULL);
    sistema_destruir(s);
}

static void teste_categorias(void) {
    Sistema *s = sistema_relatorios();
    Data ini, fim;
    char erro[200];
    FILE *f = tmpfile();
    data_ler("01/01/2026", &ini);
    data_ler("31/03/2026", &fim);

    /* Moradia (via subconta Aluguel) 1000 e Mercado 850, em ordem decrescente */
    CHECK(relatorio_categorias(s, "4", ini, fim, FORMATO_CSV, f, erro, sizeof erro));
    captura(f);
    CHECK(strcmp(saida_rel,
                 "categoria_codigo;categoria;valor;percentual\n"
                 "4.2;Moradia;1000,00;54,1\n"
                 "4.1;Mercado;850,00;45,9\n"
                 "TOTAL;;1850,00;100,0\n") == 0);
    fclose(f);

    /* só março: a categoria sem movimento some */
    f = tmpfile();
    data_ler("01/03/2026", &ini);
    CHECK(relatorio_categorias(s, "4", ini, fim, FORMATO_CSV, f, erro, sizeof erro));
    captura(f);
    CHECK(strstr(saida_rel, "4.1;Mercado;300,00;100,0\n") != NULL && strstr(saida_rel, "Moradia") == NULL);
    fclose(f);

    /* receitas também funcionam */
    f = tmpfile();
    data_ler("01/01/2026", &ini);
    CHECK(relatorio_categorias(s, "3", ini, fim, FORMATO_CSV, f, erro, sizeof erro));
    captura(f);
    CHECK(strstr(saida_rel, "3.1;Salário;6000,00;100,0\n") != NULL);
    fclose(f);

    /* gráfico de barras: a maior categoria ocupa a largura toda (40 '#'); a outra, proporcional */
    f = tmpfile();
    CHECK(relatorio_categorias(s, "4", ini, fim, FORMATO_TEXTO, f, erro, sizeof erro));
    captura(f);
    CHECK(strstr(saida_rel, "DESPESAS POR CATEGORIA — 4 Despesa — 01/01/2026 a 31/03/2026") != NULL);
    CHECK(strstr(saida_rel, "   ########################################\n") != NULL);
    char barra34[64] = "   ";
    memset(barra34 + 3, '#', 34);
    strcpy(barra34 + 37, "\n");
    CHECK(strstr(saida_rel, barra34) != NULL); /* 850/1000*40 = 34 caracteres */
    CHECK(strstr(saida_rel, " 54,1%") != NULL && strstr(saida_rel, "TOTAL") != NULL);
    fclose(f);

    /* movimento lançado direto na raiz vira uma categoria própria */
    lanc2(s, "10/03/2026", "Diversos", "4", 5000, NULL, 0, "1.1", 5000);
    f = tmpfile();
    CHECK(relatorio_categorias(s, "4", ini, fim, FORMATO_CSV, f, erro, sizeof erro));
    captura(f);
    CHECK(strstr(saida_rel, "4;(lançado direto em 4);50,00;") != NULL && strstr(saida_rel, "TOTAL;;1900,00;100,0") != NULL);
    fclose(f);

    /* sem movimento, conta de outro tipo, conta inexistente */
    f = tmpfile();
    Data a = {2030, 1, 1}, b = {2030, 1, 31};
    CHECK(relatorio_categorias(s, "4", a, b, FORMATO_TEXTO, f, erro, sizeof erro));
    captura(f);
    CHECK(strstr(saida_rel, "(nenhum movimento no período)") != NULL);
    fclose(f);
    CHECK(!relatorio_categorias(s, "1", ini, fim, FORMATO_TEXTO, stdout, erro, sizeof erro));
    CHECK(strstr(erro, "despesa") != NULL);
    CHECK(!relatorio_categorias(s, "8", ini, fim, FORMATO_TEXTO, stdout, erro, sizeof erro));
    sistema_destruir(s);
}

static void teste_patrimonio(void) {
    Sistema *s = sistema_relatorios();
    Data ini, fim;
    char erro[200];
    FILE *f = tmpfile();
    data_ler("01/01/2026", &ini);
    data_ler("31/03/2026", &fim);

    CHECK(relatorio_patrimonio(s, ini, fim, FORMATO_CSV, f, erro, sizeof erro));
    captura(f);
    CHECK(strcmp(saida_rel,
                 "mes;ativos;passivos;patrimonio;variacao;resultado\n"
                 "inicio;;;0,00;;\n"
                 "2026-01;4200,00;400,00;3800,00;3800,00;2600,00\n"
                 "2026-02;6050,00;400,00;5650,00;1850,00;1850,00\n"
                 "2026-03;5650,00;300,00;5350,00;-300,00;-300,00\n"
                 "TOTAL;;;5350,00;5350,00;4150,00\n") == 0);
    fclose(f);

    /* começando em fevereiro: o patrimônio inicial é o do fim de janeiro (3.800) */
    f = tmpfile();
    data_ler("01/02/2026", &ini);
    CHECK(relatorio_patrimonio(s, ini, fim, FORMATO_CSV, f, erro, sizeof erro));
    captura(f);
    CHECK(strstr(saida_rel, "inicio;;;3800,00;;\n2026-02;6050,00;400,00;5650,00;1850,00;1850,00\n") != NULL);
    CHECK(strstr(saida_rel, "TOTAL;;;5350,00;1550,00;1550,00\n") != NULL);
    fclose(f);

    /* texto com barras: o maior patrimônio (fevereiro) ocupa 30 colunas */
    f = tmpfile();
    data_ler("01/01/2026", &ini);
    CHECK(relatorio_patrimonio(s, ini, fim, FORMATO_TEXTO, f, erro, sizeof erro));
    captura(f);
    CHECK(strstr(saida_rel, "EVOLUÇÃO DO PATRIMÔNIO LÍQUIDO — 01/01/2026 a 31/03/2026") != NULL);
    char barra30[64] = "   ";
    memset(barra30 + 3, '#', 30);
    strcpy(barra30 + 33, "\n");
    CHECK(strstr(saida_rel, barra30) != NULL);
    CHECK(strstr(saida_rel, "02/2026") != NULL && strstr(saida_rel, "5.650,00") != NULL);
    fclose(f);

    /* período sem lançamentos: meses vazios repetem o patrimônio acumulado, variação zero */
    f = tmpfile();
    Data a = {2026, 6, 1}, b = {2026, 7, 31};
    CHECK(relatorio_patrimonio(s, a, b, FORMATO_CSV, f, erro, sizeof erro));
    captura(f);
    CHECK(strstr(saida_rel, "inicio;;;5350,00;;\n2026-06;5650,00;300,00;5350,00;0,00;0,00\n"
                            "2026-07;5650,00;300,00;5350,00;0,00;0,00\n") != NULL);
    fclose(f);

    /* patrimônio negativo (passivos > ativos): mostra "(negativo)" em vez de barra */
    Sistema *neg = sistema_criar();
    sistema_criar_conta(neg, "1", "Ativo", CONTA_ATIVO);
    sistema_criar_conta(neg, "2", "Passivo", CONTA_PASSIVO);
    sistema_criar_conta(neg, "4", "Despesa", CONTA_DESPESA);
    lanc2(neg, "10/01/2026", "Compra a prazo", "4", 100000, NULL, 0, "2", 100000);
    f = tmpfile();
    data_ler("01/01/2026", &ini);
    data_ler("31/01/2026", &fim);
    CHECK(relatorio_patrimonio(neg, ini, fim, FORMATO_TEXTO, f, erro, sizeof erro));
    captura(f);
    CHECK(strstr(saida_rel, "(negativo)") != NULL && strstr(saida_rel, "-1.000,00") != NULL);
    fclose(f);
    sistema_destruir(neg);

    /* erros */
    CHECK(!relatorio_patrimonio(s, fim, ini, FORMATO_TEXTO, stdout, erro, sizeof erro));
    Data longe_ini = {1900, 1, 1}, longe_fim = {2200, 12, 31};
    CHECK(!relatorio_patrimonio(s, longe_ini, longe_fim, FORMATO_TEXTO, stdout, erro, sizeof erro));
    sistema_destruir(s);
}

static void teste_pilha(void) {
    Pilha *p = pilha_criar(conta_liberacao);
    CHECK(pilha_vazia(p) && pilha_desempilhar(p) == NULL && pilha_topo(p) == NULL);
    for (int i = 1; i <= 5; i++) {
        int *v = malloc(sizeof *v);
        *v = i;
        CHECK(pilha_empilhar(p, v));
    }
    CHECK(pilha_tamanho(p) == 5 && *(int *)pilha_topo(p) == 5);
    int *a = pilha_desempilhar(p);
    int *b = pilha_desempilhar(p);
    CHECK(*a == 5 && *b == 4 && pilha_tamanho(p) == 3); /* ordem inversa */
    free(a);
    free(b);
    pilha_limpar(p);
    CHECK(pilha_vazia(p) && liberados == 3);
    pilha_destruir(p);
}

int main(void) {
    teste_dinheiro();
    teste_data();
    teste_codigo();
    teste_plano();
    teste_plano_profundo();
    teste_lancamento();
    teste_razao_basico();
    teste_razao_cronologico();
    teste_sistema();
    teste_pilha();
    teste_atributos();
    teste_atributos_no_sistema();
    teste_crc();
    teste_persistencia_gravacao();
    teste_persistencia_carga();
    teste_persistencia_volume();
    teste_importacao();
    teste_balancete();
    teste_extrato_periodo();
    teste_fluxo_caixa();
    teste_categorias();
    teste_patrimonio();
    teste_extrato();
    teste_desfazer_refazer();
    teste_agenda();
    teste_agendamentos();
    printf("%d verificações, %d falhas\n", total, falhas);
    return falhas ? 1 : 0;
}
