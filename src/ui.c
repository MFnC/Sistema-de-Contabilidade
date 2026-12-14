#include "ui.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "entrada.h"
#include "extrato.h"
#include "importacao.h"
#include "persistencia.h"
#include "relatorios.h"

/* Estado da persistência, definido por ui_executar. */
static const char *g_arquivo = NULL; /* NULL: persistência desativada */
static bool g_protegido = false;     /* true: arquivo existente ilegível, não sobrescrever sem confirmar */

static bool confirmar(const char *pergunta) {
    char linha[LINHA_MAX];
    printf("%s (s/N): ", pergunta);
    if (!ler_linha(NULL, linha, sizeof linha)) return false;
    return strcmp(linha, "s") == 0 || strcmp(linha, "S") == 0 || strcmp(linha, "sim") == 0;
}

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

/* Relatório de saldos: árvore completa, indentada por nível, com saldo agregado. */
static void imprime_conta_com_saldo(const InfoConta *c, int nivel, Dinheiro saldo, void *ctx) {
    (void)ctx;
    char esquerda[COD_MAX + NOME_MAX + 64], valor[32];
    snprintf(esquerda, sizeof esquerda, "%*s%s  %s", 2 * (nivel - 1), "", c->codigo, c->nome);
    dinheiro_formatar(saldo, valor, sizeof valor);
    printf("%-52s %16s\n", esquerda, valor);
}

static void acao_relatorio_saldos(Sistema *s) {
    if (plano_tamanho(sistema_plano(s)) == 0) {
        puts("Plano de contas vazio.");
        return;
    }
    puts("--- Saldos por conta (agregados com as subcontas) ---");
    plano_percorrer(sistema_plano(s), imprime_conta_com_saldo, NULL);
}

/* ---------- lançamentos ---------- */

static void imprime_lancamento(const PlanoContas *plano, const Lancamento *l) {
    char data[16], valor[32];
    data_formatar(l->data, data, sizeof data);
    char atr[96] = "";
    if (l->atributos != ATR_NENHUM) {
        char lista[80];
        atr_descrever(l->atributos, lista, sizeof lista);
        snprintf(atr, sizeof atr, "  [%s]", lista);
    }
    if (l->id != 0) printf("#%lu  %s  %s%s\n", l->id, data, l->descricao, atr);
    else printf("(agendado)  %s  %s%s\n", data, l->descricao, atr);
    for (size_t i = 0; i < l->n_partidas; i++) {
        const Partida *p = &l->partidas[i];
        InfoConta info;
        const char *nome = plano_obter(plano, p->conta, &info) ? info.nome : "?";
        dinheiro_formatar(p->valor, valor, sizeof valor);
        printf("      %c  %-8s %-28s %14s\n", p->natureza == NATUREZA_DEBITO ? 'D' : 'C', p->conta,
               nome, valor);
    }
}

