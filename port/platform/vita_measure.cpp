
#include <windows.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>

extern "C" void Stage4Log(const char* fmt, ...);

extern "C" void Stage4StatusFrame(float missionTime, unsigned int frame, unsigned int spawned,
                                  unsigned int deaths, unsigned int damage, double simMs);

extern "C" void R0DevlogFrame(unsigned int frame);
extern "C" void R0RenderFrame(void);
extern "C" void R0CaptureIfDue(void);

extern "C" void R0SimHashFrame(unsigned int frame, float missionTime);

#ifdef STAGE4_PROF
extern "C" void Stage4ProfFrame(double simMs);
#endif

static FILE* g_csv = 0;
static double g_lastMissionTime = 0.0;
static unsigned int g_frame = 0;
static unsigned int g_spawned = 0;
static unsigned int g_deaths = 0;
static unsigned int g_damage = 0;
static double g_simMs = 0.0;

static double g_harnMs = 0.0;

extern "C" void R0LogCsv(FILE* f, const char* row);
extern "C" void R0LogCsvClose(void);
static void CsvOpen(void)
{
    if (!g_csv)
    {
        g_csv = fopen("ux0:data/swbf2/decomp_frames.csv", "w");
        if (g_csv)
        {
            fprintf(g_csv, "frame,mission_s,soldiers,spawned,deaths,damage,sim_ms,harn_ms\n");
        }
    }
}

