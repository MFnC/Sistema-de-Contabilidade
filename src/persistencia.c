#include "persistencia.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define TAM_CABECALHO 32u
#define TAM_CRC 4u

const char *persistencia_status_msg(PersistStatus st) {
    switch (st) {
    case PERSIST_OK: return "ok";
    case PERSIST_ARQUIVO_INEXISTENTE: return "arquivo não encontrado";
    case PERSIST_ERRO_IO: return "erro de leitura/gravação do arquivo";
    case PERSIST_NAO_E_DESTE_PROGRAMA: return "o arquivo não é um arquivo de dados deste programa (número mágico inválido)";
    case PERSIST_VERSAO_NAO_SUPORTADA: return "versão do formato de arquivo não suportada";
    case PERSIST_CORROMPIDO: return "arquivo truncado ou corrompido";
    case PERSIST_SEM_MEMORIA: return "memória insuficiente";
    }
    return "erro desconhecido";
}

uint32_t persistencia_crc32(const uint8_t *dados, size_t n) {
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < n; i++) {
        crc ^= dados[i];
        for (int k = 0; k < 8; k++) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
    }
    return ~crc;
}

/* ---------- gravação ---------- */

typedef struct {
    uint8_t *d;
    size_t n;
    size_t cap;
    bool erro;
} Buf;

static void put_bytes(Buf *b, const void *src, size_t len) {
    if (b->erro) return;
    if (b->n + len > b->cap) {
        size_t nova = b->cap ? b->cap : 4096;
        while (nova < b->n + len) nova *= 2;
        uint8_t *novo = realloc(b->d, nova);
        if (novo == NULL) {
            b->erro = true;
            return;
        }
        b->d = novo;
        b->cap = nova;
    }
    memcpy(b->d + b->n, src, len);
    b->n += len;
}

/* little-endian, byte a byte */
static void put_uint(Buf *b, uint64_t v, int bytes) {
    uint8_t t[8];
    for (int i = 0; i < bytes; i++) t[i] = (uint8_t)((v >> (8 * i)) & 0xFFu);
    put_bytes(b, t, (size_t)bytes);
}

static void put_u8(Buf *b, uint8_t v) { put_uint(b, v, 1); }
static void put_u16(Buf *b, uint16_t v) { put_uint(b, v, 2); }
static void put_u32(Buf *b, uint32_t v) { put_uint(b, v, 4); }
static void put_u64(Buf *b, uint64_t v) { put_uint(b, v, 8); }
static void put_i64(Buf *b, int64_t v) { put_uint(b, (uint64_t)v, 8); }

/* string: 1 byte de tamanho + bytes (sem '\0') */
static void put_str(Buf *b, const char *s) {
    size_t len = strlen(s);
    if (len > 255) {
        b->erro = true;
        return;
    }
    put_u8(b, (uint8_t)len);
    put_bytes(b, s, len);
}

static void put_data(Buf *b, Data d) {
    put_u16(b, (uint16_t)d.ano);
    put_u8(b, (uint8_t)d.mes);
    put_u8(b, (uint8_t)d.dia);
}

static void put_lancamento(Buf *b, const Lancamento *l) {
    put_u64(b, l->id);
    put_data(b, l->data);
    put_u32(b, l->atributos); /* o campo de bits vai direto para o arquivo */
    put_str(b, l->descricao);
    put_u32(b, (uint32_t)l->n_partidas);
    for (size_t i = 0; i < l->n_partidas; i++) {
        const Partida *p = &l->partidas[i];
        put_str(b, p->conta);
        put_u8(b, (uint8_t)p->natureza);
        put_i64(b, p->valor);
    }
}

/* Só código, nome e tipo: débitos/créditos são recalculados a partir dos
 * lançamentos ao carregar, então nunca podem divergir deles. */
static void visita_conta(const InfoConta *c, int nivel, Dinheiro saldo, void *ctx) {
    (void)nivel;
    (void)saldo;
    Buf *b = ctx;
    put_str(b, c->codigo);
    put_str(b, c->nome);
    put_u8(b, (uint8_t)c->tipo);
}

static bool visita_lancamento(const Lancamento *l, void *ctx) {
    put_lancamento(ctx, l);
    return true;
}

