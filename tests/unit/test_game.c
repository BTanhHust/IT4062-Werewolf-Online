#include "game.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void test_mode_config(void)
{
    ww_game_config config;
    assert(ww_game_configure(1, 6, NULL) == WW_GAME_INVALID_ARGUMENT);
    assert(ww_game_configure(0, 6, &config) == WW_GAME_INVALID_MODE);
    assert(ww_game_configure(4, 12, &config) == WW_GAME_INVALID_MODE);
    const unsigned minimum[] = {0, 6, 8, 10};
    const unsigned maximum[] = {0, 8, 12, 12};
    for (unsigned mode = 1; mode <= 3; mode++) {
        for (unsigned count = 0; count <= 13; count++) {
            ww_game_result r = ww_game_configure(mode, count, &config);
            if (count < minimum[mode] || count > maximum[mode]) {
                assert(r == WW_GAME_INVALID_COUNT);
                continue;
            }
            assert(r == WW_GAME_OK);
            assert(config.mode == mode);
            assert(config.min_players == minimum[mode]);
            assert(config.max_players == maximum[mode]);
            assert(config.roles[WW_ROLE_NONE] == 0);
            assert(config.roles[WW_ROLE_WOLF] == mode);
            assert(config.roles[WW_ROLE_SEER] == 1);
            assert(config.roles[WW_ROLE_WITCH] == 1);
            assert(config.roles[WW_ROLE_HUNTER] == 1);
            assert(config.roles[WW_ROLE_GUARD] == 1);
            assert(config.roles[WW_ROLE_VILLAGER] == count - mode - 4);
            unsigned sum = 0;
            for (unsigned i = 0; i < WW_ROLE_COUNT; i++) sum += config.roles[i];
            assert(sum == count);
        }
    }
}

static void test_prepare_roster(void)
{
    ww_game first = {0}, second = {0};
    int64_t players[WW_GAME_MAX_PLAYERS] = {0};
    for (unsigned i = 0; i < WW_GAME_MAX_PLAYERS; i++) players[i] = 100 + i;
    assert(ww_game_prepare(NULL, 1, 1, players, 6) == WW_GAME_INVALID_ARGUMENT);
    assert(ww_game_prepare(&first, 0, 1, players, 6) == WW_GAME_INVALID_ARGUMENT);
    assert(ww_game_prepare(&first, 1, 1, NULL, 6) == WW_GAME_INVALID_ARGUMENT);
    assert(ww_game_prepare(&first, 1, 1, players, 5) == WW_GAME_INVALID_COUNT);
    assert(ww_game_prepare(&first, 1, 1, players, 6) == WW_GAME_OK);
    assert(first.room_id == 1 && first.count == 6 && first.mode == 1);
    assert(first.phase == WW_PHASE_LOBBY && first.round == 0);
    assert(first.winner == WW_WIN_NONE);
    for (unsigned i = 0; i < first.count; i++) {
        assert(first.players[i].account_id == players[i]);
        assert(first.players[i].role == WW_ROLE_NONE);
        assert(first.players[i].alive && first.players[i].connected);
        assert(ww_game_find_player(&first, players[i]) == (int)i);
    }
    assert(ww_game_find_player(NULL, 100) == -1);
    assert(ww_game_find_player(&first, 0) == -1);
    assert(ww_game_find_player(&first, 999) == -1);
    assert(ww_game_prepare(&second, 2, 3, players, 12) == WW_GAME_OK);
    assert(second.room_id == 2 && second.count == 12 && first.count == 6);
    players[0] = -1;
    assert(ww_game_prepare(&first, 99, 1, players, 6) == WW_GAME_INVALID_PLAYER);
    players[0] = players[1];
    assert(ww_game_prepare(&first, 99, 1, players, 6) == WW_GAME_DUPLICATE_PLAYER);
    assert(first.room_id == 1 && first.players[0].account_id == 100);
}

static void test_names(void)
{
    const char *roles[] = {"NONE", "WOLF", "SEER", "WITCH", "HUNTER", "GUARD", "VILLAGER"};
    const char *phases[] = {"LOBBY", "NIGHT", "DAY_DISCUSSION", "DAY_VOTE", "GAME_OVER"};
    for (unsigned i = 0; i < WW_ROLE_COUNT; i++)
        assert(strcmp(ww_role_name((ww_role)i), roles[i]) == 0);
    for (unsigned i = 0; i < WW_PHASE_COUNT; i++)
        assert(strcmp(ww_phase_name((ww_phase)i), phases[i]) == 0);
    assert(strcmp(ww_role_name((ww_role)-1), "UNKNOWN") == 0);
    assert(strcmp(ww_role_name(WW_ROLE_COUNT), "UNKNOWN") == 0);
    assert(strcmp(ww_phase_name((ww_phase)-1), "UNKNOWN") == 0);
    assert(strcmp(ww_phase_name(WW_PHASE_COUNT), "UNKNOWN") == 0);
}

static int fixed_rng(void *ctx, unsigned limit, unsigned *out)
{
    int mode = *(int *)ctx;
    if (mode < 0) return -1;
    *out = mode == 0 ? 0 : mode == 1 ? limit - 1 : limit;
    return 0;
}

static void test_start(void)
{
    int64_t players[WW_GAME_MAX_PLAYERS];
    for(unsigned i=0;i<WW_GAME_MAX_PLAYERS;i++) players[i]=100+i;
    ww_game g = {0};
    assert(ww_game_start(NULL,NULL,NULL)==WW_GAME_INVALID_ARGUMENT);
    assert(ww_game_start(&g,NULL,NULL)==WW_GAME_INVALID_ARGUMENT);
    for(unsigned mode=1;mode<=3;mode++) {
        unsigned count=mode==1?6:mode==2?8:10;
        for(int choice=-1;choice<=3;choice++) {
            assert(ww_game_prepare(&g,1,mode,players,count)==WW_GAME_OK);
            if(choice==-1||choice==2) {
                assert(ww_game_start(&g,fixed_rng,&choice)==WW_GAME_RANDOM_FAILED);
                assert(g.phase==WW_PHASE_LOBBY && g.round==0);
                for(unsigned i=0;i<count;i++) assert(g.players[i].role==WW_ROLE_NONE);
                continue;
            }
            assert(ww_game_start(&g,choice==3?NULL:fixed_rng,&choice)==WW_GAME_OK);
            assert(g.phase==WW_PHASE_NIGHT && g.round==1);
            unsigned roles[WW_ROLE_COUNT]={0};
            for(unsigned i=0;i<count;i++) {
                assert(g.players[i].account_id==players[i]);
                assert(g.players[i].alive && g.players[i].connected);
                roles[g.players[i].role]++;
            }
            ww_game_config cfg;
            assert(ww_game_configure(mode,count,&cfg)==WW_GAME_OK);
            assert(memcmp(roles,cfg.roles,sizeof roles)==0);
            assert(ww_game_start(&g,NULL,NULL)==WW_GAME_INVALID_PHASE);
            assert(ww_game_mark_disconnected(&g,100)==WW_GAME_OK);
            assert(!g.players[0].connected && g.players[0].alive);
            assert(ww_game_mark_disconnected(&g,999)==WW_GAME_INVALID_PLAYER);
        }
    }
    assert(ww_game_prepare(&g,1,1,players,6)==WW_GAME_OK);
    g.count=5;
    assert(ww_game_start(&g,NULL,NULL)==WW_GAME_INVALID_COUNT);
}

int main(void)
{
    test_mode_config();
    test_prepare_roster();
    test_names();
    test_start();
    puts("test_game passed");
    return 0;
}
