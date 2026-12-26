#include "room.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void) {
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
    puts("test_room passed"); return 0;
}
