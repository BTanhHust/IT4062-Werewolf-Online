#define _POSIX_C_SOURCE 200809L
#include "audit.h"
#include <inttypes.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

/* The server has one poll loop. Only that loop owns the log. */
static FILE *sink;

int ww_audit_open(const char *path)
{
    if (!path || !*path) return 0;
    sink = fopen(path, "a");
    return sink ? 0 : -1;
}

void ww_audit_close(void)
{
    if (sink) fclose(sink);
    sink = NULL;
}

static void record(ww_actor a, const char *event, const char *detail)
{
    if (!sink) return;
    struct timespec now;
    struct tm utc;
    char stamp[32];
    if (clock_gettime(CLOCK_REALTIME, &now) != 0 ||
        !gmtime_r(&now.tv_sec, &utc) ||
        !strftime(stamp, sizeof stamp, "%Y-%m-%dT%H:%M:%S", &utc) ||
        fprintf(sink, "%s.%03ldZ pid=%ld conn=%" PRIu64 " uid=%" PRId64
                " room=%u event=%s %s\n", stamp, now.tv_nsec / 1000000L,
                (long)getpid(), a.connection, a.account, a.room, event, detail) < 0 ||
        fflush(sink) != 0) {
        /* Don't bring the game down or flood stderr on a full disk. */
        fputs("Audit log write failed. Logging disabled for this run.\n", stderr);
        ww_audit_close();
    }
}

void ww_audit_event(ww_actor actor, const char *event, const char *reason)
{
    char detail[64];
    snprintf(detail, sizeof detail, "reason=%s", reason);
    record(actor, event, detail);
}

/* Never write the request, arguments, chat text, votes or response body.
 * Treat powers and private channels alike so a command cannot reveal a role. */
static const char *label(const char *line)
{
    static const char *const public_names[] = {
        "PING","ECHO","HELP","QUIT","REGISTER","LOGIN","LOGOUT","WHOAMI",
        "ROOM_CREATE","ROOM_JOIN","ROOM_LEAVE","ROOM_LIST","ROOM_INFO",
        "ROOM_MODE","READY","UNREADY","START","STATE","TIMER","NIGHT_INFO",
        "CHAT","CHAT_READ","VOTE","BALLOT","ROSTER","RESULT","REMATCH",
        "SOLO","SOLO_ROLE","SOLO_CLOCK","SOLO_NEXT"
    };
    static const char *const private_names[] = {
        "ROLE","REVEAL","WOLF_TEAM","WOLF_TARGET","WOLF_CHAT","WOLF_READ",
        "WITCH_INFO","WITCH_SAVE","WITCH_POISON","SEER_CHECK","GUARD_TARGET",
        "HUNTER_SHOT"
    };
    size_t len = strcspn(line, " ");
    for (size_t i=0; i<sizeof public_names/sizeof public_names[0]; ++i)
        if (len == strlen(public_names[i]) && !memcmp(line, public_names[i], len))
            return public_names[i];
    for (size_t i=0; i<sizeof private_names/sizeof private_names[0]; ++i)
        if (len == strlen(private_names[i]) && !memcmp(line, private_names[i], len))
            return "PRIVATE";
    return "UNKNOWN";
}

void ww_audit_command(ww_actor actor, const char *line, const char *response)
{
    if (!sink) return;
    char detail[96];
    const char *name = label(line);
    if (!strncmp(response, "ERR ", 4)) {
        /* Error codes are single constants from the server. */
        const char *code = response + 4;
        size_t n = strspn(code, "ABCDEFGHIJKLMNOPQRSTUVWXYZ_");
        if (!n || n > 40 || strcmp(code+n, "\n")) {
            code = "OTHER";
            n = strlen(code);
        }
        snprintf(detail, sizeof detail, "cmd=%s result=ERR code=%.*s", name, (int)n, code);
    } else {
        snprintf(detail, sizeof detail, "cmd=%s result=OK", name);
    }
    record(actor, "COMMAND", detail);
}

void ww_audit_step(const ww_game *g)
{
    char detail[160];
    snprintf(detail, sizeof detail,
             "round=%u phase=%s stage=%s players=%u winner=%s",
             g->round, ww_phase_name(g->phase),
             g->phase == WW_PHASE_NIGHT ? ww_night_stage_name(g->night_stage) : "-",
             g->count, ww_winner_name(g->winner));
    record((ww_actor){.room=g->room_id},
           g->phase == WW_PHASE_GAME_OVER ? "GAME_OVER" : "PHASE", detail);
}
