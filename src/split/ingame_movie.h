
#pragma once
#include <string>
#include <vector>

static bool g_igmPopOld = false;
#ifndef SWBF2_HEADLESS
static const int IGM_SLOTS = 6;
struct IgmState
{
    int state = 0;
    MvsEntry e; MvClip c;
    AVCodecContext* acc = nullptr; int as = -1; int aRate = 22050, aCh = 2;
    int w = 0, h = 0; double fps = 29.97;
    GLuint prog = 0, vbo = 0, tex[IGM_SLOTS][3] = {}; uint8_t* texMem[IGM_SLOTS][3] = {}; GLint uY = -1, uU = -1, uV = -1;
    volatile int queued = 0; int head = 0, tail = 0, shown = -1; volatile uint32_t framesDecoded = 0; uint32_t framesShown = 0;
    volatile bool run = false, decodeDone = false, skip = false;
    SceUID thread = -1, athread = -1; int port = -1;

    std::vector<int16_t> ring; volatile uint32_t rHead = 0, rTail = 0; volatile uint64_t samplesPlayed = 0; volatile uint64_t lastOutUs = 0;
    uint64_t wallStart = 0; uint32_t prevButtons = 0xffffffffu;
};
static IgmState g_igm;
static const uint32_t IGM_RING = 48000 * 2 * 2;

static bool IgmRingOld()
{
    static int s = -1;
    if (s < 0) { char ab[512] = {}; if (FILE* af = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t an = fread(ab, 1, sizeof(ab) - 1, af); ab[an] = 0; fclose(af); } s = strstr(ab, "igmringold") ? 1 : 0; }
    return s == 1;
}
static uint32_t IgmRingUsed()
{
    if (IgmRingOld()) return g_igm.rTail - g_igm.rHead;
    const uint32_t t = __atomic_load_n(&g_igm.rTail, __ATOMIC_ACQUIRE);
    const uint32_t h = __atomic_load_n(&g_igm.rHead, __ATOMIC_ACQUIRE);
    return t - h;
}
static uint32_t g_igmClipped = 0; static float g_igmPeak = 0.0f;
static void IgmPushAudio(const AVFrame* f)
{
    const int n = f->nb_samples, ch = std::max(1, std::min(2, (int)f->ch_layout.nb_channels));
    for (int i = 0; i < n; ++i)
    {
        if (g_igm.port < 0) return;
        while (g_igm.run && IgmRingUsed() + 2 > IGM_RING) sceKernelDelayThread(2000);
        if (!g_igm.run) return;
        float l = 0.0f, r = 0.0f;
        if (f->format == AV_SAMPLE_FMT_FLTP) { l = ((const float*)f->data[0])[i]; r = ch > 1 ? ((const float*)f->data[1])[i] : l; }
        else if (f->format == AV_SAMPLE_FMT_FLT) { l = ((const float*)f->data[0])[i * ch]; r = ch > 1 ? ((const float*)f->data[0])[i * ch + 1] : l; }
        else if (f->format == AV_SAMPLE_FMT_S16) { l = ((const int16_t*)f->data[0])[i * ch] / 32768.0f; r = ch > 1 ? ((const int16_t*)f->data[0])[i * ch + 1] / 32768.0f : l; }
        else if (f->format == AV_SAMPLE_FMT_S16P) { l = ((const int16_t*)f->data[0])[i] / 32768.0f; r = ch > 1 ? ((const int16_t*)f->data[1])[i] / 32768.0f : l; }
        { const float al = fabsf(l) > fabsf(r) ? fabsf(l) : fabsf(r); if (al > g_igmPeak) g_igmPeak = al; if (al > 1.0f) ++g_igmClipped; }
        {
            static int s_wav = -1; static FILE* s_wf = nullptr; static uint32_t s_wn = 0;
            if (s_wav < 0) { char ab[512] = {}; if (FILE* af = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t an = fread(ab, 1, sizeof(ab) - 1, af); ab[an] = 0; fclose(af); } s_wav = strstr(ab, "igmwav") ? 1 : 0; if (s_wav) s_wf = fopen("ux0:data/swbf2/igm_audio.raw", "wb"); }
            if (s_wf && s_wn < 48000u * 30u) { int16_t fr[2] = { (int16_t)(std::max(-1.0f, std::min(1.0f, l)) * 32767.0f), (int16_t)(std::max(-1.0f, std::min(1.0f, r)) * 32767.0f) }; fwrite(fr, 2, 2, s_wf); if (++s_wn == 48000u * 30u) { fclose(s_wf); s_wf = nullptr; } }
        }
        const uint32_t t = g_igm.rTail;
        g_igm.ring[t % IGM_RING] = (int16_t)(std::max(-1.0f, std::min(1.0f, l)) * 32767.0f);
        g_igm.ring[(t + 1) % IGM_RING] = (int16_t)(std::max(-1.0f, std::min(1.0f, r)) * 32767.0f);
        __atomic_store_n(&g_igm.rTail, t + 2, __ATOMIC_RELEASE);
    }
}

