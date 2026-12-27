#include "room.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "bots.h"

/* Force role layouts only in this test. Exercise bot decisions against the
 * real skill checks, teardown, and the same timer used by the network loop. */
static void test_solo(void) {
    ww_lobby l;
    ww_sessions s;
    char out[WW_RESPONSE_CAP];
    ww_lobby_init(&l);
    ww_sessions_init(&s);
    ww_account a={.id=1000000000,.username="Alice"}, b={.id=2,.username="Bob"};
    assert(ww_session_login(&s,7,&a)==WW_SESSION_OK);
    assert(ww_session_login(&s,3,&b)==WW_SESSION_OK);
#define CHECK(slot,cmd,reply) do { assert(ww_room_command(&l,&s,slot,cmd,out)); assert(!strcmp(out,reply "\n")); } while(0)
    CHECK(0,"SOLO 1","ERR NOT_AUTHENTICATED");
    CHECK(7,"SOLO","ERR INVALID_ARGUMENTS");
    CHECK(7,"SOLO 0","ERR INVALID_ARGUMENTS");
    CHECK(7,"SOLO 4","ERR INVALID_MODE");
    CHECK(7,"SOLO_NEXT 1-ACTIONS","ERR NOT_IN_ROOM");
    CHECK(7,"SOLO 1","OK ROOM 1");
    CHECK(7,"SOLO 2","ERR ALREADY_IN_ROOM");
    CHECK(7,"SOLO_NEXT","ERR INVALID_ARGUMENTS");
    CHECK(7,"SOLO_NEXT 1-ACTIONS","ERR WRONG_PHASE");
    CHECK(7,"ROOM_INFO","OK ROOM_INFO 1 1 6 Alice:1:1 An.bot:0:1 Bao.bot:0:1 Chi.bot:0:1 Duy.bot:0:1 Ha.bot:0:1");
    CHECK(3,"ROOM_LIST","OK ROOMS");
    CHECK(3,"ROOM_JOIN 1","ERR ROOM_NOT_FOUND");
    CHECK(3,"ROOM_CREATE 1","OK ROOM 2");
    CHECK(3,"SOLO_NEXT 1-ACTIONS","ERR SOLO_ONLY");
    CHECK(7,"ROOM_LIST","OK ROOMS 2:1:1");
    CHECK(7,"START","OK GAME_STARTED");
    ww_room *r=&l.rooms[0];
    ww_game *g=&r->game;
    assert(g->count==6 && r->count==1 && g->players[1].account_id!=a.id);
    CHECK(7,"SOLO_NEXT 1-WITCH","ERR WRONG_STAGE");
    CHECK(7,"NIGHT_INFO","OK NIGHT_INFO ACTIONS 20000");
    ww_lobby_tick(&l,20000);
    CHECK(7,"SOLO_NEXT 1-ACTIONS","ERR WRONG_STAGE");
    CHECK(7,"NIGHT_INFO","OK NIGHT_INFO WITCH 15000");
    CHECK(7,"SOLO_NEXT 1-WITCH","OK ADVANCED");
    CHECK(7,"REVEAL","ERR WRONG_PHASE");
    CHECK(7,"ROOM_LEAVE","OK LEFT_ROOM");
    assert(!r->count && !r->solo && !r->deadline_ms);
    CHECK(7,"SOLO 3","OK ROOM 3");
    CHECK(7,"START","OK GAME_STARTED");
    assert(g->count==10);
    CHECK(7,"ROOM_LEAVE","OK LEFT_ROOM");
    CHECK(7,"SOLO 1","OK ROOM 4");
    CHECK(7,"ROOM_MODE 2","OK MODE_CHANGED");
    CHECK(7,"START","OK GAME_STARTED");
    assert(g->count==8);
    g->players[0].role=WW_ROLE_WOLF;
    g->players[1].role=WW_ROLE_WOLF;
    g->players[2].role=WW_ROLE_SEER;
    for (unsigned i=3;i<8;i++) g->players[i].role=WW_ROLE_VILLAGER;
    CHECK(7,"WOLF_TARGET 1000000002","OK SKILL_ACCEPTED");
    assert(g->players[1].wolf_target==1000000002);
    CHECK(7,"WOLF_TARGET 1000000001","ERR INVALID_TARGET");
    CHECK(7,"ROOM_LEAVE","OK LEFT_ROOM");

    /* Bot seats 1 through 5 are Wolf, Seer, Witch, Hunter and Guard. */
    CHECK(7,"SOLO 1","OK ROOM 5");
    CHECK(7,"START","OK GAME_STARTED");
    assert(ww_game_prepare(g,r->id,1,r->member_ids,6)==WW_GAME_OK);
    g->phase=WW_PHASE_NIGHT;
    g->round=1;
    g->players[0].role=WW_ROLE_VILLAGER;
    for (unsigned i=1;i<=5;i++) g->players[i].role=(ww_role)i;
    memset(&r->bots,0,sizeof r->bots);
    memset(&r->wolf_chat,0,sizeof r->wolf_chat);
    ww_bots_enter(r);
    assert(g->players[1].wolf_target && g->players[1].wolf_target!=r->member_ids[1]);
    assert(r->wolf_chat.count==1 && g->guard_target && g->seer_target);
    CHECK(7,"WOLF_READ 0","ERR WRONG_ROLE");
    int known=ww_game_find_player(g,g->seer_target);
    assert(known!=2 && r->bots.checked[known]==(known==1 ? WW_ROLE_WOLF : WW_ROLE_VILLAGER));
    int64_t guarded=g->guard_target;
    CHECK(7,"SOLO_NEXT 1-ACTIONS","OK ADVANCED");
    assert(g->attack_target && g->heal_selected && !g->poison_target);
    r->bots.checked[1]=WW_ROLE_WOLF;
    CHECK(7,"SOLO_NEXT 1-WITCH","OK ADVANCED");
    assert(g->heal_used && g->phase==WW_PHASE_DAY_DISCUSSION);
    assert(r->public_chat.count>=2);
    CHECK(7,"CHAT @An.bot","OK SENT 4");
    CHECK(7,"CHAT @An.bot","OK SENT 5");
    CHECK(7,"SOLO_NEXT 1-DAY_DISCUSSION","OK ADVANCED");
    assert(g->players[2].day_vote==r->member_ids[1]);
    assert(!g->players[0].day_vote);
    int total=0;
    for (unsigned i=0;i<6;i++) {
        total+=r->bots.suspicion[i];
        if (i) assert(g->players[i].day_vote && g->players[i].day_vote!=r->member_ids[i]);
    }
    assert(total<=4 && r->bots.suspicion[1]>=1);
    /* Force a draw with no votes, then check the Guard limit and poison. */
    for (unsigned i=0;i<6;i++) g->players[i].day_vote=0;
    CHECK(7,"SOLO_NEXT 1-DAY_VOTE","OK ADVANCED");
    assert(g->round==2 && g->guard_target!=guarded && g->guard_target);
    g->round=3;
    CHECK(7,"SOLO_NEXT 3-ACTIONS","OK ADVANCED");
    assert(g->poison_target && g->poison_target!=g->attack_target && !g->heal_selected);
    g->poison_target=0;
    g->attack_target=r->member_ids[4];
    g->guard_target=0;
    CHECK(7,"SOLO_NEXT 3-WITCH","OK ADVANCED");
    assert(g->night_stage==WW_NIGHT_HUNTER && g->hunter_target);
    g->hunter_target=r->member_ids[1];
    CHECK(7,"SOLO_NEXT 3-HUNTER","OK ADVANCED");
    CHECK(7,"RESULT","OK RESULT VILLAGE");
    CHECK(7,"REMATCH","OK LOBBY");
    assert(!r->public_chat.count && !r->wolf_chat.count && !r->bots.checked[1]);
    CHECK(7,"START","OK GAME_STARTED");
    assert(ww_game_prepare(g,r->id,1,r->member_ids,6)==WW_GAME_OK);
    g->phase=WW_PHASE_DAY_VOTE;
    g->round=1;
    g->players[0].role=WW_ROLE_VILLAGER;
    for (unsigned i=1;i<=5;i++) g->players[i].role=(ww_role)i;
    g->players[0].day_vote=r->member_ids[4];
    CHECK(7,"SOLO_NEXT 1-DAY_VOTE","OK ADVANCED");
    assert(g->phase==WW_PHASE_DAY_HUNTER && g->hunter_target);
    ww_room_leave(&l,7);
    CHECK(3,"ROOM_LIST","OK ROOMS 2:1:1");
#undef CHECK
}

