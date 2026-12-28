
extern "C" {
#include "libavformat/avformat.h"
#include "libavcodec/avcodec.h"
}
#include <psp2/kernel/threadmgr.h>
#include <psp2/kernel/processmgr.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdint.h>

extern "C" void Stage4Log(const char* fmt, ...);
extern "C" void R0VitaPath(const char* in, char* out, unsigned n);
extern "C" void R0LangPath(char* path, unsigned n);
extern "C" void R0MtDrainC(void);
extern "C" void R0MixSync(void);

namespace {

uint32_t PblHashStr(const char* s)
{
    uint32_t v = 0x811c9dc5u;
    for (; *s; ++s) { v ^= (uint32_t)(unsigned char)*s | 0x20u; v *= 0x01000193u; }
    return v;
}

struct Io { FILE* f; int64_t base, len, pos; };
int IoRead(void* op, uint8_t* buf, int size)
{
    Io* io = (Io*)op;
    const int64_t left = io->len - io->pos;
    if (left <= 0) return AVERROR_EOF;
    const int n = (int)(size < left ? size : left);
    fseek(io->f, (long)(io->base + io->pos), SEEK_SET);
    const size_t got = fread(buf, 1, (size_t)n, io->f);
    if (!got) return AVERROR_EOF;
    io->pos += (int64_t)got;
    return (int)got;
}
int64_t IoSeek(void* op, int64_t off, int whence)
{
    Io* io = (Io*)op;
    if (whence == AVSEEK_SIZE) return io->len;
    whence &= ~AVSEEK_FORCE;
    const int64_t p = whence == SEEK_SET ? off : whence == SEEK_CUR ? io->pos + off : whence == SEEK_END ? io->len + off : -1;
    if (p < 0 || p > io->len) return -1;
    io->pos = p;
    return p;
}

int s_preOld = -1;
const int kSlots = 14, kMissionSlots = 10, kFewSlots = 6;

struct Slot { uint8_t* mem; AVFrame* ref; uint8_t* y; uint8_t* u; uint8_t* v; double t; volatile int full; };

static int g_prepSoon = 0;

struct Player
{
    Io io;
    AVIOContext* avio;
    AVFormatContext* fmt;
    AVCodecContext* vcc;
    AVCodecContext* acc;
    AVPacket* pkt;
    AVFrame* fr;
    int vs, as;
    int w, h;
    double fps;
    Slot slot[kSlots];
    int head;
    int tail;

    int16_t* pcm;
    int pcmCap;
    volatile int pcmW, pcmR;
    int srcRate;
    double resPos;
    volatile long long played;
    volatile int run;
    volatile int decodeDone;
    SceUID thread;
    uint64_t t0;
    int shownFrames;
    int prevSlot;
    int nslots;
    volatile int started;
    int late;
    AVBufferPool* pool;
    size_t poolSize;
    uint64_t decUs, decMaxUs;
    int decN;