static uint32_t g_igmUnderruns = 0;
static uint32_t g_igmLateOuts = 0; static float g_igmWorstGapMs = 0.0f;

static int IgmGrain()
{
    static int g = 0;
    if (g == 0) { char ab[512] = {}; if (FILE* af = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t an = fread(ab, 1, sizeof(ab) - 1, af); ab[an] = 0; fclose(af); } g = strstr(ab, "igmgrain4096") ? 4096 : 1024; }
    return g;
}
static int IgmDecodeThread(SceSize, void*)
{
    MvClip& c = g_igm.c;
    AVFrame* af = av_frame_alloc();
    std::deque<AVPacket*> vpend;
    bool eof = false;
    while (g_igm.run && !g_igm.skip)
    {
        const bool roomForVideo = __atomic_load_n(&g_igm.queued, __ATOMIC_ACQUIRE) < IGM_SLOTS - 2;

        if (roomForVideo && avcodec_receive_frame(c.cc, c.fr) == 0)
        {
            if (c.fr->width == g_igm.w && c.fr->height == g_igm.h)
            {
                const int slot = g_igm.tail;
                uint8_t* dy = g_igm.texMem[slot][0]; uint8_t* du = g_igm.texMem[slot][1]; uint8_t* dv = g_igm.texMem[slot][2];
                const int W = g_igm.w, H = g_igm.h;
                for (int y = 0; y < H; ++y) memcpy(dy + (size_t)y * W, c.fr->data[0] + (size_t)y * c.fr->linesize[0], (size_t)W);
                for (int y = 0; y < H / 2; ++y)
                {
                    memcpy(du + (size_t)y * (W / 2), c.fr->data[1] + (size_t)y * c.fr->linesize[1], (size_t)(W / 2));
                    memcpy(dv + (size_t)y * (W / 2), c.fr->data[2] + (size_t)y * c.fr->linesize[2], (size_t)(W / 2));
                }
                g_igm.tail = (g_igm.tail + 1) % IGM_SLOTS;
                ++g_igm.framesDecoded;
                __atomic_add_fetch(&g_igm.queued, 1, __ATOMIC_RELEASE);
            }
            continue;
        }
        if (g_igm.acc) while (avcodec_receive_frame(g_igm.acc, af) == 0) IgmPushAudio(af);

        if (roomForVideo && !vpend.empty())
        {
            AVPacket* vp = vpend.front();
            if (avcodec_send_packet(c.cc, vp) != AVERROR(EAGAIN)) { vpend.pop_front(); av_packet_free(&vp); }
            continue;
        }
        if (roomForVideo && eof && vpend.empty()) break;

        const bool audioRoom = IgmRingUsed() + 8192 < IGM_RING;
        if (!eof && (g_igmPopOld ? roomForVideo : (audioRoom && vpend.size() < 240)))
        {
            if (av_read_frame(c.fmt, c.pkt) < 0) { eof = true; continue; }
            if (c.pkt->stream_index == c.vs) { if (g_igmPopOld) avcodec_send_packet(c.cc, c.pkt); else vpend.push_back(av_packet_clone(c.pkt)); }
            else if (g_igm.acc && c.pkt->stream_index == g_igm.as) avcodec_send_packet(g_igm.acc, c.pkt);
            av_packet_unref(c.pkt);
            continue;
        }
        if (eof && g_igmPopOld) break;
        sceKernelDelayThread(2000);
    }
    for (AVPacket* vp : vpend) av_packet_free(&vp);

    if (g_igm.acc && !g_igm.skip) { avcodec_send_packet(g_igm.acc, nullptr); while (g_igm.run && avcodec_receive_frame(g_igm.acc, af) == 0) IgmPushAudio(af); }
    av_frame_free(&af);
    g_igm.decodeDone = true;
    return 0;
}
static int IgmAudioThread(SceSize, void*)
{
    const int GRAIN = IgmGrain();
    std::vector<int16_t> bufs[2] = { std::vector<int16_t>((size_t)GRAIN * 2), std::vector<int16_t>((size_t)GRAIN * 2) };
    int bi = 0;
    static int s_dblOld = -1;
    if (s_dblOld < 0) { char ab[512] = {}; if (FILE* af = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t an = fread(ab, 1, sizeof(ab) - 1, af); ab[an] = 0; fclose(af); } s_dblOld = strstr(ab, "audiodblold") ? 1 : 0; }
    uint64_t lastOut = 0;
    while (g_igm.run)
    {
        const uint32_t used = IgmRingUsed();
        if (used >= (uint32_t)GRAIN * 2)
        {
            const uint32_t h = g_igm.rHead;
            for (int i = 0; i < GRAIN * 2; ++i) bufs[bi][(size_t)i] = g_igm.ring[(h + (uint32_t)i) % IGM_RING];
            __atomic_store_n(&g_igm.rHead, h + (uint32_t)GRAIN * 2, __ATOMIC_RELEASE);
        }
        else if (g_igm.decodeDone && used > 0)
        {

            const uint32_t h = g_igm.rHead;
            std::fill(bufs[bi].begin(), bufs[bi].end(), (int16_t)0);
            for (uint32_t i = 0; i < used; ++i) bufs[bi][(size_t)i] = g_igm.ring[(h + i) % IGM_RING];
            __atomic_store_n(&g_igm.rHead, h + used, __ATOMIC_RELEASE);
        }
        else
        {
            if (g_igm.decodeDone && used == 0) { sceKernelDelayThread(5000); continue; }
            std::fill(bufs[bi].begin(), bufs[bi].end(), (int16_t)0);
            if (g_igm.samplesPlayed > 0) ++g_igmUnderruns;
            if (g_igm.port >= 0) { sceAudioOutOutput(g_igm.port, bufs[bi].data()); if (!s_dblOld) bi ^= 1; }
            continue;
        }
        if (g_igm.port >= 0) { sceAudioOutOutput(g_igm.port, bufs[bi].data()); if (!s_dblOld) bi ^= 1; }
        {

            const uint64_t now = sceKernelGetProcessTimeWide();
            if (lastOut != 0)
            {
                const float gapMs = (float)(now - lastOut) / 1000.0f, grainMs = (float)GRAIN * 1000.0f / (float)(g_igm.aRate > 0 ? g_igm.aRate : 48000);
                if (gapMs > g_igmWorstGapMs) g_igmWorstGapMs = gapMs;
                if (gapMs > grainMs * 1.9f) ++g_igmLateOuts;
            }
            lastOut = now;
        }
        g_igm.samplesPlayed += GRAIN;
        g_igm.lastOutUs = sceKernelGetProcessTimeWide();
    }
    return 0;
}
static void IgmStop()
{
    if (g_igm.state == 0) return;
    g_igm.skip = true; g_igm.run = false;
    if (g_igm.thread >= 0) { sceKernelWaitThreadEnd(g_igm.thread, nullptr, nullptr); sceKernelDeleteThread(g_igm.thread); g_igm.thread = -1; }
    if (g_igm.athread >= 0) { sceKernelWaitThreadEnd(g_igm.athread, nullptr, nullptr); sceKernelDeleteThread(g_igm.athread); g_igm.athread = -1; }
    if (g_igm.port >= 0) { sceAudioOutReleasePort(g_igm.port); g_igm.port = -1; }
    if (g_igm.acc) avcodec_free_context(&g_igm.acc);
    MvClipClose(g_igm.c);
    for (int s = 0; s < IGM_SLOTS; ++s) for (int i = 0; i < 3; ++i) if (g_igm.tex[s][i]) { glDeleteTextures(1, &g_igm.tex[s][i]); g_igm.tex[s][i] = 0; g_igm.texMem[s][i] = nullptr; }
    checkpointf("INGAMEMOVIE FMVPOP2 \"%s\": %u clipped sample(s), peak %.3f | FMVPOP3 grain %d, late submissions %u, worst gap %.1f ms", g_igm.e.name.c_str(), g_igmClipped, g_igmPeak, IgmGrain(), g_igmLateOuts, g_igmWorstGapMs);
    checkpointf("INGAMEMOVIE \"%s\" ended: %u frame(s) decoded, %u shown, %.1f s of audio, %u audio gap(s)%s", g_igm.e.name.c_str(),
                (unsigned)g_igm.framesDecoded, g_igm.framesShown, g_igm.aRate > 0 ? (double)g_igm.samplesPlayed / g_igm.aRate : 0.0,
                g_igmUnderruns, g_igm.decodeDone ? "" : " (skipped)");
    g_igmUnderruns = 0; g_igmClipped = 0; g_igmPeak = 0.0f; g_igmLateOuts = 0; g_igmWorstGapMs = 0.0f;
    const GLuint prog = g_igm.prog, vbo = g_igm.vbo; const GLint uY = g_igm.uY, uU = g_igm.uU, uV = g_igm.uV;
    std::vector<int16_t> keep; keep.swap(g_igm.ring);
    g_igm = IgmState(); g_igm.prog = prog; g_igm.vbo = vbo; g_igm.uY = uY; g_igm.uU = uU; g_igm.uV = uV;
}