/* Lê data, descrição e partidas. Retorna false se o usuário cancelar. */
static bool ler_lancamento(const Sistema *s, Lancamento *l) {
    char linha[LINHA_MAX], txt[64], txt2[64];

    for (;;) {
        if (!ler_linha("Data (dd/mm/aaaa, vazio cancela): ", linha, sizeof linha)) return false;
        if (linha[0] == '\0') return false;
        if (data_ler(linha, &l->data)) break;
        puts("Data inválida.");
    }
    if (!ler_linha("Descrição: ", linha, sizeof linha)) return false;
    if (strlen(linha) >= DESC_MAX) {
        puts("Descrição longa demais.");
        return false;
    }
    strcpy(l->descricao, linha);

    puts("Partidas (deixe a conta vazia para encerrar):");
    for (;;) {
        char conta[LINHA_MAX];
        InfoConta info;
        Natureza nat;
        Dinheiro valor;

        if (!ler_linha("  Conta: ", conta, sizeof conta)) return false;
        if (conta[0] == '\0') break;
        if (!plano_obter(sistema_plano(s), conta, &info)) {
            puts("  Conta inexistente.");
            continue;
        }
        printf("  -> %s\n", info.nome);
        if (!ler_linha("  Débito ou crédito (D/C): ", linha, sizeof linha)) return false;
        if (strlen(linha) != 1 || (linha[0] != 'D' && linha[0] != 'd' && linha[0] != 'C' && linha[0] != 'c')) {
            puts("  Digite D ou C.");
            continue;
        }
        nat = (linha[0] == 'D' || linha[0] == 'd') ? NATUREZA_DEBITO : NATUREZA_CREDITO;
        if (!ler_linha("  Valor (ex.: 120,50): ", linha, sizeof linha)) return false;
        if (!dinheiro_ler(linha, &valor) || valor <= 0) {
            puts("  Valor inválido (use um número positivo).");
            continue;
        }
        if (!lancamento_adicionar_partida(l, info.codigo, nat, valor)) {
            puts("  Memória insuficiente.");
            return false;
        }
        dinheiro_formatar(lancamento_total(l, NATUREZA_DEBITO), txt, sizeof txt);
        dinheiro_formatar(lancamento_total(l, NATUREZA_CREDITO), txt2, sizeof txt2);
        printf("  (débitos %s | créditos %s)\n", txt, txt2);
    }
    return true;
}

static void acao_registrar(Sistema *s) {
    Lancamento l;
    char erro[160];
    lancamento_iniciar(&l);
    if (ler_lancamento(s, &l)) {
        if (sistema_registrar(s, &l, erro, sizeof erro)) puts("Lançamento registrado.");
        else printf("Lançamento rejeitado: %s.\n", erro);
    } else {
        puts("Operação cancelada.");
    }
    lancamento_liberar(&l);
}

static bool visita_lancamento(const Lancamento *l, void *ctx) {
    imprime_lancamento((const PlanoContas *)ctx, l);
    return true;
}

static void acao_listar_lancamentos(Sistema *s) {
    if (razao_tamanho(sistema_razao(s)) == 0) {
        puts("Nenhum lançamento registrado.");
        return;
    }
    printf("--- %zu lançamento(s) ---\n", razao_tamanho(sistema_razao(s)));
    razao_percorrer(sistema_razao(s), visita_lancamento, (void *)sistema_plano(s));
}

/* Extrato navegável: avança/retrocede lançamento a lançamento a partir de qualquer data. */
static void acao_extrato(Sistema *s) {
    char cod[LINHA_MAX], linha[LINHA_MAX], valor[32];
    Data inicio = {0, 0, 0};
    bool usar_data = false;

    if (!ler_linha("Código da conta: ", cod, sizeof cod)) return;
    if (!ler_linha("Começar na data (dd/mm/aaaa; vazio = mais recente): ", linha, sizeof linha)) return;
    if (linha[0] != '\0') {
        if (!data_ler(linha, &inicio)) {
            puts("Data inválida.");
            return;
        }
        usar_data = true;
    }
    Extrato *e = extrato_abrir(s, cod, usar_data, inicio);
    if (e == NULL) {
        puts("Conta inexistente.");
        return;
    }
    if (extrato_atual(e) == NULL) {
        puts("Esta conta não tem lançamentos.");
        extrato_fechar(e);
        return;
    }
    for (;;) {
        const Lancamento *l = extrato_atual(e);
        imprime_lancamento(sistema_plano(s), l);
        dinheiro_formatar(extrato_efeito(e, l), valor, sizeof valor);
        printf("      efeito em %s: %s\n", cod, valor);
        if (!ler_linha("[n] próximo  [p] anterior  [i] início  [f] fim  [q] sair > ", linha, sizeof linha)) break;
        if (strcmp(linha, "q") == 0) break;
        else if (strcmp(linha, "n") == 0) {
            if (!extrato_avancar(e)) puts("(já é o lançamento mais recente da conta)");
        } else if (strcmp(linha, "p") == 0) {
            if (!extrato_retroceder(e)) puts("(já é o lançamento mais antigo da conta)");
        } else if (strcmp(linha, "i") == 0) extrato_ir_inicio(e);
        else if (strcmp(linha, "f") == 0) extrato_ir_fim(e);
        else puts("Comando inválido.");
    }
    extrato_fechar(e);
}