    int bg;
    volatile int preroll;
    int bgStarted, slowed;
    double base, lastT;
    int trimA, trimB;
};
Player* g_p = 0;
volatile int g_playing = 0;

Player* g_next = 0;
SceUID g_prepThread = -1;
volatile int g_prepState = 0;
int g_prepSlots = 0;
char g_prepPath[300], g_prepName[64];

void Unref(void* op, uint8_t* data) { av_free(data); }
AVBufferRef* PoolAlloc(void*, size_t n)
{
    uint8_t* d = (uint8_t*)av_malloc(n);
    if (!d) return 0;
    AVBufferRef* b = av_buffer_create(d, n, Unref, 0, 0);
    if (!b) av_free(d);
    return b;
}

int GetTightBuffer(AVCodecContext* c, AVFrame* f, int flags)
{
    Player* p = (Player*)c->opaque;
    if (c->codec_type != AVMEDIA_TYPE_VIDEO || f->format != AV_PIX_FMT_YUV420P || (f->width & 15) || f->width != p->w || f->height != p->h)
        return avcodec_default_get_buffer2(c, f, flags);
    const size_t W = (size_t)f->width, H = (size_t)((f->height + 31) & ~31), ysz = W * H, csz = ysz / 4, need = ysz + 2 * csz + 64;
    if (!p->pool) { p->pool = av_buffer_pool_init2(need, 0, PoolAlloc, 0); p->poolSize = need; }
    if (!p->pool || p->poolSize != need) return avcodec_default_get_buffer2(c, f, flags);
    AVBufferRef* b = av_buffer_pool_get(p->pool);
    if (!b) return AVERROR(ENOMEM);
    f->buf[0] = b;
    f->data[0] = b->data; f->data[1] = b->data + ysz; f->data[2] = b->data + ysz + csz;
    f->linesize[0] = (int)W; f->linesize[1] = f->linesize[2] = (int)(W / 2);
    f->extended_data = f->data;
    return 0;
}

double Clock(Player* p)
{
    if (p->bg) return p->lastT;
    if (!p->started) return 0.0;
    if (p->as >= 0 && p->srcRate > 0) return (double)p->played / (double)p->srcRate;
    return (double)(sceKernelGetProcessTimeWide() - p->t0) / 1e6;
}

void PushAudio(Player* p, const AVFrame* f)
{
    const int n = f->nb_samples, ch = f->ch_layout.nb_channels;
    for (int i = 0; i < n; ++i)
    {
        float l, r;
        if (f->format == AV_SAMPLE_FMT_FLTP) { l = ((const float*)f->data[0])[i]; r = ch > 1 ? ((const float*)f->data[1])[i] : l; }
        else if (f->format == AV_SAMPLE_FMT_FLT) { l = ((const float*)f->data[0])[i * ch]; r = ch > 1 ? ((const float*)f->data[0])[i * ch + 1] : l; }
        else if (f->format == AV_SAMPLE_FMT_S16P) { l = ((const int16_t*)f->data[0])[i] / 32768.0f; r = ch > 1 ? ((const int16_t*)f->data[1])[i] / 32768.0f : l; }
        else { l = ((const int16_t*)f->data[0])[i * ch] / 32768.0f; r = ch > 1 ? ((const int16_t*)f->data[0])[i * ch + 1] / 32768.0f : l; }
        while (p->run && ((p->pcmW + 1) % p->pcmCap) == __atomic_load_n(&p->pcmR, __ATOMIC_ACQUIRE)) sceKernelDelayThread(2000);
        if (!p->run) return;
        int li = (int)(l * 32767.0f), ri = (int)(r * 32767.0f);
        if (li > 32767) li = 32767; if (li < -32768) li = -32768;
        if (ri > 32767) ri = 32767; if (ri < -32768) ri = -32768;
        p->pcm[p->pcmW * 2] = (int16_t)li;
        p->pcm[p->pcmW * 2 + 1] = (int16_t)ri;
        __atomic_store_n(&p->pcmW, (p->pcmW + 1) % p->pcmCap, __ATOMIC_RELEASE);
    }
}

void PushVideo(Player* p, AVFrame* f, double t)
{
    while (p->run && __atomic_load_n(&p->slot[p->head].full, __ATOMIC_ACQUIRE)) sceKernelDelayThread(2000);
    if (!p->run) return;
    Slot& s = p->slot[p->head];
    const int W = p->w, H = p->h;
    if (s.ref)
    {
        av_frame_unref(s.ref);
        if (f->linesize[0] == W && f->linesize[1] == W / 2 && f->linesize[2] == W / 2)
        {
            av_frame_move_ref(s.ref, f);
            s.y = s.ref->data[0]; s.u = s.ref->data[1]; s.v = s.ref->data[2];
            s.t = t;
            __atomic_store_n(&s.full, 1, __ATOMIC_RELEASE);
            p->head = (p->head + 1) % p->nslots;
            return;
        }
    }
    if (!s.mem)
    {
        s.mem = (uint8_t*)malloc((size_t)W * H * 3 / 2);
        if (!s.mem) return;
    }
    s.y = s.mem; s.u = s.y + (size_t)W * H; s.v = s.u + (size_t)W * H / 4;
    for (int y = 0; y < H; ++y) memcpy(s.y + (size_t)y * W, f->data[0] + (size_t)y * f->linesize[0], (size_t)W);
    for (int y = 0; y < H / 2; ++y)
    {
        memcpy(s.u + (size_t)y * (W / 2), f->data[1] + (size_t)y * f->linesize[1], (size_t)(W / 2));
        memcpy(s.v + (size_t)y * (W / 2), f->data[2] + (size_t)y * f->linesize[2], (size_t)(W / 2));
    }
    s.t = t;
    __atomic_store_n(&s.full, 1, __ATOMIC_RELEASE);
    p->head = (p->head + 1) % p->nslots;
}

void SetTrim(Player* p, uint32_t clip)
{
    static const struct { uint32_t clip; int a, b; } kTrim[] = {
        { 0xb4a21ed9u, 37, 1299 }, { 0x3d379d5fu, 32, 1049 },
        { 0x3bc33baau, 37, 1102 }, { 0x72e4c431u, 35, 1041 },
    };
    for (const auto& k : kTrim)
        if (k.clip == clip) { p->trimA = k.a; p->trimB = k.b; }
}

int DecodeThread(SceSize, void* argp)
{
    Player* p = *(Player**)argp;
    long vframes = 0;
    bool ended = false;
    const uint64_t t00 = sceKernelGetProcessTimeWide();
    while (p->run && !ended)
    {
        if (av_read_frame(p->fmt, p->pkt) < 0) break;
        if (p->pkt->stream_index == p->vs)
        {
            const uint64_t t0 = sceKernelGetProcessTimeWide();
            const int sent = avcodec_send_packet(p->vcc, p->pkt);
            const uint64_t us = sceKernelGetProcessTimeWide() - t0;
            p->decUs += us; ++p->decN;
            if (us > p->decMaxUs) p->decMaxUs = us;
            if (sent == 0)
                while (p->run && avcodec_receive_frame(p->vcc, p->fr) == 0)
                    if (p->fr->width == p->w && p->fr->height == p->h)
                    {
                        const long n = vframes++;
                        if (p->trimB && n > p->trimB) { ended = true; break; }
                        if (n < p->trimA)
                        {
                            if (__atomic_load_n(&p->preroll, __ATOMIC_ACQUIRE)) sceKernelDelayThread(15000);
                            continue;
                        }
                        PushVideo(p, p->fr, (double)n / p->fps);

                        for (int i = 0; i < (__atomic_load_n(&g_prepSoon, __ATOMIC_ACQUIRE) ? 3 : 15) && p->run && __atomic_load_n(&p->preroll, __ATOMIC_ACQUIRE); ++i) sceKernelDelayThread(10000);
                    }
        }
        else if (p->pkt->stream_index == p->as && p->acc)
        {
            if (avcodec_send_packet(p->acc, p->pkt) == 0)
                while (p->run && avcodec_receive_frame(p->acc, p->fr) == 0) PushAudio(p, p->fr);
        }
        av_packet_unref(p->pkt);
    }
    Stage4Log("IGMOVIE decode done: %ld video frames, decode avg %.1f ms max %.1f ms, %.1f ms per picture in all", vframes,
              p->decN ? (double)p->decUs / p->decN / 1000.0 : 0.0, (double)p->decMaxUs / 1000.0,
              vframes ? (double)(sceKernelGetProcessTimeWide() - t00) / vframes / 1000.0 : 0.0);
    __atomic_store_n(&p->decodeDone, 1, __ATOMIC_RELEASE);
    return 0;
}

void FreePlayer(Player* p)
{
    if (!p) return;
    for (int i = 0; i < kSlots; ++i) if (p->slot[i].ref) av_frame_free(&p->slot[i].ref);
    if (p->fr) av_frame_free(&p->fr);
    if (p->pkt) av_packet_free(&p->pkt);
    if (p->vcc) avcodec_free_context(&p->vcc);
    if (p->acc) avcodec_free_context(&p->acc);
    if (p->fmt) avformat_close_input(&p->fmt);
    if (p->avio) { av_freep(&p->avio->buffer); avio_context_free(&p->avio); }
    if (p->io.f) fclose(p->io.f);
    for (int i = 0; i < kSlots; ++i) free(p->slot[i].mem);
    if (p->pool) av_buffer_pool_uninit(&p->pool);
    free(p->pcm);
    free(p);
}

}

