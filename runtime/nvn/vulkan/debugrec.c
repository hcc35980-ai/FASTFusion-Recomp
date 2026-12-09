// Debug mode (launcher: General > Debug, larecomp.ini debug_mode): the whole session recorded, for bug reports.
// Each session gets a folder <data>/debug/<date>_<time>/ with
//   session.mkv  the game image as shown, 1280x720 at 30 fps (H.264 by libx264, else FFmpeg's MPEG-4); Matroska, so
//                a session that ends in a crash still plays up to there
//   log.txt      the session's log (copied every 30 s and at the end; [debugrec] lines give the video time)
//   info.txt     this PC, the GPU and the settings file
//   dump_N/      a frame dump (every pass's image; the draws in log.txt) 0.6 s after a shader is drawn for the first
//                time mid-race, blended (a crash's fire and smoke, a first boost); up to 12 a session, 4 s apart, each a pause of a few seconds
// The capture never waits for the GPU: each 1/30 s the game image is scaled and copied into one of a few readback
// buffers in the frame's own submission (exec.c vk_capture_game_image), read once that submission is done, and handed
// to an encoder thread; with no free buffer or a full queue the frame is skipped (the video's timestamps stay real).
// For local testing only: the shipped FFmpeg has no encoders, and then this logs once and records nothing.
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/opt.h>
#include <libswscale/swscale.h>
#include <SDL3/SDL.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#ifdef _WIN32
#include <windows.h>
#endif

#include "../../paths.h"
#include "../../rt.h"
#include "../../settings.h"
#include "vk.h"
#include "record.h"

void vk_capture_game_image(TexBackend *b, VkImage img, VkImageView view, uint32_t w, uint32_t h, VkBuffer buf);
const char *vk_gpu_name(void);

enum { NSLOT = 6, NQ = 12 };
static int W = 1280, H = 720;  // (LARECOMP_DEBUGREC_SIZE=2560x1440: full size - pixel-sized shimmer shows)
static int FPS = 30;  // (LARECOMP_DEBUGREC_FPS=60: every frame - a flicker that alternates frames shows)
#define FRAME_BYTES ((size_t)W * H * 4)

typedef struct {
    VkImage img; VmaAllocation imem; VkImageView view;
    VkBuffer buf; VmaAllocation bmem; uint8_t *ptr;
    uint64_t seq, t_ns;
    bool busy, laid_out;
} Slot;

static Slot slots[NSLOT];
char g_debug_pass_dir[1024];
bool g_debugrec_on;  // (exec.c: call debugrec_note_fs)
static bool warm = true;  // outside a race (and its first 2 s): shaders seen are only noted
static uint64_t new_fs;   // a shader first drawn since the last present, mid-race

// exec.c, each change of fragment shader: the session's set of shaders (open addressing, 8192)
static uint64_t set[32768];
static int set_n;
// <data>/debug/known_effects.bin: the keys every earlier debug session drew - an effect new to all of them counts,
// whenever in a race it is first drawn (the user's crashes came 2 s after GO)
static void known_path(char *out, size_t n) { snprintf(out, n, "%s/debug/known_effects.bin", rt_data_root()); }
static void set_add(uint64_t h) {
    uint32_t i = (uint32_t)(h ^ h >> 29) & 32767;
    for (int n = 0; n < 32768; n++, i = (i + 1) & 32767) {
        if (set[i] == h) return;
        if (!set[i]) { set[i] = h; set_n++; return; }
    }
}
static void known_load(void) {
    char p[1100];
    known_path(p, sizeof p);
    FILE *f = fopen(p, "rb");
    if (!f) return;
    uint64_t h;
    while (fread(&h, 8, 1, f) == 1 && set_n < 30000) if (h) set_add(h);
    fclose(f);
    LOG("[debugrec] %d effects known from earlier sessions\n", set_n);
}
static void known_save(void) {
    char p[1100];
    known_path(p, sizeof p);
    FILE *f = fopen(p, "wb");
    if (!f) return;
    for (int i = 0; i < 32768; i++) if (set[i]) fwrite(&set[i], 8, 1, f);
    fclose(f);
}
void debugrec_note_fs(uint64_t h) {
    if (set_n >= 30000) return;
    uint32_t i = (uint32_t)(h ^ h >> 29) & 32767;
    for (int n = 0; n < 32768; n++, i = (i + 1) & 32767) {
        if (set[i] == h) return;
        if (!set[i]) {
            set[i] = h, set_n++;
            if (!warm && !new_fs) new_fs = h;
            return;
        }
    }
}  // (exec.c: where a frame dump's pass images go; empty: build/)
static int state;  // 0 not started, 1 recording, -1 off (failed / not asked for)
static char dir[1024];
static uint64_t t0_ns, next_ns, captured, dropped;

