#include "game.h"
#include <string.h>
#include <openssl/rand.h>

ww_game_result ww_game_configure(unsigned mode, unsigned count, ww_game_config *out)
{
    if (!out) return WW_GAME_INVALID_ARGUMENT;
    if (mode < 1 || mode > 3) return WW_GAME_INVALID_MODE;

    unsigned minimum = mode == 1 ? 6 : (mode == 2 ? 8 : 10);
    unsigned maximum = mode == 1 ? 8 : WW_GAME_MAX_PLAYERS;
    if (count < minimum || count > maximum) return WW_GAME_INVALID_COUNT;

    ww_game_config config = {0};
    config.mode = mode;
    config.min_players = minimum;
    config.max_players = maximum;
    config.roles[WW_ROLE_WOLF] = mode;
    config.roles[WW_ROLE_SEER] = 1;
    config.roles[WW_ROLE_WITCH] = 1;
    config.roles[WW_ROLE_HUNTER] = 1;
    config.roles[WW_ROLE_GUARD] = 1;
    config.roles[WW_ROLE_VILLAGER] = count - mode - 4;
    *out = config;
    return WW_GAME_OK;
}

ww_game_result ww_game_prepare(ww_game *game, unsigned room_id, unsigned mode,
                               const int64_t *account_ids, unsigned count)
{
    if (!game || !room_id || !account_ids) return WW_GAME_INVALID_ARGUMENT;
    ww_game_config config;
    ww_game_result result = ww_game_configure(mode, count, &config);
    if (result != WW_GAME_OK) return result;

    ww_game candidate = {0};
    candidate.room_id = room_id;
    candidate.mode = config.mode;
    candidate.count = count;
    candidate.phase = WW_PHASE_LOBBY;
    candidate.winner = WW_WIN_NONE;
    for (unsigned i = 0; i < count; i++) {
        if (account_ids[i] <= 0) return WW_GAME_INVALID_PLAYER;
        for (unsigned j = 0; j < i; j++) {
            if (account_ids[j] == account_ids[i]) return WW_GAME_DUPLICATE_PLAYER;
        }
        candidate.players[i] = (ww_game_player){
            .account_id = account_ids[i], .role = WW_ROLE_NONE,
            .alive = 1, .connected = 1
        };
    }
    *game = candidate;
    return WW_GAME_OK;
}

int ww_game_find_player(const ww_game *game, int64_t account_id)
{
    if (!game || account_id <= 0) return -1;
    for (unsigned i = 0; i < game->count; i++) {
        if (game->players[i].account_id == account_id) return (int)i;
    }
    return -1;
}

const char *ww_role_name(ww_role role)
{
    static const char *const names[] = {
        "NONE", "WOLF", "SEER", "WITCH", "HUNTER", "GUARD", "VILLAGER"
    };
    if ((unsigned)role >= WW_ROLE_COUNT) return "UNKNOWN";
    return names[role];
}

const char *ww_phase_name(ww_phase phase)
{
    static const char *const names[] = {
        "LOBBY", "NIGHT", "DAY_DISCUSSION", "DAY_VOTE", "GAME_OVER", "DAY_HUNTER"
    };
    if ((unsigned)phase >= WW_PHASE_COUNT) return "UNKNOWN";
    return names[phase];
}

static int secure_random(void *ctx, unsigned limit, unsigned *out)
{
    (void)ctx;
    uint32_t value;
    uint32_t threshold = (uint32_t)(0u - limit) % limit;
    do {
        if (RAND_bytes((unsigned char *)&value, sizeof value) != 1) return -1;
    } while (value < threshold);
    *out = value % limit;
    return 0;
}