static int g_igOn = 1;
extern "C" int R0IgMovieOn(void) { return g_igOn; }
extern "C" void R0SetIgMovie(int on) { g_igOn = on; }
extern "C" int R0MovieIsPlaying(void) { return g_playing; }
extern "C" float R0MovieTime(void) { return g_p && g_playing ? (float)Clock(g_p) : -1.0f; }

extern "C" int R0MovieShown(void) { return g_p ? g_p->shownFrames : 0; }

static void StopPlayer(Player* p)
{
    p->run = 0;
    if (p->thread >= 0) { sceKernelWaitThreadEnd(p->thread, 0, 0); sceKernelDeleteThread(p->thread); }
    Stage4Log("IGMOVIE closed (%d frames shown, %d skipped late, %d slowed, %d ahead)", p->shownFrames, p->late, p->slowed, p->nslots);
    FreePlayer(p);
}
static void PrepJoin()
{
    if (g_prepThread >= 0) { sceKernelWaitThreadEnd(g_prepThread, 0, 0); sceKernelDeleteThread(g_prepThread); g_prepThread = -1; }
}
static void PrepDiscard()
{
    PrepJoin();
    if (g_next) { StopPlayer(g_next); g_next = 0; }
    g_prepState = 0;
}

static int FitSlots(int w, int h, int want)
{
    void* room = malloc(8u << 20);
    void* t[kSlots + 3];
    int got = 0;
    while (room && got < want + 3 && (t[got] = malloc((size_t)w * h * 3 / 2 + (size_t)w * 48 + 128)) != 0) ++got;
    for (int i = 0; i < got; ++i) free(t[i]);
    free(room);
    return got - 3;
}

