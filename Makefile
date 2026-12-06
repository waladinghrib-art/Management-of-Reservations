CC      ?= gcc
CFLAGS  ?= -std=c11 -Wall -Wextra -Wpedantic -O2
CFLAGS  += -Iinclude

LIB_SRC := source/utils.c source/rooms.c source/reservation.c source/billing.c source/stats.c
BIN     := reservations
TEST    := tests/test_core

.PHONY: all run test clean

all: $(BIN)

$(BIN): $(LIB_SRC) source/main.c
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
