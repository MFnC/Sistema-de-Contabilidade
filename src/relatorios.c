#include "relatorios.h"

#include <stdlib.h>
#include <string.h>

/* ====================================================================== */
/* Utilidades de saída                                                    */
/* ====================================================================== */

/* Largura em colunas = número de pontos de código UTF-8 (bytes de continuação
 * 10xxxxxx não contam), para que nomes acentuados fiquem alinhados. */
static int largura_utf8(const char *s) {
    int n = 0;
    for (; *s; s++)
        if (((unsigned char)*s & 0xC0u) != 0x80u) n++;
    return n;
}

/* Texto alinhado à esquerda em `largura` colunas (corta se for maior). */
static void campo(FILE *out, const char *s, int largura) {
    int w = largura_utf8(s);
    if (w <= largura) {
        fputs(s, out);
        for (int i = w; i < largura; i++) fputc(' ', out);
        return;
    }
    int n = 0;
    for (const char *p = s; *p; p++) {
        if (((unsigned char)*p & 0xC0u) != 0x80u) {
            if (n == largura) break;
            n++;
        }
        fputc(*p, out);
    }
}

static void num(FILE *out, Dinheiro v, int largura) {
    char b[48];
    dinheiro_formatar(v, b, sizeof b);
    fprintf(out, "%*s", largura, b);
}

/* Valor líquido com sufixo D (devedor) ou C (credor): "1.200,00 D". */
static void num_dc(FILE *out, Dinheiro liquido, int largura) {
    char f[48], b[64];
    dinheiro_formatar(liquido < 0 ? -liquido : liquido, f, sizeof f);
    snprintf(b, sizeof b, "%s%s", f, liquido > 0 ? " D" : liquido < 0 ? " C" : "  ");
    fprintf(out, "%*s", largura, b);
}

static void linha_tracos(FILE *out, int n) {
    for (int i = 0; i < n; i++) fputc('-', out);
    fputc('\n', out);
}

static void csv_texto(FILE *out, const char *s) {
    if (strpbrk(s, ";\"\r\n") == NULL) {
        fputs(s, out);
        return;
    }
    fputc('"', out);
    for (; *s; s++) {
        if (*s == '"') fputc('"', out);
        fputc(*s, out);
    }
    fputc('"', out);
}

/* "1234,56" (sem separador de milhar). */
static void csv_num(FILE *out, Dinheiro v) {
    char f[48], g[48];
    size_t j = 0;
    dinheiro_formatar(v, f, sizeof f);
    for (size_t i = 0; f[i]; i++)
        if (f[i] != '.') g[j++] = f[i];
    g[j] = '\0';
    fputs(g, out);
}

static void msg_erro(char *erro, size_t n, const char *texto) {
    if (erro != NULL && n > 0) snprintf(erro, n, "%s", texto);
}

static bool periodo_valido(Data ini, Data fim, char *erro, size_t n) {
    if (!data_valida(ini.ano, ini.mes, ini.dia) || !data_valida(fim.ano, fim.mes, fim.dia)) {
        msg_erro(erro, n, "data inválida");
        return false;
    }
    if (data_comparar(ini, fim) > 0) {
        msg_erro(erro, n, "a data inicial é posterior à data final");
        return false;
    }
    return true;
}

typedef struct {
    Data primeira, ultima;
    bool vazio;
} CtxLimites;

static bool visita_limites(const Lancamento *l, void *ctx) {
    CtxLimites *c = ctx;
    if (c->vazio) {
        c->primeira = l->data;
        c->vazio = false;
    }
    c->ultima = l->data; /* o razão está em ordem cronológica */
    return true;
}

bool relatorio_limites(const Sistema *s, Data *primeira, Data *ultima) {
    CtxLimites c = {{0, 0, 0}, {0, 0, 0}, true};
    razao_percorrer(sistema_razao(s), visita_limites, &c);
    if (c.vazio) return false;
    *primeira = c.primeira;
    *ultima = c.ultima;
    return true;
}

/* ====================================================================== */
/* Balancete de verificação                                               */
/* ====================================================================== */

typedef struct {
    InfoConta info;
    int nivel;
    Dinheiro ini_d, ini_c; /* movimento ANTES do período (próprio da conta) */
    Dinheiro per_d, per_c; /* movimento DENTRO do período (próprio da conta) */
} Linha;

typedef struct {
    Linha *v;
    size_t n, cap;
    bool sem_memoria;
} Linhas;

/* O plano chega em pré-ordem, ou seja, ordenado por código: dá para usar busca binária. */
static void coleta_conta(const InfoConta *c, int nivel, Dinheiro saldo, void *ctx) {
    (void)saldo;
    Linhas *L = ctx;
    if (L->sem_memoria) return;
    if (L->n == L->cap) {
        size_t nova = L->cap ? L->cap * 2 : 32;
        Linha *novo = realloc(L->v, nova * sizeof(Linha));
        if (novo == NULL) {
            L->sem_memoria = true;
            return;
        }
        L->v = novo;
        L->cap = nova;
    }
    Linha *x = &L->v[L->n++];
    memset(x, 0, sizeof *x);
    x->info = *c;
    x->nivel = nivel;
}