// ---- the encoder thread's queue
static uint8_t *q_buf[NQ];
static uint64_t q_t[NQ];
static int q_head, q_n;
static bool q_stop;
static pthread_mutex_t q_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t q_cond = PTHREAD_COND_INITIALIZER;
static pthread_t enc_thread;

static AVFormatContext *fmt;
static AVCodecContext *enc;
static AVStream *vst;
static struct SwsContext *sws;
static AVFrame *yuv;
static AVPacket *pkt;
static uint64_t encoded;

static void write_packets(void) {
    while (avcodec_receive_packet(enc, pkt) == 0) {
        av_packet_rescale_ts(pkt, enc->time_base, vst->time_base);
        pkt->stream_index = vst->index;
        av_interleaved_write_frame(fmt, pkt);
    }
}

static bool encoder_open(void) {
    char path[1100];
    snprintf(path, sizeof path, "%s/session.mkv", dir);
    if (avformat_alloc_output_context2(&fmt, NULL, "matroska", path) < 0 || !fmt) return false;
    const char *names[] = {"libx264", "mpeg4"};
    for (int i = 0; i < 2 && !enc; i++) {
        const AVCodec *c = avcodec_find_encoder_by_name(names[i]);
        if (!c) continue;
        enc = avcodec_alloc_context3(c);
        enc->width = W, enc->height = H, enc->pix_fmt = AV_PIX_FMT_YUV420P;
        enc->time_base = (AVRational){1, 1000};  // (ms: frames carry their real times)
        enc->framerate = (AVRational){FPS, 1};
        enc->gop_size = FPS * 2;
        enc->thread_count = 4;
        if (fmt->oformat->flags & AVFMT_GLOBALHEADER) enc->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;
        if (i == 0) {
            av_opt_set(enc->priv_data, "preset", "veryfast", 0);
            av_opt_set(enc->priv_data, "crf", "20", 0);
        } else {
            enc->flags |= AV_CODEC_FLAG_QSCALE;
            enc->global_quality = FF_QP2LAMBDA * 3;
        }
        if (avcodec_open2(enc, c, NULL) < 0) { avcodec_free_context(&enc); continue; }
        LOG("[debugrec] encoder %s\n", names[i]);
    }
    if (!enc) { LOG("[debugrec] no video encoder in this FFmpeg: the session is not recorded (log and info only)\n"); return false; }
    vst = avformat_new_stream(fmt, NULL);
    vst->time_base = (AVRational){1, 1000};
    avcodec_parameters_from_context(vst->codecpar, enc);
    if (avio_open(&fmt->pb, path, AVIO_FLAG_WRITE) < 0 || avformat_write_header(fmt, NULL) < 0) {
        LOG("[debugrec] cannot write %s\n", path);
        return false;
    }
    sws = sws_getContext(W, H, AV_PIX_FMT_RGBA, W, H, AV_PIX_FMT_YUV420P, SWS_BILINEAR, NULL, NULL, NULL);
    yuv = av_frame_alloc();
    yuv->format = AV_PIX_FMT_YUV420P, yuv->width = W, yuv->height = H;
    av_frame_get_buffer(yuv, 0);
    pkt = av_packet_alloc();
    return sws && yuv && pkt;
}

