extern "C" int Stage4ProfStackText(char* out, int n);
#include <psp2/io/fcntl.h>
#include <psp2/power.h>

#include <windows.h>

#undef s_addr
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/appmgr.h>
extern "C" void Stage4LogClose(void);
extern "C" void R0MtDrainC(void);
#include <psp2/kernel/threadmgr.h>
#include <psp2/rtc.h>
#include <psp2/sysmodule.h>
#include <psp2/notificationutil.h>
#include <psp2/net/net.h>

extern "C" void Stage4Log(const char* fmt, ...);
extern "C" void Stage4MeasureFrameLine(void);

extern "C" void R0MixStateEvent(const char* label);

extern "C" int R0WatchLine(char* out, int n);
extern "C" void R0DSFinal(void);

#ifdef STAGE4_PROF
extern "C" int Stage4ProfStatus(char* out, int n);
extern "C" void Stage4ProfFlush(void);
#endif

#define STATUS_DIR "ux0:data/swbf2/"
#define STATUS_PATH STATUS_DIR "decomp_status.txt"

extern "C" int R0WriteInPlace(const char* path, const char* text, unsigned size)
{
    static char s_buf[4096]; static int s_lock = 0;
    if (size > sizeof(s_buf)) size = sizeof(s_buf);
    while (__atomic_exchange_n(&s_lock, 1, __ATOMIC_ACQUIRE)) sceKernelDelayThread(1000);
    memset(s_buf, '\n', size);
    const size_t n = strlen(text); memcpy(s_buf, text, n < size ? n : size);
    const SceUID f = sceIoOpen(path, SCE_O_WRONLY | SCE_O_CREAT, 0666);
    const int r = f >= 0 ? (int)sceIoWrite(f, s_buf, size) : (int)f;
    if (f >= 0) sceIoClose(f);
    __atomic_store_n(&s_lock, 0, __ATOMIC_RELEASE);
    return r;
}
#define STATUS_TMP  STATUS_DIR "decomp_status.txt.tmp"
#define CMD_PATH    STATUS_DIR "decomp_cmd.txt"

