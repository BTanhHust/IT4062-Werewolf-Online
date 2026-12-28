#include "room.h"
#include "bots.h"
#include <stdio.h>
#include <string.h>
#include <limits.h>
#include <inttypes.h>

void ww_lobby_init(ww_lobby *l) {
    memset(l, 0, sizeof *l); l->next_id = 1;
    l->actions_ms=30000; l->witch_ms=15000; l->hunter_ms=15000;
    l->discussion_ms=90000; l->vote_ms=30000;
}
static void begin_step(const ww_lobby *l, ww_room *r)
{
    const ww_game *g = &r->game;
    uint64_t duration = 0;
    switch (g->phase) {
        case WW_PHASE_NIGHT:
            duration = g->night_stage == WW_NIGHT_ACTIONS ? l->actions_ms :
                       g->night_stage == WW_NIGHT_WITCH ? l->witch_ms : l->hunter_ms;
            break;
        case WW_PHASE_DAY_DISCUSSION: duration = l->discussion_ms; break;
        case WW_PHASE_DAY_VOTE: duration = l->vote_ms; break;
        case WW_PHASE_DAY_HUNTER: duration = l->hunter_ms; break;
        default: break;
    }
    if (r->solo && duration) {
        ww_bots_enter(r);
        uint64_t limit = g->phase == WW_PHASE_DAY_DISCUSSION ? 25000 :
                         g->phase == WW_PHASE_NIGHT && g->night_stage == WW_NIGHT_ACTIONS
                            ? 20000 : 15000;
        if (duration > limit) duration = limit;
    }
    r->deadline_ms = duration ? l->now_ms + duration : 0;
    if (l->on_step) l->on_step(g);
}

static void advance(const ww_lobby *l, ww_room *r)
{
    if (r->game.phase == WW_PHASE_NIGHT) ww_game_advance_night(&r->game);
    else ww_game_advance_day(&r->game);
    begin_step(l,r);
}

