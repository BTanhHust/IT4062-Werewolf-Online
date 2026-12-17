#ifndef WW_PROTOCOL_H
#define WW_PROTOCOL_H

#include "framing.h"

#define WW_RESPONSE_CAP (WW_MAX_LINE + 32u)

typedef enum {
    WW_KEEP_CONNECTION = 0,
    WW_CLOSE_CONNECTION = 1
} ww_action;

/* line is a NUL-terminated payload validated by the framer.
 * response must point to at least WW_RESPONSE_CAP bytes. */
ww_action ww_handle_command(const char *line, char response[WW_RESPONSE_CAP]);

#endif