static long achar_linha(const Linhas *L, const char *codigo) {
    size_t lo = 0, hi = L->n;
    while (lo < hi) {
        size_t meio = lo + (hi - lo) / 2;
        int c = codigo_comparar(L->v[meio].info.codigo, codigo);
        if (c == 0) return (long)meio;
        if (c < 0) lo = meio + 1;
        else hi = meio;
    }
    return -1;
}

typedef struct {
    Linhas *L;
    Data ini, fim;
} CtxMov;

static bool acumula_movimento(const Lancamento *l, void *ctx) {
    CtxMov *c = ctx;
    if (data_comparar(l->data, c->fim) > 0) return false; /* cronológico: o resto é posterior */
    bool antes = data_comparar(l->data, c->ini) < 0;
    for (size_t i = 0; i < l->n_partidas; i++) {
        const Partida *p = &l->partidas[i];
        long k = achar_linha(c->L, p->conta);
        if (k < 0) continue;
        Linha *x = &c->L->v[k];
        if (p->natureza == NATUREZA_DEBITO) {
            if (antes) x->ini_d += p->valor;
            else x->per_d += p->valor;
        } else {
            if (antes) x->ini_c += p->valor;
            else x->per_c += p->valor;
        }
    }
    return true;
}

/* Soma, em `ag`, cada conta com todos os seus descendentes (contíguos no vetor). */
static void agrega(const Linhas *L, Linha *ag) {
    for (size_t i = 0; i < L->n; i++) {
        ag[i] = L->v[i];
        for (size_t j = i + 1; j < L->n && L->v[j].nivel > L->v[i].nivel; j++) {
            ag[i].ini_d += L->v[j].ini_d;
            ag[i].ini_c += L->v[j].ini_c;
            ag[i].per_d += L->v[j].per_d;
            ag[i].per_c += L->v[j].per_c;
        }
    }
}

static bool linha_vazia(const Linha *x) {
    return x->ini_d == 0 && x->ini_c == 0 && x->per_d == 0 && x->per_c == 0;
}

bool relatorio_balancete(const Sistema *s, Data ini, Data fim, FormatoRelatorio fmt, FILE *out,
                         ResumoBalancete *resumo, char *erro, size_t n) {
    ResumoBalancete local;
    if (resumo == NULL) resumo = &local;
    memset(resumo, 0, sizeof *resumo);
    if (!periodo_valido(ini, fim, erro, n)) return false;

    Linhas L = {NULL, 0, 0, false};
    plano_percorrer(sistema_plano(s), coleta_conta, &L);
    Linha *ag = L.sem_memoria ? NULL : malloc((L.n + 1) * sizeof(Linha));
    if (L.sem_memoria || ag == NULL) {
        free(L.v);
        free(ag);
        msg_erro(erro, n, "memória insuficiente");
        return false;
    }
    CtxMov c = {&L, ini, fim};
    razao_percorrer(sistema_razao(s), acumula_movimento, &c);
    agrega(&L, ag);

    /* totais: só contas de nível 1 (cada lançamento já está dentro de uma delas) */
    Dinheiro sd = 0, sc = 0;
    for (size_t i = 0; i < L.n; i++) {
        if (ag[i].nivel != 1) continue;
        resumo->total_debitos += ag[i].per_d;
        resumo->total_creditos += ag[i].per_c;
        Dinheiro fin = (ag[i].ini_d + ag[i].per_d) - (ag[i].ini_c + ag[i].per_c);
        if (fin > 0) sd += fin;
        else sc += -fin;
    }
    resumo->total_devedor = sd;
    resumo->total_credor = sc;
    resumo->fecha = resumo->total_debitos == resumo->total_creditos && sd == sc;

    char sini[16], sfim[16];
    data_formatar(ini, sini, sizeof sini);
    data_formatar(fim, sfim, sizeof sfim);

    if (fmt == FORMATO_CSV) {
        fputs("codigo;conta;tipo;saldo_inicial_devedor;saldo_inicial_credor;debitos;creditos;"
              "saldo_final_devedor;saldo_final_credor\n", out);
        for (size_t i = 0; i < L.n; i++) {
            if (linha_vazia(&ag[i])) continue;
            Dinheiro in = ag[i].ini_d - ag[i].ini_c;
            Dinheiro fin = (ag[i].ini_d + ag[i].per_d) - (ag[i].ini_c + ag[i].per_c);
            csv_texto(out, ag[i].info.codigo);
            fputc(';', out);
            csv_texto(out, ag[i].info.nome);
            fprintf(out, ";%s;", tipo_nome(ag[i].info.tipo));
            csv_num(out, in > 0 ? in : 0);
            fputc(';', out);
            csv_num(out, in < 0 ? -in : 0);
            fputc(';', out);
            csv_num(out, ag[i].per_d);
            fputc(';', out);
            csv_num(out, ag[i].per_c);
            fputc(';', out);
            csv_num(out, fin > 0 ? fin : 0);
            fputc(';', out);
            csv_num(out, fin < 0 ? -fin : 0);
            fputc('\n', out);
        }
        fputs("TOTAL;;;;;", out);
        csv_num(out, resumo->total_debitos);
        fputc(';', out);
        csv_num(out, resumo->total_creditos);
        fputc(';', out);
        csv_num(out, resumo->total_devedor);
        fputc(';', out);
        csv_num(out, resumo->total_credor);
        fputc('\n', out);
    } else {
        fprintf(out, "BALANCETE DE VERIFICAÇÃO — %s a %s\n", sini, sfim);
        fputs("Saldo inicial = até o dia anterior ao início; saldo final = acumulado até a data final.\n", out);
        fputs("Subcontas são somadas nas contas-pai; contas sem movimento nem saldo são omitidas.\n\n", out);
        campo(out, "Conta", 38);
        fprintf(out, "%16s%15s%15s%16s%15s\n", "Saldo inicial", "Débitos", "Créditos", "Saldo devedor",
                "Saldo credor");
        linha_tracos(out, 38 + 16 + 15 + 15 + 16 + 15);
        for (size_t i = 0; i < L.n; i++) {
            if (linha_vazia(&ag[i])) continue;
            char rotulo[COD_MAX + NOME_MAX + 8];
            snprintf(rotulo, sizeof rotulo, "%*s%s %s", 2 * (ag[i].nivel - 1), "", ag[i].info.codigo,
                     ag[i].info.nome);
            campo(out, rotulo, 38);
            num_dc(out, ag[i].ini_d - ag[i].ini_c, 16);
            num(out, ag[i].per_d, 15);
            num(out, ag[i].per_c, 15);
            Dinheiro fin = (ag[i].ini_d + ag[i].per_d) - (ag[i].ini_c + ag[i].per_c);
            if (fin > 0) num(out, fin, 16);
            else fprintf(out, "%16s", "");
            if (fin < 0) num(out, -fin, 15);
            else fprintf(out, "%15s", "");
            fputc('\n', out);
        }
        linha_tracos(out, 38 + 16 + 15 + 15 + 16 + 15);
        campo(out, "TOTAIS", 38);
        fprintf(out, "%16s", "");
        num(out, resumo->total_debitos, 15);
        num(out, resumo->total_creditos, 15);
        num(out, resumo->total_devedor, 16);
        num(out, resumo->total_credor, 15);
        fputc('\n', out);
        if (resumo->fecha) {
            fputs("\nVerificação: OK — débitos = créditos e saldos devedores = saldos credores.\n", out);
        } else {
            char a[48], b[48];
            dinheiro_formatar(resumo->total_debitos - resumo->total_creditos, a, sizeof a);
            dinheiro_formatar(resumo->total_devedor - resumo->total_credor, b, sizeof b);
            fprintf(out, "\nVerificação: DIFERENÇA — débitos-créditos = %s; devedores-credores = %s\n", a, b);
        }
    }
    free(L.v);
    free(ag);
    return true;
}