static bool ler_id(const char *prompt, unsigned long *id) {
    char linha[LINHA_MAX], *fim;
    if (!ler_linha(prompt, linha, sizeof linha)) return false;
    if (linha[0] == '\0' || linha[0] == '-') {
        puts("Identificador inválido.");
        return false;
    }
    unsigned long v = strtoul(linha, &fim, 10);
    if (*fim != '\0' || v == 0) {
        puts("Identificador inválido.");
        return false;
    }
    *id = v;
    return true;
}

static void acao_editar(Sistema *s) {
    unsigned long id;
    Lancamento novo;
    char erro[160];

    if (!ler_id("Id do lançamento a editar: ", &id)) return;
    const Lancamento *atual = razao_buscar(sistema_razao(s), id);
    if (atual == NULL) {
        printf("Lançamento #%lu não existe.\n", id);
        return;
    }
    puts("Lançamento atual:");
    imprime_lancamento(sistema_plano(s), atual);
    puts("Digite o lançamento COMPLETO com os novos dados:");
    lancamento_iniciar(&novo);
    if (ler_lancamento(s, &novo)) {
        if (sistema_editar(s, id, &novo, erro, sizeof erro)) puts("Lançamento editado.");
        else printf("Edição rejeitada: %s.\n", erro);
    } else {
        puts("Operação cancelada.");
    }
    lancamento_liberar(&novo);
}

static void acao_remover(Sistema *s) {
    unsigned long id;
    char erro[160];

    if (!ler_id("Id do lançamento a remover: ", &id)) return;
    const Lancamento *atual = razao_buscar(sistema_razao(s), id);
    if (atual == NULL) {
        printf("Lançamento #%lu não existe.\n", id);
        return;
    }
    imprime_lancamento(sistema_plano(s), atual);
    if (sistema_remover(s, id, erro, sizeof erro)) puts("Lançamento removido (use Desfazer para recuperar).");
    else printf("Remoção rejeitada: %s.\n", erro);
}

static void acao_desfazer(Sistema *s) {
    char msg[160];
    sistema_desfazer(s, msg, sizeof msg);
    puts(msg);
}

static void acao_refazer(Sistema *s) {
    char msg[160];
    sistema_refazer(s, msg, sizeof msg);
    puts(msg);
}

/* ---------- agendamentos ---------- */

static void acao_agendar(Sistema *s) {
    Lancamento l;
    char erro[200], hoje[16];
    data_formatar(sistema_data_atual(s), hoje, sizeof hoje);
    printf("Data atual do sistema: %s. O vencimento deve ser posterior.\n", hoje);
    lancamento_iniciar(&l);
    if (ler_lancamento(s, &l)) {
        if (sistema_agendar(s, &l, erro, sizeof erro)) puts("Lançamento agendado.");
        else printf("Agendamento rejeitado: %s.\n", erro);
    } else {
        puts("Operação cancelada.");
    }
    lancamento_liberar(&l);
}

static void acao_listar_agendados(Sistema *s) {
    if (agenda_vazia(sistema_agenda(s))) {
        puts("Nenhum lançamento agendado.");
        return;
    }
    printf("--- %zu agendamento(s), por ordem de vencimento ---\n", agenda_tamanho(sistema_agenda(s)));
    agenda_percorrer(sistema_agenda(s), visita_lancamento, (void *)sistema_plano(s));
}

static void acao_avancar_data(Sistema *s) {
    char linha[LINHA_MAX], atual[16], erro[160];
    Data nova;
    size_t feitos;

    data_formatar(sistema_data_atual(s), atual, sizeof atual);
    printf("Data atual do sistema: %s\n", atual);
    if (!ler_linha("Nova data (dd/mm/aaaa): ", linha, sizeof linha)) return;
    if (!data_ler(linha, &nova)) {
        puts("Data inválida.");
        return;
    }
    if (sistema_avancar_data(s, nova, &feitos, erro, sizeof erro))
        printf("Data atual avançada. %zu agendamento(s) efetivado(s).\n", feitos);
    else
        printf("Não foi possível avançar: %s.\n", erro);
}

