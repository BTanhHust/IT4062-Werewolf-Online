CC ?= gcc
CPPFLAGS += -I src/common
CFLAGS ?= -O2 -g
CFLAGS += -std=c11 -Wall -Wextra -Wpedantic -Werror
BIN := bin
COMMON := src/common/framing.c src/common/protocol.c
HEADERS := src/common/framing.h src/common/protocol.h

.PHONY: all test unit integration coverage clean
all: $(BIN)/werewolf_server $(BIN)/werewolf_client

$(BIN):
	mkdir -p $@

$(BIN)/werewolf_server: src/server/main.c $(COMMON) $(HEADERS) | $(BIN)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) src/server/main.c $(COMMON) -o $@

$(BIN)/werewolf_client: src/client_cli/main.c | $(BIN)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) $< -o $@

$(BIN)/test_common: tests/unit/test_common.c $(COMMON) $(HEADERS) | $(BIN)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) tests/unit/test_common.c $(COMMON) -o $@

unit: $(BIN)/test_common
	./$(BIN)/test_common

integration: all
	python3 tests/integration/test_network.py

test: unit integration

coverage:
	mkdir -p coverage
	$(CC) $(CPPFLAGS) -std=c11 -Wall -Wextra -Wpedantic -Werror -O0 -g --coverage $(abspath tests/unit/test_common.c) $(abspath $(COMMON)) -o coverage/test_common
	./coverage/test_common
	cd coverage && gcov -b test_common-framing.gcno test_common-protocol.gcno

clean:
	rm -rf $(BIN) coverage
