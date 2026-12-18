#include "accounts.h"
#include "auth_command.h"
#include "session.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void command(ww_accounts *store, ww_sessions *sessions, size_t slot,
                    const char *line, const char *expected)
{
    char response[WW_RESPONSE_CAP];
    assert(ww_auth_command(store, sessions, slot, line, response) == 1);
    assert(strcmp(response, expected) == 0);
}

static void test_sessions(void)
{
    ww_sessions sessions;
    ww_sessions_init(&sessions);
    ww_account alice = {1, "Alice"}, bob = {2, "Bob"}, invalid = {0, ""};
    assert(!ww_session_current(&sessions, 0));
    assert(!ww_session_current(&sessions, WW_MAX_SESSIONS));
    assert(ww_session_login(&sessions, 0, &invalid) == WW_SESSION_INVALID);
    assert(ww_session_login(&sessions, WW_MAX_SESSIONS, &alice) == WW_SESSION_INVALID);
    assert(ww_session_login(&sessions, 0, &alice) == WW_SESSION_OK);
    assert(ww_session_login(&sessions, 0, &bob) == WW_SESSION_ALREADY);
    assert(ww_session_login(&sessions, 1, &alice) == WW_SESSION_IN_USE);
    assert(ww_session_login(&sessions, 1, &bob) == WW_SESSION_OK);
    assert(strcmp(ww_session_current(&sessions, 0)->username, "Alice") == 0);
    ww_session_logout(&sessions, 0);
    assert(!ww_session_current(&sessions, 0));
    assert(ww_session_login(&sessions, 0, &alice) == WW_SESSION_OK);
    ww_session_logout(&sessions, WW_MAX_SESSIONS);
}

static void test_account_store(void)
{
    ww_accounts store;
    ww_account user;
    assert(ww_accounts_open(&store, "/dev/null/not-a-db") == -1);
    ww_accounts_close(&store);
    assert(ww_accounts_open(&store, ":memory:") == 0);
    assert(!ww_username_valid("ab"));
    assert(!ww_username_valid("abcdefghijklmnopqrstuvwxyz"));
    assert(!ww_username_valid("foo-bar"));
    assert(ww_username_valid("Ab9_"));
    assert(ww_username_valid("abcdefghijklmnopqrstuvwx"));
    assert(!ww_password_valid("short"));
    assert(!ww_password_valid("abcdefg "));
    assert(!ww_password_valid("abcdefg\x7f"));
    assert(ww_password_valid("example!"));
    char longpass[66];
    memset(longpass, 'a', 65); longpass[65] = 0;
    assert(!ww_password_valid(longpass));
    longpass[64] = 0;
    assert(ww_password_valid(longpass));

    assert(ww_account_register(&store, "x", "example!") == WW_ACCOUNT_BAD_USERNAME);
    assert(ww_account_register(&store, "Alice", "x") == WW_ACCOUNT_BAD_PASSWORD);
    assert(ww_account_register(&store, "Alice", "example!") == WW_ACCOUNT_OK);
    assert(ww_account_register(&store, "Bob", "example!") == WW_ACCOUNT_OK);
    assert(ww_account_register(&store, "Alice", "example!") == WW_ACCOUNT_EXISTS);
    assert(ww_account_verify(&store, "Alice", "example!", &user) == WW_ACCOUNT_OK);
    assert(user.id > 0 && strcmp(user.username, "Alice") == 0);
    assert(ww_account_verify(&store, "Alice", "badpass1", &user) == WW_ACCOUNT_BAD_CREDENTIALS);
    assert(user.id == 0);
    assert(ww_account_verify(&store, "Ghost", "example!", &user) == WW_ACCOUNT_BAD_CREDENTIALS);
    assert(ww_account_verify(&store, "x", "example!", &user) == WW_ACCOUNT_BAD_CREDENTIALS);
    assert(ww_account_verify(&store, "Alice", "x", &user) == WW_ACCOUNT_BAD_CREDENTIALS);
    sqlite3_stmt *stmt = NULL;
    assert(sqlite3_prepare_v2(store.db,
        "SELECT count(DISTINCT salt),count(DISTINCT password_hash) FROM accounts",
        -1, &stmt, NULL) == SQLITE_OK);
    assert(sqlite3_step(stmt) == SQLITE_ROW);
    assert(sqlite3_column_int(stmt, 0) == 2 && sqlite3_column_int(stmt, 1) == 2);
    sqlite3_finalize(stmt);
    assert(sqlite3_exec(store.db, "DROP TABLE accounts", NULL, NULL, NULL) == SQLITE_OK);
    assert(ww_account_register(&store, "Carol", "example!") == WW_ACCOUNT_INTERNAL);
    assert(ww_account_verify(&store, "Alice", "example!", &user) == WW_ACCOUNT_INTERNAL);
    ww_accounts_close(&store);
    assert(ww_account_register(&store, "Carol", "example!") == WW_ACCOUNT_INTERNAL);
    assert(ww_account_verify(&store, "Alice", "example!", &user) == WW_ACCOUNT_INTERNAL);
}