static bool IgmStartNext()
{
    while (!g_igmQueue.empty())
    {
        const std::string name = g_igmQueue.front(); g_igmQueue.erase(g_igmQueue.begin());
        const std::string path = std::string(GAME_DATA_ROOT) + "movies/" + g_igmFile;
        const std::vector<MvsEntry> dir = ReadMvsDirectory(path, { name });
        const MvsEntry* e = nullptr;
        for (const MvsEntry& d : dir) if (d.name == name) { e = &d; break; }
        if (e == nullptr) { checkpointf("INGAMEMOVIE \"%s\": not in %s (%u entries) - skipped", name.c_str(), path.c_str(), (unsigned)dir.size()); continue; }

        const std::string keepPath = g_sm.path; g_sm.path = path;
        IgmState& m = g_igm; m.e = *e;
        const bool ok = MvClipOpen(m.c, *e);
        g_sm.path = keepPath;
        if (!ok) { checkpointf("INGAMEMOVIE \"%s\": open failed", name.c_str()); MvClipClose(m.c); continue; }
        m.w = m.c.cc->width; m.h = m.c.cc->height; m.fps = m.c.fps;
        if (m.w <= 0 || m.h <= 0 || (m.w % 16) != 0) { checkpointf("INGAMEMOVIE \"%s\": %dx%d unsupported", name.c_str(), m.w, m.h); MvClipClose(m.c); continue; }

        for (unsigned i = 0; i < m.c.fmt->nb_streams; ++i)
            if (m.c.fmt->streams[i]->codecpar->codec_type == AVMEDIA_TYPE_AUDIO) { m.as = (int)i; break; }
        if (m.as >= 0)
        {
            const AVCodec* ac = avcodec_find_decoder(m.c.fmt->streams[m.as]->codecpar->codec_id);
            if (ac && (m.acc = avcodec_alloc_context3(ac)) && avcodec_parameters_to_context(m.acc, m.c.fmt->streams[m.as]->codecpar) >= 0
                && avcodec_open2(m.acc, ac, nullptr) == 0)
            { m.aRate = m.acc->sample_rate; m.aCh = m.acc->ch_layout.nb_channels; }
            else { if (m.acc) avcodec_free_context(&m.acc); m.as = -1; }
        }

        if (m.prog == 0)
        {
            GLuint vsh = glCreateShader(GL_CG_VERTEX_SHADER_EXT), fsh = glCreateShader(GL_CG_FRAGMENT_SHADER_EXT);
            if (CompileSkinShader(vsh, kPostVertCg, "igm vertex") && CompileSkinShader(fsh, kMovieFragCg, "igm fragment"))
            {
                m.prog = glCreateProgram(); glAttachShader(m.prog, vsh); glAttachShader(m.prog, fsh);
                glBindAttribLocation(m.prog, 0, "aPos"); glBindAttribLocation(m.prog, 1, "aUV"); glLinkProgram(m.prog);
                GLint linked = 0; glGetProgramiv(m.prog, GL_LINK_STATUS, &linked); if (!linked) m.prog = 0;
                m.uY = glGetUniformLocation(m.prog, "Uy"); m.uU = glGetUniformLocation(m.prog, "Uu"); m.uV = glGetUniformLocation(m.prog, "Uv");
            }
        }
        if (m.prog == 0) { checkpoint("INGAMEMOVIE: the YUV program did not build - movie skipped"); IgmStop(); continue; }
        const int pw[3] = { m.w, m.w / 2, m.w / 2 }, ph[3] = { m.h, m.h / 2, m.h / 2 };
        for (int s = 0; s < IGM_SLOTS; ++s) for (int i = 0; i < 3; ++i)
        {
            glGenTextures(1, &m.tex[s][i]); glBindTexture(GL_TEXTURE_2D, m.tex[s][i]);
            std::vector<uint8_t> init((size_t)pw[i] * ph[i], i == 0 ? 0 : 128);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_LUMINANCE, pw[i], ph[i], 0, GL_LUMINANCE, GL_UNSIGNED_BYTE, init.data());
            m.texMem[s][i] = (uint8_t*)vglGetTexDataPointer(GL_TEXTURE_2D);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        }
        glBindTexture(GL_TEXTURE_2D, 0);
        if (m.vbo == 0)
        {
            const float sx = ((float)SCREEN_H * m.w / m.h) / (float)SCREEN_W;
            const float quad[16] = { -sx, -1.0f, 0.0f, 1.0f,   sx, -1.0f, 1.0f, 1.0f,   -sx, 1.0f, 0.0f, 0.0f,   sx, 1.0f, 1.0f, 0.0f };
            glGenBuffers(1, &m.vbo); glBindBuffer(GL_ARRAY_BUFFER, m.vbo);
            glBufferData(GL_ARRAY_BUFFER, sizeof(quad), quad, GL_STATIC_DRAW); glBindBuffer(GL_ARRAY_BUFFER, 0);
        }
        m.ring.assign(IGM_RING, 0);
        m.run = true; m.state = 1; m.wallStart = 0;
        if (m.acc)
        {
            m.port = sceAudioOutOpenPort(SCE_AUDIO_OUT_PORT_TYPE_BGM, IgmGrain(), m.aRate, SCE_AUDIO_OUT_MODE_STEREO);

            if (m.port < 0) { const int bgmErr = m.port; m.port = sceAudioOutOpenPort(SCE_AUDIO_OUT_PORT_TYPE_MAIN, IgmGrain(), m.aRate, SCE_AUDIO_OUT_MODE_STEREO);
                              checkpointf("INGAMEMOVIE: BGM port busy (0x%08x) - MAIN port %s", bgmErr, m.port >= 0 ? "opened" : "failed too"); }
            if (m.port >= 0)
            {
                int vol[2] = { SCE_AUDIO_VOLUME_0DB, SCE_AUDIO_VOLUME_0DB };
                sceAudioOutSetVolume(m.port, (SceAudioOutChannelFlag)(SCE_AUDIO_VOLUME_FLAG_L_CH | SCE_AUDIO_VOLUME_FLAG_R_CH), vol);
                m.athread = sceKernelCreateThread("igm_audio", IgmAudioThread, 0x10000100 - 10, 0x10000, 0, 0, nullptr);
                if (m.athread >= 0) sceKernelStartThread(m.athread, 0, nullptr);
            }
            else checkpointf("INGAMEMOVIE: audio port at %d Hz failed (0x%08x) - silent", m.aRate, m.port);
        }
        m.thread = sceKernelCreateThread("igm_decode", IgmDecodeThread, 0x10000100 + 5, 0x40000, 0, SCE_KERNEL_CPU_MASK_USER_2, nullptr);
        if (m.thread >= 0) sceKernelStartThread(m.thread, 0, nullptr);
        ++g_igmShown;
        checkpointf("INGAMEMOVIE playing \"%s\" (%dx%d %.2f fps, audio %s %d Hz %d ch)", name.c_str(), m.w, m.h, m.fps,
                    m.acc ? "yes" : "none", m.aRate, m.aCh);
        return true;
    }
    return false;
}

