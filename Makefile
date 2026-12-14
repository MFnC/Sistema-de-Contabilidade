CC      = gcc
CFLAGS  = -Wall -Wextra -std=c11 -g
BIN     = contabil

SRC     = $(wildcard src/*.c)
OBJ     = $(SRC:src/%.c=build/%.o)

all: $(BIN)

$(BIN): $(OBJ)
	$(CC) $(CFLAGS) -o $@ $^

build/%.o: src/%.c | build
	$(CC) $(CFLAGS) -MMD -c $< -o $@

build:
	mkdir -p build

clean:
	rm -rf build $(BIN)

# Testes unitários: compila tudo menos main.c junto com tests/test_unit.c
test: $(filter-out build/main.o,$(OBJ)) | build
	$(CC) $(CFLAGS) -Isrc -o build/test_unit tests/test_unit.c $(filter-out build/main.o,$(OBJ))
	./build/test_unit

# Verificação de memória: valgrind (se instalado) ou, como alternativa,
# AddressSanitizer/UBSan. Roda as sessões gravadas em tests/.
SESSOES = tests/sessao_fase1.txt tests/sessao_fase2.txt tests/sessao_fase3.txt tests/sessao_fase4.txt

valgrind: $(BIN)
	for f in $(SESSOES); do valgrind --leak-check=full --error-exitcode=1 ./$(BIN) -n < $$f > /dev/null || exit 1; done

asan: | build
	$(CC) $(CFLAGS) -fsanitize=address,undefined -fno-omit-frame-pointer -o build/contabil_asan $(SRC)
	for f in $(SESSOES); do ./build/contabil_asan -n < $$f > /dev/null || exit 1; done
	$(CC) $(CFLAGS) -fsanitize=address,undefined -Isrc -o build/test_asan tests/test_unit.c $(filter-out src/main.c,$(SRC))
	./build/test_asan

# Testes de ponta a ponta: persistência (salvar, recarregar, arquivo corrompido) e
# relatórios (cruzam os números de um relatório com os de outro, sobre a massa de dados)
e2e: $(BIN)
	bash tests/e2e_persistencia.sh
	bash tests/e2e_relatorios.sh

# Gera demo.dat: seis meses de dados realistas para a demonstração (./contabil demo.dat)
demo: $(filter-out build/main.o,$(OBJ)) tools/gerar_demo.c | build
	$(CC) $(CFLAGS) -Isrc -o build/gerar_demo tools/gerar_demo.c $(filter-out build/main.o,$(OBJ))
	./build/gerar_demo demo.dat

.PHONY: all clean test valgrind asan e2e demo
-include $(OBJ:.o=.d)
