#ifndef WW_ACCOUNTS_H
#define WW_ACCOUNTS_H

#include <stdint.h>
#include <sqlite3.h>

#define WW_USERNAME_MAX 24
#define WW_PASSWORD_MAX 64
#define WW_PASSWORD_ROUNDS 600000

typedef struct { sqlite3 *db; } ww_accounts;
typedef struct {
    int64_t id;
    char username[WW_USERNAME_MAX + 1];
} ww_account;

typedef enum {
    WW_ACCOUNT_OK, WW_ACCOUNT_BAD_USERNAME, WW_ACCOUNT_BAD_PASSWORD,
    WW_ACCOUNT_EXISTS, WW_ACCOUNT_BAD_CREDENTIALS, WW_ACCOUNT_INTERNAL
} ww_account_result;

int ww_accounts_open(ww_accounts *store, const char *path);
void ww_accounts_close(ww_accounts *store);
int ww_username_valid(const char *name);
int ww_password_valid(const char *password);
ww_account_result ww_account_register(ww_accounts *store, const char *name,
                                      const char *password);
ww_account_result ww_account_verify(ww_accounts *store, const char *name,
                                    const char *password, ww_account *out);
#endif
