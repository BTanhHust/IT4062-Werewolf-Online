#include "game.h"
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
        "LOBBY", "NIGHT", "DAY_DISCUSSION", "DAY_VOTE", "GAME_OVER"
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

ww_game_result ww_game_start(ww_game *game, ww_game_rng rng, void *ctx)
{
    if (!game || !game->room_id) return WW_GAME_INVALID_ARGUMENT;
    if (game->phase != WW_PHASE_LOBBY) return WW_GAME_INVALID_PHASE;
    ww_game_config config;
    ww_game_result result = ww_game_configure(game->mode, game->count, &config);
    if (result != WW_GAME_OK) return result;
    ww_role roles[WW_GAME_MAX_PLAYERS];
    unsigned n = 0;
    for (unsigned role = WW_ROLE_WOLF; role < WW_ROLE_COUNT; role++)
        for (unsigned i = 0; i < config.roles[role]; i++)
            roles[n++] = (ww_role)role;
    if (!rng) rng = secure_random;
    for (unsigned i = n; i > 1; i--) {
        unsigned j = 0;
        if (rng(ctx, i, &j) != 0 || j >= i) return WW_GAME_RANDOM_FAILED;
        ww_role temp = roles[i-1];
        roles[i-1] = roles[j];
        roles[j] = temp;
    }
    for (unsigned i = 0; i < n; i++) game->players[i].role = roles[i];
    game->round = 1;
    game->phase = WW_PHASE_NIGHT;
    return WW_GAME_OK;
}

ww_game_result ww_game_mark_disconnected(ww_game *game, int64_t account_id)
{
    int i = ww_game_find_player(game, account_id);
    if (i < 0) return WW_GAME_INVALID_PLAYER;
    game->players[i].connected = 0;
    return WW_GAME_OK;
}
