#!/usr/bin/env bash
# Teste de ponta a ponta dos relatórios sobre a massa de dados de demonstração.
# Roda o executável de verdade pelo menu, exporta cada relatório em CSV e CRUZA os
# relatórios entre si (o mesmo número precisa aparecer igual em relatórios diferentes).
# Uso: make e2e
BIN=./contabil
DIR=$(mktemp -d)
falhas=0

confere() { # descrição, comando
    if eval "$2"; then echo "  ok: $1"; else echo "  FALHOU: $1"; falhas=$((falhas + 1)); fi
}

[ -e demo.dat ] && TINHA_DEMO=1 || TINHA_DEMO=0 # não apaga um demo.dat que já existia
make demo > /dev/null 2>&1 || { echo "make demo falhou"; exit 1; }
cp demo.dat "$DIR/dados.dat"

# num: converte "1.234,56" ou "1234,56" em 1234.56
num() { echo "$1" | tr -d '.' | tr ',' '.'; }
igual() { awk -v a="$1" -v b="$2" 'BEGIN { d = a - b; if (d < 0) d = -d; exit !(d < 0.005) }'; }

rel() { # nome-do-csv, entradas do submenu (separadas por \n)
    printf "20\n%b\n$DIR/$1.csv\n0\n0\n" "$2" | $BIN "$DIR/dados.dat" > "$DIR/$1.txt" 2>&1
}

echo "1) Balancete de verificação fecha no período todo e mês a mês"
rel bal_total "1\n01/06/2026\n30/11/2026"
tot=$(grep '^TOTAL;' "$DIR/bal_total.csv")
IFS=';' read -r _ _ _ _ _ deb cred dev cre <<< "$tot"
confere "débitos == créditos ($deb)" 'igual "$(num $deb)" "$(num $cred)"'
confere "saldos devedores == credores ($dev)" 'igual "$(num $dev)" "$(num $cre)"'
confere "texto do relatório diz que a verificação está OK" 'grep -q "Verificação: OK" "$DIR/bal_total.txt"'
meses="06:30 07:31 08:31 09:30 10:31 11:30"
for m in $meses; do
    mm=${m%%:*}; dd=${m##*:}
    rel "bal_$mm" "1\n01/$mm/2026\n$dd/$mm/2026"
    IFS=';' read -r _ _ _ _ _ d c v w <<< "$(grep '^TOTAL;' "$DIR/bal_$mm.csv")"
    confere "mês $mm fecha" 'igual "$(num $d)" "$(num $c)" && igual "$(num $v)" "$(num $w)"'
done

echo "2) Extrato: saldo final bate com o saldo mostrado pelo menu"
rel ext_bb "2\n1.1.1\n01/06/2026\n30/11/2026"
final=$(grep '^;;Saldo final' "$DIR/ext_bb.csv" | awk -F';' '{print $6}')
printf '5\n1.1.1\n0\n' | $BIN "$DIR/dados.dat" 2> /dev/null > "$DIR/saldo_bb.txt"
menu=$(grep -o 'R\$ [-0-9.,]*' "$DIR/saldo_bb.txt" | head -1 | sed 's/R\$ //')
confere "saldo final do extrato ($final) == saldo do menu ($menu)" 'igual "$(num $final)" "$(num $menu)"'
confere "extrato começa pelo saldo anterior" 'grep -q "^;;Saldo anterior;;;" "$DIR/ext_bb.csv"'
# o saldo acumulado de cada linha = saldo anterior + débito - crédito (ativo)
bad=$(awk -F';' 'function n(x){gsub(",",".",x); return x+0}
  NR==2 {s=n($6); next}
  NF==6 && $2 ~ /^[0-9]+$/ {s += n($4) - n($5); d = s - n($6); if (d<0) d=-d; if (d>0.005) bad++}
  END {print bad+0}' "$DIR/ext_bb.csv")
confere "saldo acumulado linha a linha consistente (0 linhas erradas)" '[ "$bad" = "0" ]'

echo "3) Fluxo de caixa: saldo final == saldo devedor de Bancos no balancete"
rel fluxo "3\n1.1\n01/06/2026\n30/11/2026"
fluxo_final=$(grep '^TOTAL;' "$DIR/fluxo.csv" | awk -F';' '{print $5}')
bancos=$(grep '^1.1;' "$DIR/bal_total.csv" | awk -F';' '{print $8}')
confere "fluxo ($fluxo_final) == balancete ($bancos)" 'igual "$(num $fluxo_final)" "$(num $bancos)"'

echo "4) Despesas por categoria: soma das categorias == saldo de Despesa no balancete"
rel cat "4\n4\n01/06/2026\n30/11/2026"
soma=$(awk -F';' 'function n(x){gsub(",",".",x); return x+0} NR>1 && $1!="TOTAL" {s+=n($3)} END {printf "%.2f", s}' "$DIR/cat.csv")
total_cat=$(grep '^TOTAL;' "$DIR/cat.csv" | awk -F';' '{print $3}')
desp=$(grep '^4;' "$DIR/bal_total.csv" | awk -F';' '{print $8}')
confere "soma das linhas ($soma) == TOTAL ($total_cat)" 'igual "$soma" "$(num $total_cat)"'
confere "total de despesas ($total_cat) == balancete ($desp)" 'igual "$(num $total_cat)" "$(num $desp)"'
confere "gráfico de barras ASCII aparece na tela" 'grep -q "####" "$DIR/cat.txt"'

echo "5) Patrimônio: final == ativos - passivos do balancete"
rel pat "5\n01/06/2026\n30/11/2026"
pat_final=$(grep '^TOTAL;' "$DIR/pat.csv" | awk -F';' '{print $4}')
ativos=$(grep '^1;' "$DIR/bal_total.csv" | awk -F';' '{print $8}')
passivos=$(grep '^2;' "$DIR/bal_total.csv" | awk -F';' '{print $9}')
esperado=$(awk -v a="$(num $ativos)" -v p="$(num $passivos)" 'BEGIN {printf "%.2f", a - p}')
confere "patrimônio ($pat_final) == ativos ($ativos) - passivos ($passivos)" 'igual "$(num $pat_final)" "$esperado"'

echo "6) Entradas inválidas não derrubam o programa"
printf '20\n1\n31/02/2026\n20\n3\n2.1\n0\n0\n' | $BIN "$DIR/dados.dat" > "$DIR/erros.txt" 2>&1; rc=$?
confere "código de saída 0" '[ $rc -eq 0 ]'
confere "mensagem para data inválida" 'grep -q "Data inválida" "$DIR/erros.txt"'

rm -rf "$DIR"
[ $TINHA_DEMO -eq 0 ] && rm -f demo.dat
if [ $falhas -eq 0 ]; then echo "TUDO OK"; else echo "$falhas FALHA(S)"; exit 1; fi
