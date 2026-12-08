#include "persistencia.h"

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