PersistStatus persistencia_salvar(const Sistema *s, const char *caminho) {
    Buf b = {NULL, 0, 0, false};
    const PlanoContas *plano = sistema_plano(s);
    const Razao *razao = sistema_razao(s);
    const Agenda *agenda = sistema_agenda(s);

    /* cabeçalho */
    put_bytes(&b, PERSIST_MAGIC, 4);
    put_u16(&b, PERSIST_VERSAO);
    put_u16(&b, 0); /* reservado (flags do formato): deve ser 0 */
    put_u64(&b, razao_proximo_id(razao));
    put_data(&b, sistema_data_atual(s));
    put_u32(&b, (uint32_t)plano_tamanho(plano));
    put_u32(&b, (uint32_t)razao_tamanho(razao));
    put_u32(&b, (uint32_t)agenda_tamanho(agenda));

    /* corpo */
    plano_percorrer(plano, visita_conta, &b); /* pré-ordem: pai sempre antes dos filhos */
    razao_percorrer(razao, visita_lancamento, &b);
    agenda_percorrer(agenda, visita_lancamento, &b); /* em ordem de vencimento */

    /* rodapé: CRC-32 de tudo o que veio antes */
    if (!b.erro) put_u32(&b, persistencia_crc32(b.d, b.n));
    if (b.erro) {
        free(b.d);
        return PERSIST_SEM_MEMORIA;
    }

    /* gravação atômica: arquivo temporário + rename */
    size_t len = strlen(caminho);
    char *tmp = malloc(len + 5);
    if (tmp == NULL) {
        free(b.d);
        return PERSIST_SEM_MEMORIA;
    }
    memcpy(tmp, caminho, len);
    memcpy(tmp + len, ".tmp", 5);

    PersistStatus st = PERSIST_OK;
    FILE *f = fopen(tmp, "wb");
    if (f == NULL) {
        st = PERSIST_ERRO_IO;
    } else {
        bool ok = fwrite(b.d, 1, b.n, f) == b.n;
        ok = (fflush(f) == 0) && ok;
        ok = (ferror(f) == 0) && ok;
        ok = (fclose(f) == 0) && ok;
        if (!ok) st = PERSIST_ERRO_IO;
    }
    if (st == PERSIST_OK && rename(tmp, caminho) != 0) st = PERSIST_ERRO_IO;
    if (st != PERSIST_OK) remove(tmp);

    free(tmp);
    free(b.d);
    return st;
}

/* ---------- carregamento ---------- */

typedef struct {
    const uint8_t *d;
    size_t n;   /* fim dos dados (exclui o CRC) */
    size_t pos;
    bool erro;  /* ficou true ao tentar ler além do fim */
} Leitor;

static uint64_t get_uint(Leitor *r, int bytes) {
    if (r->erro || r->n - r->pos < (size_t)bytes) {
        r->erro = true;
        return 0;
    }
    uint64_t v = 0;
    for (int i = 0; i < bytes; i++) v |= (uint64_t)r->d[r->pos + (size_t)i] << (8 * i);
    r->pos += (size_t)bytes;
    return v;
}

static uint8_t get_u8(Leitor *r) { return (uint8_t)get_uint(r, 1); }
static uint16_t get_u16(Leitor *r) { return (uint16_t)get_uint(r, 2); }
static uint32_t get_u32(Leitor *r) { return (uint32_t)get_uint(r, 4); }
static uint64_t get_u64(Leitor *r) { return get_uint(r, 8); }
static int64_t get_i64(Leitor *r) { return (int64_t)get_uint(r, 8); }

/* `max` é o tamanho do destino (inclui o '\0'). */
static void get_str(Leitor *r, char *dst, size_t max) {
    size_t len = get_u8(r);
    if (r->erro || len >= max || r->n - r->pos < len) {
        r->erro = true;
        dst[0] = '\0';
        return;
    }
    memcpy(dst, r->d + r->pos, len);
    dst[len] = '\0';
    r->pos += len;
    if (memchr(dst, '\0', len) != NULL) r->erro = true; /* '\0' embutido no texto */
}

static void set_detalhe(char *det, size_t n, const char *fmt, const char *a, unsigned long b) {
    if (det != NULL && n > 0) snprintf(det, n, fmt, a, b);
}

/* 0 = ok, 1 = dados inválidos/truncados, 2 = sem memória. Em qualquer caso o
 * chamador deve liberar `l` com lancamento_liberar. */
static int ler_lancamento(Leitor *r, Lancamento *l) {
    lancamento_iniciar(l);
    l->id = get_u64(r);
    l->data.ano = get_u16(r);
    l->data.mes = get_u8(r);
    l->data.dia = get_u8(r);
    l->atributos = get_u32(r);
    get_str(r, l->descricao, DESC_MAX);
    uint32_t np = get_u32(r);
    if (r->erro) return 1;
    if (np > (r->n - r->pos) / 11) return 1; /* cada partida ocupa no mínimo 11 bytes */
    for (uint32_t i = 0; i < np; i++) {
        char conta[COD_MAX];
        get_str(r, conta, sizeof conta);
        uint8_t nat = get_u8(r);
        int64_t valor = get_i64(r);
        if (r->erro || nat > 1) return 1;
        if (!lancamento_adicionar_partida(l, conta, (Natureza)nat, valor)) return 2;
    }
    return 0;
}