static void test_commands(void)
{
    ww_accounts store;
    ww_sessions sessions;
    ww_sessions_init(&sessions);
    assert(ww_accounts_open(&store, ":memory:") == 0);
    char response[WW_RESPONSE_CAP];
    assert(!ww_auth_command(&store, &sessions, 0, "PING", response));
    assert(!ww_auth_command(&store, &sessions, 0, "LOGINX", response));
    command(&store, &sessions, 0, "WHOAMI", "ERR NOT_AUTHENTICATED\n");
    command(&store, &sessions, 0, "LOGOUT x", "ERR INVALID_ARGUMENTS\n");
    command(&store, &sessions, 0, "REGISTER", "ERR INVALID_ARGUMENTS\n");
    command(&store, &sessions, 0, "REGISTER  foo", "ERR INVALID_ARGUMENTS\n");
    command(&store, &sessions, 0, "REGISTER Alice ", "ERR INVALID_ARGUMENTS\n");
    command(&store, &sessions, 0, "LOGIN Alice pass extra", "ERR INVALID_ARGUMENTS\n");
    command(&store, &sessions, 0, "REGISTER A!ice example!", "ERR INVALID_USERNAME\n");
    command(&store, &sessions, 0, "REGISTER Alice short", "ERR INVALID_PASSWORD\n");
    command(&store, &sessions, 0, "REGISTER abcdefghijklmnopqrstuvwxyz example!", "ERR INVALID_USERNAME\n");
    command(&store, &sessions, 0, "LOGIN abcdefghijklmnopqrstuvwxyz example!", "ERR INVALID_CREDENTIALS\n");
    command(&store, &sessions, 0, "REGISTER Alice aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa",
            "ERR INVALID_PASSWORD\n");
    command(&store, &sessions, 0, "REGISTER Alice example!", "OK REGISTERED Alice\n");
    command(&store, &sessions, 0, "REGISTER Alice example!", "ERR USER_EXISTS\n");
    command(&store, &sessions, 0, "LOGIN Alice wrongpass", "ERR INVALID_CREDENTIALS\n");
    command(&store, &sessions, 0, "LOGIN Alice example!", "OK LOGGED_IN Alice\n");
    command(&store, &sessions, 1, "LOGIN Alice example!", "ERR ACCOUNT_IN_USE\n");
    command(&store, &sessions, 0, "WHOAMI", "OK USER Alice\n");
    command(&store, &sessions, 0, "REGISTER Bob example!", "ERR ALREADY_AUTHENTICATED\n");
    command(&store, &sessions, 0, "LOGIN Alice example!", "ERR ALREADY_AUTHENTICATED\n");
    command(&store, &sessions, 0, "LOGOUT", "OK LOGGED_OUT\n");
    command(&store, &sessions, 0, "LOGOUT", "ERR NOT_AUTHENTICATED\n");
    command(&store, &sessions, WW_MAX_SESSIONS, "LOGIN Alice example!", "ERR INTERNAL\n");
    ww_accounts_close(&store);
    command(&store, &sessions, 0, "LOGIN Alice example!", "ERR INTERNAL\n");
}

int main(void)
{
    test_sessions();
    test_account_store();
    test_commands();
    puts("All account/session/auth-command unit tests passed.");
    return 0;
}
