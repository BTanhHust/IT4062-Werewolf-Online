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
    const char *phases[] = {"LOBBY", "NIGHT", "DAY_DISCUSSION", "DAY_VOTE", "GAME_OVER", "DAY_HUNTER"};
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

static ww_game fixture(unsigned mode)
{
    ww_game g;
    int64_t ids[12];
    for(unsigned i=0;i<12;i++) ids[i]=i+1;
    int choice=1;
    assert(ww_game_prepare(&g,1,mode,ids,mode==1?6:8)==WW_GAME_OK);
    assert(ww_game_start(&g,fixed_rng,&choice)==WW_GAME_OK);
    return g;
}

#define S(g,a,skill,t,result) assert(ww_game_skill(&(g),a,skill,t,NULL)==result)
static void test_night(void)
{
    ww_game g=fixture(1);
    ww_role inspected=WW_ROLE_NONE;
    assert(ww_game_skill(NULL,1,WW_SKILL_WOLF,2,NULL)==WW_GAME_INVALID_ARGUMENT);
    S(g,1,WW_SKILL_COUNT,2,WW_GAME_INVALID_ARGUMENT);
    S(g,99,WW_SKILL_WOLF,2,WW_GAME_INVALID_PLAYER);
    S(g,6,WW_SKILL_WOLF,2,WW_GAME_WRONG_ROLE);
    S(g,1,WW_SKILL_WOLF_TEAM,0,WW_GAME_OK);
    S(g,1,WW_SKILL_WOLF,1,WW_GAME_BAD_TARGET);
    S(g,1,WW_SKILL_WOLF,99,WW_GAME_BAD_TARGET);
    S(g,1,WW_SKILL_WOLF,6,WW_GAME_OK);
    S(g,1,WW_SKILL_WOLF,4,WW_GAME_OK);
    S(g,2,WW_SKILL_SEER,2,WW_GAME_BAD_TARGET);
    S(g,2,WW_SKILL_SEER,1,WW_GAME_INVALID_ARGUMENT);
    assert(ww_game_skill(&g,2,WW_SKILL_SEER,1,&inspected)==WW_GAME_OK);
    assert(inspected==WW_ROLE_WOLF);
    S(g,2,WW_SKILL_SEER,6,WW_GAME_ALREADY_USED);
    S(g,5,WW_SKILL_GUARD,5,WW_GAME_OK);
    S(g,3,WW_SKILL_WITCH_INFO,0,WW_GAME_WRONG_STAGE);
    S(g,4,WW_SKILL_HUNTER,1,WW_GAME_WRONG_STAGE);
    assert(ww_game_advance_night(&g)==WW_GAME_OK);
    assert(g.night_stage==WW_NIGHT_WITCH && g.attack_target==4);
    S(g,3,WW_SKILL_WITCH_INFO,0,WW_GAME_OK);
    S(g,1,WW_SKILL_WOLF,6,WW_GAME_WRONG_STAGE);
    S(g,3,WW_SKILL_SAVE,0,WW_GAME_OK);
    S(g,3,WW_SKILL_POISON,3,WW_GAME_BAD_TARGET);
    S(g,3,WW_SKILL_POISON,6,WW_GAME_OK);
    assert(ww_game_advance_night(&g)==WW_GAME_OK);
    assert(g.phase==WW_PHASE_DAY_DISCUSSION && g.players[3].alive);
    assert(!g.players[5].alive && g.heal_used && g.poison_used);
    S(g,1,WW_SKILL_WOLF,2,WW_GAME_INVALID_PHASE);
    assert(ww_game_advance_night(&g)==WW_GAME_INVALID_PHASE);
    assert(ww_game_begin_night(&g)==WW_GAME_INVALID_PHASE);
    g.phase=WW_PHASE_DAY_VOTE;
    assert(ww_game_begin_night(&g)==WW_GAME_OK);
    assert(g.round==2 && !g.attack_target && !g.seer_target && !g.players[0].wolf_target);
    S(g,5,WW_SKILL_GUARD,5,WW_GAME_REPEAT_GUARD);
    S(g,5,WW_SKILL_GUARD,4,WW_GAME_OK);
    S(g,1,WW_SKILL_WOLF,4,WW_GAME_OK);
    S(g,1,WW_SKILL_WOLF,6,WW_GAME_BAD_TARGET);
    assert(ww_game_skill(&g,2,WW_SKILL_SEER,4,&inspected)==WW_GAME_OK);
    assert(inspected==WW_ROLE_VILLAGER);
    assert(ww_game_advance_night(&g)==WW_GAME_OK);
    S(g,3,WW_SKILL_SAVE,0,WW_GAME_ALREADY_USED);
    S(g,3,WW_SKILL_POISON,1,WW_GAME_ALREADY_USED);
    assert(ww_game_advance_night(&g)==WW_GAME_OK);
    assert(g.players[3].alive && g.phase==WW_PHASE_DAY_DISCUSSION);
}