static ww_game_result deal(ww_game *game, ww_game_rng rng, void *ctx, ww_role fixed)
{
    if (!game || !game->room_id) return WW_GAME_INVALID_ARGUMENT;
    if (game->phase != WW_PHASE_LOBBY) return WW_GAME_INVALID_PHASE;
    ww_game_config config;
    ww_game_result result = ww_game_configure(game->mode, game->count, &config);
    if (result != WW_GAME_OK) return result;
    ww_role roles[WW_GAME_MAX_PLAYERS];
    unsigned n = 0;
    if (fixed != WW_ROLE_NONE) {
        if ((unsigned)fixed >= WW_ROLE_COUNT || !config.roles[fixed]) return WW_GAME_INVALID_ARGUMENT;
        --config.roles[fixed];
        roles[n++] = fixed;
    }
    const unsigned first = n;
    for (unsigned role = WW_ROLE_WOLF; role < WW_ROLE_COUNT; role++)
        for (unsigned i = 0; i < config.roles[role]; i++)
            roles[n++] = (ww_role)role;
    if (!rng) rng = secure_random;
    for (unsigned i = n; i > first + 1; i--) {
        unsigned j = 0;
        if (rng(ctx, i-first, &j) != 0 || j >= i-first) return WW_GAME_RANDOM_FAILED;
        j += first;
        ww_role temp = roles[i-1];
        roles[i-1] = roles[j];
        roles[j] = temp;
    }
    for (unsigned i = 0; i < n; i++) game->players[i].role = roles[i];
    game->round = 1;
    game->phase = WW_PHASE_NIGHT;
    return WW_GAME_OK;
}

ww_game_result ww_game_start(ww_game *game, ww_game_rng rng, void *ctx)
{
    return deal(game,rng,ctx,WW_ROLE_NONE);
}

ww_game_result ww_game_start_practice(ww_game *game, ww_role role)
{
    return deal(game,NULL,NULL,role);
}

ww_game_result ww_game_mark_disconnected(ww_game *game, int64_t account_id)
{
    int i = ww_game_find_player(game, account_id);
    if (i < 0) return WW_GAME_INVALID_PLAYER;
    game->players[i].connected = 0;
    return WW_GAME_OK;
}

const char *ww_night_stage_name(ww_night_stage stage)
{
    switch (stage) {
        case WW_NIGHT_ACTIONS: return "ACTIONS";
        case WW_NIGHT_WITCH: return "WITCH";
        case WW_NIGHT_HUNTER: return "HUNTER";
    }
    return "UNKNOWN";
}

const char *ww_winner_name(ww_winner winner)
{
    switch (winner) {
        case WW_WIN_NONE: return "NONE";
        case WW_WIN_VILLAGE: return "VILLAGE";
        case WW_WIN_WOLVES: return "WOLVES";
    }
    return "UNKNOWN";
}

const char *ww_game_error(ww_game_result result)
{
    switch (result) {
        case WW_GAME_INVALID_PHASE: return "WRONG_PHASE";
        case WW_GAME_INVALID_PLAYER: return "NOT_IN_GAME";
        case WW_GAME_WRONG_ROLE: return "WRONG_ROLE";
        case WW_GAME_NOT_ALIVE: return "NOT_ALIVE";
        case WW_GAME_BAD_TARGET: return "INVALID_TARGET";
        case WW_GAME_ALREADY_USED: return "ALREADY_USED";
        case WW_GAME_REPEAT_GUARD: return "REPEAT_GUARD";
        case WW_GAME_WRONG_STAGE: return "WRONG_STAGE";
        case WW_GAME_OFFLINE: return "OFFLINE";
        default: return "GAME_ERROR";
    }
}

