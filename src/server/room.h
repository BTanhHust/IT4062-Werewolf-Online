#ifndef WW_ROOM_H
#define WW_ROOM_H
#include "session.h"
#include "game.h"
#include "protocol.h"
#define WW_ROOM_MAX 16
#define WW_ROOM_PLAYERS 12
typedef struct {
    unsigned id, mode, count;
    size_t slots[WW_ROOM_PLAYERS];
    int ready[WW_ROOM_PLAYERS];
    int64_t member_ids[WW_ROOM_PLAYERS];
    ww_game game;
    uint64_t deadline_ms;
} ww_room;
typedef struct {
    ww_room rooms[WW_ROOM_MAX];
    unsigned next_id;
    uint64_t now_ms, actions_ms, witch_ms, hunter_ms;
} ww_lobby;
void ww_lobby_init(ww_lobby *l);
void ww_lobby_tick(ww_lobby *l, uint64_t now_ms);
void ww_room_leave(ww_lobby *l, size_t slot);
int ww_room_command(ww_lobby *l, const ww_sessions *s, size_t slot,
                    const char *line, char response[WW_RESPONSE_CAP]);
#endif
