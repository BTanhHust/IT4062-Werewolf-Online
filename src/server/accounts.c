#include "accounts.h"

#include <openssl/crypto.h>
#include <openssl/evp.h>
#include <openssl/rand.h>
#include <string.h>

#define SALT_SIZE 16
#define HASH_SIZE 32

static int derive(const char *password, const unsigned char salt[SALT_SIZE],
                  int rounds, unsigned char hash[HASH_SIZE])
{
    return PKCS5_PBKDF2_HMAC(password, (int)strlen(password), salt, SALT_SIZE,
                             rounds, EVP_sha256(), HASH_SIZE, hash) == 1;
}

int ww_username_valid(const char *name)
{
    size_t n = strlen(name);
    if (n < 3 || n > WW_USERNAME_MAX) return 0;
    for (size_t i = 0; i < n; ++i) {
        unsigned char c = (unsigned char)name[i];
        if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
              (c >= '0' && c <= '9') || c == '_')) return 0;
    }
    return 1;
}

int ww_password_valid(const char *password)
{
    size_t n = strlen(password);
    if (n < 8 || n > WW_PASSWORD_MAX) return 0;
    for (size_t i = 0; i < n; ++i) {
        unsigned char c = (unsigned char)password[i];
        if (c < 33 || c > 126) return 0;
    }
    return 1;
}

int ww_accounts_open(ww_accounts *store, const char *path)
{
    store->db = NULL;
    if (sqlite3_open_v2(path, &store->db,
                        SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE, NULL) != SQLITE_OK) {
        ww_accounts_close(store);
        return -1;
    }
    const char schema[] =
        "CREATE TABLE IF NOT EXISTS accounts ("
        "id INTEGER PRIMARY KEY, username TEXT NOT NULL UNIQUE,"
        "salt BLOB NOT NULL CHECK(length(salt)=16),"
        "password_hash BLOB NOT NULL CHECK(length(password_hash)=32),"
        "rounds INTEGER NOT NULL CHECK(rounds=600000));";
    if (sqlite3_busy_timeout(store->db, 1000) != SQLITE_OK ||
        sqlite3_exec(store->db, schema, NULL, NULL, NULL) != SQLITE_OK) {
        ww_accounts_close(store);
        return -1;
    }
    return 0;
}

void ww_accounts_close(ww_accounts *store)
{
    if (store->db) sqlite3_close(store->db);
    store->db = NULL;
}

ww_account_result ww_account_register(ww_accounts *store, const char *name,
                                      const char *password)
{
    if (!ww_username_valid(name)) return WW_ACCOUNT_BAD_USERNAME;
    if (!ww_password_valid(password)) return WW_ACCOUNT_BAD_PASSWORD;
    if (!store->db) return WW_ACCOUNT_INTERNAL;
    unsigned char salt[SALT_SIZE], hash[HASH_SIZE] = {0};
    sqlite3_stmt *stmt = NULL;
    ww_account_result result = WW_ACCOUNT_INTERNAL;
    if (RAND_bytes(salt, sizeof salt) != 1 ||
        !derive(password, salt, WW_PASSWORD_ROUNDS, hash)) goto done;
    if (sqlite3_prepare_v2(store->db,
            "INSERT INTO accounts(username,salt,password_hash,rounds) VALUES(?,?,?,?)",
            -1, &stmt, NULL) != SQLITE_OK) goto done;
    if (sqlite3_bind_text(stmt, 1, name, -1, SQLITE_TRANSIENT) != SQLITE_OK ||
        sqlite3_bind_blob(stmt, 2, salt, sizeof salt, SQLITE_TRANSIENT) != SQLITE_OK ||
        sqlite3_bind_blob(stmt, 3, hash, sizeof hash, SQLITE_TRANSIENT) != SQLITE_OK ||
        sqlite3_bind_int(stmt, 4, WW_PASSWORD_ROUNDS) != SQLITE_OK) goto done;
    int rc = sqlite3_step(stmt);
    if (rc == SQLITE_DONE) result = WW_ACCOUNT_OK;
    else if (sqlite3_extended_errcode(store->db) == SQLITE_CONSTRAINT_UNIQUE)
        result = WW_ACCOUNT_EXISTS;
done:
    sqlite3_finalize(stmt);
    OPENSSL_cleanse(hash, sizeof hash);
    return result;
}

ww_account_result ww_account_verify(ww_accounts *store, const char *name,
                                    const char *password, ww_account *out)
{
    memset(out, 0, sizeof *out);
    if (!ww_username_valid(name) || !ww_password_valid(password))
        return WW_ACCOUNT_BAD_CREDENTIALS;
    if (!store->db) return WW_ACCOUNT_INTERNAL;
    sqlite3_stmt *stmt = NULL;
    ww_account_result result = WW_ACCOUNT_INTERNAL;
    unsigned char hash[HASH_SIZE] = {0};
    unsigned char dummy[SALT_SIZE] = {0};
    if (sqlite3_prepare_v2(store->db,
            "SELECT id,salt,password_hash,rounds FROM accounts WHERE username=?",
            -1, &stmt, NULL) != SQLITE_OK) goto done;
    if (sqlite3_bind_text(stmt, 1, name, -1, SQLITE_TRANSIENT) != SQLITE_OK) goto done;
    int rc = sqlite3_step(stmt);
    if (rc == SQLITE_DONE) {
        /* Spend comparable work even if the username does not exist. */
        if (derive(password, dummy, WW_PASSWORD_ROUNDS, hash))
            result = WW_ACCOUNT_BAD_CREDENTIALS;
        goto done;
    }
    if (rc != SQLITE_ROW) goto done;
    if (sqlite3_column_bytes(stmt, 1) != SALT_SIZE ||
        sqlite3_column_bytes(stmt, 2) != HASH_SIZE ||
        sqlite3_column_int(stmt, 3) != WW_PASSWORD_ROUNDS) goto done;
    const unsigned char *salt = sqlite3_column_blob(stmt, 1);
    const unsigned char *expected = sqlite3_column_blob(stmt, 2);
    if (!salt || !expected || !derive(password, salt, WW_PASSWORD_ROUNDS, hash))
        goto done;
    if (CRYPTO_memcmp(hash, expected, HASH_SIZE) != 0) {
        result = WW_ACCOUNT_BAD_CREDENTIALS;
        goto done;
    }
    out->id = sqlite3_column_int64(stmt, 0);
    if (out->id <= 0) goto done;
    strcpy(out->username, name);
    result = WW_ACCOUNT_OK;
done:
    sqlite3_finalize(stmt);
    OPENSSL_cleanse(hash, sizeof hash);
    return result;
}