/* ---------- atributos (bits) ---------- */

#define AJUDA_ATRIBUTOS "atributos: conciliado, estornado, agendado, importado, revisao"

static void acao_atributos(Sistema *s) {
    unsigned long id;
    char linha[LINHA_MAX], erro[160];
    Atributos ligar, desligar, alternar;

    if (!ler_id("Id do lançamento: ", &id)) return;
    const Lancamento *atual = razao_buscar(sistema_razao(s), id);
    if (atual == NULL) {
        printf("Lançamento #%lu não existe.\n", id);
        return;
    }
    imprime_lancamento(sistema_plano(s), atual);
    puts("Use +nome para marcar, -nome para desmarcar, ^nome para inverter (pode abreviar: imp, conc, rev).");
    puts("Ex.: +conc -rev   |   " AJUDA_ATRIBUTOS);
    if (!ler_linha("Alterações: ", linha, sizeof linha)) return;
    if (!atr_ler_expressao(linha, &ligar, &desligar, &alternar, erro, sizeof erro)) {
        printf("Expressão inválida: %s.\n", erro);
        return;
    }
    if ((ligar | desligar | alternar) == 0) {
        puts("Nada informado.");
        return;
    }
    if (sistema_alterar_atributos(s, id, ligar, desligar, alternar, erro, sizeof erro)) {
        puts("Atributos atualizados (use Desfazer para reverter):");
        imprime_lancamento(sistema_plano(s), razao_buscar(sistema_razao(s), id));
    } else {
        printf("Não foi possível alterar: %s.\n", erro);
    }
}

typedef struct {
    const PlanoContas *plano;
    Atributos exigidos;
    Atributos proibidos;
    size_t encontrados;
} CtxFiltro;

static bool visita_filtrado(const Lancamento *l, void *ctx) {
    CtxFiltro *f = ctx;
    if (atr_casa(l->atributos, f->exigidos, f->proibidos)) {
        imprime_lancamento(f->plano, l);
        f->encontrados++;
    }
    return true;
}

static void acao_listar_filtrado(Sistema *s) {
    char linha[LINHA_MAX], erro[160];
    Atributos alternar;
    CtxFiltro f = {sistema_plano(s), 0, 0, 0};

    puts("Filtro: +nome exige o atributo, -nome exige que NÃO tenha. Ex.: +imp -conc (importados e não conciliados)");
    puts(AJUDA_ATRIBUTOS);
    if (!ler_linha("Filtro (vazio = todos): ", linha, sizeof linha)) return;
    if (!atr_ler_expressao(linha, &f.exigidos, &f.proibidos, &alternar, erro, sizeof erro)) {
        printf("Filtro inválido: %s.\n", erro);
        return;
    }
    if (alternar != 0) {
        puts("Filtro inválido: ^ não se aplica a filtros.");
        return;
    }
    razao_percorrer(sistema_razao(s), visita_filtrado, &f);
    printf("--- %zu de %zu lançamento(s) ---\n", f.encontrados, razao_tamanho(sistema_razao(s)));
}

/* ---------- importação de extrato CSV ---------- */

typedef struct {
    const Sistema *s;
    const char *conta_extrato;
} CtxPergunta;