/* ====================================================================== */
/* Extrato de conta por período                                           */
/* ====================================================================== */

typedef struct {
    const Sistema *s;
    InfoConta conta;
    bool devedora;
    bool tem_subcontas;
    Data ini, fim;
    FormatoRelatorio fmt;
    FILE *out;
    Dinheiro saldo;
    Dinheiro tot_d, tot_c;
    size_t linhas;
    bool cabecalho;
} CtxExtrato;

static void cab_extrato(CtxExtrato *c) {
    char sini[16], sfim[16];
    data_formatar(c->ini, sini, sizeof sini);
    data_formatar(c->fim, sfim, sizeof sfim);
    if (c->fmt == FORMATO_CSV) {
        fputs("data;id;descricao;debito;credito;saldo\n;;Saldo anterior;;;", c->out);
        csv_num(c->out, c->saldo);
        fputc('\n', c->out);
    } else {
        fprintf(c->out, "EXTRATO — %s %s [%s]%s — %s a %s\n", c->conta.codigo, c->conta.nome,
                tipo_nome(c->conta.tipo), c->tem_subcontas ? " (inclui subcontas)" : "", sini, sfim);
        fputs("Saldo no sentido natural da conta, acumulado linha a linha.\n\n", c->out);
        campo(c->out, "Data", 12);
        campo(c->out, "Id", 7);
        campo(c->out, "Descrição", 30);
        fprintf(c->out, "%14s%14s%16s\n", "Débito", "Crédito", "Saldo");
        linha_tracos(c->out, 12 + 7 + 30 + 14 + 14 + 16);
        campo(c->out, "", 19);
        campo(c->out, "Saldo anterior", 30);
        fprintf(c->out, "%28s", "");
        num(c->out, c->saldo, 16);
        fputc('\n', c->out);
    }
    c->cabecalho = true;
}

static bool toca_conta(const char *codigo, const char *conta) {
    return strcmp(codigo, conta) == 0 || codigo_descendente(codigo, conta);
}

