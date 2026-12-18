#ifndef WW_AUTH_COMMAND_H
#define WW_AUTH_COMMAND_H
#include "protocol.h"
#include "session.h"

/* Returns 1 when the command belongs to the authentication module. */
int ww_auth_command(ww_accounts *store, ww_sessions *sessions, size_t slot,
                    const char *line, char response[WW_RESPONSE_CAP]);
#endif
