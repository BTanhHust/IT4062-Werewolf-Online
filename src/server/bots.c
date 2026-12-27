#include "bots.h"
#include <stdio.h>
#include <string.h>

const char *ww_bot_name(unsigned seat)
{
    /* A dot cannot occur in a registered username. */
    static const char *const names[WW_ROOM_PLAYERS] = {
        NULL, "An.bot", "Bao.bot", "Chi.bot", "Duy.bot", "Ha.bot", "Khoa.bot",
        "Linh.bot", "Minh.bot", "Quynh.bot", "Son.bot", "Vy.bot"
    };
    return names[seat];
}

/* Non-security randomness, only for bot decisions. The engine still
 * shuffles all secret roles with its own secure generator. */
static unsigned roll(ww_room *r, unsigned n)
{
    r->bots.seed = r->bots.seed * 1664525u + 1013904223u;
    return (r->bots.seed >> 8) % n;
}

static int64_t uid(const ww_room *r, unsigned i)
{
    return r->game.players[i].account_id;
}

/* Use only a player's own role, private skill results and public seats.
 * The pack is visible only to a wolf, just as with WOLF_TEAM. */
static int teammate(const ww_room *r, unsigned me, unsigned other)
{
    return r->game.players[me].role == WW_ROLE_WOLF &&
           r->game.players[other].role == WW_ROLE_WOLF;
}

typedef enum { ATTACK, INSPECT, PROTECT, POISON, SUSPECT } choice;
static int pick(ww_room *r, unsigned me, choice why)
{
    const ww_game *g = &r->game;
    int best = -1, weight = -10000;
    for (unsigned j = 0; j < g->count; ++j) {
        if (!g->players[j].alive || (j == me && why != PROTECT) || teammate(r, me, j))
            continue;
        if (why == PROTECT && uid(r,j) == g->last_guard_target) continue;
        if (why == POISON && uid(r,j) == g->attack_target) continue;
        int score = (int)roll(r, 100);
        if (why == INSPECT && r->bots.checked[j] != WW_ROLE_NONE) score -= 200;
        if (why == SUSPECT || why == POISON) {
            score += r->bots.suspicion[j] * 36;
            if (g->players[me].role == WW_ROLE_SEER) {
                if (r->bots.checked[j] == WW_ROLE_WOLF) score += 1000;
                if (r->bots.checked[j] == WW_ROLE_VILLAGER) score -= 1000;
            }
        }
        if (score > weight) { best = (int)j; weight = score; }
    }
    return best;
}

static void say(ww_room *r, unsigned me, int pack, const char *format, int target)
{
    char text[WW_CHAT_BYTES + 1];
    snprintf(text, sizeof text, format, r->names[target]);
    ww_room_bot_chat(r, me, pack, text);
}

/* Only the most recent explicit accusation per speaker counts. Messages
 * influence the decision but cannot directly cast or force another vote. */
static void read_discussion(ww_room *r)
{
    const ww_chat *c = &r->public_chat;
    int used[WW_ROOM_PLAYERS] = {0};
    memset(r->bots.suspicion, 0, sizeof r->bots.suspicion);
    for (uint64_t n = 0; n < c->count && n < WW_CHAT_SIZE; n++) {
        const ww_message *m = &c->entries[(c->count-1-n) % WW_CHAT_SIZE];
        if (m->round != r->game.round) break;
        const char *tag = strchr(m->text, '@');
        int speaker = ww_game_find_player(&r->game, m->sender);
        if (!tag || speaker < 0 || used[speaker]) continue;
        ++tag;
        size_t len = strcspn(tag, " ,:;!?\t");
        for (unsigned j = 0; j < r->game.count; j++) {
            if (strlen(r->names[j]) == len && !strncmp(tag, r->names[j], len)) {
                used[speaker] = 1;
                r->bots.suspicion[j]++;
                break;
            }
        }
    }
}

