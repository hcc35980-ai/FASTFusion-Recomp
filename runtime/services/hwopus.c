// hwopus: the Switch's Opus decoder service, answered by the host's libopus (FAST RMX streams its music and voices
// as Opus through nn::codec::HardwareOpusDecoder; Link's Awakening never opens this service).
// Manager: 0 OpenHardwareOpusDecoder({s32 sample rate, s32 channels}, u32 work size, transfer memory) -> decoder,
//          1 GetWorkBufferSize({s32 sample rate, s32 channels}) -> u32.
// Decoder: 0 DecodeInterleaved(in: {u32 BE size, u32 BE final range} + packet; out: s16 interleaved PCM)
//          -> u32 bytes consumed, u32 samples per channel; 4 the same with a u64 time after them (3.0.0 on).
#include <opus/opus.h>
#include <stdlib.h>
#include <string.h>

#include "../hle.h"
#include "../ipc.h"
#include "../rt.h"

#define R_OPUS_INVALID_INPUT (111u | (6u << 9))  // codec module: a packet libopus refused (logged)

typedef struct {
    OpusDecoder *dec;
    int channels;
} OpusState;

static uint32_t be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }

static void decoder_close(Service *s) {
    OpusState *o = s->state;
    if (o) opus_decoder_destroy(o->dec);
    free(o);
    s->state = NULL;
}

static void decode(OpusState *o, IpcReq *req, IpcResp *resp, bool with_time) {
    IpcBuf *in = in_buf(req, 0), *out = out_buf(req, 0);
    if (!in || !out || in->size < 8) { resp->result = R_OPUS_INVALID_INPUT; return; }
    const uint8_t *ip = (const uint8_t *)(uintptr_t)in->addr;
    uint32_t size = be32(ip);
    if (size > in->size - 8) { resp->result = R_OPUS_INVALID_INPUT; return; }
    int max_frames = (int)(out->size / (2u * (uint32_t)o->channels));
    int n = opus_decode(o->dec, ip + 8, (opus_int32)size, (opus_int16 *)(uintptr_t)out->addr, max_frames, 0);
    if (n < 0) {
        static int logged;
        if (logged++ < 5) LOG("[hwopus] opus_decode: %s (packet %u bytes)\n", opus_strerror(n), size);
        resp->result = R_OPUS_INVALID_INPUT;
        return;
    }
    OUT(uint32_t, 0) = 8 + size;
    OUT(uint32_t, 4) = (uint32_t)n;
    resp_size(resp, 8);
    if (with_time) {
        OUT(uint64_t, 8) = 0;
        resp_size(resp, 16);
    }
}

static void hw_opus_decoder(Service *s, IpcReq *req, IpcResp *resp) {
    OpusState *o = s->state;
    switch (req->cmd) {
    case 0: decode(o, req, resp, false); break;
    case 4: decode(o, req, resp, true); break;
    case 6: case 8:  // (6.0.0 / 7.0.0 on: with a 'reset the decoder first' flag; FAST Fusion uses 8)
        if (IN(uint8_t, 0)) opus_decoder_ctl(o->dec, OPUS_RESET_STATE);
        decode(o, req, resp, true);
        break;
    default: LOG("[hwopus] IHardwareOpusDecoder cmd %u (not implemented)\n", req->cmd);
    }
}

static bool valid(int32_t rate, int32_t ch) {
    return (rate == 8000 || rate == 12000 || rate == 16000 || rate == 24000 || rate == 48000) && (ch == 1 || ch == 2);
}

SERVICE("hwopus", hwopus) {
    (void)s;
    switch (req->cmd) {
    case 0: case 4: {  // (4: OpenHardwareOpusDecoderEx, 12.0.0 on - the same two fields, then flags)
        int32_t rate = IN(int32_t, 0), ch = IN(int32_t, 4);
        int err = OPUS_BAD_ARG;
        OpusDecoder *dec = valid(rate, ch) ? opus_decoder_create(rate, ch, &err) : NULL;
        if (!dec) {
            LOG("[hwopus] can't open a decoder for %d Hz, %d channels: %s\n", rate, ch, opus_strerror(err));
            resp->result = R_OPUS_INVALID_INPUT;
            break;
        }
        OpusState *o = calloc(1, sizeof *o);
        o->dec = dec;
        o->channels = ch;
        Service *d = service_new("IHardwareOpusDecoder", hw_opus_decoder, o);
        d->on_close = decoder_close;
        LOG("[hwopus] decoder %d Hz, %d channels\n", rate, ch);
        ipc_return_object(resp, d);
        break;
    }
    case 1: case 5: case 8: {  // (5 / 8: GetWorkBufferSizeEx / ExEx; the host decoder doesn't use the guest's work buffer: any size the SDK can allocate)
        int32_t ch = IN(int32_t, 4);
        OUT(uint32_t, 0) = 0x4000 + (uint32_t)opus_decoder_get_size(ch == 2 ? 2 : 1);
        resp_size(resp, 4);
        break;
    }
    default: LOG("[hwopus] cmd %u (not implemented)\n", req->cmd);
    }
}
