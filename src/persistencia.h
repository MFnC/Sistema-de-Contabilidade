#ifndef PERSISTENCIA_H
#define PERSISTENCIA_H

#include <stddef.h>
#include <stdint.h>

#include "sistema.h"

/* Formato binário do arquivo de dados (ver DECISOES.md, "Fase 3"):
 *   cabeçalho (32 bytes) | contas | lançamentos | agendados | CRC-32 (4 bytes)
 * Inteiros sempre em little-endian com largura fixa, gravados byte a byte (nada
 * de fwrite de struct: não depende de padding, endianness nem do compilador). */
#define PERSIST_MAGIC "PDCT" /* número mágico: 4 bytes ASCII */
#define PERSIST_VERSAO 1u

typedef enum {
    PERSIST_OK,
    PERSIST_ARQUIVO_INEXISTENTE,
    PERSIST_ERRO_IO,
    PERSIST_NAO_E_DESTE_PROGRAMA, /* número mágico diferente */
    PERSIST_VERSAO_NAO_SUPORTADA,
    PERSIST_CORROMPIDO, /* truncado, alterado ou com dados inconsistentes */
    PERSIST_SEM_MEMORIA
} PersistStatus;

const char *persistencia_status_msg(PersistStatus st);

/* CRC-32 (IEEE 802.3) usado como soma de verificação do arquivo. */
uint32_t persistencia_crc32(const uint8_t *dados, size_t n);

/* Grava o estado completo (plano de contas, lançamentos, agendamentos, data atual
 * e próximo id). A gravação é atômica: escreve em "<caminho>.tmp" e só então
 * renomeia, então uma falha no meio nunca destrói o arquivo anterior. */
PersistStatus persistencia_salvar(const Sistema *s, const char *caminho);

/* Lê e VALIDA o arquivo, devolvendo um Sistema novo (o chamador o destrói), ou NULL.
 * Em caso de falha `*status` diz o motivo e `detalhe` (opcional) recebe uma frase
 * mais específica. Nada é alterado em lugar nenhum se falhar: arquivo vazio, de
 * outro programa, de versão futura, truncado, com byte alterado ou com dados
 * incoerentes (conta duplicada, lançamento que não balanceia, ...) são rejeitados. */
Sistema *persistencia_carregar(const char *caminho, PersistStatus *status, char *detalhe, size_t n);

#endif