int main(void) {
    test_solo();
    ww_lobby l; ww_sessions s; char out[WW_RESPONSE_CAP];
    ww_lobby_init(&l); ww_sessions_init(&s);
    for(size_t i=0;i<12;i++) {ww_account a={.id=(int64_t)i+1}; snprintf(a.username,sizeof a.username,"user%u",(unsigned)i); assert(ww_session_login(&s,i,&a)==WW_SESSION_OK);}
#define T(slot,cmd,expected) do {assert(ww_room_command(&l,&s,slot,cmd,out)); assert(strcmp(out,expected "\n")==0);}while(0)
    T(20,"ROOM_LIST","ERR NOT_AUTHENTICATED");
    T(0,"ROOM_CREATE 1","OK ROOM 1");
    T(0,"ROOM_CREATE 2","ERR ALREADY_IN_ROOM");
    T(1,"ROOM_JOIN 99","ERR ROOM_NOT_FOUND");
    T(1,"ROOM_JOIN 1","OK ROOM 1");
    T(1,"ROOM_MODE 2","ERR NOT_HOST");
    T(0,"START","ERR NOT_ENOUGH_PLAYERS");
    T(0,"READY","OK READY");
    T(0,"ROOM_INFO","OK ROOM_INFO 1 1 2 user0:1:1 user1:0:0");
    T(0,"ROOM_LEAVE","OK LEFT_ROOM");
    T(1,"ROOM_INFO","OK ROOM_INFO 1 1 1 user1:1:0");
    T(1,"ROOM_MODE 2","OK MODE_CHANGED");
    ww_room_leave(&l,1); T(0,"ROOM_LIST","OK ROOMS");
    T(0,"ROOM_CREATE 1","OK ROOM 2");
    T(0,"ROLE","ERR GAME_NOT_STARTED");
    T(0,"STATE","ERR GAME_NOT_STARTED");
    for(size_t i=1;i<6;i++) T(i,"ROOM_JOIN 2","OK ROOM 2");
    T(0,"START","ERR NOT_ALL_READY");
    T(0,"UNREADY","OK UNREADY");
    for(size_t i=0;i<6;i++) T(i,"READY","OK READY");
    T(0,"START","OK GAME_STARTED");
    assert(ww_room_command(&l,&s,0,"ROLE",out));
    assert(strncmp(out,"OK ROLE ",8)==0);
    T(0,"STATE","OK STATE 2 NIGHT 1 1:1:1 2:1:1 3:1:1 4:1:1 5:1:1 6:1:1");
    T(6,"ROOM_JOIN 2","ERR GAME_IN_PROGRESS");
    T(6,"ROLE","ERR NOT_IN_ROOM");
    T(6,"STATE","ERR NOT_IN_ROOM");
    T(0,"ROOM_MODE 2","ERR GAME_IN_PROGRESS");
    T(0,"READY","ERR GAME_IN_PROGRESS");
    T(0,"START","ERR GAME_IN_PROGRESS");
    T(0,"ROOM_LEAVE","OK LEFT_ROOM");
    T(1,"STATE","OK STATE 2 NIGHT 1 1:1:0 2:1:1 3:1:1 4:1:1 5:1:1 6:1:1");
    for(size_t i=1;i<6;i++) ww_room_leave(&l,i);
    T(6,"ROOM_LIST","OK ROOMS");
    T(0,"ROOM_CREATE 1","OK ROOM 3");
    T(0,"NIGHT_INFO","ERR GAME_NOT_STARTED");
    for(size_t i=1;i<6;i++) T(i,"ROOM_JOIN 3","OK ROOM 3");
    for(size_t i=0;i<6;i++) T(i,"READY","OK READY");
    T(0,"START","OK GAME_STARTED");
    /* Deterministic fixture only inside unit test; real TCP uses random roles. */
    ww_game *g=&l.rooms[0].game;
    for(unsigned i=0;i<6;i++) g->players[i].role=(ww_role)(i+1);
    T(0,"NIGHT_INFO","OK NIGHT_INFO ACTIONS 30000");
    T(0,"RESULT","OK RESULT NONE");
    T(0,"WOLF_TEAM","OK WOLF_TEAM 1");
    T(5,"WOLF_TEAM","ERR WRONG_ROLE");
    T(0,"WOLF_TARGET 9223372036854775808","ERR INVALID_ARGUMENTS");
    T(0,"WOLF_TARGET -1","ERR INVALID_ARGUMENTS");
    T(0,"WOLF_TARGET","ERR INVALID_ARGUMENTS");
    T(0,"WOLF_TARGET 4","OK SKILL_ACCEPTED");
    T(1,"SEER_CHECK 1","OK SEER WOLF");
    T(1,"SEER_CHECK 6","ERR ALREADY_USED");
    T(2,"WITCH_INFO","ERR WRONG_STAGE");
    ww_lobby_tick(&l,30000);
    T(2,"WITCH_INFO","OK WITCH_INFO 4 1 1");
    T(5,"WITCH_INFO","ERR WRONG_ROLE");
    T(0,"NIGHT_INFO","OK NIGHT_INFO WITCH 15000");
    ww_lobby_tick(&l,45000);
    T(0,"NIGHT_INFO","OK NIGHT_INFO HUNTER 15000");
    T(3,"HUNTER_SHOT 1","OK SKILL_ACCEPTED");
    ww_lobby_tick(&l,60000);
    T(1,"RESULT","OK RESULT VILLAGE");
    T(1,"NIGHT_INFO","ERR WRONG_PHASE");
    T(0,"REVEAL","OK REVEAL 1:WOLF 2:SEER 3:WITCH 4:HUNTER 5:GUARD 6:VILLAGER");
    T(1,"REMATCH","ERR NOT_HOST");
    T(0,"REMATCH","OK LOBBY");
    T(0,"START","ERR NOT_ALL_READY");
    T(0,"CHAT_READ 0","ERR GAME_NOT_STARTED");
    for(size_t i=0;i<6;i++) T(i,"READY","OK READY");
    T(0,"START","OK GAME_STARTED");
    for(unsigned i=0;i<6;i++) g->players[i].role=(ww_role)(i+1);
    T(0,"ROSTER","OK ROSTER 1:user0 2:user1 3:user2 4:user3 5:user4 6:user5");
    T(0,"REMATCH","ERR WRONG_PHASE");
    T(0,"WOLF_CHAT abc","OK SENT 1");
    T(0,"WOLF_READ 0","OK MESSAGE 1 1 1 abc");
    T(1,"WOLF_READ 0","ERR WRONG_ROLE");
    T(0,"CHAT test","ERR WRONG_PHASE");
    T(0,"REVEAL","ERR WRONG_PHASE");
    T(0,"CHAT_READ 0","OK EMPTY");
    T(0,"CHAT_READ","ERR INVALID_ARGUMENTS");
    T(0,"CHAT_READ x","ERR INVALID_ARGUMENTS");
    for(size_t i=6;i<12;i++) {
        if(i==6) T(i,"ROOM_CREATE 1","OK ROOM 4");
        else T(i,"ROOM_JOIN 4","OK ROOM 4");
    }
    for(size_t i=6;i<12;i++) T(i,"READY","OK READY");
    T(6,"START","OK GAME_STARTED");
    ww_lobby_tick(&l,90000);
    ww_lobby_tick(&l,105000);
    T(0,"TIMER","OK TIMER DAY_DISCUSSION 90000");
    T(0,"WOLF_CHAT abc","ERR WRONG_PHASE");
    T(0,"CHAT    ","ERR INVALID_ARGUMENTS");
    T(0,"CHAT hello world","OK SENT 1");
    T(1,"CHAT_READ 0","OK MESSAGE 1 1 1 hello world");
    T(6,"CHAT_READ 0","OK EMPTY");
    T(1,"CHAT_READ 1","OK EMPTY");
    g->players[5].alive=0;
    T(5,"CHAT msg","ERR NOT_ALIVE");
    T(5,"CHAT_READ 0","OK MESSAGE 1 1 1 hello world");
    for(unsigned i=0;i<WW_CHAT_SIZE;i++) assert(ww_room_command(&l,&s,1,"CHAT newer",out));
    T(0,"CHAT_READ 0","OK MESSAGE 2 1 2 newer");
    T(0,"VOTE 2","ERR WRONG_PHASE");
    ww_lobby_tick(&l,195000);
    T(0,"TIMER","OK TIMER DAY_VOTE 30000");
    T(0,"VOTE 4","OK VOTED");
    T(0,"VOTE 0","ERR INVALID_ARGUMENTS");
    T(1,"VOTE 1","OK VOTED");
    T(2,"VOTE 4","OK VOTED");
    T(4,"VOTE 10","ERR INVALID_TARGET");
    ww_lobby_tick(&l,225000);
    T(0,"TIMER","OK TIMER DAY_HUNTER 15000");
    T(3,"HUNTER_SHOT 1","OK SKILL_ACCEPTED");
    ww_lobby_tick(&l,240000);
    T(1,"RESULT","OK RESULT VILLAGE");
    T(6,"RESULT","OK RESULT NONE");
    T(6,"TIMER","OK TIMER NIGHT 15000");
    puts("test_room passed"); return 0;
}