static void test_resolution(void)
{
    ww_game g=fixture(1);
    S(g,1,WW_SKILL_WOLF,4,WW_GAME_OK);
    assert(ww_game_advance_night(&g)==WW_GAME_OK);
    assert(ww_game_advance_night(&g)==WW_GAME_OK);
    assert(g.night_stage==WW_NIGHT_HUNTER && g.hunter_id==4 && !g.players[3].alive);
    S(g,4,WW_SKILL_HUNTER,4,WW_GAME_BAD_TARGET);
    S(g,4,WW_SKILL_HUNTER,1,WW_GAME_OK);
    assert(ww_game_advance_night(&g)==WW_GAME_OK);
    assert(g.phase==WW_PHASE_GAME_OVER && g.winner==WW_WIN_VILLAGE);
    S(g,1,WW_SKILL_WOLF_TEAM,0,WW_GAME_NOT_ALIVE);

    g=fixture(1);
    S(g,1,WW_SKILL_WOLF,4,WW_GAME_OK);
    assert(ww_game_advance_night(&g)==WW_GAME_OK);
    S(g,3,WW_SKILL_POISON,4,WW_GAME_OK);
    assert(ww_game_advance_night(&g)==WW_GAME_OK);
    assert(g.phase==WW_PHASE_DAY_DISCUSSION && !g.hunter_id && !g.players[3].alive);
    g=fixture(1);
    assert(ww_game_mark_disconnected(&g,4)==WW_GAME_OK);
    S(g,4,WW_SKILL_HUNTER,1,WW_GAME_OFFLINE);
    S(g,1,WW_SKILL_WOLF,4,WW_GAME_OK);
    assert(ww_game_advance_night(&g)==WW_GAME_OK);
    assert(ww_game_advance_night(&g)==WW_GAME_OK);
    assert(g.phase==WW_PHASE_DAY_DISCUSSION && !g.hunter_id);
    g=fixture(1);
    g.players[1].alive=0;
    S(g,2,WW_SKILL_SEER,1,WW_GAME_NOT_ALIVE);
    for(unsigned i=2;i<5;i++) g.players[i].alive=0;
    assert(ww_game_check_winner(&g)==WW_WIN_WOLVES && g.phase==WW_PHASE_GAME_OVER);
    g=fixture(2);
    S(g,1,WW_SKILL_WOLF,7,WW_GAME_OK);
    S(g,2,WW_SKILL_WOLF,8,WW_GAME_OK);
    assert(ww_game_advance_night(&g)==WW_GAME_OK && !g.attack_target);
    S(g,4,WW_SKILL_SAVE,0,WW_GAME_BAD_TARGET);
    assert(ww_game_advance_night(&g)==WW_GAME_OK);
    assert(g.players[6].alive && g.players[7].alive);
    g=fixture(2);
    S(g,1,WW_SKILL_WOLF,7,WW_GAME_OK);
    S(g,2,WW_SKILL_WOLF,7,WW_GAME_OK);
    assert(ww_game_advance_night(&g)==WW_GAME_OK && g.attack_target==7);
    assert(ww_game_advance_night(&g)==WW_GAME_OK && !g.players[6].alive);
    g=fixture(1);
    g.night_stage=(ww_night_stage)99;
    assert(ww_game_advance_night(&g)==WW_GAME_WRONG_STAGE);
}

static void test_night_names(void)
{
    assert(!strcmp(ww_night_stage_name(WW_NIGHT_ACTIONS),"ACTIONS"));
    assert(!strcmp(ww_night_stage_name(WW_NIGHT_WITCH),"WITCH"));
    assert(!strcmp(ww_night_stage_name(WW_NIGHT_HUNTER),"HUNTER"));
    assert(!strcmp(ww_night_stage_name((ww_night_stage)99),"UNKNOWN"));
    assert(!strcmp(ww_winner_name(WW_WIN_NONE),"NONE"));
    assert(!strcmp(ww_winner_name(WW_WIN_VILLAGE),"VILLAGE"));
    assert(!strcmp(ww_winner_name(WW_WIN_WOLVES),"WOLVES"));
    assert(!strcmp(ww_winner_name((ww_winner)99),"UNKNOWN"));
    for(unsigned i=0;i<=WW_GAME_OFFLINE;i++) assert(ww_game_error((ww_game_result)i)[0]);
}