static RespostaContrapartida perguntar_contrapartida(void *ctx, size_t linha, Data data, const char *desc,
                                                     Dinheiro valor, char *conta, size_t n) {
    CtxPergunta *c = ctx;
    char sdata[16], svalor[32], entrada[LINHA_MAX];
    InfoConta info;
    data_formatar(data, sdata, sizeof sdata);
    dinheiro_formatar(valor, svalor, sizeof svalor);
    printf("Linha %zu: %s  %s  %s\n", linha, sdata, desc, svalor);
    for (;;) {
        if (!ler_linha("  Contrapartida (código; vazio = pular; q = cancelar): ", entrada, sizeof entrada))
            return CONTRAP_CANCELAR;
        if (entrada[0] == '\0') return CONTRAP_PULAR;
        if (strcmp(entrada, "q") == 0 || strcmp(entrada, "Q") == 0) return CONTRAP_CANCELAR;
        if (!plano_obter(sistema_plano(c->s), entrada, &info)) {
            puts("  Conta inexistente.");
            continue;
        }
        if (strcmp(info.codigo, c->conta_extrato) == 0) {
            puts("  A contrapartida não pode ser a própria conta do extrato.");
            continue;
        }
        printf("  -> %s\n", info.nome);
        snprintf(conta, n, "%s", info.codigo);
        return CONTRAP_OK;
    }
}

static void acao_importar(Sistema *s) {
    char caminho[LINHA_MAX], extrato[LINHA_MAX], fixa[LINHA_MAX], erro[200];
    InfoConta info;
    ResumoImportacao r;

    puts("Formato do CSV: data;descricao;valor  (valor positivo = débito na conta do extrato, negativo = crédito)");
    if (!ler_linha("Arquivo CSV: ", caminho, sizeof caminho) || caminho[0] == '\0') {
        puts("Cancelado.");
        return;
    }
    FILE *f = fopen(caminho, "r");
    if (f == NULL) {
        printf("Não foi possível abrir '%s'.\n", caminho);
        return;
    }
    if (!ler_linha("Conta a que o extrato se refere (ex.: o banco): ", extrato, sizeof extrato) ||
        !plano_obter(sistema_plano(s), extrato, &info)) {
        puts("Conta inexistente. Importação cancelada.");
        fclose(f);
        return;
    }
    snprintf(extrato, sizeof extrato, "%s", info.codigo);
    printf("-> %s\n", info.nome);

    CtxPergunta ctx = {s, extrato};
    OpcoesImportacao op = {extrato, NULL, perguntar_contrapartida, &ctx, stdout};
    if (confirmar("Usar a MESMA conta de contrapartida para todas as linhas?")) {
        if (!ler_linha("Conta de contrapartida: ", fixa, sizeof fixa) ||
            !plano_obter(sistema_plano(s), fixa, &info)) {
            puts("Conta inexistente. Importação cancelada.");
            fclose(f);
            return;
        }
        snprintf(fixa, sizeof fixa, "%s", info.codigo);
        op.contrapartida_fixa = fixa;
        printf("-> %s\n", info.nome);
    }

    puts("Linhas ignoradas:");
    if (!importar_csv(s, f, &op, &r, erro, sizeof erro)) {
        printf("Importação não realizada: %s.\n", erro);
        fclose(f);
        return;
    }
    fclose(f);
    if (r.malformadas + r.rejeitadas == 0) puts("  (nenhuma)");
    printf("Importação %s: %zu lançamento(s) importado(s) de %zu linha(s) | %zu malformada(s), %zu recusada(s), "
           "%zu pulada(s).\n",
           r.cancelada ? "CANCELADA" : "concluída", r.importadas, r.linhas, r.malformadas, r.rejeitadas,
           r.puladas);
    if (r.importadas > 0) puts("Dica: opção 16 com o filtro \"+imp -conc\" lista os importados ainda não conciliados.");
}

/* ---------- relatórios ---------- */

typedef enum { REL_BALANCETE, REL_EXTRATO, REL_FLUXO, REL_CATEGORIAS, REL_PATRIMONIO } TipoRelatorio;

typedef struct {
    TipoRelatorio tipo;
    char conta[COD_MAX];
    Data ini, fim;
} PedidoRelatorio;