static bool visita_extrato(const Lancamento *l, void *ctx) {
    CtxExtrato *c = ctx;
    if (data_comparar(l->data, c->fim) > 0) return false;
    Dinheiro deb = 0, cred = 0;
    for (size_t i = 0; i < l->n_partidas; i++) {
        const Partida *p = &l->partidas[i];
        if (!toca_conta(p->conta, c->conta.codigo)) continue;
        if (p->natureza == NATUREZA_DEBITO) deb += p->valor;
        else cred += p->valor;
    }
    if (deb == 0 && cred == 0) return true;
    Dinheiro efeito = c->devedora ? deb - cred : cred - deb;
    if (data_comparar(l->data, c->ini) < 0) {
        c->saldo += efeito; /* só acumula o saldo anterior */
        return true;
    }
    if (!c->cabecalho) cab_extrato(c);
    c->saldo += efeito;
    c->tot_d += deb;
    c->tot_c += cred;
    c->linhas++;

    char data[16];
    data_formatar(l->data, data, sizeof data);
    if (c->fmt == FORMATO_CSV) {
        fprintf(c->out, "%s;%lu;", data, l->id);
        csv_texto(c->out, l->descricao);
        fputc(';', c->out);
        if (deb != 0) csv_num(c->out, deb);
        fputc(';', c->out);
        if (cred != 0) csv_num(c->out, cred);
        fputc(';', c->out);
        csv_num(c->out, c->saldo);
        fputc('\n', c->out);
    } else {
        char id[16];
        snprintf(id, sizeof id, "#%lu", l->id);
        campo(c->out, data, 12);
        campo(c->out, id, 7);
        campo(c->out, l->descricao, 30);
        if (deb != 0) num(c->out, deb, 14);
        else fprintf(c->out, "%14s", "");
        if (cred != 0) num(c->out, cred, 14);
        else fprintf(c->out, "%14s", "");
        num(c->out, c->saldo, 16);
        fputc('\n', c->out);
    }
    return true;
}

static void acha_subconta(const InfoConta *c, int nivel, Dinheiro saldo, void *ctx) {
    (void)nivel;
    (void)saldo;
    struct { const char *pai; bool achou; } *x = ctx;
    if (codigo_descendente(c->codigo, x->pai)) x->achou = true;
}

bool relatorio_extrato(const Sistema *s, const char *conta, Data ini, Data fim, FormatoRelatorio fmt,
                       FILE *out, char *erro, size_t n) {
    if (!periodo_valido(ini, fim, erro, n)) return false;
    CtxExtrato c;
    memset(&c, 0, sizeof c);
    if (!plano_obter(sistema_plano(s), conta, &c.conta)) {
        msg_erro(erro, n, "conta inexistente");
        return false;
    }
    c.s = s;
    c.devedora = c.conta.tipo == CONTA_ATIVO || c.conta.tipo == CONTA_DESPESA;
    struct { const char *pai; bool achou; } busca = {c.conta.codigo, false};
    plano_percorrer(sistema_plano(s), acha_subconta, &busca);
    c.tem_subcontas = busca.achou;
    c.ini = ini;
    c.fim = fim;
    c.fmt = fmt;
    c.out = out;

    razao_percorrer(sistema_razao(s), visita_extrato, &c);
    if (!c.cabecalho) cab_extrato(&c); /* sem movimento no período: só o saldo anterior */

    if (fmt == FORMATO_CSV) {
        fputs(";;Totais do período;", out);
        csv_num(out, c.tot_d);
        fputc(';', out);
        csv_num(out, c.tot_c);
        fputs(";\n;;Saldo final;;;", out);
        csv_num(out, c.saldo);
        fputc('\n', out);
    } else {
        if (c.linhas == 0) fputs("(nenhum lançamento no período)\n", out);
        linha_tracos(out, 12 + 7 + 30 + 14 + 14 + 16);
        campo(out, "", 19);
        campo(out, "Totais do período", 30);
        num(out, c.tot_d, 14);
        num(out, c.tot_c, 14);
        fputc('\n', out);
        campo(out, "", 19);
        campo(out, "Saldo final", 30);
        fprintf(out, "%28s", "");
        num(out, c.saldo, 16);
        fputc('\n', out);
    }
    return true;
}

/* ====================================================================== */
/* Fluxo de caixa mês a mês                                               */
/* ====================================================================== */

#define MAX_MESES 1200 /* 100 anos */

static int chave_mes(Data d) {
    return d.ano * 12 + (d.mes - 1);
}

static void mes_texto(int chave, FormatoRelatorio fmt, char *buf, size_t n) {
    if (fmt == FORMATO_CSV) snprintf(buf, n, "%04d-%02d", chave / 12, chave % 12 + 1);
    else snprintf(buf, n, "%02d/%04d", chave % 12 + 1, chave / 12);
}

/* Aloca vetores zerados para os meses de [ini, fim]; retorna a quantidade (0 = erro). */
static int meses_do_periodo(Data ini, Data fim, char *erro, size_t n) {
    int total = chave_mes(fim) - chave_mes(ini) + 1;
    if (total > MAX_MESES) {
        msg_erro(erro, n, "período longo demais para um relatório mensal (máximo de 100 anos)");
        return 0;
    }
    return total;
}