static void test_day(void)
{
    ww_game g=fixture(1);
    assert(ww_game_advance_day(NULL)==WW_GAME_INVALID_ARGUMENT);
    assert(ww_game_advance_day(&g)==WW_GAME_INVALID_PHASE);
    assert(ww_game_vote(&g,1,2)==WW_GAME_INVALID_PHASE);
    g.phase=WW_PHASE_DAY_DISCUSSION;
    assert(ww_game_advance_day(&g)==WW_GAME_OK && g.phase==WW_PHASE_DAY_VOTE);
    assert(ww_game_vote(&g,99,2)==WW_GAME_INVALID_PLAYER);
    assert(ww_game_vote(&g,2,2)==WW_GAME_BAD_TARGET);
    assert(ww_game_vote(&g,2,99)==WW_GAME_BAD_TARGET);
    g.players[5].alive=0;
    assert(ww_game_vote(&g,6,1)==WW_GAME_NOT_ALIVE);
    assert(ww_game_vote(&g,2,6)==WW_GAME_BAD_TARGET);
    g.players[4].connected=0;
    assert(ww_game_vote(&g,5,1)==WW_GAME_OFFLINE);
    assert(ww_game_vote(&g,1,2)==WW_GAME_OK);
    assert(ww_game_vote(&g,1,3)==WW_GAME_OK);
    assert(ww_game_vote(&g,2,1)==WW_GAME_OK);
    assert(ww_game_vote(&g,4,3)==WW_GAME_OK);
    assert(ww_game_advance_day(&g)==WW_GAME_OK && !g.players[2].alive);
    assert(g.phase==WW_PHASE_NIGHT && g.round==2);
    assert(g.ballot_round==1 && g.ballot_out==3);
    assert(g.ballot_counts[2]==2 && g.ballot_counts[0]==1 && g.ballot_counts[1]==0);
    for(unsigned i=0;i<g.count;i++) assert(!g.players[i].day_vote);
    g.phase=WW_PHASE_DAY_VOTE;
    assert(ww_game_vote(&g,1,2)==WW_GAME_OK);
    assert(ww_game_vote(&g,2,1)==WW_GAME_OK);
    assert(ww_game_advance_day(&g)==WW_GAME_OK && g.players[0].alive && g.players[1].alive);
    assert(g.round==3);
    assert(g.ballot_round==2 && !g.ballot_out && g.ballot_counts[0]==1 && g.ballot_counts[1]==1);
    g.phase=WW_PHASE_DAY_VOTE;
    assert(ww_game_advance_day(&g)==WW_GAME_OK && g.round==4);
    assert(g.ballot_round==3 && !g.ballot_out);
    for(unsigned i=0;i<g.count;i++) assert(!g.ballot_counts[i]);
    g.phase=WW_PHASE_DAY_VOTE;
    assert(ww_game_vote(&g,2,1)==WW_GAME_OK);
    assert(ww_game_advance_day(&g)==WW_GAME_OK && g.winner==WW_WIN_VILLAGE);

    g=fixture(1);
    g.phase=WW_PHASE_DAY_VOTE;
    g.players[1].alive=g.players[2].alive=g.players[4].alive=0;
    assert(ww_game_vote(&g,1,4)==WW_GAME_OK);
    assert(ww_game_advance_day(&g)==WW_GAME_OK && g.phase==WW_PHASE_DAY_HUNTER);
    assert(g.winner==WW_WIN_NONE);
    S(g,1,WW_SKILL_WOLF,6,WW_GAME_INVALID_PHASE);
    S(g,4,WW_SKILL_HUNTER,1,WW_GAME_OK);
    assert(ww_game_advance_day(&g)==WW_GAME_OK && g.winner==WW_WIN_VILLAGE);

    g=fixture(1);
    g.phase=WW_PHASE_DAY_VOTE;
    assert(ww_game_vote(&g,1,4)==WW_GAME_OK);
    assert(ww_game_advance_day(&g)==WW_GAME_OK && g.phase==WW_PHASE_DAY_HUNTER);
    assert(ww_game_advance_day(&g)==WW_GAME_OK && g.phase==WW_PHASE_NIGHT);
    assert(g.round==2 && !g.players[3].alive && !g.hunter_id);
    g.phase=WW_PHASE_DAY_VOTE;
    g.players[1].alive=g.players[2].alive=0;
    assert(ww_game_vote(&g,1,6)==WW_GAME_OK);
    assert(ww_game_advance_day(&g)==WW_GAME_OK && g.winner==WW_WIN_WOLVES);
}

int main(void)
{
    for(unsigned mode=1;mode<=3;mode++) {
        for(unsigned role=WW_ROLE_WOLF;role<WW_ROLE_COUNT;role++) {
            const int64_t ids[]={1,2,3,4,5,6,7,8,9,10};
            ww_game g;
            unsigned n=4+mode*2;
            assert(ww_game_prepare(&g,1,mode,ids,n)==WW_GAME_OK);
            assert(ww_game_start_practice(&g,WW_ROLE_COUNT)==WW_GAME_INVALID_ARGUMENT);
            assert(ww_game_start_practice(&g,(ww_role)role)==WW_GAME_OK);
            assert(g.players[0].role==(ww_role)role);
            unsigned counts[WW_ROLE_COUNT]={0};
            for(unsigned j=0;j<n;j++) ++counts[g.players[j].role];
            ww_game_config expected;
            assert(ww_game_configure(mode,n,&expected)==WW_GAME_OK);
            assert(!memcmp(counts,expected.roles,sizeof counts));
        }
    }
    test_mode_config();
    test_prepare_roster();
    test_names();
    test_start();
    test_day();
    test_night();
    test_resolution();
    test_night_names();
    puts("test_game passed");
    return 0;
}