static void *encoder_run(void *arg) {
    (void)arg;
    bool ok = encoder_open();
    uint8_t *frame = malloc(FRAME_BYTES);
    uint64_t last_pts = 0;
    for (;;) {
        pthread_mutex_lock(&q_lock);
        while (!q_n && !q_stop) pthread_cond_wait(&q_cond, &q_lock);
        if (!q_n && q_stop) { pthread_mutex_unlock(&q_lock); break; }
        uint8_t *b = q_buf[q_head];
        uint64_t t = q_t[q_head];
        memcpy(frame, b, FRAME_BYTES);
        q_head = (q_head + 1) % NQ, q_n--;
        pthread_mutex_unlock(&q_lock);
        if (!ok) continue;
        uint64_t pts = (t - t0_ns) / 1000000ull;
        if (encoded && pts <= last_pts) pts = last_pts + 1;  // (strictly increasing)
        last_pts = pts;
        av_frame_make_writable(yuv);
        const uint8_t *src[1] = {frame};
        int stride[1] = {W * 4};
        sws_scale(sws, src, stride, 0, H, yuv->data, yuv->linesize);
        yuv->pts = (int64_t)pts;
        if (avcodec_send_frame(enc, yuv) == 0) write_packets();
        encoded++;
    }
    if (ok) {
        avcodec_send_frame(enc, NULL);
        write_packets();
        av_write_trailer(fmt);
        avio_closep(&fmt->pb);
    }
    free(frame);
    return NULL;
}

// ---- the session folder
static void copy_file(const char *from, const char *to) {
    FILE *a = fopen(from, "rb");
    if (!a) return;
    FILE *b = fopen(to, "wb");
    if (b) {
        char buf[65536];
        size_t n;
        while ((n = fread(buf, 1, sizeof buf, a)) > 0) fwrite(buf, 1, n, b);
        fclose(b);
    }
    fclose(a);
}

// The file the log goes to (stderr): a file the launch redirected it to, or the GUI launch's lasrecomp-backup-*.log
static bool log_path(char *out, size_t n) {
#ifdef _WIN32
    HANDLE h = GetStdHandle(STD_ERROR_HANDLE);
    if (!h || h == INVALID_HANDLE_VALUE || GetFileType(h) != FILE_TYPE_DISK) return false;
    DWORD k = GetFinalPathNameByHandleA(h, out, (DWORD)n, FILE_NAME_NORMALIZED);
    if (!k || k >= n) return false;
    if (!strncmp(out, "\\\\?\\", 4)) memmove(out, out + 4, strlen(out + 4) + 1);
    return true;
#else
    (void)out, (void)n;
    return false;
#endif
}

static void copy_log(void) {
    char from[1024], to[1100];
    if (!log_path(from, sizeof from)) return;
    snprintf(to, sizeof to, "%s/log.txt", dir);
    copy_file(from, to);
}

static void write_info(void) {
    char p[1100];
    snprintf(p, sizeof p, "%s/info.txt", dir);
    FILE *f = fopen(p, "w");
    if (!f) return;
    time_t now = time(NULL);
    fprintf(f, "FAST Fusion Recomp debug session\nstarted: %s", ctime(&now));
    fprintf(f, "GPU: %s\nCPU threads: %d, RAM: %d MB\n", vk_gpu_name(), SDL_GetNumLogicalCPUCores(), SDL_GetSystemRAM());
    fprintf(f, "video: %dx%d, %d fps, timestamps from the session start\n", W, H, FPS);
    char lp[1024];
    if (log_path(lp, sizeof lp)) fprintf(f, "log: %s\n", lp);
    fprintf(f, "\n---- settings (larecomp.ini) ----\n");
    FILE *s = fopen(getenv("LARECOMP_SETTINGS") ? getenv("LARECOMP_SETTINGS") : "larecomp.ini", "r");
    if (s) {
        char line[512];
        while (fgets(line, sizeof line, s)) fputs(line, f);
        fclose(s);
    }
    fclose(f);
}

