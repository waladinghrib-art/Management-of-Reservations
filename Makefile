CC      ?= gcc
CFLAGS  ?= -std=c11 -Wall -Wextra -Wpedantic -O2
CFLAGS  += -Iinclude

LIB_SRC := src/utils.c src/rooms.c src/reservations.c src/billing.c src/stats.c
BIN     := reservations
TEST    := tests/test_core

.PHONY: all run test clean

all: $(BIN)

$(BIN): $(LIB_SRC) src/main.c
	$(CC) $(CFLAGS) -o $@ $^

$(TEST): $(LIB_SRC) tests/test_core.c
	$(CC) $(CFLAGS) -o $@ $^

run: $(BIN)
	./$(BIN)

test: $(TEST) $(BIN)
	./$(TEST)
	sh tests/smoke_test.sh

clean:
	rm -f $(BIN) $(TEST)
	rm -rf data invoices