static bool executar_relatorio(const Sistema *s, const PedidoRelatorio *p, FormatoRelatorio fmt, FILE *out,
                               char *erro, size_t n) {
    switch (p->tipo) {
    case REL_BALANCETE: return relatorio_balancete(s, p->ini, p->fim, fmt, out, NULL, erro, n);
    case REL_EXTRATO: return relatorio_extrato(s, p->conta, p->ini, p->fim, fmt, out, erro, n);
    case REL_FLUXO: return relatorio_fluxo_caixa(s, p->conta, p->ini, p->fim, fmt, out, erro, n);
    case REL_CATEGORIAS: return relatorio_categorias(s, p->conta, p->ini, p->fim, fmt, out, erro, n);
    case REL_PATRIMONIO: return relatorio_patrimonio(s, p->ini, p->fim, fmt, out, erro, n);
    }
    return false;
}

/* Mostra o relatório na tela e oferece exportá-lo em CSV. */
static void mostrar_e_exportar(Sistema *s, const PedidoRelatorio *p) {
    char erro[160], caminho[LINHA_MAX];

    puts("");
    if (!executar_relatorio(s, p, FORMATO_TEXTO, stdout, erro, sizeof erro)) {
        printf("Não foi possível gerar o relatório: %s.\n", erro);
        return;
    }
    if (!ler_linha("\nExportar para CSV? Caminho do arquivo (vazio = não): ", caminho, sizeof caminho) ||
        caminho[0] == '\0')
        return;
    FILE *existe = fopen(caminho, "r");
    if (existe != NULL) {
        fclose(existe);
        if (!confirmar("O arquivo já existe e será substituído. Continuar?")) {
            puts("Exportação cancelada.");
            return;
        }
    }
    FILE *f = fopen(caminho, "w");
    if (f == NULL) {
        printf("Não foi possível criar '%s'.\n", caminho);
        return;
    }
    bool ok = executar_relatorio(s, p, FORMATO_CSV, f, erro, sizeof erro);
    if (fclose(f) != 0) ok = false;
    if (ok) printf("Relatório exportado para '%s'.\n", caminho);
    else printf("Falha ao exportar: %s.\n", erro);
}

/* Pede o período; vazio = do primeiro ao último lançamento. */
static bool ler_periodo(const Sistema *s, Data *ini, Data *fim) {
    Data primeira, ultima;
    char linha[LINHA_MAX], a[16], b[16];

    if (!relatorio_limites(s, &primeira, &ultima)) {
        puts("Não há lançamentos registrados.");
        return false;
    }
    data_formatar(primeira, a, sizeof a);
    data_formatar(ultima, b, sizeof b);
    printf("Período (vazio = do primeiro ao último lançamento: %s a %s)\n", a, b);
    if (!ler_linha("  Data inicial (dd/mm/aaaa): ", linha, sizeof linha)) return false;
    if (linha[0] == '\0') *ini = primeira;
    else if (!data_ler(linha, ini)) {
        puts("Data inválida.");
        return false;
    }
    if (!ler_linha("  Data final   (dd/mm/aaaa): ", linha, sizeof linha)) return false;
    if (linha[0] == '\0') *fim = ultima;
    else if (!data_ler(linha, fim)) {
        puts("Data inválida.");
        return false;
    }
    if (data_comparar(*ini, *fim) > 0) {
        puts("A data inicial é posterior à data final.");
        return false;
    }
    return true;
}

static void acao_rel_balancete(Sistema *s) {
    PedidoRelatorio p = {REL_BALANCETE, "", {0, 0, 0}, {0, 0, 0}};
    if (!ler_periodo(s, &p.ini, &p.fim)) return;
    mostrar_e_exportar(s, &p);
}

static void acao_rel_extrato(Sistema *s) {
    PedidoRelatorio p = {REL_EXTRATO, "", {0, 0, 0}, {0, 0, 0}};
    char cod[LINHA_MAX];
    InfoConta info;
    if (!ler_linha("Código da conta: ", cod, sizeof cod)) return;
    if (!plano_obter(sistema_plano(s), cod, &info)) {
        puts("Conta inexistente.");
        return;
    }
    snprintf(p.conta, sizeof p.conta, "%s", info.codigo);
    if (!ler_periodo(s, &p.ini, &p.fim)) return;
    mostrar_e_exportar(s, &p);
}