typedef struct {
    const char *conta;
    Data ini, fim;
    int chave_ini;
    Dinheiro saldo_inicial; /* variação líquida (D - C) antes do período */
    Dinheiro *entradas, *saidas;
} CtxFluxo;

static bool visita_fluxo(const Lancamento *l, void *ctx) {
    CtxFluxo *c = ctx;
    if (data_comparar(l->data, c->fim) > 0) return false;
    Dinheiro liquido = 0;
    bool toca = false;
    for (size_t i = 0; i < l->n_partidas; i++) {
        const Partida *p = &l->partidas[i];
        if (!toca_conta(p->conta, c->conta)) continue;
        toca = true;
        liquido += (p->natureza == NATUREZA_DEBITO) ? p->valor : -p->valor;
    }
    if (!toca || liquido == 0) return true; /* transferência interna: não é fluxo */
    if (data_comparar(l->data, c->ini) < 0) {
        c->saldo_inicial += liquido;
        return true;
    }
    int m = chave_mes(l->data) - c->chave_ini;
    if (liquido > 0) c->entradas[m] += liquido;
    else c->saidas[m] += -liquido;
    return true;
}

bool relatorio_fluxo_caixa(const Sistema *s, const char *conta, Data ini, Data fim, FormatoRelatorio fmt,
                           FILE *out, char *erro, size_t n) {
    InfoConta info;
    if (!periodo_valido(ini, fim, erro, n)) return false;
    if (!plano_obter(sistema_plano(s), conta, &info)) {
        msg_erro(erro, n, "conta inexistente");
        return false;
    }
    if (info.tipo != CONTA_ATIVO) {
        msg_erro(erro, n, "o fluxo de caixa se aplica a contas de ativo (ex.: bancos, carteira)");
        return false;
    }
    int meses = meses_do_periodo(ini, fim, erro, n);
    if (meses == 0) return false;

    CtxFluxo c = {info.codigo, ini, fim, chave_mes(ini), 0, NULL, NULL};
    c.entradas = calloc((size_t)meses, sizeof(Dinheiro));
    c.saidas = calloc((size_t)meses, sizeof(Dinheiro));
    if (c.entradas == NULL || c.saidas == NULL) {
        free(c.entradas);
        free(c.saidas);
        msg_erro(erro, n, "memória insuficiente");
        return false;
    }
    razao_percorrer(sistema_razao(s), visita_fluxo, &c);

    char sini[16], sfim[16], mes[16];
    data_formatar(ini, sini, sizeof sini);
    data_formatar(fim, sfim, sizeof sfim);
    Dinheiro acumulado = c.saldo_inicial, tot_e = 0, tot_s = 0;

    if (fmt == FORMATO_CSV) {
        fputs("mes;entradas;saidas;liquido;saldo_acumulado\nsaldo_inicial;;;;", out);
        csv_num(out, acumulado);
        fputc('\n', out);
    } else {
        fprintf(out, "FLUXO DE CAIXA — %s %s — %s a %s\n", info.codigo, info.nome, sini, sfim);
        fputs("Entradas e saídas = variação líquida de cada lançamento na conta (e subcontas);\n"
              "transferências entre subcontas se anulam.\n\n", out);
        fprintf(out, "%-13s%14s%14s%14s%18s\n", "Mês", "Entradas", "Saídas", "Líquido", "Saldo acumulado");
        linha_tracos(out, 13 + 14 + 14 + 14 + 18);
        campo(out, "Saldo inicial", 13);
        fprintf(out, "%42s", "");
        num(out, acumulado, 18);
        fputc('\n', out);
    }
    for (int m = 0; m < meses; m++) {
        Dinheiro liquido = c.entradas[m] - c.saidas[m];
        acumulado += liquido;
        tot_e += c.entradas[m];
        tot_s += c.saidas[m];
        mes_texto(c.chave_ini + m, fmt, mes, sizeof mes);
        if (fmt == FORMATO_CSV) {
            fprintf(out, "%s;", mes);
            csv_num(out, c.entradas[m]);
            fputc(';', out);
            csv_num(out, c.saidas[m]);
            fputc(';', out);
            csv_num(out, liquido);
            fputc(';', out);
            csv_num(out, acumulado);
            fputc('\n', out);
        } else {
            campo(out, mes, 13);
            num(out, c.entradas[m], 14);
            num(out, c.saidas[m], 14);
            num(out, liquido, 14);
            num(out, acumulado, 18);
            fputc('\n', out);
        }
    }
    if (fmt == FORMATO_CSV) {
        fputs("TOTAL;", out);
        csv_num(out, tot_e);
        fputc(';', out);
        csv_num(out, tot_s);
        fputc(';', out);
        csv_num(out, tot_e - tot_s);
        fputc(';', out);
        csv_num(out, acumulado);
        fputc('\n', out);
    } else {
        linha_tracos(out, 13 + 14 + 14 + 14 + 18);
        campo(out, "TOTAL", 13);
        num(out, tot_e, 14);
        num(out, tot_s, 14);
        num(out, tot_e - tot_s, 14);
        fputc('\n', out);
    }
    free(c.entradas);
    free(c.saidas);
    return true;
}