static void discussion(ww_room *r)
{
    const ww_game *g = &r->game;
    static const char *const hints[] = {
        "Mình nghi @%s, mọi người thấy sao?", "Tôi sẽ để mắt đến @%s",
        "Có ai soi @%s chưa?", "Tôi muốn nghe @%s giải thích!"
    };
    unsigned first = 1 + roll(r, g->count-1), voices = 0;
    for (unsigned k = 0; k < g->count-1; ++k) {
        unsigned i = 1 + (first-1+k) % (g->count-1);
        if (!g->players[i].alive) continue;
        if (g->players[i].role == WW_ROLE_SEER) {
            int target = ww_game_find_player(g, g->seer_target);
            for (unsigned j = 0; j < g->count; j++) {
                if (g->players[j].alive && r->bots.checked[j] == WW_ROLE_WOLF) {
                    target = (int)j;
                    break;
                }
            }
            if (target >= 0 && g->players[target].alive) {
                say(r,i,0,r->bots.checked[target] == WW_ROLE_WOLF ?
                    "Tôi là Tiên tri. Tôi đã soi ra Sói @%s" :
                    "Tôi đã soi %s. Người này không phải Sói.",target);
                continue;
            }
        }
        if (voices < 2) {
            int target = pick(r,i,SUSPECT);
            if (target >= 0) {
                say(r,i,0,hints[(first+voices) % 4],target);
                ++voices;
            }
        }
    }
}

/* All actions go through the same game rules as TCP commands. */
void ww_bots_follow(ww_room *r, int64_t target)
{
    for (unsigned i = 1; i < r->game.count; ++i) {
        const ww_game_player *p = &r->game.players[i];
        if (p->alive && p->role == WW_ROLE_WOLF)
            ww_game_skill(&r->game, p->account_id, WW_SKILL_WOLF, target, NULL);
    }
}

static void night(ww_room *r)
{
    ww_game *g = &r->game;
    int pack_target = -1;
    for (unsigned i = 1; i < g->count; ++i) {
        ww_game_player *p = &g->players[i];
        if (!p->alive) continue;
        if (p->role == WW_ROLE_WOLF && pack_target < 0) {
            pack_target = pick(r,i,ATTACK);
            if (pack_target >= 0) {
                ww_bots_follow(r,uid(r,pack_target));
                say(r,i,1,"Đêm nay bầy mình nhắm vào %s nhé.",pack_target);
            }
        } else if (p->role == WW_ROLE_GUARD) {
            int j = pick(r,i,PROTECT);
            if (j >= 0) ww_game_skill(g,uid(r,i),WW_SKILL_GUARD,uid(r,j),NULL);
        } else if (p->role == WW_ROLE_SEER) {
            int j = pick(r,i,INSPECT);
            if (j >= 0) ww_game_skill(g,uid(r,i),WW_SKILL_SEER,uid(r,j),&r->bots.checked[j]);
        }
    }
}

static void witch(ww_room *r)
{
    ww_game *g = &r->game;
    for (unsigned i = 1; i < g->count; ++i) {
        const ww_game_player *p = &g->players[i];
        if (!p->alive || p->role != WW_ROLE_WITCH) continue;
        if (g->attack_target && !g->heal_used)
            ww_game_skill(g,uid(r,i),WW_SKILL_SAVE,0,NULL);
        if (g->round > 1 && !g->poison_used) {
            int j = pick(r,i,POISON);
            if (j >= 0 && (r->bots.suspicion[j] >= 2 || g->round >= 3))
                ww_game_skill(g,uid(r,i),WW_SKILL_POISON,uid(r,j),NULL);
        }
    }
}

/* Called exactly once on entry to each step, even if the human ends it
 * early. No threads, sleeping or synthetic socket traffic. */
void ww_bots_enter(ww_room *r)
{
    ww_game *g = &r->game;
    if (g->phase == WW_PHASE_DAY_DISCUSSION) {
        discussion(r);
    } else if (g->phase == WW_PHASE_DAY_VOTE) {
        read_discussion(r);
        for (unsigned i = 1; i < g->count; ++i) {
            if (!g->players[i].alive) continue;
            int j = pick(r,i,SUSPECT);
            if (j >= 0) ww_game_vote(g,uid(r,i),uid(r,j));
        }
    } else if (g->phase == WW_PHASE_DAY_HUNTER ||
              (g->phase == WW_PHASE_NIGHT && g->night_stage == WW_NIGHT_HUNTER)) {
        int i = ww_game_find_player(g,g->hunter_id);
        if (i > 0) {
            int j = pick(r,(unsigned)i,SUSPECT);
            if (j >= 0) ww_game_skill(g,g->hunter_id,WW_SKILL_HUNTER,uid(r,j),NULL);
        }
    } else if (g->phase == WW_PHASE_NIGHT) {
        if (g->night_stage == WW_NIGHT_ACTIONS) night(r);
        else witch(r);
    }
}
