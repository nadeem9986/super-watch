/* ANCS answers with exactly the attributes the request asked for, in order.
 * ble_phone.c requests app(0), title(1) and message(3); ancs_parser.h expects
 * 0,1,3 and drops the command at the first id it did not ask for. When the
 * request left the title out, the phone answered app then message, the parser
 * read attribute 3 where it expected the title, and every notification was
 * dropped without a word on the screen.
 */
#include "../src/ancs_parser.h"
#include <assert.h>
#include <stdio.h>

/* the attribute ids ble_phone.c asks for, in the order it asks for them */
static const uint8_t REQUESTED[] = {0, 1, 3};

static size_t build_response(uint8_t *out, const uint8_t *ids, size_t count, size_t width) {
    size_t at = 0;
    out[at++] = 0;                                             /* command 0: attributes */
    out[at++] = 0x78; out[at++] = 0x56; out[at++] = 0x34; out[at++] = 0x12; /* uid */
    for (size_t i = 0; i < count; ++i) {
        out[at++] = ids[i];
        out[at++] = (uint8_t)(width & 0xff);
        out[at++] = (uint8_t)(width >> 8);
        for (size_t c = 0; c < width; ++c) out[at++] = (uint8_t)('a' + i);
    }
    return at;
}

int main(void) {
    uint8_t frame[64];
    AncsParser p;

    /* the request the watch makes: app, title, message */
    size_t n = build_response(frame, REQUESTED, sizeof(REQUESTED), 4);
    ancs_parser_begin(&p, 0x12345678, 0, 0);
    ancs_parser_feed(&p, frame, n);
    assert(p.valid);
    assert(!strcmp(p.value.app, "aaaa"));
    assert(!strcmp(p.value.title, "bbbb"));
    assert(!strcmp(p.value.message, "cccc"));

    /* the same phone answering a request that left the title out */
    const uint8_t short_request[] = {0, 3};
    n = build_response(frame, short_request, 2, 4);
    ancs_parser_begin(&p, 0x12345678, 0, 0);
    ancs_parser_feed(&p, frame, n);
    assert(!p.valid && !p.active);

    /* out of order is refused too, so the request and the parser must agree */
    const uint8_t reordered[] = {0, 3, 1};
    n = build_response(frame, reordered, 3, 4);
    ancs_parser_begin(&p, 0x12345678, 0, 0);
    ancs_parser_feed(&p, frame, n);
    assert(!p.valid);

    puts("ANCS request: app/title/message parse, a title-less request is dropped, out of order is refused PASS");
    return 0;
}