void ww_lobby_tick(ww_lobby *l,uint64_t now_ms) {
    l->now_ms=now_ms;
    for (unsigned i=0;i<WW_ROOM_MAX;i++) {
        ww_room *r=&l->rooms[i];
        if (r->count && !r->manual_clock && r->deadline_ms && now_ms >= r->deadline_ms) advance(l,r);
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
static int member_index(const ww_lobby *l, size_t slot, unsigned *index) {
    for (unsigned i=0;i<WW_ROOM_MAX;i++)
        for (unsigned j=0;j<l->rooms[i].count;j++)
            if (l->rooms[i].slots[j]==slot) { *index=j; return (int)i; }
    return -1;
}
static ww_room *find_member(ww_lobby *l, size_t slot, unsigned *index) {
    int i = member_index(l, slot, index);
    return i < 0 ? NULL : &l->rooms[i];
}
unsigned ww_room_id(const ww_lobby *l, size_t slot) {
    unsigned j;
    int i = member_index(l, slot, &j);
    return i < 0 ? 0 : l->rooms[i].id;
}
static void reset_ready(ww_room *r) {
    memset(r->ready,0,sizeof r->ready);
    if (r->solo) r->ready[0] = 1;
}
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
static unsigned seats(const ww_room *r) { return r->solo ? minimum(r->mode) : r->count; }
/* The order here matches the additional commands after the eight skills. */
enum { CMD_VOTE = 13 + WW_SKILL_COUNT, CMD_CHAT, CMD_CHAT_READ,
       CMD_WOLF_CHAT, CMD_WOLF_READ, CMD_TIMER, CMD_ROSTER, CMD_REVEAL, CMD_REMATCH, CMD_SOLO, CMD_NEXT, CMD_CLOCK, CMD_BALLOT, CMD_PRACTICE };

static const char *chat_command(ww_room *r, const ww_game_player *player,
                                unsigned cmd, const char *arg, char *out)
{
    int wolves = cmd == CMD_WOLF_CHAT || cmd == CMD_WOLF_READ;
    int sending = cmd == CMD_CHAT || cmd == CMD_WOLF_CHAT;
    if (wolves && player->role != WW_ROLE_WOLF) return "WRONG_ROLE";
    if ((wolves || sending) && !player->alive) return "NOT_ALIVE";
    ww_chat *chat = wolves ? &r->wolf_chat : &r->public_chat;
    if (sending) {
        if (r->game.phase != (wolves ? WW_PHASE_NIGHT : WW_PHASE_DAY_DISCUSSION))
            return "WRONG_PHASE";
        if (!arg || !arg[strspn(arg, " \t")] || strlen(arg) > WW_CHAT_BYTES)
            return "INVALID_ARGUMENTS";
        ww_message *msg = &chat->entries[chat->count % WW_CHAT_SIZE];
        msg->round = r->game.round;
        msg->sender = player->account_id;
        strcpy(msg->text, arg);
        chat->count++;
        snprintf(out, WW_RESPONSE_CAP, "OK SENT %" PRIu64 "\n", chat->count);
    } else {
        if (!arg || (strcmp(arg, "0") && !account_number(arg))) return "INVALID_ARGUMENTS";
        uint64_t after = (uint64_t)account_number(arg);
        if (after >= chat->count) {
            strcpy(out, "OK EMPTY\n");
            return NULL;
        }
        if (chat->count - after > WW_CHAT_SIZE) after = chat->count - WW_CHAT_SIZE;
        const ww_message *msg = &chat->entries[after % WW_CHAT_SIZE];
        snprintf(out, WW_RESPONSE_CAP, "OK MESSAGE %" PRIu64 " %u %" PRId64 " %s\n",
                 after+1, msg->round, msg->sender, msg->text);
    }
    return NULL;
}

void ww_room_bot_chat(ww_room *r, unsigned seat, int pack, const char *text)
{
    char reply[WW_RESPONSE_CAP];
    chat_command(r, &r->game.players[seat], pack ? CMD_WOLF_CHAT : CMD_CHAT, text, reply);
}

/* Never include other voters' choices or open ballot totals per target.
 * The aggregate snapshot comes from the same count that decides elimination. */
static void ballot_reply(const ww_game *g, int me, char *out)
{
    unsigned cast = 0, eligible = 0;
    int64_t mine = 0;
    if (g->phase == WW_PHASE_DAY_VOTE) {
        for (unsigned i=0; i<g->count; ++i) {
            if (!g->players[i].alive) continue;
            ++eligible;
            if (g->players[i].day_vote) ++cast;
        }
        mine = g->players[me].day_vote;
    }
    snprintf(out, WW_RESPONSE_CAP, "OK BALLOT %u %u %" PRId64 " %u %" PRId64,
             cast, eligible, mine, g->ballot_round, g->ballot_out);
    for (unsigned i=0; i<g->count; ++i) {
        if (!g->ballot_counts[i]) continue;
        size_t k = strlen(out);
        snprintf(out+k, WW_RESPONSE_CAP-k, " %" PRId64 ":%u",
                 g->players[i].account_id, g->ballot_counts[i]);
    }
    strcat(out, "\n");
}

static void match_command(ww_lobby *l, ww_room *r, unsigned member, int64_t actor,
                          unsigned cmd, const char *arg, char *out)
{
    ww_game *g = &r->game;
    int i = ww_game_find_player(g, actor);
    if (i < 0) { strcpy(out, "ERR NOT_IN_GAME\n"); return; }
    if (cmd == CMD_BALLOT) {
        ballot_reply(g,i,out);
    } else if (cmd == CMD_VOTE) {
        ww_game_result result = ww_game_vote(g, actor, account_number(arg));
        if (result == WW_GAME_OK) strcpy(out, "OK VOTED\n");
        else snprintf(out, WW_RESPONSE_CAP, "ERR %s\n", ww_game_error(result));
    } else if (cmd >= CMD_CHAT && cmd <= CMD_WOLF_READ) {
        const char *error = chat_command(r, &g->players[i], cmd, arg, out);
        if (error) snprintf(out, WW_RESPONSE_CAP, "ERR %s\n", error);
    } else if (cmd == CMD_TIMER) {
        uint64_t ms = !r->manual_clock && r->deadline_ms > l->now_ms ? r->deadline_ms - l->now_ms : 0;
        snprintf(out, WW_RESPONSE_CAP, "OK TIMER %s %" PRIu64 "\n", ww_phase_name(g->phase), ms);
    } else if (cmd == CMD_ROSTER || cmd == CMD_REVEAL) {
        if (cmd == CMD_REVEAL && g->phase != WW_PHASE_GAME_OVER) {
            strcpy(out, "ERR WRONG_PHASE\n");
            return;
        }
        strcpy(out, cmd == CMD_ROSTER ? "OK ROSTER" : "OK REVEAL");
        for (unsigned n = 0; n < g->count; n++) {
            size_t k = strlen(out);
            snprintf(out+k, WW_RESPONSE_CAP-k, " %" PRId64 ":%s", g->players[n].account_id,
                     cmd == CMD_ROSTER ? r->names[n] : ww_role_name(g->players[n].role));
        }
        strcat(out, "\n");
    } else if (member != 0) strcpy(out, "ERR NOT_HOST\n");
    else if (g->phase != WW_PHASE_GAME_OVER) strcpy(out, "ERR WRONG_PHASE\n");
    else {
        memset(g, 0, sizeof *g);
        memset(&r->public_chat, 0, sizeof r->public_chat);
        memset(&r->wolf_chat, 0, sizeof r->wolf_chat);
        memset(r->names, 0, sizeof r->names);
        r->deadline_ms = 0;
        memset(&r->bots, 0, sizeof r->bots);
        reset_ready(r);
        strcpy(out, "OK LOBBY\n");
    }
}

int ww_room_command(ww_lobby *l,const ww_sessions *s,size_t slot,
                    const char *line,char response[WW_RESPONSE_CAP]) {
    const char *words[]={"ROOM_CREATE","ROOM_LIST","ROOM_JOIN","ROOM_LEAVE","ROOM_INFO","ROOM_MODE","READY","UNREADY","START","ROLE","STATE","NIGHT_INFO","RESULT",
        "WOLF_TARGET","SEER_CHECK","GUARD_TARGET","WITCH_SAVE","WITCH_POISON",
        "HUNTER_SHOT","WITCH_INFO","WOLF_TEAM","VOTE","CHAT","CHAT_READ",
        "WOLF_CHAT","WOLF_READ","TIMER","ROSTER","REVEAL","REMATCH","SOLO","SOLO_NEXT","SOLO_CLOCK","BALLOT","SOLO_ROLE"};
    _Static_assert(sizeof words/sizeof words[0] == CMD_PRACTICE+1, "command order");
    unsigned cmd=0,j=0; const char *arg=strchr(line,' ');
    size_t len=arg?(size_t)(arg-line):strlen(line);
    for (;cmd<sizeof words/sizeof words[0];cmd++) if (strlen(words[cmd])==len&&!memcmp(line,words[cmd],len)) break;
    if (cmd==sizeof words/sizeof words[0]) return 0;
#define REPLY(msg) do { strcpy(response,msg "\n"); return 1; } while(0)
    const ww_account *account=ww_session_current(s,slot);
    if (!account) REPLY("ERR NOT_AUTHENTICATED");
    unsigned n=number(arg?arg+1:NULL);
    if (cmd==0||cmd==2||cmd==5||cmd==CMD_SOLO) { if (!n) REPLY("ERR INVALID_ARGUMENTS"); }
    else if (cmd==13||cmd==14||cmd==15||cmd==17||cmd==18||cmd==CMD_VOTE) {
        if (!account_number(arg?arg+1:NULL)) REPLY("ERR INVALID_ARGUMENTS");
    } else if (cmd==CMD_CLOCK) {
        if (!arg || (strcmp(arg+1,"MANUAL") && strcmp(arg+1,"AUTO"))) REPLY("ERR INVALID_ARGUMENTS");
    } else if (cmd==CMD_NEXT || cmd==CMD_PRACTICE) {
        if (!arg || !arg[1]) REPLY("ERR INVALID_ARGUMENTS");
    } else if (arg && !(cmd>=CMD_CHAT && cmd<=CMD_WOLF_READ)) REPLY("ERR INVALID_ARGUMENTS");
    ww_room *r=find_member(l,slot,&j);
    if (cmd==1) {
        strcpy(response,"OK ROOMS");
        for (unsigned i=0;i<WW_ROOM_MAX;i++) {
            ww_room *q=&l->rooms[i];
            if(q->count && !q->solo) { size_t k=strlen(response); snprintf(response+k,WW_RESPONSE_CAP-k," %u:%u:%u",q->id,q->mode,q->count); }
        }
        strcat(response,"\n"); return 1;
    }
    if (cmd==0||cmd==2||cmd==CMD_SOLO) {
        if (r) REPLY("ERR ALREADY_IN_ROOM");
        if (cmd==0||cmd==CMD_SOLO) {
            if(n>3) REPLY("ERR INVALID_MODE");
            for(unsigned i=0;i<WW_ROOM_MAX;i++) if(!l->rooms[i].count) {r=&l->rooms[i];break;}
            if(!r||!l->next_id) REPLY("ERR ROOM_LIMIT");
            r->id=l->next_id++; r->mode=n; r->solo=(cmd==CMD_SOLO);
        } else {
            for(unsigned i=0;i<WW_ROOM_MAX;i++) if(l->rooms[i].count&&l->rooms[i].id==n) {r=&l->rooms[i];break;}
            if(!r || r->solo) REPLY("ERR ROOM_NOT_FOUND");
            if(r->game.phase!=WW_PHASE_LOBBY) REPLY("ERR GAME_IN_PROGRESS");
            if(r->count>=capacity(r->mode)) REPLY("ERR ROOM_FULL");
        }
        r->member_ids[r->count]=account->id;
        r->slots[r->count++]=slot; reset_ready(r);
        snprintf(response,WW_RESPONSE_CAP,"OK ROOM %u\n",r->id); return 1;
    }
    if(!r) REPLY("ERR NOT_IN_ROOM");
    if(cmd==CMD_PRACTICE) {
        if(!r->solo) REPLY("ERR SOLO_ONLY");
        if(r->game.phase!=WW_PHASE_LOBBY) REPLY("ERR GAME_IN_PROGRESS");
        for(unsigned role=WW_ROLE_NONE;role<WW_ROLE_COUNT;role++) {
            if(!strcmp(arg+1,ww_role_name((ww_role)role))) {
                r->practice_role=(ww_role)role;
                REPLY("OK ROLE_SET");
            }
        }
        REPLY("ERR INVALID_ARGUMENTS");
    }
    if(cmd==CMD_CLOCK) {
        if(!r->solo) REPLY("ERR SOLO_ONLY");
        if(r->game.phase!=WW_PHASE_LOBBY) REPLY("ERR GAME_IN_PROGRESS");
        r->manual_clock=!strcmp(arg+1,"MANUAL");
        REPLY("OK CLOCK_SET");
    }
    if(cmd==CMD_NEXT) {
        if(!r->solo) REPLY("ERR SOLO_ONLY");
        if(!r->deadline_ms) REPLY("ERR WRONG_PHASE");
        /* Ignore stale clicks arriving just after a timeout. */
        const ww_game *g = &r->game;
        const char *step = g->phase == WW_PHASE_NIGHT ?
            ww_night_stage_name(g->night_stage) : ww_phase_name(g->phase);
        char expected[48];
        snprintf(expected,sizeof expected,"%u-%s",g->round,step);
        if(strcmp(arg+1,expected)) REPLY("ERR WRONG_STAGE");
        advance(l,r);
        REPLY("OK ADVANCED");
    }
    if(cmd==3) {ww_room_leave(l,slot); REPLY("OK LEFT_ROOM");}
    if(cmd==4) {
        snprintf(response,WW_RESPONSE_CAP,"OK ROOM_INFO %u %u %u",r->id,r->mode,seats(r));
        for(unsigned i=0;i<r->count;i++) {
            const ww_account *a=ww_session_current(s,r->slots[i]);
            size_t k=strlen(response);
            snprintf(response+k,WW_RESPONSE_CAP-k," %s:%d:%d",a?a->username:"offline",i==0,r->ready[i]);
        }
        for(unsigned i=r->count;i<seats(r);i++) {
            size_t k=strlen(response);
            snprintf(response+k,WW_RESPONSE_CAP-k," %s:0:1",ww_bot_name(i));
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
        if(cmd>=CMD_VOTE) {
            match_command(l,r,j,account->id,cmd,arg?arg+1:NULL,response);
            return 1;
        }
        if(cmd==11) {
            if(r->game.phase!=WW_PHASE_NIGHT) REPLY("ERR WRONG_PHASE");
            uint64_t remaining=!r->manual_clock && r->deadline_ms>l->now_ms?r->deadline_ms-l->now_ms:0;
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
        if(r->solo && skill==WW_SKILL_WOLF)
            ww_bots_follow(r,r->game.players[0].wolf_target);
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
        if(seats(r)<minimum(r->mode)) REPLY("ERR NOT_ENOUGH_PLAYERS");
        for(unsigned i=0;i<r->count;i++) if(!r->ready[i]) REPLY("ERR NOT_ALL_READY");
        ww_game candidate;
        /* Synthetic IDs need only be unique inside this roster. Keep them
         * within JavaScript's exact integer range, outside ordinary demo IDs. */
        int64_t bot_id = 1000000000;
        for(unsigned i=r->count;i<seats(r);i++) {
            if(bot_id==r->member_ids[0]) ++bot_id;
            r->member_ids[i]=bot_id++;
            strcpy(r->names[i],ww_bot_name(i));
        }
        if(ww_game_prepare(&candidate,r->id,r->mode,r->member_ids,seats(r))!=WW_GAME_OK ||
           (r->solo ? ww_game_start_practice(&candidate,r->practice_role) :
                      ww_game_start(&candidate,NULL,NULL))!=WW_GAME_OK) REPLY("ERR GAME_START_FAILED");
        for(unsigned i=0;i<r->count;i++) {
            const ww_account *a=ww_session_current(s,r->slots[i]);
            if(!a || a->id!=r->member_ids[i]) REPLY("ERR GAME_START_FAILED");
            snprintf(r->names[i],sizeof r->names[i],"%s",a->username);
        }
        r->game=candidate;
        r->bots.seed=(uint32_t)l->now_ms ^ r->id;
        begin_step(l,r);
        REPLY("OK GAME_STARTED");
    }
    r->ready[j]=(cmd==6);
    if(cmd==6) REPLY("OK READY");
    REPLY("OK UNREADY");
#undef REPLY
}
