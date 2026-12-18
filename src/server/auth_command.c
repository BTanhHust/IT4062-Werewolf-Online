#include "auth_command.h"
#include <openssl/crypto.h>
#include <stdio.h>
#include <string.h>

static int is_command(const char *line, const char *word)
{
    size_t n = strlen(word);
    return strncmp(line, word, n) == 0 && (line[n] == '\0' || line[n] == ' ');
}

static const char *account_error(ww_account_result result)
{
    switch (result) {
        case WW_ACCOUNT_BAD_USERNAME: return "ERR INVALID_USERNAME\n";
        case WW_ACCOUNT_BAD_PASSWORD: return "ERR INVALID_PASSWORD\n";
        case WW_ACCOUNT_EXISTS: return "ERR USER_EXISTS\n";
        case WW_ACCOUNT_BAD_CREDENTIALS: return "ERR INVALID_CREDENTIALS\n";
        default: return "ERR INTERNAL\n";
    }
}

int ww_auth_command(ww_accounts *store, ww_sessions *sessions, size_t slot,
                    const char *line, char response[WW_RESPONSE_CAP])
{
    int registration = is_command(line, "REGISTER");
    int login = is_command(line, "LOGIN");
    int logout = is_command(line, "LOGOUT");
    int who = is_command(line, "WHOAMI");
    if (!registration && !login && !logout && !who) return 0;
    const ww_account *current = ww_session_current(sessions, slot);
    const char *args = strchr(line, ' ');
    if (logout || who) {
        if (args) strcpy(response, "ERR INVALID_ARGUMENTS\n");
        else if (!current) strcpy(response, "ERR NOT_AUTHENTICATED\n");
        else if (logout) {
            ww_session_logout(sessions, slot);
            strcpy(response, "OK LOGGED_OUT\n");
        } else snprintf(response, WW_RESPONSE_CAP, "OK USER %s\n", current->username);
        return 1;
    }
    if (current) {
        strcpy(response, "ERR ALREADY_AUTHENTICATED\n");
        return 1;
    }
    const char *separator = args ? strchr(args + 1, ' ') : NULL;
    if (!separator || separator == args + 1 || !separator[1] || strchr(separator + 1, ' ')) {
        strcpy(response, "ERR INVALID_ARGUMENTS\n");
        return 1;
    }
    size_t name_len = (size_t)(separator - args - 1);
    if (name_len > WW_USERNAME_MAX || strlen(separator + 1) > WW_PASSWORD_MAX) {
        strcpy(response, login ? "ERR INVALID_CREDENTIALS\n" :
              (name_len > WW_USERNAME_MAX ? "ERR INVALID_USERNAME\n" : "ERR INVALID_PASSWORD\n"));
        return 1;
    }
    char name[WW_USERNAME_MAX + 1];
    char password[WW_PASSWORD_MAX + 1];
    memcpy(name, args + 1, name_len);
    name[name_len] = '\0';
    strcpy(password, separator + 1);
    if (registration) {
        ww_account_result result = ww_account_register(store, name, password);
        if (result == WW_ACCOUNT_OK)
            snprintf(response, WW_RESPONSE_CAP, "OK REGISTERED %s\n", name);
        else strcpy(response, account_error(result));
    } else {
        ww_account account;
        ww_account_result result = ww_account_verify(store, name, password, &account);
        if (result != WW_ACCOUNT_OK) strcpy(response, account_error(result));
        else {
            switch (ww_session_login(sessions, slot, &account)) {
                case WW_SESSION_OK:
                    snprintf(response, WW_RESPONSE_CAP, "OK LOGGED_IN %s\n", name);
                    break;
                case WW_SESSION_IN_USE: strcpy(response, "ERR ACCOUNT_IN_USE\n"); break;
                default: strcpy(response, "ERR INTERNAL\n"); break;
            }
        }
    }
    OPENSSL_cleanse(password, sizeof password);
    return 1;
}
