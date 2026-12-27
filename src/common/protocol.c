#include "protocol.h"
#include <stdio.h>
#include <string.h>

ww_action ww_handle_command(const char *line, char response[WW_RESPONSE_CAP])
{
    if (line[0] == '\0') {
        strcpy(response, "ERR EMPTY_COMMAND\n");
    } else if (strcmp(line, "PING") == 0) {
        strcpy(response, "OK PONG\n");
    } else if (strcmp(line, "HELP") == 0) {
        strcpy(response, "OK COMMANDS PING ECHO HELP QUIT REGISTER LOGIN LOGOUT WHOAMI ROOM_CREATE ROOM_JOIN ROOM_LEAVE ROOM_LIST ROOM_INFO ROOM_MODE READY UNREADY START ROLE STATE NIGHT_INFO RESULT WOLF_TARGET SEER_CHECK GUARD_TARGET WITCH_SAVE WITCH_POISON HUNTER_SHOT WITCH_INFO WOLF_TEAM VOTE CHAT CHAT_READ WOLF_CHAT WOLF_READ TIMER ROSTER REVEAL REMATCH SOLO SOLO_NEXT SOLO_CLOCK BALLOT SOLO_ROLE\n");
    } else if (strcmp(line, "QUIT") == 0) {
        strcpy(response, "OK BYE\n");
        return WW_CLOSE_CONNECTION;
    } else if (strcmp(line, "ECHO") == 0) {
        strcpy(response, "OK ECHO\n");
    } else if (strncmp(line, "ECHO ", 5) == 0) {
        snprintf(response, WW_RESPONSE_CAP, "OK ECHO %s\n", line + 5);
    } else {
        strcpy(response, "ERR UNKNOWN_COMMAND\n");
    }
    return WW_KEEP_CONNECTION;
}