static int comparar_ids(const void *a, const void *b) {
    unsigned long x = *(const unsigned long *)a, y = *(const unsigned long *)b;
    return (x > y) - (x < y);
}

#define MIN_BYTES_CONTA 5u
#define MIN_BYTES_LANC 20u
#define FALHA(texto)                                      \
    do {                                                  \
        *st = PERSIST_CORROMPIDO;                         \
        set_detalhe(det, ndet, "%s%.0lu", texto, 0);      \
        goto erro;                                        \
    } while (0)

/* Interpreta o conteúdo completo do arquivo já lido em memória. */
static Sistema *interpretar(const uint8_t *d, size_t tam, PersistStatus *st, char *det, size_t ndet) {
    Sistema *s = NULL;
    unsigned long *ids = NULL;
    Lancamento l;
    lancamento_iniciar(&l);
    char erro[200];

    *st = PERSIST_CORROMPIDO;
    if (tam < 4 || memcmp(d, PERSIST_MAGIC, 4) != 0) {
        *st = PERSIST_NAO_E_DESTE_PROGRAMA;
        set_detalhe(det, ndet, "%s%.0lu", "número mágico diferente de \"PDCT\"", 0);
        return NULL;
    }
    if (tam < 6) {
        set_detalhe(det, ndet, "%s%.0lu", "arquivo truncado no cabeçalho", 0);
        return NULL;
    }
    unsigned versao = (unsigned)d[4] | ((unsigned)d[5] << 8);
    if (versao != PERSIST_VERSAO) {
        *st = PERSIST_VERSAO_NAO_SUPORTADA;
        if (det != NULL && ndet > 0)
            snprintf(det, ndet, "arquivo na versão %u; este programa lê a versão %u", versao, PERSIST_VERSAO);
        return NULL;
    }
    if (tam < TAM_CABECALHO + TAM_CRC) {
        set_detalhe(det, ndet, "%s%.0lu", "arquivo truncado (menor que cabeçalho + rodapé)", 0);
        return NULL;
    }
    uint32_t esperado = 0;
    for (int i = 0; i < 4; i++) esperado |= (uint32_t)d[tam - 4 + (size_t)i] << (8 * i);
    if (persistencia_crc32(d, tam - TAM_CRC) != esperado) {
        set_detalhe(det, ndet, "%s%.0lu", "soma de verificação (CRC-32) não confere: arquivo alterado ou truncado", 0);
        return NULL;
    }

    Leitor r = {d, tam - TAM_CRC, 6, false};
    if (get_u16(&r) != 0) FALHA("campo reservado do cabeçalho diferente de zero");
    uint64_t prox_id = get_u64(&r);
    Data hoje;
    hoje.ano = get_u16(&r);
    hoje.mes = get_u8(&r);
    hoje.dia = get_u8(&r);
    uint32_t n_contas = get_u32(&r), n_lanc = get_u32(&r), n_agend = get_u32(&r);
    if (r.erro) FALHA("cabeçalho incompleto");
    if (!data_valida(hoje.ano, hoje.mes, hoje.dia)) FALHA("data atual inválida no cabeçalho");
    if (prox_id == 0 || prox_id > 0xFFFFFFFFu) FALHA("próximo id inválido no cabeçalho");
    {
        uint64_t minimo = (uint64_t)n_contas * MIN_BYTES_CONTA + ((uint64_t)n_lanc + n_agend) * MIN_BYTES_LANC;
        if (minimo > r.n - r.pos) FALHA("quantidades do cabeçalho incompatíveis com o tamanho do arquivo");
    }

    s = sistema_criar();
    ids = malloc(((size_t)n_lanc + 1) * sizeof *ids);
    if (s == NULL || ids == NULL) {
        *st = PERSIST_SEM_MEMORIA;
        goto erro;
    }

    for (uint32_t i = 0; i < n_contas; i++) {
        char cod[COD_MAX], nome[NOME_MAX];
        get_str(&r, cod, sizeof cod);
        get_str(&r, nome, sizeof nome);
        uint8_t tipo = get_u8(&r);
        if (r.erro) FALHA("arquivo truncado ou inválido na seção de contas");
        if (tipo >= NUM_TIPOS) FALHA("tipo de conta inválido");
        PlanoStatus ps = sistema_criar_conta(s, cod, nome, (TipoConta)tipo);
        if (ps == PLANO_SEM_MEMORIA) {
            *st = PERSIST_SEM_MEMORIA;
            goto erro;
        }
        if (ps != PLANO_OK) {
            *st = PERSIST_CORROMPIDO;
            if (det != NULL && ndet > 0)
                snprintf(det, ndet, "conta \"%s\" inválida no arquivo: %s", cod, plano_status_msg(ps));
            goto erro;
        }
    }

    for (uint32_t i = 0; i < n_lanc; i++) {
        int rc = ler_lancamento(&r, &l);
        if (rc == 2) {
            *st = PERSIST_SEM_MEMORIA;
            goto erro;
        }
        if (rc != 0) FALHA("arquivo truncado ou inválido na seção de lançamentos");
        if (l.id == 0) FALHA("lançamento com id zero");
        ids[i] = (unsigned long)l.id;
        if (!sistema_carregar_lancamento(s, &l, erro, sizeof erro)) {
            *st = PERSIST_CORROMPIDO;
            if (det != NULL && ndet > 0) snprintf(det, ndet, "lançamento #%lu inválido: %s", l.id, erro);
            goto erro;
        }
        lancamento_liberar(&l);
    }

    for (uint32_t i = 0; i < n_agend; i++) {
        int rc = ler_lancamento(&r, &l);
        if (rc == 2) {
            *st = PERSIST_SEM_MEMORIA;
            goto erro;
        }
        if (rc != 0) FALHA("arquivo truncado ou inválido na seção de agendamentos");
        if (l.id != 0) FALHA("agendamento com id diferente de zero");
        if (!sistema_carregar_agendado(s, &l, erro, sizeof erro)) {
            *st = PERSIST_CORROMPIDO;
            if (det != NULL && ndet > 0) snprintf(det, ndet, "agendamento inválido: %s", erro);
            goto erro;
        }
        lancamento_liberar(&l);
    }

    if (r.pos != r.n) FALHA("há dados excedentes depois do último registro");

    /* ids únicos e todos menores que o próximo id */
    qsort(ids, n_lanc, sizeof *ids, comparar_ids);
    for (uint32_t i = 0; i < n_lanc; i++) {
        if (i > 0 && ids[i] == ids[i - 1]) FALHA("ids de lançamento duplicados");
        if (ids[i] >= prox_id) FALHA("lançamento com id maior ou igual ao próximo id");
    }

    sistema_restaurar(s, hoje, (unsigned long)prox_id);
    free(ids);
    *st = PERSIST_OK;
    return s;

erro:
    lancamento_liberar(&l);
    free(ids);
    sistema_destruir(s);
    return NULL;
}

