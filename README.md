# Contabilidade Pessoal por Partidas Dobradas

Projeto da disciplina Programação C (COMP0512) — Turma T02 — 2026.2.

## Integrantes

- João Eduardo Montenegro
- Matheus Felipe Nascimento Costa (MFnC)

## Compilar e executar

    make            # gera ./contabil
    ./contabil              # usa/cria o arquivo de dados contabil.dat (carrega ao abrir, salva ao sair)
    ./contabil meus.dat     # usa outro arquivo
    ./contabil -n           # sessão descartável: não lê nem grava arquivo

Requer `gcc` e `make` (Linux). Compila com `-Wall -Wextra -std=c11`, sem warnings,
usando apenas a biblioteca padrão.

Outros alvos: `make test` (testes unitários), `make e2e` (teste de ponta a ponta da
persistência), `make asan` (sanitizers), `make valgrind`, `make clean`.

## Uso

Menu de terminal (o cabeçalho mostra a data atual do sistema e quantos
lançamentos estão agendados):

| Opção | O que faz |
|---|---|
| 1 | Criar conta (código hierárquico, nome, tipo) |
| 2 | Listar o plano de contas (hierarquia indentada) |
| 3 | Registrar lançamento (data, descrição, partidas D/C) — aceita datas retroativas |
| 4 | Listar lançamentos (sempre em ordem cronológica) |
| 5 | Saldo de uma conta (agrega as subcontas) |
| 6 | Relatório de saldos: árvore completa de contas com saldo agregado |
| 7 | Extrato navegável de uma conta: `n` próximo, `p` anterior, `i` início, `f` fim, `q` sair |
| 8 | Editar lançamento (informa o id e redigita o lançamento completo) |
| 9 | Remover lançamento |
| 10 / 11 | Desfazer / Refazer (inclusão, edição e remoção; ordem inversa) |
| 12 | Agendar lançamento futuro (vencimento posterior à data atual) |
| 13 | Listar agendamentos por ordem de vencimento |
| 14 | Avançar a data atual: efetiva os agendamentos vencidos, do mais antigo ao mais novo |
| 15 | Marcar/desmarcar atributos de um lançamento: `+conc`, `-rev`, `^imp` (conciliado, estornado, agendado, importado, revisao; pode abreviar) |
| 16 | Listar lançamentos filtrando por atributos: `+imp -conc` = importados e não conciliados |
| 17 / 18 | Salvar agora / Recarregar do arquivo |
| 19 | Importar extrato CSV (`data;descricao;valor`), com contrapartida única ou por linha |
| 0 | Sair (salva automaticamente) |

Valores aceitam vírgula ou ponto decimal (`120,50`), sem separador de milhar.
Datas no formato `dd/mm/aaaa`. Um lançamento só é aceito se débitos = créditos.
Subcontas devem ter o mesmo tipo da conta pai.

### Arquivo de dados
Ao abrir, o programa carrega `contabil.dat` (se existir) e ao sair grava de novo,
de forma atômica. Se o arquivo estiver **truncado ou corrompido**, o programa avisa,
começa vazio e **não o sobrescreve** (a opção 17 pede confirmação). O formato binário
(número mágico, versão e CRC-32) está documentado em [DECISOES.md](DECISOES.md).

### Importação de CSV
`tests/exemplo_extrato.csv` traz um extrato de exemplo, com algumas linhas defeituosas
de propósito. Valor positivo = débito na conta do extrato; negativo = crédito.

## Estrutura do código

    src/dinheiro.*    dinheiro em centavos (int64)
    src/data.*        datas
    src/codigo.*      códigos hierárquicos (1.1.2)
    src/contas.*      plano de contas (TAD opaco; árvore)
    src/lancamento.*  lançamento e partidas, regra de ouro
    src/razao.*       lançamentos em ordem cronológica (TAD opaco; lista dupla) + cursor
    src/extrato.*     extrato navegável de uma conta
    src/pilha.*       pilha genérica (TAD) — desfazer/refazer
    src/agenda.*      fila de prioridade (heap) — lançamentos agendados
    src/atributos.*   atributos de lançamento em bits (máscaras e operações bit-a-bit)
    src/persistencia.* arquivo binário: salvar/carregar com validação e CRC-32
    src/importacao.*  importação de extrato CSV
    src/sistema.*     fachada: plano + razão + histórico + agenda, saldos consistentes
    src/entrada.*     leitura robusta de linhas
    src/ui.*          menu de terminal
    tests/            testes unitários, teste e2e, sessões gravadas (fases 1 a 3) e CSV de exemplo

As decisões de projeto estão em [DECISOES.md](DECISOES.md).