static void debugrec_finish(void) {
    if (state != 1) return;
    state = -1;
    g_debugrec_on = false;
    known_save();
    pthread_mutex_lock(&q_lock);
    q_stop = true;
    pthread_cond_signal(&q_cond);
    pthread_mutex_unlock(&q_lock);
    pthread_join(enc_thread, NULL);
    LOG("[debugrec] session ended: %llu frames recorded, %llu skipped -> %s\n", (unsigned long long)encoded,
        (unsigned long long)dropped, dir);
    copy_log();
}

static bool start(void) {
    char base[1024];
    snprintf(base, sizeof base, "%s/debug", rt_data_root());
    mkdir(base, 0755);
    time_t now = time(NULL);
    struct tm tm;
#ifdef _WIN32
    localtime_s(&tm, &now);
#else
    localtime_r(&now, &tm);
#endif
    snprintf(dir, sizeof dir, "%s/%04d-%02d-%02d_%02d-%02d-%02d", base, tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday,
             tm.tm_hour, tm.tm_min, tm.tm_sec);
    if (mkdir(dir, 0755) != 0) { LOG("[debugrec] cannot make %s\n", dir); return false; }
    {
        const char *e = getenv("LARECOMP_DEBUGREC_SIZE");
        int w, h;
        if (e && sscanf(e, "%dx%d", &w, &h) == 2 && w >= 320 && h >= 180 && w <= 7680 && h <= 4320) W = w & ~1, H = h & ~1;
    }
    for (int i = 0; i < NSLOT; i++) {
        Slot *s = &slots[i];
        VkImageCreateInfo ci = {.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO, .imageType = VK_IMAGE_TYPE_2D, .format = VK_FORMAT_R8G8B8A8_UNORM,
                                .extent = {W, H, 1}, .mipLevels = 1, .arrayLayers = 1, .samples = VK_SAMPLE_COUNT_1_BIT,
                                .tiling = VK_IMAGE_TILING_OPTIMAL, .usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT};
        VmaAllocationCreateInfo ai = {.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE};
        if (vmaCreateImage(g_vk.vma, &ci, &ai, &s->img, &s->imem, NULL) != VK_SUCCESS) return false;
        VkImageViewCreateInfo vci = {.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO, .image = s->img, .viewType = VK_IMAGE_VIEW_TYPE_2D,
                                     .format = VK_FORMAT_R8G8B8A8_UNORM, .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1}};
        if (vkCreateImageView(g_vk.dev, &vci, NULL, &s->view) != VK_SUCCESS) return false;
        VkBufferCreateInfo bi = {.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .size = FRAME_BYTES, .usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT};
        VmaAllocationCreateInfo bai = {.usage = VMA_MEMORY_USAGE_AUTO_PREFER_HOST,
                                       .flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_RANDOM_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT};
        VmaAllocationInfo info;
        if (vmaCreateBuffer(g_vk.vma, &bi, &bai, &s->buf, &s->bmem, &info) != VK_SUCCESS) return false;
        s->ptr = info.pMappedData;
    }
    for (int i = 0; i < NQ; i++) q_buf[i] = malloc(FRAME_BYTES);
    { const char *e = getenv("LARECOMP_DEBUGREC_FPS"); if (e && atoi(e) >= 10 && atoi(e) <= 120) FPS = atoi(e); }
    known_load();
    write_info();
    t0_ns = SDL_GetTicksNS();
    if (pthread_create(&enc_thread, NULL, encoder_run, NULL) != 0) return false;
    atexit(debugrec_finish);
    LOG("[debugrec] recording the session to %s (video time 0 = log t=%.1f)\n", dir, t0_ns / 1e9);
    return true;
}

