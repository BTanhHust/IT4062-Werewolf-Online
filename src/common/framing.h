#ifndef WW_FRAMING_H
#define WW_FRAMING_H

#include <stddef.h>

/* Maximum number of payload bytes excluding CR/LF. */
#define WW_MAX_LINE 1024u

typedef struct {
    char buffer[WW_MAX_LINE + 2u];
    size_t used;
} ww_framer;

/* Return nonzero from a callback to stop processing this chunk. */
typedef int (*ww_on_line)(void *context, const char *line);

typedef enum {
    WW_FRAME_OK = 0,
    WW_FRAME_STOP = 1,
    WW_FRAME_INVALID = -1
} ww_frame_result;

void ww_framer_init(ww_framer *framer);
ww_frame_result ww_framer_feed(ww_framer *framer, const void *bytes,
                               size_t length, ww_on_line on_line, void *context);

#endif
