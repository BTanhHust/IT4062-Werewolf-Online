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
    puts("test_room passed"); return 0;
}