/* ====================================================================== */
/* Despesas (ou receitas) por categoria, com gráfico de barras ASCII      */
/* ====================================================================== */

#define LARGURA_BARRA 40

typedef struct {
    char codigo[COD_MAX];
    char nome[NOME_MAX + 32];
    Dinheiro valor;
} Categoria;

typedef struct {
    const char *raiz;
    int nivel_filho;
    Categoria *v;
    size_t n, cap;
    bool sem_memoria;
} Categorias;

static bool categorias_adicionar(Categorias *C, const char *codigo, const char *nome) {
    if (C->n == C->cap) {
        size_t nova = C->cap ? C->cap * 2 : 16;
        Categoria *novo = realloc(C->v, nova * sizeof(Categoria));
        if (novo == NULL) return false;
        C->v = novo;
        C->cap = nova;
    }
    Categoria *x = &C->v[C->n++];
    memset(x, 0, sizeof *x);
    snprintf(x->codigo, sizeof x->codigo, "%s", codigo);
    snprintf(x->nome, sizeof x->nome, "%s", nome);
    return true;
}

static void coleta_categoria(const InfoConta *c, int nivel, Dinheiro saldo, void *ctx) {
    (void)saldo;
    Categorias *C = ctx;
    if (C->sem_memoria || nivel != C->nivel_filho || !codigo_descendente(c->codigo, C->raiz)) return;
    if (!categorias_adicionar(C, c->codigo, c->nome)) C->sem_memoria = true;
}

typedef struct {
    Categorias *C;
    const char *raiz;
    bool devedora;
    Data ini, fim;
    Dinheiro direto;
} CtxCategorias;

static bool visita_categorias(const Lancamento *l, void *ctx) {
    CtxCategorias *c = ctx;
    if (data_comparar(l->data, c->fim) > 0) return false;
    if (data_comparar(l->data, c->ini) < 0) return true;
    for (size_t i = 0; i < l->n_partidas; i++) {
        const Partida *p = &l->partidas[i];
        bool aumenta = c->devedora ? (p->natureza == NATUREZA_DEBITO) : (p->natureza == NATUREZA_CREDITO);
        Dinheiro v = aumenta ? p->valor : -p->valor;
        if (strcmp(p->conta, c->raiz) == 0) {
            c->direto += v;
            continue;
        }
        if (!codigo_descendente(p->conta, c->raiz)) continue;
        for (size_t k = 0; k < c->C->n; k++) {
            if (toca_conta(p->conta, c->C->v[k].codigo)) {
                c->C->v[k].valor += v;
                break;
            }
        }
    }
    return true;
}

static int comparar_categorias(const void *a, const void *b) {
    const Categoria *x = a, *y = b;
    if (x->valor != y->valor) return x->valor < y->valor ? 1 : -1; /* decrescente */
    return codigo_comparar(x->codigo, y->codigo);
}

static void percentual_texto(Dinheiro valor, Dinheiro total, FormatoRelatorio fmt, char *buf, size_t n) {
    double pct = total != 0 ? 100.0 * (double)valor / (double)total : 0.0; /* só para exibição */
    snprintf(buf, n, "%.1f", pct);
    if (fmt == FORMATO_CSV) {
        for (char *p = buf; *p; p++)
            if (*p == '.') *p = ',';
    }
}

