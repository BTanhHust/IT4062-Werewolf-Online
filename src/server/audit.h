#ifndef WW_AUDIT_H
#define WW_AUDIT_H
#include "game.h"

/* Zero means no connection, account or room for this event. */
typedef struct {
    uint64_t connection;
    int64_t account;
    unsigned room;
} ww_actor;

int ww_audit_open(const char *path);
void ww_audit_close(void);
/* Use server-defined event and reason constants only, never user input. */
void ww_audit_event(ww_actor actor, const char *event, const char *reason);
void ww_audit_command(ww_actor actor, const char *line, const char *response);
void ww_audit_step(const ww_game *game);
#endif