extern "C" void R0MovieClose(void)
{
    PrepDiscard();
    Player* p = g_p;
    if (!p) return;

    g_playing = 0;
    __atomic_store_n(&g_p, (Player*)0, __ATOMIC_RELEASE);
    R0MtDrainC();
    R0MixSync();
    StopPlayer(p);
}

extern "C" int g_r0MovieFull;
static int FullRange(const AVCodecContext* c)
{
    static int s_old = -1;
    if (s_old < 0) { FILE* f = fopen("ux0:data/swbf2/movierangeold.txt", "rb"); if (f) fclose(f); s_old = f ? 1 : 0; }
    return !s_old && c->color_range == AVCOL_RANGE_JPEG;
}

static Player* OpenPlayer(const char* path, const char* name, int bg, int prio, int preroll, int slots)
{
    FILE* f = fopen(path, "rb");
    if (!f) { Stage4Log("IGMOVIE open %s: no file", path); return 0; }
    uint8_t hdr[0x800];
    const size_t n = fread(hdr, 1, sizeof hdr, f);
    uint32_t dirSize = 0;
    if (n >= 0x40 && !memcmp(hdr, "KB2", 3)) { fclose(f); Stage4Log("IGMOVIE open %s: Bink 2, which this player cannot decode", path); return 0; }
    const bool bare = n >= 0x40 && !memcmp(hdr, "BIK", 3);
    if (!bare && (n < 0x40 || memcmp(hdr, "ucfb", 4))) { fclose(f); Stage4Log("IGMOVIE open %s: not an mvs", path); return 0; }
    if (!bare) memcpy(&dirSize, hdr + 0x1c, 4);
    if (0x20 + dirSize > n) { fclose(f); Stage4Log("IGMOVIE open %s: directory too big", path); return 0; }
    const uint32_t want = name[0] == '#' ? (uint32_t)strtoul(name + 1, 0, 16) : PblHashStr(name), H_NAME = 0x8d39bde6u, H_LENGTH = 0x83d03615u;
    uint64_t off = 0x800, len = 0, curLen = 0;
    bool have = false, found = false;
    for (uint32_t o = 0x20; o + 8 <= 0x20 + dirSize && !found; o += 8)
    {
        uint32_t k, v;
        memcpy(&k, hdr + o, 4); memcpy(&v, hdr + o + 4, 4);
        if (k == H_NAME)
        {
            if (have) off = (off + curLen + 0x7ff) & ~(uint64_t)0x7ff;
            have = true; curLen = 0;
            if (v == want) found = true;
        }
        else if (k == H_LENGTH && have) curLen = v;
    }
    if (found)
    {

        for (uint32_t o = 0x20; o + 8 <= 0x20 + dirSize; o += 8)
        {
            uint32_t k, v;
            memcpy(&k, hdr + o, 4); memcpy(&v, hdr + o + 4, 4);
            if (k == H_NAME && v == want && o + 16 <= 0x20 + dirSize) { memcpy(&k, hdr + o + 8, 4); memcpy(&v, hdr + o + 12, 4); if (k == H_LENGTH) len = v; break; }
        }
    }
    if (bare)
    {
        fseek(f, 0, SEEK_END);
        off = 0; len = (uint64_t)ftell(f); found = true;
    }
    if (!found || !len) { fclose(f); Stage4Log("IGMOVIE open %s: clip %s (%08x) not in the directory", path, name, (unsigned)want); return 0; }

    Player* p = (Player*)calloc(1, sizeof(Player));
    p->vs = p->as = -1;
    p->thread = -1;
    p->prevSlot = -1;
    p->bg = bg;
    p->preroll = preroll;
    if (bg && !bare) SetTrim(p, want);
    p->io.f = f; p->io.base = (int64_t)off; p->io.len = (int64_t)len;
    const int IOBUF = 64 * 1024;
    p->avio = avio_alloc_context((uint8_t*)av_malloc(IOBUF), IOBUF, 0, &p->io, IoRead, 0, IoSeek);
    p->fmt = avformat_alloc_context();
    p->fmt->pb = p->avio;
    p->fmt->flags |= AVFMT_FLAG_CUSTOM_IO;
    p->pkt = av_packet_alloc();
    p->fr = av_frame_alloc();
    if (avformat_open_input(&p->fmt, 0, av_find_input_format("bink"), 0) != 0)
    { p->fmt = 0; FreePlayer(p); Stage4Log("IGMOVIE %s: not a Bink clip", name); return 0; }
    if (!bg) avformat_find_stream_info(p->fmt, 0);
    for (unsigned i = 0; i < p->fmt->nb_streams; ++i)
    {
        const AVCodecParameters* cp = p->fmt->streams[i]->codecpar;
        if (cp->codec_type == AVMEDIA_TYPE_VIDEO && p->vs < 0) p->vs = (int)i;
        if (cp->codec_type == AVMEDIA_TYPE_AUDIO && p->as < 0 && !bg) p->as = (int)i;
    }
    const AVCodec* vc = p->vs >= 0 ? avcodec_find_decoder(p->fmt->streams[p->vs]->codecpar->codec_id) : 0;
    if (!vc || !(p->vcc = avcodec_alloc_context3(vc)) || avcodec_parameters_to_context(p->vcc, p->fmt->streams[p->vs]->codecpar) < 0
        || avcodec_open2(p->vcc, vc, 0) != 0)
    { FreePlayer(p); Stage4Log("IGMOVIE %s: no video decoder", name); return 0; }
    p->w = p->vcc->width; p->h = p->vcc->height;
    const AVRational r = p->fmt->streams[p->vs]->avg_frame_rate.num ? p->fmt->streams[p->vs]->avg_frame_rate : p->fmt->streams[p->vs]->r_frame_rate;
    p->fps = (r.num && r.den) ? av_q2d(r) : 29.97;
    if (p->as >= 0)
    {
        const AVCodec* ac = avcodec_find_decoder(p->fmt->streams[p->as]->codecpar->codec_id);
        if (!ac || !(p->acc = avcodec_alloc_context3(ac)) || avcodec_parameters_to_context(p->acc, p->fmt->streams[p->as]->codecpar) < 0
            || avcodec_open2(p->acc, ac, 0) != 0)
        { if (p->acc) avcodec_free_context(&p->acc); p->as = -1; }
        else p->srcRate = p->acc->sample_rate;
    }
    const size_t ysz = (size_t)p->w * p->h, csz = ysz / 4;
    const char* file = strrchr(path, '/');
    file = file ? file + 1 : path;
    if (s_preOld < 0)
    {
        FILE* t = fopen("ux0:data/swbf2/clipbufferold.txt", "rb");
        if (t) fclose(t);
        s_preOld = t ? 1 : 0;
    }
    const int64_t frames = p->fmt->streams[p->vs]->duration;
    const double mbps = frames > 0 ? (double)len * 8.0 * p->fps / (double)frames / 1e6 : 0.0;
    p->nslots = kFewSlots;
    if (bg || (!s_preOld && mbps > 4.5))
    {

        const int fit = slots ? slots : FitSlots(p->w, p->h, !bg && strncasecmp(file, "ingame", 6) == 0 ? kMissionSlots : kSlots);
        if (fit >= kFewSlots)
        {
            p->nslots = fit;
            for (int i = 0; i < p->nslots; ++i) p->slot[i].ref = av_frame_alloc();
            p->vcc->opaque = p;
            p->vcc->get_buffer2 = GetTightBuffer;
        }
        Stage4Log("IGMOVIE %s %.1f Mbps: %d pictures ahead, %s", bg ? "background clip" : "heavy movie", mbps, p->nslots, p->slot[0].ref ? "no copy" : "copied (little memory)");
    }
    p->started = p->slot[0].ref && !bg ? 0 : 1;
    for (int i = 0; i < p->nslots; ++i)
    {
        if (p->slot[i].ref) continue;
        p->slot[i].mem = (uint8_t*)malloc(ysz + 2 * csz);
        if (!p->slot[i].mem) { FreePlayer(p); Stage4Log("IGMOVIE %s: out of memory", name); return 0; }
    }
    if (p->as >= 0)
    {
        p->pcmCap = p->srcRate > 0 ? p->srcRate * 2 : 1;
        p->pcm = (int16_t*)malloc((size_t)p->pcmCap * 4);
        if (!p->pcm) p->as = -1;
    }
    p->run = 1;
    p->t0 = sceKernelGetProcessTimeWide();

    p->thread = sceKernelCreateThread("r0_igmovie", DecodeThread, prio, 0x40000, 0,
                                      s_preOld == 1 ? 0 : SCE_KERNEL_CPU_MASK_USER_0 | SCE_KERNEL_CPU_MASK_USER_2, 0);
    if (p->thread < 0 || sceKernelStartThread(p->thread, sizeof(p), &p) < 0)
    {
        Stage4Log("IGMOVIE %s: thread failed 0x%08x", name, (unsigned)p->thread);
        if (p->thread >= 0) { sceKernelDeleteThread(p->thread); p->thread = -1; }
        FreePlayer(p);
        return 0;
    }
    Stage4Log("IGMOVIE open %s clip=%s off=%llu len=%llu %dx%d %.2f fps audio=%s %d Hz range=%s", path, name,
              (unsigned long long)off, (unsigned long long)len, p->w, p->h, p->fps, p->as >= 0 ? "yes" : "no", p->srcRate, FullRange(p->vcc) ? "0-255" : "16-235");
    return p;
}

