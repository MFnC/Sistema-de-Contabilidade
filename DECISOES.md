# DECISOES.md

Registro das decisões de projeto. Uma seção por fase; mudanças de estrutura em
fases posteriores são registradas na seção da fase em que ocorreram.

## Decisões gerais

### Representação de dinheiro
`Dinheiro` é um `int64_t` que guarda **centavos**. Motivo: `float`/`double` não
representam 0,10 exatamente, e somar milhares de valores acumularia erro (um
balancete com diferença de R$ 0,01 estaria errado). Com inteiros, somas e
subtrações são exatas; só há conversão na entrada (`dinheiro_ler`) e na saída
(`dinheiro_formatar`). `int64_t` comporta valores de até ~9×10^16 reais; a entrada
limita cada valor a 13 dígitos inteiros e a validação do lançamento rejeita somas
que estourariam o tipo.

### Datas
`Data` é uma struct {ano, mes, dia} validada pelo calendário gregoriano
(inclui anos bissextos). Comparação por `data_comparar`.

### Saldo por débitos e créditos acumulados
Cada conta guarda `debitos` e `creditos` totais (não um saldo já "assinado").
Assim, desfazer um lançamento é simplesmente aplicar o efeito inverso, e o saldo
natural é derivado pelo tipo da conta (ativo/despesa: D−C; demais: C−D).

### Regras de modelagem assumidas
- Uma subconta deve ter o **mesmo tipo** da conta pai (senão a soma hierárquica
  de saldos misturaria sinais diferentes).
- Lançamentos podem ser feitos em qualquer conta (inclusive intermediárias); o
  saldo agregado é sempre "saldo próprio + subcontas".
- Contas não podem ser removidas (o enunciado não pede), o que garante que
  toda partida registrada continua apontando para uma conta existente.

---

## Fase 1 — Fundações

### (a) Estruturas escolhidas

| Dado | Estrutura | Onde |
|---|---|---|
| Plano de contas | vetor dinâmico (`realloc`, capacidade dobrando) mantido **ordenado** por código | `contas.c` |
| Lançamentos | vetor dinâmico de `Lancamento` | `razao.c` |
| Partidas de um lançamento | vetor dinâmico dentro de cada `Lancamento` | `lancamento.c` |

`PlanoContas` e `Razao` já são TADs opacos desde a Fase 1 (a struct só existe
no `.c`), para que a troca de implementação nas fases seguintes não mexa nos
módulos clientes.

### (b) Por que essas e não outras
- **Sem limite fixo e sem desperdício:** arrays estáticos (`Conta contas[1000]`)
  violam o requisito de suportar 10 ou 10.000 lançamentos sem recompilar, ou
  desperdiçam memória. O vetor dinâmico com capacidade dobrando usa no máximo
  ~2× o necessário e dá custo amortizado O(1) por inserção.
- **Partidas:** um lançamento não sabe quantas partidas terá, então cada um
  carrega seu próprio vetor dinâmico (começa com 4 e dobra).
- **Plano ordenado + busca binária:** a validação "código duplicado" e "pai
  existe" exige buscar contas por código a cada criação e a cada partida. Ordenar
  o vetor pelo código (comparação numérica por segmento: 1.2 < 1.10) permite busca
  binária e deixa os descendentes de uma conta **contíguos** logo após ela,
  o que torna a listagem hierárquica trivial (pré-ordem = ordem do vetor) e o
  saldo agregado uma soma sobre um trecho contíguo.
- **Lista encadeada para lançamentos?** Na Fase 1 só se inclui no fim e se
  percorre em ordem; o vetor é mais compacto e tem melhor localidade de cache.
  (Na Fase 2 os requisitos mudam — ver lá.)

### (c) Custo das operações principais
Sejam `n` = nº de contas, `m` = nº de lançamentos, `p` = partidas do lançamento,
`k` = nº de descendentes da conta.

| Operação | Custo |
|---|---|
| Buscar conta por código | O(log n) comparações |
| Criar conta | O(log n) para validar + O(n) para o deslocamento (`memmove`) |
| Listar plano | O(n) (+ O(n·k) para calcular saldos agregados) |
| Saldo de uma conta | O(log n + k) |
| Registrar lançamento | O(p · log n) validação + O(p) aplicação + O(p) cópia; inserção no razão O(1) amortizado |
| Listar lançamentos | O(m · p) |
| Buscar lançamento por id | O(m) |

## Verificação
`make test` (unitários), `make asan` (AddressSanitizer + UBSan + LeakSanitizer
sobre uma sessão gravada) e `make valgrind` quando o valgrind estiver instalado.
