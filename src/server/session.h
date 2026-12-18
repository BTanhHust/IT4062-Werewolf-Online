#ifndef WW_SESSION_H
#define WW_SESSION_H

#include "accounts.h"
#include <stddef.h>

#define WW_MAX_SESSIONS 128
typedef struct { ww_account entries[WW_MAX_SESSIONS]; } ww_sessions;
typedef enum {
    WW_SESSION_OK, WW_SESSION_ALREADY, WW_SESSION_IN_USE, WW_SESSION_INVALID
} ww_session_result;

void ww_sessions_init(ww_sessions *sessions);
const ww_account *ww_session_current(const ww_sessions *sessions, size_t slot);
ww_session_result ww_session_login(ww_sessions *sessions, size_t slot,
                                   const ww_account *account);
void ww_session_logout(ww_sessions *sessions, size_t slot);
#endif
