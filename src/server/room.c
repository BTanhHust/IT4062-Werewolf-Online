#include "room.h"
#include <stdio.h>
#include <string.h>
#include <limits.h>
#include <inttypes.h>

void ww_lobby_init(ww_lobby *l) {
    memset(l, 0, sizeof *l); l->next_id = 1;
    l->actions_ms=30000; l->witch_ms=15000; l->hunter_ms=15000;
}
void ww_lobby_tick(ww_lobby *l,uint64_t now_ms) {
    l->now_ms=now_ms;
    for (unsigned i=0;i<WW_ROOM_MAX;i++) {
        ww_room *r=&l->rooms[i];
        if (!r->count || r->game.phase!=WW_PHASE_NIGHT || now_ms<r->deadline_ms)
            continue;
        if(ww_game_advance_night(&r->game)!=WW_GAME_OK) continue;
        if(r->game.phase!=WW_PHASE_NIGHT) r->deadline_ms=0;
        else r->deadline_ms=now_ms+(r->game.night_stage==WW_NIGHT_WITCH ?
                                    l->witch_ms : l->hunter_ms);
    }
}
static int64_t account_number(const char *s) {
    int64_t n=0;
    if(!s || !*s) return 0;
    for(;*s;s++) {
        if(*s<'0'||*s>'9'||n>(INT64_MAX-(*s-'0'))/10) return 0;
        n=n*10+(*s-'0');
    }
    return n;
}
static ww_room *find_member(ww_lobby *l, size_t slot, unsigned *index) {
    for (unsigned i=0;i<WW_ROOM_MAX;i++)
        for (unsigned j=0;j<l->rooms[i].count;j++)
            if (l->rooms[i].slots[j]==slot) { *index=j; return &l->rooms[i]; }
    return NULL;
}
static void reset_ready(ww_room *r) { memset(r->ready,0,sizeof r->ready); }
void ww_room_leave(ww_lobby *l, size_t slot) {
    unsigned j; ww_room *r=find_member(l,slot,&j);
    if (!r) return;
    if (r->game.phase != WW_PHASE_LOBBY)
        ww_game_mark_disconnected(&r->game,r->member_ids[j]);
    for (;j+1<r->count;j++) {
        r->slots[j]=r->slots[j+1];
        r->member_ids[j]=r->member_ids[j+1];
    }
    if (--r->count==0) memset(r,0,sizeof *r);
    else reset_ready(r);
}
static unsigned number(const char *s) {
    unsigned n=0;
    if (!s || !*s) return 0;
    for (;*s;s++) {
        if (*s<'0'||*s>'9'||n>(UINT_MAX-(unsigned)(*s-'0'))/10) return 0;
        n=n*10+(unsigned)(*s-'0');
    }
    return n;
}
static unsigned capacity(unsigned mode) { return mode==1?8:12; }
static unsigned minimum(unsigned mode) { return mode==1?6:mode==2?8:10; }
int ww_room_command(ww_lobby *l,const ww_sessions *s,size_t slot,
                    const char *line,char response[WW_RESPONSE_CAP]) {
    const char *words[]={"ROOM_CREATE","ROOM_LIST","ROOM_JOIN","ROOM_LEAVE","ROOM_INFO","ROOM_MODE","READY","UNREADY","START","ROLE","STATE","NIGHT_INFO","RESULT",
        "WOLF_TARGET","SEER_CHECK","GUARD_TARGET","WITCH_SAVE","WITCH_POISON",
        "HUNTER_SHOT","WITCH_INFO","WOLF_TEAM"};
    unsigned cmd=0,j=0; const char *arg=strchr(line,' ');
    size_t len=arg?(size_t)(arg-line):strlen(line);
    for (;cmd<sizeof words/sizeof words[0];cmd++) if (strlen(words[cmd])==len&&!memcmp(line,words[cmd],len)) break;
    if (cmd==sizeof words/sizeof words[0]) return 0;
#define REPLY(msg) do { strcpy(response,msg "\n"); return 1; } while(0)
    const ww_account *account=ww_session_current(s,slot);
    if (!account) REPLY("ERR NOT_AUTHENTICATED");
    unsigned n=number(arg?arg+1:NULL);
    if (cmd==0||cmd==2||cmd==5) { if (!n) REPLY("ERR INVALID_ARGUMENTS"); }
    else if (cmd==13||cmd==14||cmd==15||cmd==17||cmd==18) {
        if (!account_number(arg?arg+1:NULL)) REPLY("ERR INVALID_ARGUMENTS");
    } else if (arg) REPLY("ERR INVALID_ARGUMENTS");
    ww_room *r=find_member(l,slot,&j);
    if (cmd==1) {
        strcpy(response,"OK ROOMS");
        for (unsigned i=0;i<WW_ROOM_MAX;i++) {
            ww_room *q=&l->rooms[i];
            if(q->count) { size_t k=strlen(response); snprintf(response+k,WW_RESPONSE_CAP-k," %u:%u:%u",q->id,q->mode,q->count); }
        }
        strcat(response,"\n"); return 1;
    }
    if (cmd==0||cmd==2) {
        if (r) REPLY("ERR ALREADY_IN_ROOM");
        if (cmd==0) {
            if(n>3) REPLY("ERR INVALID_MODE");
            for(unsigned i=0;i<WW_ROOM_MAX;i++) if(!l->rooms[i].count) {r=&l->rooms[i];break;}
            if(!r||!l->next_id) REPLY("ERR ROOM_LIMIT");
            r->id=l->next_id++; r->mode=n;
        } else {
            for(unsigned i=0;i<WW_ROOM_MAX;i++) if(l->rooms[i].count&&l->rooms[i].id==n) {r=&l->rooms[i];break;}
            if(!r) REPLY("ERR ROOM_NOT_FOUND");
            if(r->game.phase!=WW_PHASE_LOBBY) REPLY("ERR GAME_IN_PROGRESS");
            if(r->count>=capacity(r->mode)) REPLY("ERR ROOM_FULL");
        }
        r->member_ids[r->count]=account->id;
        r->slots[r->count++]=slot; reset_ready(r);
        snprintf(response,WW_RESPONSE_CAP,"OK ROOM %u\n",r->id); return 1;
    }
    if(!r) REPLY("ERR NOT_IN_ROOM");
    if(cmd==3) {ww_room_leave(l,slot); REPLY("OK LEFT_ROOM");}
    if(cmd==4) {
        snprintf(response,WW_RESPONSE_CAP,"OK ROOM_INFO %u %u %u",r->id,r->mode,r->count);
        for(unsigned i=0;i<r->count;i++) {
            const ww_account *a=ww_session_current(s,r->slots[i]);
            size_t k=strlen(response);
            snprintf(response+k,WW_RESPONSE_CAP-k," %s:%d:%d",a?a->username:"offline",i==0,r->ready[i]);
        }
        strcat(response,"\n"); return 1;
    }
    if(cmd==9||cmd==10) {
        if(r->game.phase==WW_PHASE_LOBBY) REPLY("ERR GAME_NOT_STARTED");
        if(cmd==9) {
            int i=ww_game_find_player(&r->game,account->id);
            if(i<0) REPLY("ERR NOT_IN_GAME");
            snprintf(response,WW_RESPONSE_CAP,"OK ROLE %s\n",ww_role_name(r->game.players[i].role));
        } else {
            snprintf(response,WW_RESPONSE_CAP,"OK STATE %u %s %u",r->id,
                     ww_phase_name(r->game.phase),r->game.round);
            for(unsigned i=0;i<r->game.count;i++) {
                const ww_game_player *p=&r->game.players[i];
                size_t k=strlen(response);
                snprintf(response+k,WW_RESPONSE_CAP-k," %" PRId64 ":%d:%d",
                         p->account_id,p->alive,p->connected);
            }
            strcat(response,"\n");
        }
        return 1;
    }
    if(cmd>=11) {
        if(r->game.phase==WW_PHASE_LOBBY) REPLY("ERR GAME_NOT_STARTED");
        if(cmd==11) {
            if(r->game.phase!=WW_PHASE_NIGHT) REPLY("ERR WRONG_PHASE");
            uint64_t remaining=r->deadline_ms>l->now_ms?r->deadline_ms-l->now_ms:0;
            snprintf(response,WW_RESPONSE_CAP,"OK NIGHT_INFO %s %" PRIu64 "\n",
                     ww_night_stage_name(r->game.night_stage),remaining);
            return 1;
        }
        if(cmd==12) {
            snprintf(response,WW_RESPONSE_CAP,"OK RESULT %s\n",ww_winner_name(r->game.winner));
            return 1;
        }
        ww_skill skill=(ww_skill)(cmd-13);
        ww_role inspected=WW_ROLE_NONE;
        ww_game_result result=ww_game_skill(&r->game,account->id,skill,
                             account_number(arg?arg+1:NULL),&inspected);
        if(result!=WW_GAME_OK) {
            snprintf(response,WW_RESPONSE_CAP,"ERR %s\n",ww_game_error(result));
            return 1;
        }
        if(skill==WW_SKILL_SEER) {
            snprintf(response,WW_RESPONSE_CAP,"OK SEER %s\n",
                     inspected==WW_ROLE_WOLF?"WOLF":"VILLAGE");
            return 1;
        }
        if(skill==WW_SKILL_WITCH_INFO) {
            snprintf(response,WW_RESPONSE_CAP,"OK WITCH_INFO %" PRId64 " %d %d\n",
                     r->game.attack_target,!r->game.heal_used,!r->game.poison_used);
            return 1;
        }
        if(skill==WW_SKILL_WOLF_TEAM) {
            strcpy(response,"OK WOLF_TEAM");
            for(unsigned i=0;i<r->game.count;i++) {
                const ww_game_player *p=&r->game.players[i];
                if(p->role==WW_ROLE_WOLF) {
                    size_t k=strlen(response);
                    snprintf(response+k,WW_RESPONSE_CAP-k," %" PRId64,p->account_id);
                }
            }
            strcat(response,"\n"); return 1;
        }
        REPLY("OK SKILL_ACCEPTED");
    }
    if(r->game.phase!=WW_PHASE_LOBBY) REPLY("ERR GAME_IN_PROGRESS");
    if(cmd==5||cmd==8) {
        if(j!=0) REPLY("ERR NOT_HOST");
        if(cmd==5) {
            if(n>3) REPLY("ERR INVALID_MODE");
            if(r->count>capacity(n)) REPLY("ERR ROOM_FULL");
            r->mode=n; reset_ready(r); REPLY("OK MODE_CHANGED");
        }
        if(r->count<minimum(r->mode)) REPLY("ERR NOT_ENOUGH_PLAYERS");
        for(unsigned i=0;i<r->count;i++) if(!r->ready[i]) REPLY("ERR NOT_ALL_READY");
        ww_game candidate;
        if(ww_game_prepare(&candidate,r->id,r->mode,r->member_ids,r->count)!=WW_GAME_OK ||
           ww_game_start(&candidate,NULL,NULL)!=WW_GAME_OK) REPLY("ERR GAME_START_FAILED");
        r->game=candidate;
        r->deadline_ms=l->now_ms+l->actions_ms;
        REPLY("OK GAME_STARTED");
    }
    r->ready[j]=(cmd==6);
    if(cmd==6) REPLY("OK READY");
    REPLY("OK UNREADY");
#undef REPLY
}