ww_game_result ww_game_skill(ww_game *g, int64_t actor, ww_skill skill,
                             int64_t target, ww_role *inspected)
{
    static const ww_role required[] = {
        WW_ROLE_WOLF, WW_ROLE_SEER, WW_ROLE_GUARD, WW_ROLE_WITCH,
        WW_ROLE_WITCH, WW_ROLE_HUNTER, WW_ROLE_WITCH, WW_ROLE_WOLF
    };
    if (!g || (unsigned)skill >= WW_SKILL_COUNT) return WW_GAME_INVALID_ARGUMENT;
    int i = ww_game_find_player(g, actor);
    if (i < 0) return WW_GAME_INVALID_PLAYER;
    ww_game_player *p = &g->players[i];
    if (!p->connected) return WW_GAME_OFFLINE;
    if (p->role != required[skill]) return WW_GAME_WRONG_ROLE;
    if (skill == WW_SKILL_WOLF_TEAM) return p->alive ? WW_GAME_OK : WW_GAME_NOT_ALIVE;
    if (g->phase != WW_PHASE_NIGHT &&
        !(g->phase == WW_PHASE_DAY_HUNTER && skill == WW_SKILL_HUNTER))
        return WW_GAME_INVALID_PHASE;
    if (skill == WW_SKILL_HUNTER) {
        if ((g->phase == WW_PHASE_NIGHT && g->night_stage != WW_NIGHT_HUNTER) ||
            g->hunter_id != actor)
            return WW_GAME_WRONG_STAGE;
    } else {
        if (!p->alive) return WW_GAME_NOT_ALIVE;
        ww_night_stage stage = skill == WW_SKILL_SAVE || skill == WW_SKILL_POISON ||
                               skill == WW_SKILL_WITCH_INFO ? WW_NIGHT_WITCH : WW_NIGHT_ACTIONS;
        if (g->night_stage != stage) return WW_GAME_WRONG_STAGE;
    }
    if (skill == WW_SKILL_WITCH_INFO) return WW_GAME_OK;
    if (skill == WW_SKILL_SAVE) {
        if (g->heal_used) return WW_GAME_ALREADY_USED;
        if (!g->attack_target) return WW_GAME_BAD_TARGET;
        g->heal_selected = 1;
        return WW_GAME_OK;
    }
    int t = ww_game_find_player(g, target);
    if (t < 0 || !g->players[t].alive) return WW_GAME_BAD_TARGET;
    ww_game_player *q = &g->players[t];
    switch (skill) {
        case WW_SKILL_WOLF:
            if (q->role == WW_ROLE_WOLF) return WW_GAME_BAD_TARGET;
            p->wolf_target = target;
            return WW_GAME_OK;
        case WW_SKILL_SEER:
            if (actor == target) return WW_GAME_BAD_TARGET;
            if (g->seer_target) return WW_GAME_ALREADY_USED;
            if (!inspected) return WW_GAME_INVALID_ARGUMENT;
            g->seer_target = target;
            *inspected = q->role == WW_ROLE_WOLF ? WW_ROLE_WOLF : WW_ROLE_VILLAGER;
            return WW_GAME_OK;
        case WW_SKILL_GUARD:
            if (target == g->last_guard_target) return WW_GAME_REPEAT_GUARD;
            g->guard_target = target;
            return WW_GAME_OK;
        case WW_SKILL_POISON:
            if (target == actor) return WW_GAME_BAD_TARGET;
            if (g->poison_used) return WW_GAME_ALREADY_USED;
            g->poison_target = target;
            return WW_GAME_OK;
        case WW_SKILL_HUNTER:
            g->hunter_target = target;
            return WW_GAME_OK;
        default: return WW_GAME_INVALID_ARGUMENT;
    }
}

static int64_t unique_choice(const ww_game *g, int night, unsigned *closed)
{
    unsigned votes[WW_GAME_MAX_PLAYERS] = {0};
    for (unsigned i = 0; i < g->count; i++) {
        const ww_game_player *p = &g->players[i];
        if (p->alive && (!night || p->role == WW_ROLE_WOLF)) {
            int target = ww_game_find_player(g, night ? p->wolf_target : p->day_vote);
            if (target >= 0) votes[target]++;
        }
    }
    if (closed) memcpy(closed, votes, sizeof votes);
    unsigned best = 0;
    int64_t chosen = 0;
    for (unsigned i = 0; i < g->count; i++) {
        if (votes[i] > best) {
            best = votes[i];
            chosen = g->players[i].account_id;
        } else if (votes[i] == best) chosen = 0;
    }
    return chosen;
}

ww_winner ww_game_check_winner(ww_game *g)
{
    unsigned wolves = 0, village = 0;
    for (unsigned i = 0; i < g->count; i++) {
        if (!g->players[i].alive) continue;
        if (g->players[i].role == WW_ROLE_WOLF) wolves++;
        else village++;
    }
    g->winner = wolves == 0 ? WW_WIN_VILLAGE : wolves >= village ? WW_WIN_WOLVES : WW_WIN_NONE;
    if (g->winner != WW_WIN_NONE) g->phase = WW_PHASE_GAME_OVER;
    return g->winner;
}

static void finish_night(ww_game *g)
{
    if (ww_game_check_winner(g) == WW_WIN_NONE) g->phase = WW_PHASE_DAY_DISCUSSION;
}