/* Pede um código de conta existente; devolve o código normalizado em `destino`. */
static bool ler_conta_relatorio(const Sistema *s, const char *prompt, char *destino, size_t n) {
    char cod[LINHA_MAX];
    InfoConta info;
    if (!ler_linha(prompt, cod, sizeof cod)) return false;
    if (!plano_obter(sistema_plano(s), cod, &info)) {
        puts("Conta inexistente.");
        return false;
    }
    snprintf(destino, n, "%s", info.codigo);
    return true;
}

static void acao_rel_fluxo(Sistema *s) {
    PedidoRelatorio p = {REL_FLUXO, "", {0, 0, 0}, {0, 0, 0}};
    if (!ler_conta_relatorio(s, "Conta de ativo (ex.: 1.1 para os bancos, ou 1 para tudo): ", p.conta, sizeof p.conta))
        return;
    if (!ler_periodo(s, &p.ini, &p.fim)) return;
    mostrar_e_exportar(s, &p);
}

static void acao_rel_categorias(Sistema *s) {
    PedidoRelatorio p = {REL_CATEGORIAS, "", {0, 0, 0}, {0, 0, 0}};
    if (!ler_conta_relatorio(s, "Conta de despesa ou receita (ex.: 4 para despesas, 3 para receitas): ", p.conta,
                             sizeof p.conta))
        return;
    if (!ler_periodo(s, &p.ini, &p.fim)) return;
    mostrar_e_exportar(s, &p);
}

static void acao_rel_patrimonio(Sistema *s) {
    PedidoRelatorio p = {REL_PATRIMONIO, "", {0, 0, 0}, {0, 0, 0}};
    if (!ler_periodo(s, &p.ini, &p.fim)) return;
    mostrar_e_exportar(s, &p);
}

typedef struct {
    const char *tecla;
    const char *rotulo;
    void (*acao)(Sistema *);
} ItemSubmenu;

static const ItemSubmenu MENU_REL[] = {
    {"1", "Balancete de verificação", acao_rel_balancete},
    {"2", "Extrato de conta por período (com saldo acumulado)", acao_rel_extrato},
    {"3", "Fluxo de caixa mês a mês", acao_rel_fluxo},
    {"4", "Despesas (ou receitas) por categoria, com gráfico de barras", acao_rel_categorias},
    {"5", "Evolução do patrimônio líquido", acao_rel_patrimonio},
    {"0", "Voltar", NULL},
};

#define N_MENU_REL (sizeof MENU_REL / sizeof MENU_REL[0])

static void acao_relatorios(Sistema *s) {
    char opcao[LINHA_MAX];
    for (;;) {
        puts("\n--- Relatórios ---");
        for (size_t i = 0; i < N_MENU_REL; i++) printf("%s) %s\n", MENU_REL[i].tecla, MENU_REL[i].rotulo);
        if (!ler_linha("relatórios> ", opcao, sizeof opcao) || strcmp(opcao, "0") == 0) return;
        bool achou = false;
        for (size_t i = 0; i < N_MENU_REL; i++) {
            if (MENU_REL[i].acao != NULL && strcmp(opcao, MENU_REL[i].tecla) == 0) {
                MENU_REL[i].acao(s);
                achou = true;
                break;
            }
        }
        if (!achou) puts("Opção inválida.");
    }
}

/* ---------- persistência ---------- */

static void resumo_dados(const Sistema *s) {
    printf("%zu conta(s), %zu lançamento(s), %zu agendamento(s)", plano_tamanho(sistema_plano(s)),
           razao_tamanho(sistema_razao(s)), agenda_tamanho(sistema_agenda(s)));
}

static bool gravar(const Sistema *s) {
    PersistStatus st = persistencia_salvar(s, g_arquivo);
    if (st == PERSIST_OK) {
        printf("Dados salvos em '%s' (", g_arquivo);
        resumo_dados(s);
        puts(").");
        g_protegido = false;
        return true;
    }
    printf("ERRO ao salvar '%s': %s.\n", g_arquivo, persistencia_status_msg(st));
    return false;
}

