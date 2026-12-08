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

---

## Fase 2 — O razão vivo: histórico, correções e hierarquia

### (a) Estruturas escolhidas (e o que mudou desde a Fase 1)

| Necessidade | Estrutura | Módulo |
|---|---|---|
| Lançamentos sempre em ordem de data, com retroativos | **lista duplamente encadeada** ordenada por data (era vetor) | `razao.c` |
| Extrato navegável nos dois sentidos | **cursor** (`RazaoIter`) sobre a lista dupla | `razao.c`, `extrato.c` |
| Desfazer / refazer | **duas pilhas** (lista encadeada) de *comandos* | `pilha.c`, `sistema.c` |
| Lançamentos agendados | **fila de prioridade: heap binário** em vetor dinâmico | `agenda.c` |
| Plano de contas e saldos hierárquicos | **árvore** filho-primeiro/irmão-seguinte (era vetor), com recursão | `contas.c` |

Todas as coleções centrais (`PlanoContas`, `Razao`, `RazaoIter`, `Pilha`,
`Agenda`, `Extrato`, `Sistema`) são **TADs opacos**: o `.h` expõe só o tipo e as
operações; a `struct` fica no `.c`. Como `PlanoContas` e `Razao` já eram opacos
desde a Fase 1, trocar vetor por árvore/lista **não exigiu alterar nenhum módulo
cliente** (a UI e o `sistema.c` seguem iguais) — é a vantagem prática do TAD.

### (b) Por que essas e não as alternativas

**Razão cronológico → lista dupla (e não vetor ordenado).** O requisito proíbe
deslocar/copiar os registros existentes ao inserir um lançamento antigo no meio
de milhares. No vetor, inserir no meio exige `memmove` de todos os posteriores
(O(m)). Na lista, inserir é só religar 4 ponteiros depois de achar a posição.
A busca da posição começa pela **cauda**, porque a maioria dos lançamentos é
recente: custa O(k), onde k é o número de lançamentos com data posterior ao novo
(para um lançamento "de hoje" k = 0, ou seja, O(1)). Datas iguais mantêm a ordem
de inserção (estável). *Alternativa considerada:* árvore balanceada (AVL/rubro-
negra) daria O(log m) para localizar a posição, mas complica a navegação
sequencial (precisa de sucessor/antecessor) e não traz ganho relevante dado o
padrão de acesso (quase tudo é recente). Fica como evolução possível.

**Extrato navegável → cursor sobre lista dupla.** "Retroceder sem percorrer tudo
desde o início" é exatamente o que um ponteiro `ant` dá: avançar e retroceder são
O(1) por passo, a partir de qualquer ponto. Uma lista *simples* obrigaria a
recomeçar do início para voltar um lançamento (O(m)). O extrato de uma conta
pula os lançamentos que não a tocam; o pior caso é percorrer os intermediários
(custo proporcional ao que se pula, nunca ao que ficou para trás). Se não acha
vizinho na direção pedida, o cursor **não perde a posição** (usa um cursor
auxiliar copiado por `razao_iter_atribuir`).

