# Contabilidade Pessoal por Partidas Dobradas

Projeto da disciplina Programação C (COMP0512) — Turma T02 — 2026.2.

## Integrantes

- João Eduardo Montenegro
- Matheus Felipe Nascimento Costa (MFnC)

## Compilar e executar

    make            # gera ./contabil
    ./contabil

Requer `gcc` e `make` (Linux). Compila com `-Wall -Wextra -std=c11`, sem warnings,
usando apenas a biblioteca padrão.

Outros alvos: `make test` (testes unitários), `make asan` (sanitizers),
`make valgrind`, `make clean`.

## Uso (Fase 1)

Menu de terminal:

| Opção | O que faz |
|---|---|
| 1 | Criar conta (código hierárquico, nome, tipo) |
| 2 | Listar o plano de contas (hierarquia indentada) |
| 3 | Registrar lançamento (data, descrição, partidas D/C) |
| 4 | Listar lançamentos |
| 5 | Saldo de uma conta (agrega as subcontas) |
| 0 | Sair |

Valores aceitam vírgula ou ponto decimal (`120,50`), sem separador de milhar.
Datas no formato `dd/mm/aaaa`. Um lançamento só é aceito se débitos = créditos.

## Estrutura do código

    src/dinheiro.*    dinheiro em centavos (int64)
    src/data.*        datas
    src/codigo.*      códigos hierárquicos (1.1.2)
    src/contas.*      plano de contas (TAD opaco)
    src/lancamento.*  lançamento e partidas, regra de ouro
    src/razao.*       coleção de lançamentos (TAD opaco)
    src/sistema.*     fachada: plano + razão, saldos consistentes
    src/entrada.*     leitura robusta de linhas
    src/ui.*          menu de terminal
    tests/            testes unitários e sessão gravada

As decisões de projeto estão em [DECISOES.md](DECISOES.md).
