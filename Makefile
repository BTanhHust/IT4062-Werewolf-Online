CC ?= gcc
CPPFLAGS += -I src/common -I src/server
CFLAGS ?= -O2 -g
CFLAGS += -std=c11 -Wall -Wextra -Wpedantic -Werror
BIN := bin
COMMON := src/common/framing.c src/common/protocol.c
ROOM := src/server/room.c src/server/bots.c
ROOM_HEADERS := src/server/room.h src/server/bots.h
GAME := src/server/game.c
GAME_HEADERS := src/server/game.h
AUTH := src/server/accounts.c src/server/session.c src/server/auth_command.c
AUTH_HEADERS := src/server/accounts.h src/server/session.h src/server/auth_command.h
CRYPTO_LIBS ?= -lcrypto
AUTH_LIBS ?= -lsqlite3 -lcrypto
HEADERS := src/common/framing.h src/common/protocol.h

.PHONY: all test unit integration coverage clean
all: $(BIN)/werewolf_server $(BIN)/werewolf_client

$(BIN):
	mkdir -p $@

$(BIN)/werewolf_server: src/server/main.c $(COMMON) $(HEADERS) $(AUTH) $(AUTH_HEADERS) $(ROOM) $(ROOM_HEADERS) $(GAME) $(GAME_HEADERS) | $(BIN)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) src/server/main.c $(COMMON) $(AUTH) $(ROOM) $(GAME) -o $@ $(AUTH_LIBS)

$(BIN)/werewolf_client: src/client_cli/main.c | $(BIN)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) $< -o $@

$(BIN)/test_common: tests/unit/test_common.c $(COMMON) $(HEADERS) | $(BIN)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) tests/unit/test_common.c $(COMMON) -o $@

$(BIN)/test_accounts: tests/unit/test_accounts.c $(AUTH) $(AUTH_HEADERS) $(HEADERS) | $(BIN)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) tests/unit/test_accounts.c $(AUTH) -o $@ $(AUTH_LIBS)

$(BIN)/test_room: tests/unit/test_room.c $(ROOM) $(ROOM_HEADERS) $(GAME) $(GAME_HEADERS) src/server/session.c | $(BIN)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) tests/unit/test_room.c $(ROOM) $(GAME) src/server/session.c -o $@ $(CRYPTO_LIBS)

$(BIN)/test_game: tests/unit/test_game.c $(GAME) $(GAME_HEADERS) | $(BIN)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) tests/unit/test_game.c $(GAME) -o $@ $(CRYPTO_LIBS)

unit: $(BIN)/test_common $(BIN)/test_accounts $(BIN)/test_room $(BIN)/test_game
	./$(BIN)/test_common
	./$(BIN)/test_accounts
	./$(BIN)/test_room
	./$(BIN)/test_game

integration: all
	python3 tests/integration/test_network.py
	python3 tests/integration/test_auth.py
	python3 tests/integration/test_room.py

test: unit integration

coverage:
	rm -rf coverage
	mkdir -p coverage
	$(CC) $(CPPFLAGS) -std=c11 -Wall -Wextra -Wpedantic -Werror -O0 -g --coverage $(abspath tests/unit/test_common.c) $(abspath $(COMMON)) -o coverage/test_common
	./coverage/test_common
	$(CC) $(CPPFLAGS) -std=c11 -Wall -Wextra -Wpedantic -Werror -O0 -g --coverage $(abspath tests/unit/test_accounts.c) $(abspath $(AUTH)) -o coverage/test_accounts $(AUTH_LIBS)
	./coverage/test_accounts
	$(CC) $(CPPFLAGS) -std=c11 -Wall -Wextra -Wpedantic -Werror -O0 -g --coverage $(abspath tests/unit/test_room.c) $(abspath $(ROOM)) $(abspath $(GAME)) $(abspath src/server/session.c) -o coverage/test_room $(CRYPTO_LIBS)
	./coverage/test_room
	$(CC) $(CPPFLAGS) -std=c11 -Wall -Wextra -Wpedantic -Werror -O0 -g --coverage $(abspath tests/unit/test_game.c) $(abspath $(GAME)) -o coverage/test_game $(CRYPTO_LIBS)
	./coverage/test_game
	cd coverage && gcov -b test_common-framing.gcno test_common-protocol.gcno test_accounts-accounts.gcno test_accounts-session.gcno test_accounts-auth_command.gcno test_room-room.gcno test_room-bots.gcno test_game-game.gcno

clean:
	rm -rf $(BIN) coverage

.PHONY: gateway gateway-test
gateway:
	python3 gateway/bridge.py

gateway-test: all
	python3 tests/unit/test_gateway.py
	python3 tests/integration/test_gateway.py