**Desfazer/refazer → duas pilhas de comandos.** A ordem pedida ("a última
operação é a primeira a ser desfeita") é LIFO por definição. Cada operação vira um
*comando* com o necessário para inverter e repetir (`antes`/`depois`). Desfazer =
desempilha de `desfazer`, executa o inverso, empilha em `refazer`; qualquer
operação nova **limpa** `refazer` (senão refazer faria sentido incoerente).
Pilha em lista encadeada: push/pop O(1) sem realocar nem limite.
*Decisão:* efetivações de agendamentos **não** entram no histórico — são
consequência do tempo, não de uma ação do usuário; se quiser reverter uma, basta
remover o lançamento gerado (e essa remoção é desfazível).

**Agendados → heap (fila de prioridade), e não fila FIFO simples.** "O primeiro a
vencer é o primeiro a ser efetivado" depende da **data de vencimento**, não da
ordem em que o usuário agendou (ele pode agendar junho antes de abril). Uma fila
FIFO comum efetivaria na ordem errada; uma lista ordenada daria pop O(1) mas
inserção O(n). O heap dá inserção e retirada O(log n) e consulta do próximo O(1).
Empates de data desempatam por número de sequência (FIFO entre iguais). Para
*listar* os agendamentos em ordem é preciso ordenar uma cópia de ponteiros
(O(n log n)), operação rara e que não altera a agenda.

**Hierarquia → árvore com recursão.** O plano de contas *é* uma árvore (pai →
filhos), e o saldo agregado e o relatório são definidos recursivamente: saldo(nó)
= saldo próprio + Σ saldo(filhos). Representação filho-primeiro/irmão-seguinte:
2 ponteiros por nó (qualquer número de filhos), filhos ordenados pelo último
segmento do código. Busca por código desce pelos segmentos (profundidade ≤ 20).
O vetor ordenado da Fase 1 funcionava, mas inserir era O(n) (`memmove`) e a
agregação dependia do truque de "descendentes contíguos"; na árvore a estrutura
espelha o domínio. A travessia (`saldo_recursivo`, `percorrer_recursivo`,
`destruir_filhos`) é recursiva, como pede o enunciado.

### (c) Custo das operações

`m` = lançamentos no razão, `k` = lançamentos com data posterior ao inserido,
`a` = agendamentos, `n` = contas, `d` = profundidade do código (≤ 20),
`s` = subcontas (descendentes) da conta, `p` = partidas do lançamento.

| Item | Operação | Estrutura | Custo |
|---|---|---|---|
| 1 | Inserir lançamento (inclusive retroativo) | lista dupla | O(k) busca da posição + O(1) religação; **0 cópias** de registros existentes. Hoje: O(1); pior caso (data mais antiga): O(m) |
| 1 | Percorrer em ordem de data | lista dupla | O(m) |
| 1 | Buscar/remover/editar por id | lista dupla | O(m) (varredura a partir da cauda); religar é O(1) |
| 2 | Abrir extrato posicionado numa data | cursor | O(m) uma vez |
| 2 | Avançar / retroceder um lançamento da conta | cursor | O(1) por nó visitado (só percorre os que pula) |
| 3 | Desfazer / refazer | pilhas | O(1) para empilhar/desempilhar + custo da operação inversa (inserir/remover: ver item 1) |
| 4 | Agendar | heap | O(log a) |
| 4 | Consultar o próximo a vencer | heap | O(1) |
| 4 | Efetivar um vencido | heap + razão | O(log a) para retirar + custo de inserir no razão |
| 4 | Listar agendados em ordem | heap | O(a log a) |
| 5 | Buscar conta por código | árvore | O(d · f), f = nº de irmãos por nível |
| 5 | Saldo agregado de uma conta | árvore (recursivo) | O(d · f + s) |
| 5 | Relatório de saldos de toda a árvore | árvore (recursivo) | O(n · d) no pior caso (cada nó recalcula seu saldo agregado) |
| — | Registrar lançamento | validação + razão | O(p · d · f) + inserção do item 1 |

*Limitações conhecidas:* buscar por id é linear. Um índice (tabela hash id → nó)
tornaria buscar/remover O(1); não foi necessário para os requisitos da fase.
Uma falta de memória no meio de uma operação é tratada como erro: as operações
alocam antes de modificar (`razao_substituir`, efetivação de agendamento), então
o estado não fica corrompido.

### Outras decisões da fase
- A **data atual** do sistema começa no relógio e só avança. Agendar exige
  vencimento posterior a ela; lançamentos normais podem ter qualquer data (é o que
  permite retroativos).
- Editar um lançamento é "substituir pelo lançamento completo com os novos dados"
  (mesmo id), reposicionado cronologicamente se a data mudou.

---

## Fase 3 — Dados que sobrevivem: arquivos e flags

### (a) O que foi escolhido

| Necessidade | Solução | Módulo |
|---|---|---|
| Atributos combináveis de lançamento | **um único `uint32_t`** (um bit por atributo), só com operadores bit-a-bit | `atributos.h/.c` |
| Persistência | **arquivo binário** próprio: cabeçalho com número mágico e versão, seções, **CRC-32** no rodapé | `persistencia.c` |
| Importação de extrato | leitura linha a linha de CSV `data;descricao;valor`, uma passada, sem carregar o arquivo inteiro | `importacao.c` |

Nenhuma estrutura de dados nova foi necessária: a Fase 3 reaproveita as das fases
anteriores (árvore de contas, lista cronológica, heap de agendamentos), que são
**percorridas em ordem** para gravar e **reconstruídas** ao carregar. Isso foi
possível porque os TADs já expõem percursos (`plano_percorrer`, `razao_percorrer`,
`agenda_percorrer`) sem revelar sua representação.

### (b) Atributos com bits

Atributos (`atributos.h`): `CONCILIADO = 1<<0`, `ESTORNADO = 1<<1`,
`AGENDADO = 1<<2`, `IMPORTADO = 1<<3`, `REVISAO = 1<<4`. O campo
`Lancamento.atributos` guarda a máscara inteira.

| Operação | Expressão |
|---|---|
| ligar | `a \| m` |
| desligar | `a & ~m` |
| alternar | `a ^ m` |
| testar (todos os bits de `m`) | `(a & m) == m` |
| filtro "exige X e proíbe Y" | `(a & X) == X && (a & Y) == 0` |
| aplicar várias de uma vez (menu) | `((a \| ligar) & ~desligar) ^ alternar` |

*Por que um campo único e não 5 `bool`s?* Os atributos são independentes e
combináveis; com bits, "importados e não conciliados" é **uma** comparação com
máscaras, o arquivo guarda 4 bytes em vez de 5+ campos, e acrescentar um sexto
atributo é só definir outra máscara. Ao carregar/validar, qualquer bit fora de
`ATR_TODOS` é rejeitado como dado inválido.

Semântica adotada:
- `ESTORNADO` é uma **marcação informativa**: não cria lançamento de estorno nem
  altera saldos (o enunciado trata os atributos como independentes).
- `AGENDADO` é ligado quando o lançamento é agendado e **permanece** depois que
  ele é efetivado (indica a origem). `IMPORTADO` é ligado pela importação de CSV.
- Alterar atributos é implementado como uma **edição** do lançamento, então é
  **desfazível** e refazível sem código extra. Editar o conteúdo de um lançamento
  preserva seus atributos.
- Na interface: `+nome` liga, `-nome` desliga, `^nome` inverte; em filtros `+`
  exige e `-` proíbe. Os nomes podem ser abreviados (`imp`, `conc`, `rev`).

### (c) Formato do arquivo binário (versão 1)

Regras gerais: inteiros **sem sinal ou com sinal em complemento de dois,
little-endian, largura fixa**, gravados **byte a byte** (nunca `fwrite` de uma
`struct`). Assim o formato não depende de *padding*, de *endianness* da máquina
nem do compilador. Texto = 1 byte de tamanho + os bytes (UTF-8, sem `\0`).

```
Offset  Tam  Campo
0       4    número mágico: "PDCT" (0x50 0x44 0x43 0x54)
4       2    versão do formato (u16) = 1
6       2    reservado (u16) = 0
8       8    próximo id de lançamento (u64)
16      2    data atual: ano (u16)
18      1    data atual: mês (u8)
19      1    data atual: dia (u8)
20      4    N_contas (u32)
24      4    N_lançamentos (u32)
28      4    N_agendados (u32)
32      ...  seção de contas      (N_contas registros)
...     ...  seção de lançamentos (N_lançamentos registros, em ordem cronológica)
...     ...  seção de agendados   (N_agendados registros, em ordem de vencimento)
fim-4   4    CRC-32 (u32) de TODOS os bytes anteriores

Registro de conta:        texto código | texto nome | u8 tipo (0..4)
Registro de lançamento:   u64 id | u16 ano | u8 mês | u8 dia | u32 atributos |
                          texto descrição | u32 N_partidas | partidas...
  (agendado = mesmo formato, com id = 0)
Partida:                  texto conta | u8 natureza (0=débito, 1=crédito) | i64 valor (centavos)
```

Decisões do formato:
- **Número mágico + versão** permitem reconhecer "isto não é um arquivo meu" e
  recusar versões futuras com mensagem específica, em vez de interpretar lixo.
- **Contas na ordem do percurso em pré-ordem** (pai antes dos filhos): ao carregar,
  basta chamar `criar_conta` na ordem do arquivo; a validação "o pai deve existir"
  já garante a consistência.
- **Não gravamos débitos/créditos das contas.** Eles são **recalculados** ao
  reaplicar os lançamentos. Assim é impossível o arquivo trazer um saldo que
  contradiga os lançamentos (uma fonte única de verdade).
- **O próximo id é gravado** para que ids de lançamentos removidos nunca sejam
  reaproveitados depois de recarregar.
- O **histórico de desfazer/refazer não é gravado**: é da sessão (pilhas de
  comandos que referenciam o estado em memória).
- **Gravação atômica:** escrevemos em `arquivo.tmp` e só então `rename`. Se o
  programa ou a máquina falhar no meio, o arquivo antigo continua intacto.

### (d) Detecção de arquivo truncado ou corrompido

O carregamento lê o arquivo para a memória e valida **em camadas**, parando na
primeira falha com uma mensagem específica, sem alterar nada e sem travar:

1. **Número mágico** diferente → "não é um arquivo de dados deste programa".
2. **Versão** diferente de 1 → "versão não suportada" (diz qual versão veio).
3. Tamanho menor que cabeçalho + rodapé → truncado.
4. **CRC-32** não confere → "alterado ou truncado". O CRC-32 detecta toda
   alteração de 1 byte e qualquer truncamento (confirmado nos testes, que truncam
   o arquivo em **todos** os tamanhos e alteram **cada** byte, um por vez).
5. **Leitura com limites:** todo campo é lido por funções que verificam o fim dos
   dados; contagens do cabeçalho são conferidas contra o tamanho do arquivo antes
   de alocar; tamanhos de texto são limitados aos tamanhos dos buffers.
6. **Coerência contábil:** cada conta passa por `criar_conta` (código válido, pai
   existente, tipo igual ao do pai, sem duplicata) e cada lançamento por
   `lancamento_validar` (contas existentes, valores positivos, débitos = créditos,
   atributos válidos). Ids duplicados ou ≥ ao próximo id são rejeitados.
7. **Sem dados sobrando** depois do último registro.

Como a decodificação só entrega um `Sistema` se **tudo** passar, o programa nunca
fica com um estado parcial. Ao iniciar com um arquivo ilegível, o programa
**começa vazio, avisa e NÃO sobrescreve o arquivo** (a opção "Salvar agora" pede
confirmação explícita); assim um arquivo danificado não é destruído por engano.
O teste "fuzz" também altera bytes **refazendo o CRC** (simulando um arquivo bem
formado mas incoerente): nenhum caso trava, e todo estado aceito continua com
total de débitos = total de créditos.

### (e) Importação de CSV

- Formato `data;descricao;valor`; data `dd/mm/aaaa` (aceita também `aaaa-mm-dd`),
  valor com vírgula ou ponto; cabeçalho opcional; linhas em branco e CRLF toleradas.
- **Convenção de sinal:** valor positivo = **débito** na conta do extrato e
  crédito na contrapartida; negativo = o inverso. Para um banco (ativo) é
  entrada/saída de dinheiro. (Para um cartão — passivo — o significado se
  inverte; o usuário escolhe a conta do extrato e o sinal do arquivo.)
- **Contrapartida:** o usuário escolhe, antes de começar, usar **uma conta para
  todas as linhas** ou ser **perguntado a cada linha** (pode pular uma linha ou
  cancelar tudo). A pergunta é feita por *callback*, então o módulo de importação
  não conhece o terminal e é testável sem ele.
- **Linhas ruins** (número de campos ≠ 3, data inexistente, valor inválido ou zero,
  descrição vazia/longa, linha gigante) são **relatadas com o número da linha e o
  motivo** e puladas; o resto segue. Linhas aceitas viram lançamentos com
  `IMPORTADO` ligado e passam pela mesma validação de qualquer lançamento.
- Cada linha importada é um lançamento **desfazível individualmente**.
- Custo: O(L) para L linhas (uma passada, memória constante por linha) + o custo de
  inserir cada lançamento no razão (ver Fase 2).

### (f) Custo das operações

`m` = lançamentos, `a` = agendados, `n` = contas, `p` = partidas por lançamento,
`B` = tamanho do arquivo em bytes (B = O(n + m·p + a·p)).

| Operação | Custo |
|---|---|
| Salvar | O(B) (+ O(n·d) pelo cálculo de saldos agregados feito pelo percurso do plano) |
| Carregar | O(B) para ler e calcular o CRC; contas O(n·d·f); lançamentos em ordem cronológica entram em O(1) cada (inserção pela cauda); verificação de ids únicos O(m log m); total ≈ O(B + m log m) |
| Marcar/desmarcar atributos de um lançamento | O(m) para achar o id + O(p) para a edição |
| Filtrar listagem por atributos | O(m) (uma comparação de máscara por lançamento) |
| Importar CSV de L linhas | O(L) + L inserções no razão |

## Verificação
`make test` (testes unitários, incluindo volume de 10.000 lançamentos, truncamento
em todos os tamanhos e alteração de cada byte do arquivo), `make e2e` (testa o
executável de verdade: salvar ao sair, recarregar, arquivo truncado/alterado/alheio,
confirmação para sobrescrever, `-n`), `make asan` e `make valgrind`. As sessões
gravadas rodam com `-n` para não criar arquivos de dados.
