// FAST RMX: zlib, which the game links from its own subsdk1 module, answered by the host's zlib.
// The guest z_stream is the AArch64 LP64 layout (uLong is 64-bit); Windows is LLP64 (uLong is 32-bit), so the
// fields are copied to and from a host z_stream around each call instead of passing the pointer through. The host
// stream lives in the guest stream's `state` slot, which zlib keeps private to the library.
#include <stdlib.h>
#include <string.h>
#include <zlib.h>

#include "../hle.h"

typedef struct {
    uint64_t next_in;
    uint32_t avail_in, _pad0;
    uint64_t total_in;
    uint64_t next_out;
    uint32_t avail_out, _pad1;
    uint64_t total_out;
    uint64_t msg;
    uint64_t state;
    uint64_t zalloc, zfree, opaque;  // guest allocator: unused, the host stream allocates with the host's
    int32_t data_type;
    uint32_t _pad2;
    uint64_t adler;
    uint64_t reserved;
} GuestZStream;
_Static_assert(sizeof(GuestZStream) == 0x70, "AArch64 z_stream is 0x70 bytes");

static GuestZStream *gz(Cpu *c) { return (GuestZStream *)(uintptr_t)c->x[0]; }

static z_stream *host_new(GuestZStream *g) {
    z_stream *h = calloc(1, sizeof *h);
    g->state = (uint64_t)(uintptr_t)h;
    g->msg = 0;
    g->total_in = g->total_out = 0;
    return h;
}

static void to_host(GuestZStream *g, z_stream *h) {
    h->next_in = (Bytef *)(uintptr_t)g->next_in;
    h->avail_in = g->avail_in;
    h->next_out = (Bytef *)(uintptr_t)g->next_out;
    h->avail_out = g->avail_out;
}

// (totals are counted on the guest side: the host's are 32-bit here)
static void to_guest(GuestZStream *g, z_stream *h) {
    g->total_in += (uint64_t)((uintptr_t)h->next_in - (uintptr_t)g->next_in);
    g->total_out += (uint64_t)((uintptr_t)h->next_out - (uintptr_t)g->next_out);
    g->next_in = (uint64_t)(uintptr_t)h->next_in;
    g->avail_in = h->avail_in;
    g->next_out = (uint64_t)(uintptr_t)h->next_out;
    g->avail_out = h->avail_out;
    g->msg = (uint64_t)(uintptr_t)h->msg;
    g->data_type = h->data_type;
    g->adler = h->adler;
}

static void host_free(GuestZStream *g) {
    free((void *)(uintptr_t)g->state);
    g->state = 0;
}

// int inflateInit_(z_streamp, const char *version, int stream_size)
HLE_FUNC("inflateInit_", z_inflate_init) {
    GuestZStream *g = gz(c);
    z_stream *h = host_new(g);
    to_host(g, h);
    int r = inflateInit(h);
    to_guest(g, h);
    if (r != Z_OK) host_free(g);
    c->x[0] = (uint64_t)(int64_t)r;
}

HLE_FUNC("inflate", z_inflate) {
    GuestZStream *g = gz(c);
    z_stream *h = (z_stream *)(uintptr_t)g->state;
    if (!h) { c->x[0] = (uint64_t)(int64_t)Z_STREAM_ERROR; return; }
    to_host(g, h);
    int r = inflate(h, (int)c->x[1]);
    to_guest(g, h);
    c->x[0] = (uint64_t)(int64_t)r;
}

HLE_FUNC("inflateEnd", z_inflate_end) {
    GuestZStream *g = gz(c);
    z_stream *h = (z_stream *)(uintptr_t)g->state;
    int r = h ? inflateEnd(h) : Z_STREAM_ERROR;
    host_free(g);
    c->x[0] = (uint64_t)(int64_t)r;
}

// int deflateInit2_(z_streamp, int level, int method, int windowBits, int memLevel, int strategy,
//                   const char *version, int stream_size)
HLE_FUNC("deflateInit2_", z_deflate_init2) {
    GuestZStream *g = gz(c);
    z_stream *h = host_new(g);
    to_host(g, h);
    int r = deflateInit2(h, (int)c->x[1], (int)c->x[2], (int)c->x[3], (int)c->x[4], (int)c->x[5]);
    to_guest(g, h);
    if (r != Z_OK) host_free(g);
    c->x[0] = (uint64_t)(int64_t)r;
}

HLE_FUNC("deflate", z_deflate) {
    GuestZStream *g = gz(c);
    z_stream *h = (z_stream *)(uintptr_t)g->state;
    if (!h) { c->x[0] = (uint64_t)(int64_t)Z_STREAM_ERROR; return; }
    to_host(g, h);
    int r = deflate(h, (int)c->x[1]);
    to_guest(g, h);
    c->x[0] = (uint64_t)(int64_t)r;
}

HLE_FUNC("deflateEnd", z_deflate_end) {
    GuestZStream *g = gz(c);
    z_stream *h = (z_stream *)(uintptr_t)g->state;
    int r = h ? deflateEnd(h) : Z_STREAM_ERROR;
    host_free(g);
    c->x[0] = (uint64_t)(int64_t)r;
}

// uLong deflateBound(z_streamp, uLong sourceLen)
HLE_FUNC("deflateBound", z_deflate_bound) {
    GuestZStream *g = gz(c);
    z_stream *h = (z_stream *)(uintptr_t)g->state;
    c->x[0] = h ? (uint64_t)deflateBound(h, (uLong)c->x[1]) : c->x[1] + (c->x[1] >> 12) + (c->x[1] >> 14) + 25;
}