static int OpenNow(const char* path, const char* name, int bg)
{
    R0MovieClose();
    char vpath[300];
    R0VitaPath(path, vpath, sizeof(vpath)); R0LangPath(vpath, sizeof(vpath));
    Player* p = OpenPlayer(vpath, name, bg, 0x10000100, 0, 0);
    if (!p) return 0;
    __atomic_store_n(&g_p, p, __ATOMIC_RELEASE);
    g_playing = 1;
    return 1;
}
extern "C" int R0MovieOpen(const char* path, const char* name) { return OpenNow(path, name, 0); }

extern "C" int R0MovieOpenBg(const char* path, const char* name) { return OpenNow(path, name, 1); }

static int PrepThread(SceSize, void*)
{
    g_next = OpenPlayer(g_prepPath, g_prepName, 1, 0x10000100 + 10, 1, g_prepSlots);
    __atomic_store_n(&g_prepState, g_next ? 2 : 3, __ATOMIC_RELEASE);
    return 0;
}

extern "C" void R0MoviePrepare(const char* path, const char* name, int soon)
{
    PrepDiscard();
    __atomic_store_n(&g_prepSoon, soon, __ATOMIC_RELEASE);
    R0VitaPath(path, g_prepPath, sizeof(g_prepPath));
    strncpy(g_prepName, name, sizeof(g_prepName) - 1);
    g_prepSlots = g_p ? FitSlots(g_p->w, g_p->h, kSlots) : 0;
    if (g_prepSlots < kFewSlots)
    {
        Stage4Log("IGMOVIE next clip not prepared: little memory (%d pictures)", g_prepSlots);
        g_prepState = 3;
        return;
    }
    g_prepState = 1;
    g_prepThread = sceKernelCreateThread("r0_movprep", PrepThread, 0x10000100 + 10, 0x40000, 0,
                                         SCE_KERNEL_CPU_MASK_USER_0 | SCE_KERNEL_CPU_MASK_USER_2, 0);
    if (g_prepThread < 0 || sceKernelStartThread(g_prepThread, 0, 0) < 0)
    {
        if (g_prepThread >= 0) sceKernelDeleteThread(g_prepThread);
        g_prepThread = -1;
        g_prepState = 3;
    }
}

