#ifndef NP_CE_PAGES_H
#define NP_CE_PAGES_H
#include <fileioc.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

/* Call again after any archive changes or garbage collection.
   Use one instance per game. Avoid persisting pointers into flash. */
typedef struct {
    const uint8_t *page[99];
    uint32_t bytes;
} CePages;

static inline bool ce_mount(CePages *p, const char prefix[2], uint32_t bytes) {
    p->bytes = 0;
    if (bytes < 8 || bytes > 99UL * 60000UL) return false;
    char name[] = "XXDAT00";
    name[0] = prefix[0]; name[1] = prefix[1];
    uint32_t left = bytes;
    for (unsigned i = 0; left; ++i) {
        name[5] = '0' + i / 10;
        name[6] = '0' + i % 10;
        uint8_t h = ti_Open(name, "r");
        if (!h) return false;
        unsigned n = left > 60000UL ? 60000 : (unsigned)left;
        p->page[i] = ti_IsArchived(h) && ti_GetSize(h) == n ? ti_GetDataPtr(h) : NULL;
        ti_Close(h);
        if (!p->page[i]) return false;
        left -= n;
    }
    if (memcmp(p->page[0], prefix[0]=='U' ? "UTD1" : "HKNW", 4)) return false;
    p->bytes = bytes;
    return true;
}

static inline bool ce_read(const CePages *p, uint32_t off, void *dst, size_t len) {
    if (!p->bytes || off > p->bytes || len > p->bytes - off) return false;
    uint8_t *out = dst;
    while (len) {
        unsigned pos = off % 60000UL;
        size_t n = 60000 - pos;
        if (n > len) n = len;
        memcpy(out, p->page[off / 60000UL] + pos, n);
        out += n; off += n; len -= n;
    }
    return true;
}
#endif