extern "C" {

int R0LogDropped(const char* fmt);
void Stage2Log(const char* fmt, ...)
{
    if (R0LogDropped(fmt)) return;
    char buf[1024];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    Stage4Log("%s", buf);
}

double Stage2NowMs(void)
{
    return (double)sceKernelGetProcessTimeWide() / 1000.0;
}

void Stage4Boot(const char* stage, int line)
{
    Stage4Log("BOOT t=%.0f stage=%s line=%d", Stage2NowMs(), stage ? stage : "?", line);
}

void Stage2AddSimMs(double ms)
{
    g_simMs += ms;
}

void Stage2AddHarnMs(double ms)
{
    g_harnMs += ms;
}

void Stage2CountSoldierSpawn(void) { ++g_spawned; }
void Stage2CountSoldierDeath(void) { ++g_deaths; }
void Stage2CountDamage(void) { ++g_damage; }

void Stage2Stack(const char* tag)
{
    Stage2Log("STACK %s", tag ? tag : "");
}

static volatile double s_hitch[6];
static const char* const kHitchName[6] = { "read", "open", "compile", "log", "tex", "other" };
static double s_hitchLast = 0.0;
static int s_hitchMs = 70;
static unsigned s_hitchCount = 0;
extern "C" void R0SetHitchMs(int ms) { s_hitchMs = ms; }
extern "C" void R0HitchAdd(int cat, double ms) { if (cat >= 0 && cat < 6) s_hitch[cat] += ms; }
#ifdef STAGE4_PROF
extern "C" int Stage4ProfHitchText(char* out, int n);
#endif
extern "C" int g_r0FxFast;
static void HitchCheck(void)
{
    const double now = Stage2NowMs();
    const double wall = s_hitchLast > 0.0 ? now - s_hitchLast : 0.0;
    s_hitchLast = now;

    {
        extern unsigned g_r0PartN, g_r0PartZero; extern float g_r0PartCover, g_r0PartDrawn; static double s_dr = 0.0;
        static unsigned s_f = 0, s_c[5], s_n = 0, s_z = 0; static double s_ms[5], s_cov = 0.0; static float s_mx = 0.0f;
        const float c = g_r0PartCover;

        extern int g_r0PartStat; const bool r0Seen = g_r0PartStat != 0; static unsigned s_all = 0; ++s_all;
        g_r0PartStat = !g_r0FxFast || (s_all % 7) == 0;
        if (r0Seen) {
        const int i = c < 0.1f ? 0 : c < 0.5f ? 1 : c < 1.0f ? 2 : c < 2.0f ? 3 : 4;
        if (wall > 0.0 && wall < 150.0) { ++s_c[i]; s_ms[i] += wall; }
        s_n += g_r0PartN; s_z += g_r0PartZero; s_cov += c; if (c > s_mx) s_mx = c;
        s_dr += g_r0PartDrawn; g_r0PartN = g_r0PartZero = 0; g_r0PartCover = g_r0PartDrawn = 0.0f;
        if (++s_f >= (g_r0FxFast ? 43u : 300u))
        {
            #define R0G(k) s_c[k], s_c[k] ? s_ms[k] / s_c[k] : 0.0
            if (s_n) Stage4Log("R0PART frame=%u quads=%.0f invisible=%.0f screens=%.2f drawn=%.2f max=%.2f | frames/ms by screens <0.1: %u/%.1f <0.5: %u/%.1f <1: %u/%.1f <2: %u/%.1f more: %u/%.1f",
                      g_frame, (double)s_n / s_f, (double)s_z / s_f, s_cov / s_f, s_dr / s_f, s_mx, R0G(0), R0G(1), R0G(2), R0G(3), R0G(4));
            #undef R0G
            s_f = s_n = s_z = 0; s_cov = s_dr = 0.0; s_mx = 0.0f; memset(s_c, 0, sizeof(s_c)); memset(s_ms, 0, sizeof(s_ms));
        }
        } else g_r0PartN = g_r0PartZero = 0;
    }

    {
        static unsigned s_n = 0, s_over[4]; static double s_max = 0.0, s_sum = 0.0;
        static const float kOver[4] = { 36.0f, 52.0f, 69.0f, 102.0f };
        if (wall > 0.0 && wall < 5000.0)
        {
            for (int i = 0; i < 4; ++i) s_over[i] += wall > kOver[i];
            if (wall > s_max) s_max = wall;
            s_sum += wall; ++s_n;
        }
        if (s_n >= 300)
        {
            Stage4Log("R0STUT frame=%u n=%u mean=%.1f over33=%u over50=%u over67=%u over100=%u max=%.0f ms", g_frame, s_n, s_sum / s_n, s_over[0], s_over[1], s_over[2], s_over[3], s_max);
            s_n = 0; s_max = s_sum = 0.0; memset(s_over, 0, sizeof(s_over));
        }
    }
    if (s_hitchMs > 0 && g_frame > 2 && (g_simMs >= s_hitchMs || wall >= s_hitchMs))
    {
        char b[640];
        int k = snprintf(b, sizeof(b), "R0HITCH #%u frame=%u wall=%.0f sim=%.0f |", ++s_hitchCount, g_frame, wall, g_simMs);
        for (int i = 0; i < 6 && k < (int)sizeof(b) - 24; ++i)
            if (s_hitch[i] >= 1.0) k += snprintf(b + k, sizeof(b) - k, " %s=%.0f", kHitchName[i], s_hitch[i]);
#ifdef STAGE4_PROF
        k += snprintf(b + k, sizeof(b) - k, " |");
        Stage4ProfHitchText(b + k, (int)sizeof(b) - k);
#endif
        Stage4Log("%s", b);
    }
    for (int i = 0; i < 6; ++i) s_hitch[i] = 0.0;
}

class NetSetup { public: static void RequestQuit(unsigned int uiReason); };
static float s_quitAfter = 0.0f;
static int s_quitSent = 0;
extern "C" void R0SetQuitAfter(int s) { s_quitAfter = (float)s; }
void Stage2Frame(float deltaTime, float missionTime)
{
    (void)deltaTime;
    if (s_quitAfter > 0.0f)
    {

        static float s_last = 0.0f;
        if (missionTime < 1.0f || missionTime < s_last) s_quitSent = 0;
        else if (!s_quitSent && missionTime >= s_quitAfter) { s_quitSent = 1; Stage4Log("R0QUITAFTER t=%.1f", missionTime); NetSetup::RequestQuit(0); }
        s_last = missionTime;
    }
    CsvOpen();
    ++g_frame;
    HitchCheck();
    g_lastMissionTime = (double)missionTime;
    if (g_csv)
    {
        char row[128];
        snprintf(row, sizeof(row), "%u,%.2f,%u,%u,%u,%u,%.3f,%.3f\n", g_frame, missionTime,
                 g_spawned > g_deaths ? g_spawned - g_deaths : 0, g_spawned, g_deaths, g_damage,
                 g_simMs, g_harnMs);
        R0LogCsv(g_csv, row);
    }
    Stage4StatusFrame(missionTime, g_frame, g_spawned, g_deaths, g_damage, g_simMs);

    R0SimHashFrame(g_frame, missionTime);

    R0DevlogFrame(g_frame);
    R0RenderFrame();
    R0CaptureIfDue();
#ifdef STAGE4_PROF
    Stage4ProfFrame(g_simMs);
#endif
    g_simMs = 0.0;
    g_harnMs = 0.0;
    if ((g_frame % 300) == 0 && g_frame <= 90000)
    {
        Stage4Log("FRAME %u mission=%.2f soldiers=%u spawned=%u deaths=%u damage=%u",
                  g_frame, missionTime, g_spawned > g_deaths ? g_spawned - g_deaths : 0,
                  g_spawned, g_deaths, g_damage);
    }
}

void Stage4MeasureFrameLine(void)
{
    Stage4Log("FRAME %u mission=%.2f soldiers=%u spawned=%u deaths=%u damage=%u", g_frame,
              g_lastMissionTime, g_spawned > g_deaths ? g_spawned - g_deaths : 0, g_spawned,
              g_deaths, g_damage);
}

void Stage4MeasureClose(void)
{
    if (g_csv)
    {
        R0LogCsvClose();
        fflush(g_csv);
        fclose(g_csv);
        g_csv = 0;
    }
}

}
