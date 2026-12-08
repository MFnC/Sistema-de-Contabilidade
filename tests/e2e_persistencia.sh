#!/usr/bin/env bash
# Teste de ponta a ponta da persistência, usando o executável de verdade.
# Uso: make e2e
BIN=./contabil
DIR=$(mktemp -d)
ARQ="$DIR/dados.dat"
falhas=0

confere() { # descrição, comando
    if eval "$2"; then echo "  ok: $1"; else echo "  FALHOU: $1"; falhas=$((falhas + 1)); fi
}

echo "1) primeira execução cria o arquivo ao sair"
printf '1\n1\nAtivo\n1\n1\n3\nReceita\n3\n3\n05/03/2026\nSalario\n1\nD\n100\n3\nC\n100\n\n0\n' > "$DIR/in1"
$BIN "$ARQ" < "$DIR/in1" > "$DIR/out1"
confere "arquivo criado e não vazio" '[ -s "$ARQ" ]'
confere "mensagem de dados salvos" 'grep -q "Dados salvos" "$DIR/out1"'
confere "nenhum .tmp sobrando" '[ ! -e "$ARQ.tmp" ]'

echo "2) segunda execução recarrega exatamente o que foi salvo"
printf '4\n5\n1\n0\n' > "$DIR/in2"
$BIN "$ARQ" < "$DIR/in2" > "$DIR/out2"
confere "mensagem de dados carregados" 'grep -q "Dados carregados" "$DIR/out2"'
confere "lançamento reaparece" 'grep -q "Salario" "$DIR/out2"'
confere "saldo reaparece" 'grep -q "100,00" "$DIR/out2"'
cp "$ARQ" "$DIR/bom.dat"

echo "3) arquivo truncado é rejeitado e NÃO é sobrescrito"
cp "$DIR/bom.dat" "$ARQ"
truncate -s -3 "$ARQ"
cp "$ARQ" "$DIR/truncado.dat"
printf '0\n' > "$DIR/in0"
$BIN "$ARQ" < "$DIR/in0" > "$DIR/out3"; rc=$?
confere "programa não travou (código 0)" '[ $rc -eq 0 ]'
confere "aviso claro" 'grep -q "ATENÇÃO" "$DIR/out3" && grep -q "truncado ou corrompido" "$DIR/out3"'
confere "arquivo ruim preservado" 'cmp -s "$ARQ" "$DIR/truncado.dat"'

echo "4) byte alterado é detectado"
cp "$DIR/bom.dat" "$ARQ"
printf '\xff' | dd of="$ARQ" bs=1 seek=40 conv=notrunc 2> /dev/null
$BIN "$ARQ" < "$DIR/in0" > "$DIR/out4"
confere "aviso de corrupção" 'grep -q "ATENÇÃO" "$DIR/out4"'

echo "5) arquivo que não é do programa"
echo "isto nao e um arquivo de dados" > "$ARQ"
$BIN "$ARQ" < "$DIR/in0" > "$DIR/out5"
confere "número mágico inválido" 'grep -q "número mágico" "$DIR/out5"'

echo "6) salvar à força (com confirmação) recupera o arquivo"
printf '17\ns\n0\n' > "$DIR/in6"
$BIN "$ARQ" < "$DIR/in6" > "$DIR/out6"
confere "pediu confirmação e salvou" 'grep -q "SOBRESCRITO" "$DIR/out6" && grep -q "Dados salvos" "$DIR/out6"'
$BIN "$ARQ" < "$DIR/in0" > "$DIR/out6b"
confere "agora carrega normalmente (vazio)" 'grep -q "Dados carregados" "$DIR/out6b"'

echo "7) recarregar pelo menu descarta alterações não salvas"
cp "$DIR/bom.dat" "$ARQ"
printf '1\n7\nOutra\n1\n18\ns\n2\n0\n' > "$DIR/in7"
$BIN "$ARQ" < "$DIR/in7" > "$DIR/out7"
confere "recarregou" 'grep -q "Dados recarregados" "$DIR/out7"'
confere "conta criada e não salva sumiu" '! (grep -A30 "Dados recarregados" "$DIR/out7" | grep -q "Outra")'

echo "8) -n não cria nem lê arquivo"
mkdir "$DIR/sem"
BIN_ABS="$(pwd)/contabil"
( cd "$DIR/sem" && "$BIN_ABS" -n < "$DIR/in1" > "$DIR/out8" )
confere "nenhum arquivo criado no diretório" '[ -z "$(ls -A "$DIR/sem")" ]'
confere "sem mensagens de arquivo" '! grep -q "Dados salvos" "$DIR/out8"'

rm -rf "$DIR"
if [ $falhas -eq 0 ]; then echo "TUDO OK"; else echo "$falhas FALHA(S)"; exit 1; fi