// The render thread's present (device.c backend_present_now), the frame's work submitted: `b` is the game image.
void debugrec_frame(TexBackend *b) {
    if (state < 0) return;
    if (!state) {
        // (LARECOMP_DEBUGREC=1 / 0: on / off whatever the setting says - test runs)
        const char *e = getenv("LARECOMP_DEBUGREC");
        if (e ? atoi(e) == 0 : !g_settings.debug_mode) { state = -1; return; }
        state = start() ? 1 : -1;
        g_debugrec_on = state > 0;
        if (state < 0) return;
    }
    uint64_t now = SDL_GetTicksNS(), done = vk_completed_seq();
    // finished copies -> the encoder (oldest first)
    for (;;) {
        Slot *o = NULL;
        for (int i = 0; i < NSLOT; i++)
            if (slots[i].busy && slots[i].seq <= done && (!o || slots[i].t_ns < o->t_ns)) o = &slots[i];
        if (!o) break;
        o->busy = false;
        pthread_mutex_lock(&q_lock);
        if (q_n < NQ) {
            int at = (q_head + q_n) % NQ;
            memcpy(q_buf[at], o->ptr, FRAME_BYTES);
            q_t[at] = o->t_ns;
            q_n++;
            pthread_cond_signal(&q_cond);
        } else dropped++;
        pthread_mutex_unlock(&q_lock);
    }
    static uint64_t log_next, copy_next;
    if (now >= log_next) {
        uint64_t s = (now - t0_ns) / 1000000000ull;
        LOG("[debugrec] video %02llu:%02llu\n", (unsigned long long)(s / 60), (unsigned long long)(s % 60));
        log_next = now + 10000000000ull;
    }
    if (now >= copy_next) { if (copy_next) copy_log(), known_save(); copy_next = now + 30000000000ull; }
    {   // a crash: a fragment shader drawn for the first time in the session, in a race that has run 25 s (the
        // explosion's fire and smoke, a first boost...) -> a frame dump 0.6 s later, so the effect has built up.
        // (The race HUD going away was no sign: during a crash the HUD atlas is still sampled.)
        extern uint64_t g_fast_race_ms[3];
        extern volatile int g_debug_frame_request;
        static uint64_t hud_since, dump_at, last_dump;
        static int ndump;
        uint64_t ms = SDL_GetTicks();
        bool race = g_fast_race_ms[0] && ms - g_fast_race_ms[0] < 1000;
        if (!race) hud_since = 0;
        else if (!hud_since) hud_since = ms;
        warm = !(race && ms - hud_since > 2000);  // (effects known from earlier sessions never count: known_effects.bin)
        if (new_fs && !warm && !dump_at && ndump < 8 && (!last_dump || ms - last_dump > 1500)) {
            ndump++;
            snprintf(g_debug_pass_dir, sizeof g_debug_pass_dir, "%s/dump_%d", dir, ndump);
            mkdir(g_debug_pass_dir, 0755);
            uint64_t v = (now - t0_ns) / 1000000000ull;
            LOG("[debugrec] new shader %016llx at video %02llu:%02llu: frame dump %d in 0.6 s -> %s\n", (unsigned long long)new_fs,
                (unsigned long long)(v / 60), (unsigned long long)(v % 60), ndump, g_debug_pass_dir);
            dump_at = ms + 600, last_dump = ms;
        }
        new_fs = 0;
        if (dump_at && ms >= dump_at) { g_debug_frame_request = 1; dump_at = 0; }
    }
    if (now < next_ns || !b) return;
    Slot *s = NULL;
    for (int i = 0; i < NSLOT && !s; i++) if (!slots[i].busy) s = &slots[i];
    if (!s) { dropped++; return; }
    next_ns = (next_ns && now - next_ns < 100000000ull ? next_ns : now) + 1000000000ull / FPS;
    if (!s->laid_out) { vk_image_init_layout(vk_cmd(), s->img, VK_IMAGE_ASPECT_COLOR_BIT); s->laid_out = true; }
    vk_capture_game_image(b, s->img, s->view, W, H, s->buf);
    s->seq = vk_pending_seq();
    s->t_ns = now;
    s->busy = true;
    captured++;
}

// backend_quit: the recording closed before the device goes
void debugrec_quit(void) { debugrec_finish(); }
