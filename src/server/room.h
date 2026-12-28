#ifndef WW_ROOM_H
#define WW_ROOM_H
#include "session.h"
#include "game.h"
#include "protocol.h"
#define WW_ROOM_MAX 16
#define WW_ROOM_PLAYERS 12
#define WW_CHAT_SIZE 32
#define WW_CHAT_BYTES 240
typedef struct {
    int64_t sender;
    unsigned round;
    char text[WW_CHAT_BYTES+1];
} ww_message;
typedef struct {
    uint64_t count;
    ww_message entries[WW_CHAT_SIZE];
} ww_chat;
typedef struct {
    unsigned id, mode, count; /* count tracks real TCP sessions only */
    int solo, manual_clock;
    ww_role practice_role;
    struct {
        uint32_t seed;
        ww_role checked[WW_ROOM_PLAYERS]; /* private to the one bot Seer */
        int suspicion[WW_ROOM_PLAYERS];
    } bots;
    size_t slots[WW_ROOM_PLAYERS];
    int ready[WW_ROOM_PLAYERS];
    int64_t member_ids[WW_ROOM_PLAYERS];
    ww_game game;
    uint64_t deadline_ms;
    ww_chat public_chat, wolf_chat;
    char names[WW_ROOM_PLAYERS][WW_USERNAME_MAX+1];
} ww_room;
typedef struct {
    ww_room rooms[WW_ROOM_MAX];
    unsigned next_id;
    void (*on_step)(const ww_game *);
    uint64_t now_ms, actions_ms, witch_ms, hunter_ms, discussion_ms, vote_ms;
} ww_lobby;
void ww_room_bot_chat(ww_room *r, unsigned seat, int pack, const char *text);
void ww_lobby_init(ww_lobby *l);
void ww_lobby_tick(ww_lobby *l, uint64_t now_ms);
unsigned ww_room_id(const ww_lobby *l, size_t slot);
void ww_room_leave(ww_lobby *l, size_t slot);
int ww_room_command(ww_lobby *l, const ww_sessions *s, size_t slot,
                    const char *line, char response[WW_RESPONSE_CAP]);
#endif