extern "C" int R0MovieTakeNext(void)
{
    const int st = __atomic_load_n(&g_prepState, __ATOMIC_ACQUIRE);
    if (st == 1) return 0;
    if (st != 2) { PrepDiscard(); return -1; }
    Player* n = g_next;
    int full = 0;
    for (int i = 0; i < n->nslots; ++i) full += __atomic_load_n(&n->slot[i].full, __ATOMIC_ACQUIRE) ? 1 : 0;
    if (full < n->nslots / 2 && !__atomic_load_n(&n->decodeDone, __ATOMIC_ACQUIRE)) return 0;
    PrepJoin();
    g_next = 0;
    g_prepState = 0;
    __atomic_store_n(&n->preroll, 0, __ATOMIC_RELEASE);
    const int prc = sceKernelChangeThreadPriority(n->thread, 0x10000100);
    if (prc < 0) Stage4Log("IGMOVIE priority change failed 0x%08x", (unsigned)prc);
    n->t0 = sceKernelGetProcessTimeWide();
    Player* old = g_p;
    g_playing = 0;
    __atomic_store_n(&g_p, (Player*)0, __ATOMIC_RELEASE);
    R0MtDrainC();
    R0MixSync();
    __atomic_store_n(&g_p, n, __ATOMIC_RELEASE);
    g_playing = 1;
    Stage4Log("IGMOVIE next clip was ready with %d pictures", full);
    if (old) StopPlayer(old);
    return 1;
}

