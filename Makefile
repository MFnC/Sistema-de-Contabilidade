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
# AddressSanitizer/UBSan. Roda a sessão gravada em tests/sessao_fase1.txt.
SESSAO ?= tests/sessao_fase1.txt

valgrind: $(BIN)
	valgrind --leak-check=full --error-exitcode=1 ./$(BIN) < $(SESSAO) > /dev/null

asan: | build
	$(CC) $(CFLAGS) -fsanitize=address,undefined -fno-omit-frame-pointer -o build/contabil_asan $(SRC)
	./build/contabil_asan < $(SESSAO) > /dev/null
	$(CC) $(CFLAGS) -fsanitize=address,undefined -Isrc -o build/test_asan tests/test_unit.c $(filter-out src/main.c,$(SRC))
	./build/test_asan

.PHONY: all clean test valgrind asan
-include $(OBJ:.o=.d)