static bool IgmActive() { return g_igm.state != 0 || !g_igmQueue.empty(); }
static bool IgmFrame(uint32_t buttons)
{
    if (g_igm.state == 0 && g_igmQueue.empty()) { g_igmMuteGame = false; return false; }
    if (g_igm.state == 0)
    {

        sceKernelLockMutex(g_audioMutex, 1, nullptr);
        for (int i = 0; i < MAX_VOICES; ++i) g_voices[i].active = false;
        sceKernelUnlockMutex(g_audioMutex, 1);
        g_igmMuteGame = true;
        if (!IgmStartNext()) { g_igmMuteGame = false; return false; }
        g_igm.prevButtons = buttons;
    }

    const uint32_t pressed = buttons & ~g_igm.prevButtons; g_igm.prevButtons = buttons;
    if (pressed & (SCE_CTRL_CROSS | SCE_CTRL_START)) { IgmStop(); if (!IgmStartNext()) { g_igmMuteGame = false; return false; } }

    const uint64_t now = sceKernelGetProcessTimeWide();
    const int q = __atomic_load_n(&g_igm.queued, __ATOMIC_ACQUIRE);
    if (g_igm.wallStart == 0 && q > 0) g_igm.wallStart = now;

    double interp = 0.0;
    if (g_igm.acc && g_igm.port >= 0 && g_igm.lastOutUs != 0)
    {
        const double el = (double)(sceKernelGetProcessTimeWide() - g_igm.lastOutUs) / 1e6;
        interp = el < 0.0 ? 0.0 : (el > (double)IgmGrain() / g_igm.aRate ? (double)IgmGrain() / g_igm.aRate : el);
        interp -= (double)IgmGrain() / g_igm.aRate;
        if (interp < -(double)IgmGrain() / g_igm.aRate) interp = 0.0;
    }
    const double t = (g_igm.acc && g_igm.port >= 0) ? (double)g_igm.samplesPlayed / g_igm.aRate + interp
                                                    : (g_igm.wallStart ? (now - g_igm.wallStart) / 1e6 : 0.0);
    const uint32_t due = (uint32_t)(t * g_igm.fps);
    while (__atomic_load_n(&g_igm.queued, __ATOMIC_ACQUIRE) > 0 && (g_igm.framesShown <= due || g_igm.shown < 0))
    {
        g_igm.shown = g_igm.head; g_igm.head = (g_igm.head + 1) % IGM_SLOTS; ++g_igm.framesShown;
        __atomic_sub_fetch(&g_igm.queued, 1, __ATOMIC_RELEASE);
        if (g_igm.framesShown > due) break;
    }

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, SCREEN_W, SCREEN_H);
    glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    if (g_igm.shown >= 0 && g_igm.prog)
    {
        glDisable(GL_DEPTH_TEST); glDisable(GL_BLEND); glDisable(GL_CULL_FACE);
        glUseProgram(g_igm.prog);
        for (int i = 0; i < 3; ++i) { glActiveTexture(GL_TEXTURE0 + i); glBindTexture(GL_TEXTURE_2D, g_igm.tex[g_igm.shown][i]); }
        glUniform1i(g_igm.uY, 0); glUniform1i(g_igm.uU, 1); glUniform1i(g_igm.uV, 2);
        glBindBuffer(GL_ARRAY_BUFFER, g_igm.vbo);
        glEnableVertexAttribArray(0); glEnableVertexAttribArray(1);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 16, (const void*)0);
        glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 16, (const void*)8);
        glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
        glDisableVertexAttribArray(0); glDisableVertexAttribArray(1);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        for (int i = 2; i >= 0; --i) { glActiveTexture(GL_TEXTURE0 + i); glBindTexture(GL_TEXTURE_2D, 0); }
        glUseProgram(0);
    }

    if (g_igm.decodeDone && __atomic_load_n(&g_igm.queued, __ATOMIC_ACQUIRE) == 0 && IgmRingUsed() < 2048)
    {
        IgmStop();
        if (!IgmStartNext()) return true;
    }
    return true;
}
#else
static bool IgmActive() { return false; }
static bool IgmFrame(uint32_t)
{
    while (!g_igmQueue.empty()) { checkpointf("INGAMEMOVIE (headless) would play \"%s\"", g_igmQueue.front().c_str()); g_igmQueue.erase(g_igmQueue.begin()); ++g_igmShown; }
    return false;
}
#endif
