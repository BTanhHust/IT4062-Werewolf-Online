#include "framing.h"

void ww_framer_init(ww_framer *framer)
{
    framer->used = 0;
}

ww_frame_result ww_framer_feed(ww_framer *framer, const void *bytes,
                               size_t length, ww_on_line on_line, void *context)
{
    const unsigned char *input = bytes;
    for (size_t i = 0; i < length; ++i) {
        unsigned char ch = input[i];
        if (ch == '\n') {
            size_t payload = framer->used;
            if (payload > 0 && framer->buffer[payload - 1] == '\r') {
                --payload;
            }
            framer->buffer[payload] = '\0';
            framer->used = 0;
            if (on_line(context, framer->buffer) != 0) {
                return WW_FRAME_STOP;
            }
            continue;
        }
        /* Reject embedded control characters, NUL, DEL, and malformed CRLF. */
        if ((ch < 32 && ch != '\r' && ch != '\t') || ch == 127 ||
            (framer->used > 0 && framer->buffer[framer->used - 1] == '\r') ||
            framer->used >= WW_MAX_LINE + 1u ||
            (framer->used == WW_MAX_LINE && ch != '\r')) {
            framer->used = 0;
            return WW_FRAME_INVALID;
        }
        framer->buffer[framer->used++] = (char)ch;
    }
    return WW_FRAME_OK;
}
