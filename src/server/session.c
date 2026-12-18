#include "session.h"
#include <string.h>

void ww_sessions_init(ww_sessions *sessions)
{
    memset(sessions, 0, sizeof *sessions);
}

const ww_account *ww_session_current(const ww_sessions *sessions, size_t slot)
{
    if (slot >= WW_MAX_SESSIONS || sessions->entries[slot].id <= 0) return NULL;
    return &sessions->entries[slot];
}

ww_session_result ww_session_login(ww_sessions *sessions, size_t slot,
                                   const ww_account *account)
{
    if (slot >= WW_MAX_SESSIONS || account->id <= 0) return WW_SESSION_INVALID;
    if (ww_session_current(sessions, slot)) return WW_SESSION_ALREADY;
    for (size_t i = 0; i < WW_MAX_SESSIONS; ++i)
        if (sessions->entries[i].id == account->id) return WW_SESSION_IN_USE;
    sessions->entries[slot] = *account;
    return WW_SESSION_OK;
}

void ww_session_logout(ww_sessions *sessions, size_t slot)
{
    if (slot < WW_MAX_SESSIONS)
        memset(&sessions->entries[slot], 0, sizeof sessions->entries[slot]);
}