ww_game_result ww_game_advance_night(ww_game *g)
{
    if (!g || g->phase != WW_PHASE_NIGHT) return WW_GAME_INVALID_PHASE;
    if (g->night_stage == WW_NIGHT_ACTIONS) {
        g->attack_target = unique_choice(g, 1, NULL);
        g->night_stage = WW_NIGHT_WITCH;
    } else if (g->night_stage == WW_NIGHT_WITCH) {
        int attacked = ww_game_find_player(g, g->attack_target);
        int poisoned = ww_game_find_player(g, g->poison_target);
        int saved = g->heal_selected || g->attack_target == g->guard_target;
        g->last_guard_target = g->guard_target;
        if (g->heal_selected) g->heal_used = 1;
        if (poisoned >= 0) {
            g->poison_used = 1;
            g->players[poisoned].alive = 0;
        }
        if (attacked >= 0 && !saved) {
            ww_game_player *p = &g->players[attacked];
            p->alive = 0;
            /* Poison suppresses the hunter's shot, even if also attacked. */
            if (attacked != poisoned && p->role == WW_ROLE_HUNTER && p->connected) {
                g->hunter_id = p->account_id;
                g->night_stage = WW_NIGHT_HUNTER;
                return WW_GAME_OK;
            }
        }
        finish_night(g);
    } else if (g->night_stage == WW_NIGHT_HUNTER) {
        int shot = ww_game_find_player(g, g->hunter_target);
        if (shot >= 0) g->players[shot].alive = 0;
        finish_night(g);
    } else return WW_GAME_WRONG_STAGE;
    return WW_GAME_OK;
}

ww_game_result ww_game_begin_night(ww_game *g)
{
    if (!g || (g->phase != WW_PHASE_DAY_VOTE && g->phase != WW_PHASE_DAY_HUNTER))
        return WW_GAME_INVALID_PHASE;
    g->round++;
    g->phase = WW_PHASE_NIGHT;
    g->night_stage = WW_NIGHT_ACTIONS;
    g->attack_target = g->guard_target = g->seer_target = 0;
    g->poison_target = g->hunter_id = g->hunter_target = 0;
    g->heal_selected = 0;
    for (unsigned i = 0; i < g->count; i++) {
        g->players[i].wolf_target = 0;
        g->players[i].day_vote = 0;
    }
    return WW_GAME_OK;
}

ww_game_result ww_game_vote(ww_game *g, int64_t actor, int64_t target)
{
    if (!g || g->phase != WW_PHASE_DAY_VOTE) return WW_GAME_INVALID_PHASE;
    int i = ww_game_find_player(g, actor);
    if (i < 0) return WW_GAME_INVALID_PLAYER;
    if (!g->players[i].connected) return WW_GAME_OFFLINE;
    if (!g->players[i].alive) return WW_GAME_NOT_ALIVE;
    int t = ww_game_find_player(g, target);
    if (t < 0 || t == i || !g->players[t].alive) return WW_GAME_BAD_TARGET;
    g->players[i].day_vote = target;
    return WW_GAME_OK;
}

ww_game_result ww_game_advance_day(ww_game *g)
{
    if (!g) return WW_GAME_INVALID_ARGUMENT;
    if (g->phase == WW_PHASE_DAY_DISCUSSION) {
        g->phase = WW_PHASE_DAY_VOTE;
        return WW_GAME_OK;
    }
    if (g->phase == WW_PHASE_DAY_VOTE) {
        g->ballot_round = g->round;
        g->ballot_out = unique_choice(g, 0, g->ballot_counts);
        int i = ww_game_find_player(g, g->ballot_out);
        if (i >= 0) {
            ww_game_player *p = &g->players[i];
            p->alive = 0;
            if (p->role == WW_ROLE_HUNTER && p->connected) {
                g->hunter_id = p->account_id;
                g->hunter_target = 0;
                g->phase = WW_PHASE_DAY_HUNTER;
                return WW_GAME_OK;
            }
        }
    } else if (g->phase == WW_PHASE_DAY_HUNTER) {
        int i = ww_game_find_player(g, g->hunter_target);
        if (i >= 0) g->players[i].alive = 0;
    } else return WW_GAME_INVALID_PHASE;
    if (ww_game_check_winner(g) == WW_WIN_NONE) return ww_game_begin_night(g);
    return WW_GAME_OK;
}
