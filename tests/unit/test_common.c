#include "framing.h"
#include "protocol.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    char lines[8][WW_MAX_LINE + 1];
    size_t count;
    int stop;
} capture;

static int collect(void *context, const char *line)
{
    capture *c = context;
    assert(c->count < 8);
    strcpy(c->lines[c->count++], line);
    return c->stop;
}

static void test_chunking(void)
{
    ww_framer parser;
    capture c = {0};
    ww_framer_init(&parser);
    assert(ww_framer_feed(&parser, "PI", 2, collect, &c) == WW_FRAME_OK);
    assert(c.count == 0);
    assert(ww_framer_feed(&parser, "NG\r", 3, collect, &c) == WW_FRAME_OK);
    assert(c.count == 0);
    const char more[] = "\nHELP\nECHO hello\n\r\n";
    assert(ww_framer_feed(&parser, more, sizeof more - 1, collect, &c) == WW_FRAME_OK);
    assert(c.count == 4);
    assert(strcmp(c.lines[0], "PING") == 0);
    assert(strcmp(c.lines[1], "HELP") == 0);
    assert(strcmp(c.lines[2], "ECHO hello") == 0);
    assert(strcmp(c.lines[3], "") == 0);
    const char tail[] = "ECHO \tTiếng Việt\n";
    assert(ww_framer_feed(&parser, tail, sizeof tail - 1, collect, &c) == WW_FRAME_OK);
    assert(strcmp(c.lines[4], "ECHO \tTiếng Việt") == 0);
}

static void test_boundary_and_errors(void)
{
    ww_framer parser;
    capture c = {0};
    char long_line[WW_MAX_LINE + 3];
    memset(long_line, 'A', sizeof long_line);
    long_line[WW_MAX_LINE] = '\r';
    long_line[WW_MAX_LINE + 1] = '\n';
    ww_framer_init(&parser);
    assert(ww_framer_feed(&parser, long_line, WW_MAX_LINE + 2, collect, &c) == WW_FRAME_OK);
    assert(c.count == 1 && strlen(c.lines[0]) == WW_MAX_LINE);

    long_line[WW_MAX_LINE] = '\n';
    assert(ww_framer_feed(&parser, long_line, WW_MAX_LINE + 1, collect, &c) == WW_FRAME_OK);
    assert(c.count == 2 && strlen(c.lines[1]) == WW_MAX_LINE);
    long_line[WW_MAX_LINE] = 'A';
    assert(ww_framer_feed(&parser, long_line, WW_MAX_LINE + 1, collect, &c) == WW_FRAME_INVALID);
    assert(parser.used == 0);

    unsigned char bad[] = {0};
    assert(ww_framer_feed(&parser, bad, sizeof bad, collect, &c) == WW_FRAME_INVALID);
    bad[0] = 127;
    assert(ww_framer_feed(&parser, bad, sizeof bad, collect, &c) == WW_FRAME_INVALID);
    assert(ww_framer_feed(&parser, "P\rX", 3, collect, &c) == WW_FRAME_INVALID);
    assert(ww_framer_feed(&parser, "", 0, collect, &c) == WW_FRAME_OK);
}

static void test_stop(void)
{
    ww_framer parser;
    capture c = {.stop = 1};
    ww_framer_init(&parser);
    const char input[] = "QUIT\nPING\n";
    assert(ww_framer_feed(&parser, input, sizeof input - 1, collect, &c) == WW_FRAME_STOP);
    assert(c.count == 1 && strcmp(c.lines[0], "QUIT") == 0);
}

static void test_commands(void)
{
    char response[WW_RESPONSE_CAP];
    const struct {
        const char *input;
        const char *output;
        ww_action action;
    } cases[] = {
        {"", "ERR EMPTY_COMMAND\n", WW_KEEP_CONNECTION},
        {"PING", "OK PONG\n", WW_KEEP_CONNECTION},
        {"HELP", "OK COMMANDS PING ECHO HELP QUIT REGISTER LOGIN LOGOUT WHOAMI ROOM_CREATE ROOM_JOIN ROOM_LEAVE ROOM_LIST ROOM_INFO ROOM_MODE READY UNREADY START ROLE STATE NIGHT_INFO RESULT WOLF_TARGET SEER_CHECK GUARD_TARGET WITCH_SAVE WITCH_POISON HUNTER_SHOT WITCH_INFO WOLF_TEAM VOTE CHAT CHAT_READ WOLF_CHAT WOLF_READ TIMER ROSTER REVEAL REMATCH SOLO SOLO_NEXT SOLO_CLOCK BALLOT SOLO_ROLE\n", WW_KEEP_CONNECTION},
        {"QUIT", "OK BYE\n", WW_CLOSE_CONNECTION},
        {"ECHO", "OK ECHO\n", WW_KEEP_CONNECTION},
        {"ECHO hello", "OK ECHO hello\n", WW_KEEP_CONNECTION},
        {"ECHO ", "OK ECHO \n", WW_KEEP_CONNECTION},
        {"ECHO Tiếng Việt", "OK ECHO Tiếng Việt\n", WW_KEEP_CONNECTION},
        {"PING bad", "ERR UNKNOWN_COMMAND\n", WW_KEEP_CONNECTION},
        {"ping", "ERR UNKNOWN_COMMAND\n", WW_KEEP_CONNECTION},
        {"UNKNOWN", "ERR UNKNOWN_COMMAND\n", WW_KEEP_CONNECTION}
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; ++i) {
        assert(ww_handle_command(cases[i].input, response) == cases[i].action);
        assert(strcmp(response, cases[i].output) == 0);
    }

    char longest[WW_MAX_LINE + 1];
    memset(longest, 'x', WW_MAX_LINE);
    memcpy(longest, "ECHO ", 5);
    longest[WW_MAX_LINE] = '\0';
    assert(ww_handle_command(longest, response) == WW_KEEP_CONNECTION);
    assert(strncmp(response, "OK ECHO ", 8) == 0);
    assert(strlen(response) == WW_MAX_LINE + 4);
}

int main(void)
{
    test_chunking();
    test_boundary_and_errors();
    test_stop();
    test_commands();
    puts("All common-module unit tests passed.");
    return 0;
}