extern "C" double R0MovieRemaining(void)
{
    Player* p = g_p;
    if (!p || !p->fmt || p->vs < 0) return 1e9;
    const AVStream* st = p->fmt->streams[p->vs];
    if (st->duration <= 0) return 1e9;
    const double end = p->trimB ? (double)p->trimB / p->fps : (double)st->duration * av_q2d(st->time_base);
    return end - Clock(p);
}

extern "C" int R0MovieFrame(const unsigned char** y, const unsigned char** u, const unsigned char** v, int* w, int* h)
{
    Player* p = g_p;
    if (!p || !g_playing) return 0;

    if (p->prevSlot >= 0) { __atomic_store_n(&p->slot[p->prevSlot].full, 0, __ATOMIC_RELEASE); p->prevSlot = -1; }
    if (!p->started)
    {
        int full = 0;
        for (int i = 0; i < p->nslots; ++i) full += p->slot[i].full ? 1 : 0;
        const uint64_t us = sceKernelGetProcessTimeWide() - p->t0;
        if (full < p->nslots - 2 && !p->decodeDone && us < 1200000) return 0;
        Stage4Log("IGMOVIE start with %d of %d pictures ready after %u ms", full, p->nslots, (unsigned)(us / 1000));
        p->t0 = sceKernelGetProcessTimeWide();
        __atomic_store_n(&p->started, 1, __ATOMIC_RELEASE);
    }
    const double now = Clock(p);
    static unsigned calls = 0;
    if ((calls++ % 300) == 0)
    {
        unsigned mask = 0;
        for (int i = 0; i < kSlots; ++i) mask |= (p->slot[i].full ? 1u : 0u) << i;
        Stage4Log("IGMOVIE pace call=%u clock=%.2f played=%lld pcmW=%d pcmR=%d head=%d tail=%d full=%02x tailT=%.2f done=%d shown=%d",
                  calls, now, (long long)p->played, p->pcmW, p->pcmR, p->head, p->tail, mask, p->slot[p->tail].t, p->decodeDone, p->shownFrames);
    }
    int pick = -1;

    const double slack = s_preOld == 1 ? 0.0 : 0.5 / p->fps;
    if (p->bg)
    {

        const double wall = (double)(sceKernelGetProcessTimeWide() - p->t0) / 1e6, frame = 1.0 / p->fps;
        int full = 0;
        for (int i = 0; i < p->nslots; ++i) full += __atomic_load_n(&p->slot[i].full, __ATOMIC_ACQUIRE) ? 1 : 0;
        if (full && __atomic_load_n(&p->slot[p->tail].full, __ATOMIC_ACQUIRE))
        {
            if (!p->bgStarted) { p->bgStarted = 1; p->base = wall - p->slot[p->tail].t; }
            double lag = wall - p->base - p->slot[p->tail].t;
            if (lag >= -0.003)
            {
                if (lag > 1.5 * frame && full > p->nslots / 2)
                {
                    __atomic_store_n(&p->slot[p->tail].full, 0, __ATOMIC_RELEASE);
                    p->tail = (p->tail + 1) % p->nslots;
                    ++p->late;
                    lag -= frame;
                }
                if (lag > 1.5 * frame) { p->base += lag; ++p->slowed; }
                pick = p->tail;
                p->tail = (p->tail + 1) % p->nslots;
                p->lastT = p->slot[pick].t;
            }
        }
    }
    else
    while (__atomic_load_n(&p->slot[p->tail].full, __ATOMIC_ACQUIRE) && p->slot[p->tail].t <= now - (pick >= 0 ? slack : 0.0))
    {
        if (pick >= 0) { __atomic_store_n(&p->slot[pick].full, 0, __ATOMIC_RELEASE); ++p->late; }
        pick = p->tail;
        p->tail = (p->tail + 1) % p->nslots;
    }
    if (pick < 0)
    {
        const bool audioLeft = p->as >= 0 && __atomic_load_n(&p->pcmR, __ATOMIC_ACQUIRE) != __atomic_load_n(&p->pcmW, __ATOMIC_ACQUIRE);
        if (__atomic_load_n(&p->decodeDone, __ATOMIC_ACQUIRE) && !__atomic_load_n(&p->slot[p->tail].full, __ATOMIC_ACQUIRE) && !audioLeft) g_playing = 0;
        return 0;
    }

    p->prevSlot = pick;
    g_r0MovieFull = FullRange(p->vcc);
    *y = p->slot[pick].y; *u = p->slot[pick].u; *v = p->slot[pick].v; *w = p->w; *h = p->h;
    ++p->shownFrames;
    return 1;
}

extern "C" void R0MovieMixInto(int* acc, int frames, int outRate)
{
    Player* p = g_p;
    if (!p || !g_playing || p->as < 0 || !p->pcm || !p->started) return;
    const double step = (double)p->srcRate / (double)outRate;
    for (int i = 0; i < frames; ++i)
    {
        const int r = __atomic_load_n(&p->pcmR, __ATOMIC_ACQUIRE), wpos = __atomic_load_n(&p->pcmW, __ATOMIC_ACQUIRE);
        if (r == wpos) break;
        acc[i * 2] += p->pcm[r * 2];
        acc[i * 2 + 1] += p->pcm[r * 2 + 1];
        p->resPos += step;
        while (p->resPos >= 1.0)
        {
            p->resPos -= 1.0;
            const int rr = __atomic_load_n(&p->pcmR, __ATOMIC_ACQUIRE);
            if (rr == __atomic_load_n(&p->pcmW, __ATOMIC_ACQUIRE)) break;
            __atomic_store_n(&p->pcmR, (rr + 1) % p->pcmCap, __ATOMIC_RELEASE);
            ++p->played;
        }
    }
}
