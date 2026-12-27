/* The parser writes into fixed fields: app 49, title 73, message 181 bytes, and the
 * page shows whatever arrives. A notification longer than those used to be the one
 * case nothing tested, so a change to the copy loop could shorten what a long
 * message shows without any test noticing. This pins the boundary: the field is
 * filled to capacity - 1 and closed with a NUL, the parser still reports the
 * notification as valid, and the next notification still parses.
 */
#include "../src/ancs_parser.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static size_t build(uint8_t *out, const char *app, size_t appLen, const char *title, size_t titleLen, const char *msg, size_t msgLen) {
    size_t at = 0;
    out[at++] = 0;
    out[at++] = 0x78; out[at++] = 0x56; out[at++] = 0x34; out[at++] = 0x12;
    const char *parts[3] = {app, title, msg};
    size_t lens[3] = {appLen, titleLen, msgLen};
    const uint8_t ids[3] = {0, 1, 3};
    for (int i = 0; i < 3; ++i) {
        out[at++] = ids[i];
        out[at++] = (uint8_t)(lens[i] & 0xff);
        out[at++] = (uint8_t)(lens[i] >> 8);
        memcpy(out + at, parts[i], lens[i]);
        at += lens[i];
    }
    return at;
}

int main(void) {
    static uint8_t frame[5 + 3 + 300 + 3 + 300 + 3 + 400];
    static char big[400];
    memset(big, 'x', sizeof(big));

    AncsParser p;
    ancs_parser_begin(&p, 0x12345678, 0, 4);
    size_t n = build(frame, big, 200, big, 200, big, 300);
    ancs_parser_feed(&p, frame, n);
    assert(p.valid && !p.active);
    assert(strlen(p.value.app) == sizeof(p.value.app) - 1);
    assert(strlen(p.value.title) == sizeof(p.value.title) - 1);
    assert(strlen(p.value.message) == sizeof(p.value.message) - 1);
    assert(p.value.category == 4);

    /* A short one still parses after the long one, unchanged. */
    ancs_parser_begin(&p, 0x12345678, 1, 1);
    n = build(frame, "Mail", 4, "Now", 3, "Hi", 2);
    ancs_parser_feed(&p, frame, n);
    assert(p.valid && !strcmp(p.value.app, "Mail") && !strcmp(p.value.title, "Now") && !strcmp(p.value.message, "Hi"));
    assert(p.value.flags == 1);

    puts("ANCS parser: app/title/message fill to capacity and close, the next one still parses PASS");
    return 0;
}