bool relatorio_categorias(const Sistema *s, const char *raiz, Data ini, Data fim, FormatoRelatorio fmt,
                          FILE *out, char *erro, size_t n) {
    InfoConta info;
    if (!periodo_valido(ini, fim, erro, n)) return false;
    if (!plano_obter(sistema_plano(s), raiz, &info)) {
        msg_erro(erro, n, "conta inexistente");
        return false;
    }
    if (info.tipo != CONTA_DESPESA && info.tipo != CONTA_RECEITA) {
        msg_erro(erro, n, "escolha uma conta de despesa ou de receita (ex.: 4 Despesa)");
        return false;
    }
    Categorias C = {info.codigo, codigo_nivel(info.codigo) + 1, NULL, 0, 0, false};
    plano_percorrer(sistema_plano(s), coleta_categoria, &C);
    if (C.sem_memoria) {
        free(C.v);
        msg_erro(erro, n, "memória insuficiente");
        return false;
    }
    CtxCategorias c = {&C, info.codigo, info.tipo == CONTA_DESPESA, ini, fim, 0};
    razao_percorrer(sistema_razao(s), visita_categorias, &c);
    if (c.direto != 0) {
        char nome[NOME_MAX + 32];
        snprintf(nome, sizeof nome, "(lançado direto em %s)", info.codigo);
        if (!categorias_adicionar(&C, info.codigo, nome)) {
            free(C.v);
            msg_erro(erro, n, "memória insuficiente");
            return false;
        }
        C.v[C.n - 1].valor = c.direto;
    }

    /* descarta categorias sem movimento e ordena da maior para a menor */
    size_t m = 0;
    Dinheiro total = 0, maior = 0;
    for (size_t i = 0; i < C.n; i++) {
        if (C.v[i].valor == 0) continue;
        C.v[m++] = C.v[i];
    }
    C.n = m;
    qsort(C.v, C.n, sizeof(Categoria), comparar_categorias);
    for (size_t i = 0; i < C.n; i++) {
        total += C.v[i].valor;
        if (C.v[i].valor > maior) maior = C.v[i].valor;
    }

    char sini[16], sfim[16], pct[16];
    data_formatar(ini, sini, sizeof sini);
    data_formatar(fim, sfim, sizeof sfim);
    const char *rotulo = info.tipo == CONTA_DESPESA ? "DESPESAS" : "RECEITAS";

    if (fmt == FORMATO_CSV) {
        fputs("categoria_codigo;categoria;valor;percentual\n", out);
        for (size_t i = 0; i < C.n; i++) {
            percentual_texto(C.v[i].valor, total, fmt, pct, sizeof pct);
            csv_texto(out, C.v[i].codigo);
            fputc(';', out);
            csv_texto(out, C.v[i].nome);
            fputc(';', out);
            csv_num(out, C.v[i].valor);
            fprintf(out, ";%s\n", pct);
        }
        fputs("TOTAL;;", out);
        csv_num(out, total);
        fputs(total != 0 ? ";100,0\n" : ";0,0\n", out);
    } else {
        fprintf(out, "%s POR CATEGORIA — %s %s — %s a %s\n\n", rotulo, info.codigo, info.nome, sini, sfim);
        if (C.n == 0) {
            fputs("(nenhum movimento no período)\n", out);
        } else {
            campo(out, "Categoria", 34);
            fprintf(out, "%14s%8s   %s\n", "Valor", "%", "Gráfico");
            linha_tracos(out, 34 + 14 + 8 + 3 + LARGURA_BARRA);
            for (size_t i = 0; i < C.n; i++) {
                char rot[COD_MAX + NOME_MAX + 40];
                snprintf(rot, sizeof rot, "%s %s", C.v[i].codigo, C.v[i].nome);
                percentual_texto(C.v[i].valor, total, fmt, pct, sizeof pct);
                campo(out, rot, 34);
                num(out, C.v[i].valor, 14);
                fprintf(out, "%7s%%   ", pct);
                int barra = 0;
                if (maior > 0 && C.v[i].valor > 0) {
                    barra = (int)(C.v[i].valor * LARGURA_BARRA / maior);
                    if (barra < 1) barra = 1;
                }
                for (int k = 0; k < barra; k++) fputc('#', out);
                fputc('\n', out);
            }
            linha_tracos(out, 34 + 14 + 8 + 3 + LARGURA_BARRA);
            campo(out, "TOTAL", 34);
            num(out, total, 14);
            fprintf(out, "%7s%%\n", total != 0 ? "100.0" : "0.0");
        }
    }
    free(C.v);
    return true;
}

/* ====================================================================== */
/* Evolução do patrimônio líquido                                         */
/* ====================================================================== */

typedef struct {
    const Sistema *s;
    Data ini, fim;
    int chave_ini;
    int meses;
    int cursor;              /* próximo mês cujo fechamento ainda não foi gravado */
    Dinheiro ativos, passivos;
    bool pat_ini_fixado;     /* o patrimônio anterior ao período já foi congelado? */
    Dinheiro pat_ini;
    Dinheiro *snap_ativos, *snap_passivos, *resultado;
} CtxPatrimonio;

static void fechar_meses_ate(CtxPatrimonio *c, int ate_exclusivo) {
    while (c->cursor < ate_exclusivo && c->cursor < c->meses) {
        c->snap_ativos[c->cursor] = c->ativos;
        c->snap_passivos[c->cursor] = c->passivos;
        c->cursor++;
    }
}

static bool visita_patrimonio(const Lancamento *l, void *ctx) {
    CtxPatrimonio *c = ctx;
    if (data_comparar(l->data, c->fim) > 0) return false;
    bool no_periodo = data_comparar(l->data, c->ini) >= 0;
    int m = 0;
    if (no_periodo) {
        if (!c->pat_ini_fixado) { /* tudo o que veio antes já foi somado: este é o patrimônio inicial */
            c->pat_ini = c->ativos - c->passivos;
            c->pat_ini_fixado = true;
        }
        m = chave_mes(l->data) - c->chave_ini;
        fechar_meses_ate(c, m); /* meses anteriores a este fecham com o saldo atual */
    }
    for (size_t i = 0; i < l->n_partidas; i++) {
        const Partida *p = &l->partidas[i];
        InfoConta info;
        if (!plano_obter(sistema_plano(c->s), p->conta, &info)) continue;
        Dinheiro deb = (p->natureza == NATUREZA_DEBITO) ? p->valor : 0;
        Dinheiro cred = (p->natureza == NATUREZA_CREDITO) ? p->valor : 0;
        switch (info.tipo) {
        case CONTA_ATIVO: c->ativos += deb - cred; break;
        case CONTA_PASSIVO: c->passivos += cred - deb; break;
        case CONTA_RECEITA:
            if (no_periodo) c->resultado[m] += cred - deb;
            break;
        case CONTA_DESPESA:
            if (no_periodo) c->resultado[m] -= deb - cred;
            break;
        case CONTA_PATRIMONIO: break;
        }
    }
    return true;
}

