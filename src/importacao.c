#include "importacao.h"

#include <ctype.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define LINHA_CSV_MAX 1024
#define CAMPOS_ESPERADOS 3

static void relatar(const OpcoesImportacao *op, size_t linha, const char *motivo, const char *texto) {
    if (op->relatorio != NULL) fprintf(op->relatorio, "  linha %zu ignorada: %s  >> %s\n", linha, motivo, texto);
}

/* Remove espaços das pontas (in-place) e devolve o início. */
static char *aparar(char *s) {
    while (isspace((unsigned char)*s)) s++;
    size_t len = strlen(s);
    while (len > 0 && isspace((unsigned char)s[len - 1])) s[--len] = '\0';
    return s;
}

static bool igual_sem_caixa(const char *a, const char *b) {
    for (; *a && *b; a++, b++)
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) return false;
    return *a == *b;
}

static bool ler_data_csv(const char *texto, Data *out) {
    if (data_ler(texto, out)) return true;
    int a, m, d, consumidos = 0;
    if (sscanf(texto, "%d-%d-%d%n", &a, &m, &d, &consumidos) == 3 && texto[consumidos] == '\0' &&
        data_valida(a, m, d)) {
        out->ano = a;
        out->mes = m;
        out->dia = d;
        return true;
    }
    return false;
}

/* Divide `linha` (modificando-a) em campos separados por ';'. Retorna quantos campos
 * existem (pode ser maior que `max`; só os `max` primeiros são guardados). */
static int separar(char *linha, char **campos, int max) {
    int n = 0;
    char *p = linha;
    for (;;) {
        char *fim = strchr(p, ';');
        if (n < max) campos[n] = p;
        n++;
        if (fim == NULL) break;
        *fim = '\0';
        p = fim + 1;
    }
    return n;
}

bool importar_csv(Sistema *s, FILE *entrada, const OpcoesImportacao *op, ResumoImportacao *resumo,
                  char *erro, size_t n) {
    InfoConta info;
    ResumoImportacao local = {0, 0, 0, 0, 0, false};
    if (resumo == NULL) resumo = &local;
    *resumo = local;

    if (!plano_obter(sistema_plano(s), op->conta_extrato, &info)) {
        if (erro != NULL && n > 0) snprintf(erro, n, "a conta do extrato \"%s\" não existe", op->conta_extrato);
        return false;
    }
    if (op->contrapartida_fixa != NULL) {
        if (!plano_obter(sistema_plano(s), op->contrapartida_fixa, &info)) {
            if (erro != NULL && n > 0)
                snprintf(erro, n, "a conta de contrapartida \"%s\" não existe", op->contrapartida_fixa);
            return false;
        }
        if (strcmp(op->contrapartida_fixa, op->conta_extrato) == 0) {
            if (erro != NULL && n > 0) snprintf(erro, n, "a contrapartida não pode ser a própria conta do extrato");
            return false;
        }
    } else if (op->perguntar == NULL) {
        if (erro != NULL && n > 0) snprintf(erro, n, "sem contrapartida fixa e sem como perguntar");
        return false;
    }

    char linha[LINHA_CSV_MAX];
    size_t numero = 0;
    bool primeira_nao_vazia = true;

    while (fgets(linha, sizeof linha, entrada) != NULL) {
        numero++;
        bool longa = strchr(linha, '\n') == NULL && !feof(entrada);
        if (longa) { /* descarta o resto da linha gigante */
            int c;
            while ((c = fgetc(entrada)) != '\n' && c != EOF) { /* nada */ }
        }
        char *texto = aparar(linha);
        if (*texto == '\0' && !longa) continue; /* linha em branco */

        if (longa) {
            resumo->linhas++;
            resumo->malformadas++;
            relatar(op, numero, "linha longa demais", "(truncada)");
            primeira_nao_vazia = false;
            continue;
        }

        char original[LINHA_CSV_MAX];
        snprintf(original, sizeof original, "%s", texto);

        char *campos[CAMPOS_ESPERADOS];
        int nc = separar(texto, campos, CAMPOS_ESPERADOS);

        /* cabeçalho opcional */
        if (primeira_nao_vazia) {
            primeira_nao_vazia = false;
            if (igual_sem_caixa(aparar(campos[0]), "data")) continue;
        }
        resumo->linhas++;

        if (nc != CAMPOS_ESPERADOS) {
            char motivo[80];
            snprintf(motivo, sizeof motivo, "esperados 3 campos (data;descricao;valor), encontrados %d", nc);
            resumo->malformadas++;
            relatar(op, numero, motivo, original);
            continue;
        }
        char *s_data = aparar(campos[0]);
        char *s_desc = aparar(campos[1]);
        char *s_valor = aparar(campos[2]);

        Data data;
        Dinheiro valor;
        if (!ler_data_csv(s_data, &data)) {
            resumo->malformadas++;
            relatar(op, numero, "data inválida (use dd/mm/aaaa)", original);
            continue;
        }
        if (*s_desc == '\0') {
            resumo->malformadas++;
            relatar(op, numero, "descrição vazia", original);
            continue;
        }
        if (strlen(s_desc) >= DESC_MAX) {
            resumo->malformadas++;
            relatar(op, numero, "descrição longa demais", original);
            continue;
        }
        if (!dinheiro_ler(s_valor, &valor)) {
            resumo->malformadas++;
            relatar(op, numero, "valor inválido", original);
            continue;
        }
        if (valor == 0) {
            resumo->malformadas++;
            relatar(op, numero, "valor zero", original);
            continue;
        }

        /* contrapartida: fixa, ou perguntada para esta linha */
        char contrap[COD_MAX];
        if (op->contrapartida_fixa != NULL) {
            snprintf(contrap, sizeof contrap, "%s", op->contrapartida_fixa);
        } else {
            contrap[0] = '\0';
            RespostaContrapartida r = op->perguntar(op->ctx, numero, data, s_desc, valor, contrap, sizeof contrap);
            if (r == CONTRAP_CANCELAR) {
                resumo->cancelada = true;
                break;
            }
            if (r == CONTRAP_PULAR) {
                resumo->puladas++;
                continue;
            }
        }

        Lancamento l;
        lancamento_iniciar(&l);
        l.data = data;
        snprintf(l.descricao, sizeof l.descricao, "%s", s_desc);
        l.atributos = atr_ligar(ATR_NENHUM, ATR_IMPORTADO);
        Dinheiro absoluto = valor < 0 ? -valor : valor;
        Natureza nat_extrato = valor > 0 ? NATUREZA_DEBITO : NATUREZA_CREDITO;
        Natureza nat_contra = valor > 0 ? NATUREZA_CREDITO : NATUREZA_DEBITO;

        char msg[200];
        bool ok;
        if (strcmp(contrap, op->conta_extrato) == 0) {
            snprintf(msg, sizeof msg, "a contrapartida não pode ser a própria conta do extrato");
            ok = false;
        } else if (!lancamento_adicionar_partida(&l, op->conta_extrato, nat_extrato, absoluto) ||
                   !lancamento_adicionar_partida(&l, contrap, nat_contra, absoluto)) {
            snprintf(msg, sizeof msg, "memória insuficiente");
            ok = false;
        } else {
            ok = sistema_registrar(s, &l, msg, sizeof msg);
        }
        lancamento_liberar(&l);
        if (ok) {
            resumo->importadas++;
        } else {
            resumo->rejeitadas++;
            relatar(op, numero, msg, original);
        }
    }
    return true;
}
