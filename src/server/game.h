#ifndef WW_GAME_H
#define WW_GAME_H

#include <stddef.h>
#include <stdint.h>

#define WW_GAME_MAX_PLAYERS 12

typedef enum {
    WW_ROLE_NONE, WW_ROLE_WOLF, WW_ROLE_SEER, WW_ROLE_WITCH,
    WW_ROLE_HUNTER, WW_ROLE_GUARD, WW_ROLE_VILLAGER, WW_ROLE_COUNT
} ww_role;

typedef enum {
    WW_PHASE_LOBBY, WW_PHASE_NIGHT, WW_PHASE_DAY_DISCUSSION,
    WW_PHASE_DAY_VOTE, WW_PHASE_GAME_OVER, WW_PHASE_COUNT
} ww_phase;

typedef enum { WW_WIN_NONE, WW_WIN_VILLAGE, WW_WIN_WOLVES } ww_winner;

typedef struct {
    unsigned mode, min_players, max_players;
    unsigned roles[WW_ROLE_COUNT];
} ww_game_config;

typedef struct {
    int64_t account_id;
    ww_role role;
    int alive, connected;
} ww_game_player;

typedef struct {
    unsigned room_id, mode, count, round;
    ww_phase phase;
    ww_winner winner;
    ww_game_player players[WW_GAME_MAX_PLAYERS];
} ww_game;

typedef enum {
    WW_GAME_OK, WW_GAME_INVALID_ARGUMENT, WW_GAME_INVALID_MODE,
    WW_GAME_INVALID_COUNT, WW_GAME_INVALID_PLAYER, WW_GAME_DUPLICATE_PLAYER,
    WW_GAME_INVALID_PHASE, WW_GAME_RANDOM_FAILED
} ww_game_result;

/* Returns the role allocation but does not yet assign secret roles. */
ww_game_result ww_game_configure(unsigned mode, unsigned count, ww_game_config *out);
/* Prepare a stable roster. The game is still in LOBBY until the next start step.
   Invalid input leaves the previous game unchanged. */
ww_game_result ww_game_prepare(ww_game *game, unsigned room_id, unsigned mode,
                               const int64_t *account_ids, unsigned count);
/* RNG returns 0 on success and a number in [0, limit); NULL uses OpenSSL. */
typedef int (*ww_game_rng)(void *ctx, unsigned limit, unsigned *out);
ww_game_result ww_game_start(ww_game *game, ww_game_rng rng, void *ctx);
ww_game_result ww_game_mark_disconnected(ww_game *game, int64_t account_id);
int ww_game_find_player(const ww_game *game, int64_t account_id);
const char *ww_role_name(ww_role role);
const char *ww_phase_name(ww_phase phase);

#endif