bool relatorio_patrimonio(const Sistema *s, Data ini, Data fim, FormatoRelatorio fmt, FILE *out, char *erro,
                          size_t n) {
    if (!periodo_valido(ini, fim, erro, n)) return false;
    int meses = meses_do_periodo(ini, fim, erro, n);
    if (meses == 0) return false;

    CtxPatrimonio c;
    memset(&c, 0, sizeof c);
    c.s = s;
    c.ini = ini;
    c.fim = fim;
    c.chave_ini = chave_mes(ini);
    c.meses = meses;
    c.snap_ativos = calloc((size_t)meses, sizeof(Dinheiro));
    c.snap_passivos = calloc((size_t)meses, sizeof(Dinheiro));
    c.resultado = calloc((size_t)meses, sizeof(Dinheiro));
    if (c.snap_ativos == NULL || c.snap_passivos == NULL || c.resultado == NULL) {
        free(c.snap_ativos);
        free(c.snap_passivos);
        free(c.resultado);
        msg_erro(erro, n, "memória insuficiente");
        return false;
    }

    /* Uma única passada cronológica: lançamentos anteriores a `ini` só formam o patrimônio
     * inicial; os do período alimentam o fechamento de cada mês. */
    razao_percorrer(sistema_razao(s), visita_patrimonio, &c);
    if (!c.pat_ini_fixado) c.pat_ini = c.ativos - c.passivos; /* nenhum lançamento no período */
    fechar_meses_ate(&c, meses);
    Dinheiro pat_ini = c.pat_ini;

    char sini[16], sfim[16], mes[16];
    data_formatar(ini, sini, sizeof sini);
    data_formatar(fim, sfim, sizeof sfim);
    Dinheiro maior = 0, resultado_total = 0, anterior = pat_ini;
    for (int m = 0; m < meses; m++) {
        Dinheiro pat = c.snap_ativos[m] - c.snap_passivos[m];
        if (pat > maior) maior = pat;
        resultado_total += c.resultado[m];
    }

    if (fmt == FORMATO_CSV) {
        fputs("mes;ativos;passivos;patrimonio;variacao;resultado\ninicio;;;", out);
        csv_num(out, pat_ini);
        fputs(";;\n", out);
    } else {
        fprintf(out, "EVOLUÇÃO DO PATRIMÔNIO LÍQUIDO — %s a %s\n", sini, sfim);
        fputs("Patrimônio = ativos − passivos ao final de cada mês. Resultado = receitas − despesas do mês.\n\n", out);
        fprintf(out, "%-9s%14s%14s%15s%14s%14s   %s\n", "Mês", "Ativos", "Passivos", "Patrimônio", "Variação",
                "Resultado", "Gráfico");
        linha_tracos(out, 9 + 14 + 14 + 15 + 14 + 14 + 3 + 30);
        campo(out, "Início", 9);
        fprintf(out, "%28s", "");
        num(out, pat_ini, 15);
        fputc('\n', out);
    }
    Dinheiro pat = pat_ini;
    for (int m = 0; m < meses; m++) {
        pat = c.snap_ativos[m] - c.snap_passivos[m];
        Dinheiro variacao = pat - anterior;
        anterior = pat;
        mes_texto(c.chave_ini + m, fmt, mes, sizeof mes);
        if (fmt == FORMATO_CSV) {
            fprintf(out, "%s;", mes);
            csv_num(out, c.snap_ativos[m]);
            fputc(';', out);
            csv_num(out, c.snap_passivos[m]);
            fputc(';', out);
            csv_num(out, pat);
            fputc(';', out);
            csv_num(out, variacao);
            fputc(';', out);
            csv_num(out, c.resultado[m]);
            fputc('\n', out);
        } else {
            campo(out, mes, 9);
            num(out, c.snap_ativos[m], 14);
            num(out, c.snap_passivos[m], 14);
            num(out, pat, 15);
            num(out, variacao, 14);
            num(out, c.resultado[m], 14);
            fputs("   ", out);
            if (pat < 0) {
                fputs("(negativo)", out);
            } else if (maior > 0) {
                int barra = (int)(pat * 30 / maior);
                if (barra < 1 && pat > 0) barra = 1;
                for (int k = 0; k < barra; k++) fputc('#', out);
            }
            fputc('\n', out);
        }
    }
    if (fmt == FORMATO_CSV) {
        fputs("TOTAL;;;", out);
        csv_num(out, pat);
        fputc(';', out);
        csv_num(out, pat - pat_ini);
        fputc(';', out);
        csv_num(out, resultado_total);
        fputc('\n', out);
    } else {
        linha_tracos(out, 9 + 14 + 14 + 15 + 14 + 14 + 3 + 30);
        campo(out, "TOTAL", 9);
        fprintf(out, "%28s", "");
        num(out, pat, 15);
        num(out, pat - pat_ini, 14);
        num(out, resultado_total, 14);
        fputc('\n', out);
    }
    free(c.snap_ativos);
    free(c.snap_passivos);
    free(c.resultado);
    return true;
}
