#ifndef WW_BOTS_H
#define WW_BOTS_H
#include "room.h"

/* Solo rooms keep one real session in slot zero. Other IDs exist only in
 * the local game roster and are not SQLite identities or TCP sessions. */
const char *ww_bot_name(unsigned seat);
void ww_bots_enter(ww_room *room);
void ww_bots_follow(ww_room *room, int64_t target);
#endif
