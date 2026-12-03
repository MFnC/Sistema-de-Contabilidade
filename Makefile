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

.PHONY: all clean test
-include $(OBJ:.o=.d)
