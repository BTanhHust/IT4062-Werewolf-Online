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
    WW_PHASE_DAY_VOTE, WW_PHASE_GAME_OVER, WW_PHASE_DAY_HUNTER, WW_PHASE_COUNT
} ww_phase;

typedef enum { WW_NIGHT_ACTIONS, WW_NIGHT_WITCH, WW_NIGHT_HUNTER } ww_night_stage;
typedef enum {
    WW_SKILL_WOLF, WW_SKILL_SEER, WW_SKILL_GUARD, WW_SKILL_SAVE,
    WW_SKILL_POISON, WW_SKILL_HUNTER, WW_SKILL_WITCH_INFO, WW_SKILL_WOLF_TEAM,
    WW_SKILL_COUNT
} ww_skill;

typedef enum { WW_WIN_NONE, WW_WIN_VILLAGE, WW_WIN_WOLVES } ww_winner;

typedef struct {
    unsigned mode, min_players, max_players;
    unsigned roles[WW_ROLE_COUNT];
} ww_game_config;

typedef struct {
    int64_t account_id;
    ww_role role;
    int alive, connected;
    int64_t wolf_target, day_vote;
} ww_game_player;

typedef struct {
    unsigned room_id, mode, count, round;
    ww_phase phase;
    ww_winner winner;
    /* Last closed day ballot, independent of per-turn actions. */
    unsigned ballot_round, ballot_counts[WW_GAME_MAX_PLAYERS];
    int64_t ballot_out;
    ww_night_stage night_stage;
    int64_t attack_target, guard_target, last_guard_target, seer_target;
    int64_t poison_target, hunter_id, hunter_target;
    int heal_selected, heal_used, poison_used;
    ww_game_player players[WW_GAME_MAX_PLAYERS];
} ww_game;

typedef enum {
    WW_GAME_OK, WW_GAME_INVALID_ARGUMENT, WW_GAME_INVALID_MODE,
    WW_GAME_INVALID_COUNT, WW_GAME_INVALID_PLAYER, WW_GAME_DUPLICATE_PLAYER,
    WW_GAME_INVALID_PHASE, WW_GAME_RANDOM_FAILED,
    WW_GAME_WRONG_ROLE, WW_GAME_NOT_ALIVE, WW_GAME_BAD_TARGET,
    WW_GAME_ALREADY_USED, WW_GAME_REPEAT_GUARD, WW_GAME_WRONG_STAGE,
    WW_GAME_OFFLINE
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
/* Optional fixed seat zero, exclusively for a private practice match. */
ww_game_result ww_game_start_practice(ww_game *game, ww_role role);
ww_game_result ww_game_mark_disconnected(ww_game *game, int64_t account_id);
/* All target IDs are account IDs. A seer result is returned privately via inspected. */
ww_game_result ww_game_skill(ww_game *game, int64_t actor, ww_skill skill,
                             int64_t target, ww_role *inspected);
ww_game_result ww_game_advance_night(ww_game *game);
ww_game_result ww_game_vote(ww_game *game, int64_t actor, int64_t target);
ww_game_result ww_game_advance_day(ww_game *game);
ww_game_result ww_game_begin_night(ww_game *game);
ww_winner ww_game_check_winner(ww_game *game);
const char *ww_night_stage_name(ww_night_stage stage);
const char *ww_winner_name(ww_winner winner);
const char *ww_game_error(ww_game_result result);
int ww_game_find_player(const ww_game *game, int64_t account_id);
const char *ww_role_name(ww_role role);
const char *ww_phase_name(ww_phase phase);

#endif