extern "C" {

typedef struct
{
    unsigned int h[8];
    unsigned long long len;
    unsigned char buf[64];
    unsigned int n;
} Sha256;

static const unsigned int kShaK[64] = {
    0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u,
    0x923f82a4u, 0xab1c5ed5u, 0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u,
    0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u, 0xe49b69c1u, 0xefbe4786u,
    0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
    0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u,
    0x06ca6351u, 0x14292967u, 0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u,
    0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u, 0xa2bfe8a1u, 0xa81a664bu,
    0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
    0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au,
    0x5b9cca4fu, 0x682e6ff3u, 0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u,
    0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u};

static unsigned int ShaRor(unsigned int x, int n) { return (x >> n) | (x << (32 - n)); }

static void ShaInit(Sha256* s)
{
    s->h[0] = 0x6a09e667u; s->h[1] = 0xbb67ae85u; s->h[2] = 0x3c6ef372u;
    s->h[3] = 0xa54ff53au; s->h[4] = 0x510e527fu; s->h[5] = 0x9b05688cu;
    s->h[6] = 0x1f83d9abu; s->h[7] = 0x5be0cd19u;
    s->len = 0; s->n = 0;
}

static void ShaBlock(Sha256* s, const unsigned char* p)
{
    unsigned int w[64], a, b, c, d, e, f, g, h, t1, t2;
    int i;
    for (i = 0; i < 16; ++i)
    {
        w[i] = ((unsigned int)p[i * 4] << 24) | ((unsigned int)p[i * 4 + 1] << 16) |
               ((unsigned int)p[i * 4 + 2] << 8) | (unsigned int)p[i * 4 + 3];
    }
    for (i = 16; i < 64; ++i)
    {
        unsigned int s0 = ShaRor(w[i - 15], 7) ^ ShaRor(w[i - 15], 18) ^ (w[i - 15] >> 3);
        unsigned int s1 = ShaRor(w[i - 2], 17) ^ ShaRor(w[i - 2], 19) ^ (w[i - 2] >> 10);
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    a = s->h[0]; b = s->h[1]; c = s->h[2]; d = s->h[3];
    e = s->h[4]; f = s->h[5]; g = s->h[6]; h = s->h[7];
    for (i = 0; i < 64; ++i)
    {
        t1 = h + (ShaRor(e, 6) ^ ShaRor(e, 11) ^ ShaRor(e, 25)) + ((e & f) ^ (~e & g)) +
             kShaK[i] + w[i];
        t2 = (ShaRor(a, 2) ^ ShaRor(a, 13) ^ ShaRor(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));
        h = g; g = f; f = e; e = d + t1;
        d = c; c = b; b = a; a = t1 + t2;
    }
    s->h[0] += a; s->h[1] += b; s->h[2] += c; s->h[3] += d;
    s->h[4] += e; s->h[5] += f; s->h[6] += g; s->h[7] += h;
}

static void ShaUpdate(Sha256* s, const unsigned char* p, unsigned int n)
{
    s->len += n;
    while (n)
    {
        unsigned int take = 64 - s->n;
        if (take > n) take = n;
        memcpy(s->buf + s->n, p, take);
        s->n += take; p += take; n -= take;
        if (s->n == 64)
        {
            ShaBlock(s, s->buf);
            s->n = 0;
        }
    }
}

static void ShaFinal(Sha256* s, unsigned char out[32])
{
    unsigned long long bits = s->len * 8;
    unsigned char pad = 0x80;
    unsigned char zero = 0;
    unsigned char lenb[8];
    int i;
    ShaUpdate(s, &pad, 1);
    while (s->n != 56) ShaUpdate(s, &zero, 1);
    for (i = 0; i < 8; ++i) lenb[i] = (unsigned char)(bits >> (56 - 8 * i));
    ShaUpdate(s, lenb, 8);
    for (i = 0; i < 8; ++i)
    {
        out[i * 4] = (unsigned char)(s->h[i] >> 24);
        out[i * 4 + 1] = (unsigned char)(s->h[i] >> 16);
        out[i * 4 + 2] = (unsigned char)(s->h[i] >> 8);
        out[i * 4 + 3] = (unsigned char)(s->h[i]);
    }
}

enum { S4_LOADING = 0, S4_RUNNING = 1, S4_DONE = 2, S4_FAILED = 3 };

static char s_state[16] = "LOADING";
static int s_stateId = S4_LOADING;
static char s_phase[96] = "boot";
static char s_mission[64] = "(none)";
extern "C" void R0HoldPresent(void);
static int s_missionEntries = 0;
static char s_build[128] = "eboot unknown";
static char s_reason[48] = "";
static char s_end[48] = "";
static double s_maxtime = 600.0;
static int s_ownerRun = 0;

static int s_relaunchAtEnd = 0;
static double s_t0 = 0.0;
static double s_runWall = 0.0;
static double s_lastFrameWall = 0.0;
static double s_lastBeat = -1000.0;
static int s_haveFrame = 0;
static int s_started = 0;
static int s_capHit = 0;
static int s_matchEnd = 0;
static int s_notifiedStart = 0;
static int s_notifiedEnd = 0;
static int s_notifyState = 0;
static double s_lastNotify = 0.0;

static unsigned int s_frame = 0;
static unsigned int s_spawned = 0;
static unsigned int s_deaths = 0;
static unsigned int s_damage = 0;
static double s_missionTime = 0.0;
extern "C" int R0MissionLuaDo(const char* buf, unsigned n);
static float g_luaTestAt = 0.0f, g_luaTestNext = 0.0f;
static float g_luaTestEvery = 20.0f;
extern "C" void R0SetLuaTestEvery(float s) { if (s > 0.0f) g_luaTestEvery = s; }
extern "C" void R0SetLuaTest(float at) { g_luaTestAt = at; g_luaTestNext = at; }
static double s_simRing[300];
static unsigned int s_simRingN = 0;
static unsigned int s_simRingI = 0;

static SceKernelLwMutexWork s_lock;
static SceKernelLwMutexWork s_netLock;
static int s_lockOk = 0;
static int s_netLockOk = 0;

static SceKernelLwMutexWork s_ioLock;
static int s_ioLockOk = 0;
static int s_statusLockOld = 0;
static int s_statusWriteDelayMs = 0;
static SceUID s_statusTid = -1;
static SceUID s_netTid = -1;
static volatile int s_stop = 0;
static volatile int s_stopNet = 0;
static volatile int s_finished = 0;

#define NETQ_LINES 256
#define NETQ_LEN   256
static char s_q[NETQ_LINES][NETQ_LEN];
static int s_qHead = 0;
static int s_qTail = 0;
static unsigned int s_qDrop = 0;
static int s_netEnabled = 0;
static char s_logIp[64] = "";
static int s_logPort = 9999;
static int s_sock = -1;
static double s_nextConnect = 0.0;
static unsigned int s_txLines = 0;
static unsigned int s_txDrop = 0;
static char s_pend[NETQ_LEN + 4];
static int s_pendLen = 0;

static double NowMs(void) { return (double)sceKernelGetProcessTimeWide() / 1000.0; }

static void LockStatus(void) { if (s_lockOk) sceKernelLockLwMutex(&s_lock, 1, NULL); }
static void UnlockStatus(void) { if (s_lockOk) sceKernelUnlockLwMutex(&s_lock, 1); }
static void LockNet(void) { if (s_netLockOk) sceKernelLockLwMutex(&s_netLock, 1, NULL); }
static void UnlockNet(void) { if (s_netLockOk) sceKernelUnlockLwMutex(&s_netLock, 1); }

static double FpsWall(void)
{
    double dt;
    if (!s_haveFrame || s_frame == 0) return 0.0;
    dt = (s_lastFrameWall - s_runWall) / 1000.0;
    if (dt < 0.001) return 0.0;
    return (double)s_frame / dt;
}

static double FrameAgeS(void)
{
    double since = s_haveFrame ? s_lastFrameWall : s_t0;
    double a = (NowMs() - since) / 1000.0;
    return a < 0.0 ? 0.0 : a;
}

static unsigned int SimMedianTenths(void)
{
    double v[300];
    unsigned int n = s_simRingN, i, j;
    if (n == 0) return 0;
    for (i = 0; i < n; ++i) v[i] = s_simRing[i];
    for (i = 1; i < n; ++i)
    {
        double x = v[i];
        j = i;
        while (j > 0 && v[j - 1] > x)
        {
            v[j] = v[j - 1];
            --j;
        }
        v[j] = x;
    }
    return (unsigned int)(v[n / 2] * 10.0 + 0.5);
}

static void ReadCmdFile(void)
{
    FILE* f = fopen(CMD_PATH, "r");
    char line[256];
    if (!f)
    {

        s_maxtime = 0.0;
        s_ownerRun = 1;
        Stage4Log("STATUS cmd file %s absent: owner run - no time cap, net off", CMD_PATH);
        return;
    }
    while (fgets(line, sizeof(line), f))
    {
        char* p = line;
        char* e;
        while (*p == ' ' || *p == '\t') ++p;
        e = p + strlen(p);
        while (e > p && (e[-1] == '\n' || e[-1] == '\r' || e[-1] == ' ' || e[-1] == '\t')) --e;
        *e = '\0';
        if (strncmp(p, "maxtime=", 8) == 0)
        {
            double v = atof(p + 8);
            if (v >= 1.0 && v <= 86400.0)
            {
                s_maxtime = v;
            }
        }
        else if (strncmp(p, "relaunch=1", 10) == 0)
        {
            s_ownerRun = 1;
            s_relaunchAtEnd = 1;
        }
        else if (strncmp(p, "logip=", 6) == 0)
        {
            snprintf(s_logIp, sizeof(s_logIp), "%s", p + 6);
        }
        else if (strncmp(p, "logport=", 8) == 0)
        {
            int v = atoi(p + 8);
            if (v > 0 && v < 65536) s_logPort = v;
        }
        else if (strncmp(p, "statlockold", 11) == 0)
        {
            s_statusLockOld = 1;
        }
        else if (strncmp(p, "statwriteslow=", 14) == 0)
        {
            int v = atoi(p + 14);
            if (v >= 0 && v <= 5000) s_statusWriteDelayMs = v;
        }
    }
    fclose(f);
    Stage4Log("STATUS cmd file %s: maxtime=%.0f logip=%s logport=%d", CMD_PATH, s_maxtime,
              s_logIp[0] ? s_logIp : "(off)", s_logPort);
}

static void HashEboot(void)
{
    static const char* paths[2] = {"app0:eboot.bin", "ux0:app/SWBFDECMP/eboot.bin"};
    int i;
    for (i = 0; i < 2; ++i)
    {
        FILE* f = fopen(paths[i], "rb");
        static unsigned char chunk[65536];
        Sha256 s;
        unsigned char d[32];
        unsigned long long total = 0;
        double t0;
        int k;
        Stage4Log("STATUS hash open %s -> %p", paths[i], (void*)f);
        if (!f) continue;
        ShaInit(&s);
        t0 = NowMs();
        for (;;)
        {
            size_t n = fread(chunk, 1, sizeof(chunk), f);
            if (n == 0) break;
            ShaUpdate(&s, chunk, (unsigned int)n);
            total += (unsigned long long)n;
            if ((total & 0x3fffff) == 0) Stage4Log("STATUS hash %llu B %.0f ms", total, NowMs() - t0);
        }
        fclose(f);
        ShaFinal(&s, d);
        {
            char id[sizeof(s_build)];
            snprintf(id, sizeof(id), "eboot sha256 %02x%02x%02x%02x%02x%02x%02x%02x... %llu B",
                     d[0], d[1], d[2], d[3], d[4], d[5], d[6], d[7], total);
            LockStatus();
            memcpy(s_build, id, sizeof(s_build));
            UnlockStatus();
            Stage4Log("STATUS build id: %s %s (%.0f ms)", paths[i], id, NowMs() - t0);
        }
        return;
    }
    Stage4Log("STATUS build id: eboot.bin not readable (%s, %s)", paths[0], paths[1]);
}

static int HashThreadMain(SceSize args, void* argp)
{
    (void)args;
    (void)argp;
    HashEboot();
    return 0;
}

static void StartHash(void)
{
    SceUID tid;
    snprintf(s_build, sizeof(s_build), "eboot hashing");

    tid = sceKernelCreateThread("s4hash", HashThreadMain, 0x10000100 + 20, 0x4000, 0, 0, NULL);
    if (tid < 0) tid = sceKernelCreateThread("s4hash", HashThreadMain, 0x10000100, 0x4000, 0, 0, NULL);
    if (tid >= 0 && sceKernelStartThread(tid, 0, NULL) >= 0) return;
    Stage4Log("STATUS hash thread create failed 0x%08X - hashing inline", (unsigned int)tid);
    HashEboot();
}

static void SetPhase(const char* line)
{
    int i;
    char tmp[96];
    snprintf(tmp, sizeof(tmp), "%s", line);
    for (i = 0; tmp[i]; ++i)
    {
        if (tmp[i] < 32 || tmp[i] == '=') tmp[i] = ' ';
    }
    LockStatus();
    if (s_stateId == S4_LOADING || s_stateId == S4_RUNNING)
    {
        snprintf(s_phase, sizeof(s_phase), "%s", tmp);
    }
    UnlockStatus();
}

static void DelayStatusWriteIfAsked(void)
{
    if (s_statusWriteDelayMs <= 0) return;
    const double t0 = NowMs();
    while (NowMs() - t0 < (double)s_statusWriteDelayMs)
    {

    }
}

static void WriteStatusFile(const char* why)
{
    char line[384];
    unsigned int med, fr, sp, de, dm;
    double up, fps, age, mt, writeMs;
    char st[16], ph[96], mi[64], en[48], bd[128];
    line[0] = '\0';
    (void)why;

    LockStatus();
    med = SimMedianTenths();
    up = (NowMs() - s_t0) / 1000.0;
    fps = FpsWall();
    age = FrameAgeS();
    mt = s_missionTime;
    fr = s_frame;
    sp = s_spawned;
    de = s_deaths;
    dm = s_damage;
    snprintf(st, sizeof(st), "%s", s_state);
    snprintf(ph, sizeof(ph), "%s", s_phase);
    snprintf(mi, sizeof(mi), "%s", s_mission);
    snprintf(en, sizeof(en), "%s", s_end);
    snprintf(bd, sizeof(bd), "%s", s_build);
    s_lastBeat = NowMs();
    if (!s_statusLockOld)
    {
        UnlockStatus();
    }

    {

        static unsigned s_stallFrame = 0xFFFFFFFFu; static double s_stallLast = 0.0;
        if (fr > 0 && age > 5.0 && (s_stallFrame != fr || age - s_stallLast > 30.0))
        {
            char sb[512]; Stage4ProfStackText(sb, sizeof(sb));
            Stage4Log("R0STALL frame=%u age=%.1f stack:%s", fr, age, sb);
            s_stallFrame = fr; s_stallLast = age;
        }
    }

    if (s_ioLockOk) sceKernelLockLwMutex(&s_ioLock, 1, NULL);
    {
        FILE* f;
        SceDateTime dt;
        const double w0 = NowMs();
        DelayStatusWriteIfAsked();
        memset(&dt, 0, sizeof(dt));
        sceRtcGetCurrentClockLocalTime(&dt);
        static char s_out[4096]; memset(s_out, 0, sizeof(s_out));
        f = fmemopen(s_out, sizeof(s_out) - 1, "w");
        if (!f)
        {
            Stage4Log("STATUS open %s failed", STATUS_TMP);
        }
        else
        {
            fprintf(f, "state=%s\n", st);
            fprintf(f, "phase=%s\n", ph);
            fprintf(f, "mission=%s\n", mi);
            fprintf(f, "mission_s=%.2f\n", mt);
            fprintf(f, "frames=%u\n", fr);
            fprintf(f, "fps_wall=%.2f\n", fps);
            fprintf(f, "frame_age_s=%.2f\n", age);
            fprintf(f, "soldiers=%u\n", sp > de ? sp - de : 0);
            fprintf(f, "spawned=%u\n", sp);
            fprintf(f, "deaths=%u\n", de);
            fprintf(f, "damage=%u\n", dm);
            fprintf(f, "sim_ms_median=%u.%u\n", med / 10, med % 10);
            fprintf(f, "build=%s\n", bd);
            fprintf(f, "time=%04d-%02d-%02d %02d:%02d:%02d\n", dt.year, dt.month, dt.day, dt.hour,
                    dt.minute, dt.second);
            fprintf(f, "uptime_s=%.1f\n", up);
            fprintf(f, "maxtime=%.0f\n", s_maxtime);
            fprintf(f, "net=%s:%d", s_logIp[0] ? s_logIp : "off", s_logPort);
            fprintf(f, " tx=%u drop=%u up=%d\n", s_txLines, s_txDrop, s_sock >= 0 ? 1 : 0);
            {

                char r0[192];
                if (R0WatchLine(r0, sizeof(r0)) > 0) fprintf(f, "r0=%s\n", r0);
            }
#ifdef STAGE4_PROF
            {
                char prof[320];
                if (Stage4ProfStatus(prof, sizeof(prof)) > 0 && prof[0]) fprintf(f, "prof=%s\n", prof);
            }
#endif
            if (en[0]) fprintf(f, "end=%s\n", en);
            fflush(f);
            fclose(f);
            R0WriteInPlace(STATUS_PATH, s_out, 2048);
        }
        writeMs = NowMs() - w0;
    }
    if (s_ioLockOk) sceKernelUnlockLwMutex(&s_ioLock, 1);
    if (s_statusLockOld)
    {
        UnlockStatus();
    }

    snprintf(line, sizeof(line),
             "STATUS %s %s mission=%s mission_s=%.1f frames=%u fps=%.1f age=%.1f sim=%u.%ums "
             "sw=%.1fms batt=%d%% chg=%d ac=%d btemp=%d%s%s",
             st, ph, mi, mt, fr, fps, age, med / 10, med % 10, writeMs,

             scePowerGetBatteryLifePercent(), (int)scePowerIsBatteryCharging(),
             (int)scePowerIsPowerOnline(), scePowerGetBatteryTemp(),
             en[0] ? " end=" : "", en[0] ? en : "");
    Stage4Log("%s", line);
}

static int NotifyText(const char* text)
{
    static SceWChar16 buf[0x410 / 2];
    int i, n, rc;
    n = (int)strlen(text);
    if (n > 62) n = 62;

    memset(buf, 0, sizeof(buf));
    for (i = 0; i < n; ++i) buf[i] = (SceWChar16)(unsigned char)text[i];
    rc = sceNotificationUtilSendNotification(buf);
    Stage4Log("STATUS notification rc=0x%08X \"%s\"", rc, text);
    return rc;
}

static void NotifyStart(void)
{
    char msg[96];
    snprintf(msg, sizeof(msg), "SWBF2 decomp RUNNING %s", s_mission);
    s_notifyState = NotifyText(msg) == 0 ? 1 : -1;
    s_lastNotify = NowMs();
    s_notifiedStart = 1;
    if (s_notifyState < 0)
    {
        Stage4Log("STATUS notification refused by the util (rc above) - the PC stream and "
                  "decomp_status.txt are the live cue from here");
    }
}

static int WantsNet(const char* l)
{
    if (!strncmp(l, "STATUS", 6) || !strncmp(l, "FRAME", 5) || !strncmp(l, "PROF", 4) ||
        !strncmp(l, "EXIT", 4) || !strncmp(l, "ERROR", 5) || !strncmp(l, "FAIL", 4) ||
        !strncmp(l, "WARN", 4))
    {
        return 1;
    }
    if (strstr(l, " ERROR ") || strstr(l, " failed") || strstr(l, " FAILED")) return 1;
    return 0;
}

static void NetClose(void)
{
    if (s_sock >= 0)
    {
        sceNetSocketClose(s_sock);
        s_sock = -1;
    }
}

static int NetConnect(void)
{
    SceNetSockaddrIn a;
    int s, nbio = 1;
    s = sceNetSocket("swbf2log", SCE_NET_AF_INET, SCE_NET_SOCK_STREAM, SCE_NET_IPPROTO_TCP);
    if (s < 0) return 0;
    memset(&a, 0, sizeof(a));
    a.sin_len = (unsigned char)sizeof(a);
    a.sin_family = SCE_NET_AF_INET;
    a.sin_port = sceNetHtons((unsigned short)s_logPort);
    if (sceNetInetPton(SCE_NET_AF_INET, s_logIp, &a.sin_addr) != 1)
    {
        sceNetSocketClose(s);
        return 0;
    }
    if (sceNetConnect(s, (SceNetSockaddr*)&a, sizeof(a)) < 0)
    {
        sceNetSocketClose(s);
        return 0;
    }

    sceNetSetsockopt(s, SCE_NET_SOL_SOCKET, SCE_NET_SO_NBIO, &nbio, sizeof(nbio));
    s_sock = s;
    Stage4Log("STATUS net connected %s:%d", s_logIp, s_logPort);
    return 1;
}

static int NetSendPend(void)
{
    int off = 0;
    while (off < s_pendLen)
    {
        int r = sceNetSend(s_sock, s_pend + off, (unsigned int)(s_pendLen - off), 0);
        if (r > 0)
        {
            off += r;
            continue;
        }
        if (r < 0)
        {
            memmove(s_pend, s_pend + off, (size_t)(s_pendLen - off));
            s_pendLen -= off;
            return -1;
        }
        break;
    }
    memmove(s_pend, s_pend + off, (size_t)(s_pendLen - off));
    s_pendLen -= off;
    return s_pendLen == 0 ? 1 : 0;
}

static void NetPump(int drainAll)
{
    int guard;
    if (!s_netEnabled) return;
    if (s_sock < 0)
    {
        double now = NowMs();
        if (now < s_nextConnect) return;
        if (!NetConnect())
        {
            s_nextConnect = now + 5000.0;
            return;
        }
        s_nextConnect = 0.0;
    }
    guard = 0;
    while (guard++ < 256)
    {
        if (s_pendLen == 0)
        {
            char line[NETQ_LEN];
            int have = 0;
            LockNet();
            if (s_qHead != s_qTail)
            {
                snprintf(line, sizeof(line), "%s", s_q[s_qHead]);
                s_qHead = (s_qHead + 1) % NETQ_LINES;
                have = 1;
            }
            UnlockNet();
            if (!have) break;
            snprintf(s_pend, sizeof(s_pend), "%s\n", line);
            s_pendLen = (int)strlen(s_pend);
        }
        {
            int r = NetSendPend();
            if (r < 0)
            {
                Stage4Log("STATUS net send failed - reconnecting");
                NetClose();
                s_nextConnect = NowMs() + 5000.0;
                s_pendLen = 0;
                return;
            }
            if (r == 0) return;
        }
        ++s_txLines;
    }
    (void)drainAll;
}

static void NetPush(const char* line)
{
    int len;
    if (!s_netLockOk || !s_netEnabled || !line || !line[0]) return;
    if (!WantsNet(line)) return;
    LockNet();
    len = (int)strlen(line);
    if (len > NETQ_LEN - 1) len = NETQ_LEN - 1;
    memcpy(s_q[s_qTail], line, (size_t)len);
    s_q[s_qTail][len] = '\0';
    s_qTail = (s_qTail + 1) % NETQ_LINES;
    if (s_qTail == s_qHead)
    {
        s_qHead = (s_qHead + 1) % NETQ_LINES;
        ++s_qDrop;
    }
    UnlockNet();
}

static int StatusThreadMain(SceSize args, void* argp)
{
    (void)args;
    (void)argp;
    while (!s_stop)
    {
        double now, lastBeat;
        sceKernelDelayThread(200 * 1000);
        if (s_stop || s_finished) break;
        now = NowMs();
        LockStatus();
        lastBeat = s_lastBeat;
        UnlockStatus();
        if (now - lastBeat >= 2000.0)
        {
            WriteStatusFile("");
        }
        if (s_notifyState == 1 && !s_notifiedEnd && s_haveFrame && !s_finished &&
            s_stateId == S4_RUNNING && now - s_lastNotify >= 30000.0)
        {
            char msg[96];
            unsigned int fr, med;
            double mt;
            LockStatus();
            fr = s_frame;
            mt = s_missionTime;
            med = SimMedianTenths();
            s_lastNotify = now;
            UnlockStatus();
            snprintf(msg, sizeof(msg), "SWBF2 decomp %s %.0fs %uf %.1fms", s_mission, mt, fr,
                     med / 10.0);
            (void)NotifyText(msg);
        }
    }
    return 0;
}

static int NetThreadMain(SceSize args, void* argp)
{
    (void)args;
    (void)argp;
    while (!s_stopNet)
    {
        NetPump(0);
        sceKernelDelayThread(100 * 1000);
    }

    {
        int i;
        for (i = 0; i < 100; ++i)
        {
            int pending;
            NetPump(1);
            LockNet();
            pending = (s_qHead != s_qTail) || s_pendLen > 0;
            UnlockNet();
            if (!pending) break;
            sceKernelDelayThread(10 * 1000);
        }
    }
    NetClose();
    return 0;
}

static void StartThreads(void)
{
    s_stop = 0;
    s_statusTid = sceKernelCreateThread("s4status", StatusThreadMain, 0x10000100, 0x4000, 0, 0, NULL);
    if (s_statusTid >= 0) sceKernelStartThread(s_statusTid, 0, NULL);
    else Stage4Log("STATUS heartbeat thread create failed 0x%08X", (unsigned int)s_statusTid);
    if (s_netEnabled)
    {
        s_netTid = sceKernelCreateThread("s4net", NetThreadMain, 0x10000100, 0x8000, 0, 0, NULL);
        if (s_netTid >= 0) sceKernelStartThread(s_netTid, 0, NULL);
        else Stage4Log("STATUS net thread create failed 0x%08X", (unsigned int)s_netTid);
    }
    Stage4Log("STATUS threads: heartbeat=%d net=%d", (int)s_statusTid, (int)s_netTid);
}

static int NetInit(void)
{
    int mrc, rc;
    static char mem[128 * 1024] __attribute__((aligned(64)));
    SceNetInitParam p;
    if (!s_logIp[0])
    {
        Stage4Log("STATUS net: off (no logip= line in %s)", CMD_PATH);
        return 0;
    }
    mrc = sceSysmoduleLoadModule(SCE_SYSMODULE_NET);
    memset(&p, 0, sizeof(p));
    p.memory = mem;
    p.size = (int)sizeof(mem);
    p.flags = 0;
    rc = sceNetInit(&p);
    Stage4Log("STATUS net: module rc=0x%08X sceNetInit rc=0x%08X -> %s:%d", mrc, rc, s_logIp,
              s_logPort);
    s_netEnabled = (rc == 0);
    return s_netEnabled;
}

void Stage4StatusInit(void)
{
    int mrc, brc;
    s_t0 = NowMs();
    snprintf(s_state, sizeof(s_state), "LOADING");
    s_stateId = S4_LOADING;
    s_stop = 0;
    s_stopNet = 0;
    sceKernelCreateLwMutex(&s_lock, "s4stat", 0, 0, NULL);
    s_lockOk = 1;
    sceKernelCreateLwMutex(&s_netLock, "s4net", 0, 0, NULL);
    s_netLockOk = 1;

    sceKernelCreateLwMutex(&s_ioLock, "s4io", 0, 0, NULL);
    s_ioLockOk = 1;

    mrc = sceSysmoduleLoadModule(SCE_SYSMODULE_NOTIFICATION_UTIL);
    Stage4Log("STATUS notification module load rc=0x%08X", mrc);

    brc = sceNotificationUtilBgAppInitialize();
    Stage4Log("STATUS notification BgAppInitialize rc=0x%08X", brc);
    ReadCmdFile();
    StartHash();
    NetInit();
    s_started = 1;
    WriteStatusFile("");
    StartThreads();
}

void Stage4StatusNote(const char* line)
{
    if (!line || !line[0]) return;
    if (!strncmp(line, "PRESTATE enter mission=1", 24) || strstr(line, "SCREEN enter ifs_instant_side")) R0HoldPresent();
    if (!strncmp(line, "PRESTATE enter mission=", 23))
    {

        if (line[23] == '1')
        {
            char lbl[16];
            ++s_missionEntries;
            snprintf(lbl, sizeof(lbl), "match%d", s_missionEntries);
            R0MixStateEvent(lbl);
        }
        else
            R0MixStateEvent("menu");
    }
    if (!strncmp(line, "BOOT", 4) || !strncmp(line, "STATE", 5) || !strncmp(line, "PRESTATE", 8) ||
        !strncmp(line, "GAMELOOP", 8) || !strncmp(line, "MISSION", 7))
    {
        SetPhase(line);
    }
}

void Stage4NetLine(const char* line)
{
    NetPush(line);
}

void Stage4StatusSetMission(const char* mission)
{
    if (!mission || !mission[0]) return;
    LockStatus();
    snprintf(s_mission, sizeof(s_mission), "%s", mission);
    UnlockStatus();
    WriteStatusFile("");
}

double Stage4StatusMissionTime(void)
{
    double v;
    LockStatus();
    v = s_missionTime;
    UnlockStatus();
    return v;
}

void Stage4StatusFrame(float missionTime, unsigned int frame, unsigned int spawned,
                       unsigned int deaths, unsigned int damage, double simMs)
{
    double now;
    int first = 0;
    int doClose = 0;
    int resumed = 0;
    if (!s_started) return;
    now = NowMs();
    LockStatus();
    if (!s_haveFrame || (s_stateId == S4_DONE && s_matchEnd && !s_capHit))
    {

        if (s_stateId == S4_DONE && s_matchEnd && !s_capHit)
        {
            resumed = 1;
            s_matchEnd = 0;
            s_end[0] = '\0';
            s_notifiedEnd = 0;
        }
        s_haveFrame = 1;
        if (!resumed) s_runWall = now;
        s_stateId = S4_RUNNING;
        snprintf(s_state, sizeof(s_state), "RUNNING");
        snprintf(s_phase, sizeof(s_phase), "running");
        first = 1;
    }
    s_lastFrameWall = now;
    s_missionTime = (double)missionTime;

    if (g_luaTestAt > 0.0f && missionTime >= g_luaTestNext)
    {
        g_luaTestNext = missionTime + g_luaTestEvery;
        FILE* lf = fopen("ux0:data/swbf2/decomp_test.lua", "rb");
        if (lf)
        {
            static char buf[8192];
            const unsigned n = (unsigned)fread(buf, 1, sizeof(buf), lf);
            fclose(lf);
            const int rc = R0MissionLuaDo(buf, n);
            Stage4Log("R0LUATEST t=%.1f rc=%d", missionTime, rc);
        }
        else Stage4Log("R0LUATEST no decomp_test.lua");
    }
    s_frame = frame;
    s_spawned = spawned;
    s_deaths = deaths;
    s_damage = damage;
    s_simRing[s_simRingI] = simMs;
    s_simRingI = (s_simRingI + 1) % 300;
    if (s_simRingN < 300) ++s_simRingN;

    if (!s_capHit && s_maxtime >= 1.0 && s_missionTime >= s_maxtime)
    {
        s_capHit = 1;
        snprintf(s_reason, sizeof(s_reason), "cap %.0fs", s_maxtime);
        snprintf(s_end, sizeof(s_end), "%s", s_reason);
        doClose = 1;
    }
    UnlockStatus();
    if (resumed)
    {
        Stage4Log("STATUS resumed: frames after a match end - state=RUNNING (a new match)");
        WriteStatusFile("");
    }
    if (doClose)
    {
        Stage4Log("STATUS cap reached: mission=%.2f s >= maxtime=%.0f - asking the loop to exit",
                  s_missionTime, s_maxtime);
        PostMessageA(0, WM_CLOSE, 0, 0);
    }
    if (first && !s_notifiedStart) NotifyStart();
}

void Stage4StatusEvent(const char* what)
{
    if (what && strcmp(what, "mission-cleanup") == 0)
    {
        R0MtDrainC();
        int notifyNow = 0;
        char msg[96];
        LockStatus();
        s_matchEnd = 1;
        if (!s_end[0]) snprintf(s_end, sizeof(s_end), "match end");

        if (s_stateId == S4_RUNNING || s_stateId == S4_LOADING)
        {
            s_stateId = S4_DONE;
            snprintf(s_state, sizeof(s_state), "DONE");
            snprintf(s_phase, sizeof(s_phase), "match end");
            notifyNow = !s_notifiedEnd;
            s_notifiedEnd = 1;
        }
        UnlockStatus();
        Stage4Log("STATUS mission cleanup reached (match end) at mission=%.2f s", s_missionTime);
#ifdef STAGE4_PROF

        Stage4ProfFlush();
#endif
        WriteStatusFile("");
        if (notifyNow)
        {
            snprintf(msg, sizeof(msg), "SWBF2 decomp DONE %s %.0fs %uf (match end)", s_mission,
                     s_missionTime, s_frame);
            (void)NotifyText(msg);
        }
        if (s_relaunchAtEnd)
        {

            Stage4Log("STATUS owner run: match end -> relaunching app0:eboot.bin");
            Stage4LogClose();
            sceAppMgrLoadExec("app0:eboot.bin", NULL, NULL);
        }
    }
}

void Stage4StatusEnd(int rc)
{
    const char* reason;
    char msg[96];
    int stDone = 1, ntDone = 1;
    if (!s_started) return;
    if (s_finished) return;
    LockStatus();
    s_finished = 1;
    if (s_capHit) reason = "cap";
    else if (s_matchEnd) reason = "match end";
    else if (rc != 0) reason = "exit rc!=0";
    else reason = "exit";
    if (rc != 0 && !s_capHit && !s_matchEnd)
    {
        snprintf(s_state, sizeof(s_state), "FAILED");
        snprintf(s_phase, sizeof(s_phase), "failed");
        s_stateId = S4_FAILED;
    }
    else
    {
        snprintf(s_state, sizeof(s_state), "DONE");
        snprintf(s_phase, sizeof(s_phase), "done");
        s_stateId = S4_DONE;
    }
    snprintf(s_end, sizeof(s_end), "%s", reason);
    UnlockStatus();
    s_stop = 1;
    if (s_statusTid >= 0)
    {
        SceUInt to = 300 * 1000;
        stDone = (sceKernelWaitThreadEnd(s_statusTid, NULL, &to) == 0);
    }
    Stage4MeasureFrameLine();
#ifdef STAGE4_PROF
    Stage4ProfFlush();
#endif
    WriteStatusFile(reason);
    if (!s_notifiedEnd)
    {
        snprintf(msg, sizeof(msg), "SWBF2 decomp %s %s %.0fs %uf", s_state, s_mission,
                 s_missionTime, s_frame);
        (void)NotifyText(msg);
        s_notifiedEnd = 1;
    }
    {
        R0DSFinal();
    }
    Stage4Log("STATUS %s: state=%s mission=%s mission_s=%.2f frames=%u spawned=%u deaths=%u "
              "damage=%u reason=\"%s\" file=%s",
              s_state, s_state, s_mission, s_missionTime, s_frame, s_spawned, s_deaths, s_damage,
              reason, STATUS_PATH);
    fflush(stdout);

    s_stopNet = 1;
    if (s_netTid >= 0)
    {
        SceUInt to = 3000 * 1000;
        ntDone = (sceKernelWaitThreadEnd(s_netTid, NULL, &to) == 0);
    }
    if (s_lockOk && stDone) { sceKernelDeleteLwMutex(&s_lock); s_lockOk = 0; }
    if (s_netLockOk && ntDone) { sceKernelDeleteLwMutex(&s_netLock); s_netLockOk = 0; }
    if (s_ioLockOk) { sceKernelDeleteLwMutex(&s_ioLock); s_ioLockOk = 0; }
}

}