Sistema *persistencia_carregar(const char *caminho, PersistStatus *status, char *detalhe, size_t n) {
    PersistStatus local;
    PersistStatus *st = status ? status : &local;
    if (detalhe != NULL && n > 0) detalhe[0] = '\0';

    FILE *f = fopen(caminho, "rb");
    if (f == NULL) {
        *st = (errno == ENOENT) ? PERSIST_ARQUIVO_INEXISTENTE : PERSIST_ERRO_IO;
        return NULL;
    }
    long tam_l = -1;
    if (fseek(f, 0, SEEK_END) == 0) tam_l = ftell(f);
    if (tam_l < 0 || fseek(f, 0, SEEK_SET) != 0) {
        fclose(f);
        *st = PERSIST_ERRO_IO;
        return NULL;
    }
    if (tam_l > (long)(1L << 30)) { /* 1 GiB: absurdo para este programa */
        fclose(f);
        *st = PERSIST_CORROMPIDO;
        set_detalhe(detalhe, n, "%s%.0lu", "arquivo grande demais", 0);
        return NULL;
    }
    size_t tam = (size_t)tam_l;
    uint8_t *dados = malloc(tam + 1);
    if (dados == NULL) {
        fclose(f);
        *st = PERSIST_SEM_MEMORIA;
        return NULL;
    }
    size_t lidos = fread(dados, 1, tam, f);
    bool erro_leitura = ferror(f) != 0;
    fclose(f);
    if (erro_leitura || lidos != tam) {
        free(dados);
        *st = PERSIST_ERRO_IO;
        return NULL;
    }

    Sistema *s = interpretar(dados, tam, st, detalhe, n);
    free(dados);
    return s;
}