static void acao_salvar(Sistema *s) {
    if (g_arquivo == NULL) {
        puts("Persistência desativada (programa iniciado com -n).");
        return;
    }
    if (g_protegido &&
        !confirmar("O arquivo existente não pôde ser lido e será SOBRESCRITO. Continuar?")) {
        puts("Nada foi salvo.");
        return;
    }
    gravar(s);
}

static void acao_carregar(Sistema *s) {
    PersistStatus st;
    char detalhe[256];
    if (g_arquivo == NULL) {
        puts("Persistência desativada (programa iniciado com -n).");
        return;
    }
    if (!confirmar("Isto descarta o que foi feito desde o último salvamento. Continuar?")) {
        puts("Cancelado.");
        return;
    }
    Sistema *novo = persistencia_carregar(g_arquivo, &st, detalhe, sizeof detalhe);
    if (novo == NULL) {
        printf("Não foi possível carregar '%s': %s%s%s. Os dados atuais foram mantidos.\n", g_arquivo,
               persistencia_status_msg(st), detalhe[0] ? " — " : "", detalhe);
        return;
    }
    sistema_substituir(s, novo);
    g_protegido = false;
    printf("Dados recarregados de '%s' (", g_arquivo);
    resumo_dados(s);
    puts(").");
}

static void salvar_ao_sair(const Sistema *s) {
    if (g_arquivo == NULL) return;
    if (g_protegido) {
        printf("O arquivo '%s' NÃO foi sobrescrito (não pôde ser lido ao iniciar). "
               "Use \"Salvar agora\" para substituí-lo.\n", g_arquivo);
        return;
    }
    gravar(s);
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
    {"3", "Registrar lançamento", acao_registrar},
    {"4", "Listar lançamentos", acao_listar_lancamentos},
    {"5", "Saldo de uma conta", acao_saldo},
    {"6", "Relatório de saldos (árvore de contas)", acao_relatorio_saldos},
    {"7", "Extrato navegável de uma conta", acao_extrato},
    {"8", "Editar lançamento", acao_editar},
    {"9", "Remover lançamento", acao_remover},
    {"10", "Desfazer", acao_desfazer},
    {"11", "Refazer", acao_refazer},
    {"12", "Agendar lançamento futuro", acao_agendar},
    {"13", "Listar agendamentos", acao_listar_agendados},
    {"14", "Avançar a data atual (efetiva agendamentos vencidos)", acao_avancar_data},
    {"15", "Marcar/desmarcar atributos de um lançamento", acao_atributos},
    {"16", "Listar lançamentos filtrando por atributos", acao_listar_filtrado},
    {"17", "Salvar dados agora", acao_salvar},
    {"18", "Recarregar dados do arquivo", acao_carregar},
    {"19", "Importar extrato bancário (CSV)", acao_importar},
    {"20", "Relatórios (balancete, extrato, fluxo de caixa, categorias, patrimônio)", acao_relatorios},
    {"0", "Sair", NULL},
};

#define N_MENU (sizeof MENU / sizeof MENU[0])

void ui_executar(Sistema *s, const char *arquivo, bool protegido) {
    char opcao[LINHA_MAX];
    g_arquivo = arquivo;
    g_protegido = protegido;
    for (;;) {
        char hoje[16];
        data_formatar(sistema_data_atual(s), hoje, sizeof hoje);
        printf("\n=== Contabilidade Pessoal === (data atual: %s | %zu agendado(s))\n", hoje,
               agenda_tamanho(sistema_agenda(s)));
        for (size_t i = 0; i < N_MENU; i++) printf("%s) %s\n", MENU[i].tecla, MENU[i].rotulo);
        if (!ler_linha("> ", opcao, sizeof opcao)) {
            puts("");
            salvar_ao_sair(s);
            return;
        }
        if (strcmp(opcao, "0") == 0) {
            salvar_ao_sair(s);
            return;
        }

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
