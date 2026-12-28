
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <psp2/kernel/processmgr.h>

#include "stage4_prof.h"

extern "C" void Stage4Log(const char* fmt, ...);

#ifdef STAGE4_PROF

namespace
{

const char* const kPhaseName[PH_COUNT] = {
    "lua", "sound", "input", "ai", "ent", "hud", "render", "lock", "gui",
};

struct FnName
{
    int id;
    const char* name;
    int parent;
};

const FnName kFn[] = {
    {PF_SOLDIER, "EntitySoldier::Update", PH_ENT},
    {PF_FLYER, "EntityFlyer::Update", PH_ENT},
    {PF_BUILDING, "EntityBuilding::Update", PH_ENT},
    {PF_COLLISION, "CollisionManager::Update", PH_ENT},
    {PF_C_SIMPLE, "coll simple", PH_ENT},
    {PF_C_GATHER, "coll gather", PH_ENT},
    {PF_C_TERR, "coll terrain", PH_ENT},
    {PF_C_PAIR, "coll pair", PH_ENT},
    {PF_C_GRID, "coll grid", PH_ENT},
    {PF_ANIM, "SoldierAnimator::BuildWorldMatrices", PH_ENT},
    {PF_AIHIGH, "UnitController::UpdateHighLevel", PH_AI},
    {PF_AILOW, "UnitController::UpdateLowLevel", PH_AI},
    {PF_VISION, "VisionManager::RayTests", PH_AI},
    {PF_PLAYER, "PlayerController::Update", PH_AI},
    {PF_POSTSOL, "EntitySoldier::PostCollisionUpdate", PH_ENT},
    {PF_DROID, "EntityDroid::Update", PH_ENT},
    {PF_POSTDROID, "EntityDroid::PostCollisionUpdate", PH_ENT},
    {PF_DROIDEKA, "EntityDroideka::Update", PH_ENT},
    {PF_POSTFLYER, "EntityFlyer::PostCollisionUpdate", PH_ENT},
    {PF_WALKER, "EntityWalker::Update", PH_ENT},
    {PF_HOVER, "EntityHover::Update", PH_ENT},
    {PF_RAYHIT, "CollisionManager::RayHit (count)", -1},
    {PF_R_POP, "heap pop (sort)", PH_RENDER},
    {PF_R_WALK, "RedScene::Render (walk)", PH_RENDER},
    {PF_R_FLUSH, "RedRenderer::pcFlush", PH_RENDER},
    {PF_R_ITEM, "RedRenderer::internalRenderFromHeap", PH_RENDER},
    {PF_R_FUNC, "RedRenderer::internalRenderFunc", PH_RENDER},
    {PF_R_SBE, "internalShaderBeginEnd (Prog1)", PH_RENDER},
    {PF_R_SHR, "shader RenderFunc (Prog1)", PH_RENDER},
    {PF_R_TERR, "RedTerrain::Render", PH_RENDER},
};
const int kFnCount = (int)(sizeof(kFn) / sizeof(kFn[0]));

double g_sum[PF_COUNT];
double g_frm[PF_COUNT];
unsigned int g_calls[PF_COUNT];
double g_cum[PF_COUNT];
unsigned int g_cumCalls[PF_COUNT];

unsigned int g_frames;
double g_simSum;
unsigned int g_totFrames;
double g_totSim;
double g_windowStart;

const int kMaxDepth = 64;
int g_stackId[kMaxDepth];
double g_stackStart[kMaxDepth];
int g_depth;

inline double NowMs()
{
    return (double)sceKernelGetProcessTimeWide() / 1000.0;
}

void ResetWindow()
{
    memset(g_sum, 0, sizeof(g_sum));
    memset(g_calls, 0, sizeof(g_calls));
    g_frames = 0;
    g_simSum = 0.0;
    g_windowStart = NowMs();
}

double PhaseMs(int id)
{
    return g_frames ? g_sum[id] / (double)g_frames : 0.0;
}

double PhasePct(double ms)
{
    return g_simSum > 0.0 ? 100.0 * (ms * (double)g_frames) / g_simSum : 0.0;
}

double FnMs(int id)
{
    return g_frames ? g_sum[id] / (double)g_frames : 0.0;
}

void EmitWindow(const char* tag)
{
    if (g_frames == 0)
    {
        return;
    }

    const double inv = 1.0 / (double)g_frames;
    double phaseMs[PH_COUNT];
    double phaseSum = 0.0;
    for (int p = 0; p < PH_COUNT; ++p)
    {
        phaseMs[p] = g_sum[p] * inv;
        phaseSum += g_sum[p];
    }
    const double simMs = g_simSum * inv;
    double otherMs = (g_simSum - phaseSum) * inv;
    if (otherMs < 0.0)
    {
        otherMs = 0.0;
    }

    Stage4Log("PROF %s win=%.2fs frames=%u sim=%.2fms | lua %.2f %.1f%% | sound %.2f %.1f%% | "
              "input %.2f %.1f%% | ai %.2f %.1f%% | ent %.2f %.1f%% | hud %.2f %.1f%% | "
              "render %.2f %.1f%% | lock %.2f %.1f%% | gui %.2f %.1f%% | other %.2f %.1f%%",
              tag, (NowMs() - g_windowStart) / 1000.0, g_frames, simMs,
              phaseMs[PH_LUA], PhasePct(phaseMs[PH_LUA]),
              phaseMs[PH_SOUND], PhasePct(phaseMs[PH_SOUND]),
              phaseMs[PH_INPUT], PhasePct(phaseMs[PH_INPUT]),
              phaseMs[PH_AI], PhasePct(phaseMs[PH_AI]),
              phaseMs[PH_ENT], PhasePct(phaseMs[PH_ENT]),
              phaseMs[PH_HUD], PhasePct(phaseMs[PH_HUD]),
              phaseMs[PH_RENDER], PhasePct(phaseMs[PH_RENDER]),
              phaseMs[PH_LOCK], PhasePct(phaseMs[PH_LOCK]),
              phaseMs[PH_GUI], PhasePct(phaseMs[PH_GUI]),
              otherMs, PhasePct(otherMs));

    int order[PH_COUNT];
    int n = 0;
    for (int p = 0; p < PH_COUNT; ++p)
    {
        if (g_sum[p] > 0.0)
        {
            order[n++] = p;
        }
    }
    for (int i = 0; i < n; ++i)
    {
        for (int j = i + 1; j < n; ++j)
        {
            if (g_sum[order[j]] > g_sum[order[i]])
            {
                int t = order[i];
                order[i] = order[j];
                order[j] = t;
            }
        }
    }

    for (int k = 0; k < n && k < 3; ++k)
    {
        const int p = order[k];
        int picked[3] = {-1, -1, -1};
        for (int i = 0; i < kFnCount; ++i)
        {
            if (kFn[i].parent != p || g_calls[kFn[i].id] == 0)
            {
                continue;
            }
            for (int s = 0; s < 3; ++s)
            {
                if (picked[s] < 0 || g_sum[kFn[i].id] > g_sum[picked[s]])
                {
                    for (int m = 2; m > s; --m)
                    {
                        picked[m] = picked[m - 1];
                    }
                    picked[s] = kFn[i].id;
                    break;
                }
            }
        }
        for (int s = 0; s < 3; ++s)
        {
            const int id = picked[s];
            if (id < 0)
            {
                continue;
            }
            const char* name = "";
            for (int i = 0; i < kFnCount; ++i)
            {
                if (kFn[i].id == id)
                {
                    name = kFn[i].name;
                    break;
                }
            }
            const double ms = FnMs(id);
            Stage4Log("PROF top %s #%d %s %.2fms %.1f%% of-frame (calls/frame %.1f)",
                      kPhaseName[p], s + 1, name, ms, PhasePct(ms),
                      g_frames ? (double)g_calls[id] / (double)g_frames : 0.0);
        }
    }

    for (int i = 0; i < kFnCount; ++i)
    {
        const int id = kFn[i].id;
        if (g_calls[id] == 0)
        {
            continue;
        }

        Stage4Log("PROF fn %s %.2fms %.1f%% of-frame calls/frame %.1f us/call %.2f",
                  kFn[i].name, g_frames ? g_sum[id] / (double)g_frames : 0.0,
                  PhasePct(g_frames ? g_sum[id] / (double)g_frames : 0.0),
                  g_frames ? (double)g_calls[id] / (double)g_frames : 0.0,
                  g_calls[id] ? 1000.0 * g_sum[id] / (double)g_calls[id] : 0.0);
    }
}

}

extern "C"
{

int g_r0RProf = 0;

int g_r0ProfThin = 1; int g_r0ProfAll = 0;
static int s_profSkip = 0, s_profWeight = 1;

void Stage4ProfEnter(int id)
{
    if (id < 0 || id >= PF_COUNT || g_depth >= kMaxDepth || (s_profSkip && id >= PH_COUNT))
    {
        return;
    }
    g_stackId[g_depth] = id;
    g_stackStart[g_depth] = NowMs();
    ++g_depth;
}

void Stage4ProfLeave(int id)
{
    if (g_depth <= 0 || (s_profSkip && id >= PH_COUNT))
    {
        return;
    }
    --g_depth;
    if (g_stackId[g_depth] != id)
    {
        return;
    }
    const double ms = NowMs() - g_stackStart[g_depth];
    const int w = id >= PH_COUNT ? s_profWeight : 1;
    g_sum[id] += ms * w;
    g_frm[id] += ms;
    g_cum[id] += ms * w;
    g_calls[id] += w;
    g_cumCalls[id] += w;
}

void Stage4ProfCount(int id)
{
    if (id < 0 || id >= PF_COUNT)
    {
        return;
    }
    ++g_calls[id];
    ++g_cumCalls[id];
}

int Stage4ProfStackText(char* out, int n)
{
    int k = 0; const int d = g_depth;
    out[0] = 0;
    for (int i = 0; i < d && i < kMaxDepth && k < n - 64; ++i)
    {
        const int id = g_stackId[i];
        const char* nm = id < PH_COUNT ? kPhaseName[id] : 0;
        for (int j = 0; !nm && j < kFnCount; ++j) if (kFn[j].id == id) nm = kFn[j].name;
        k += snprintf(out + k, n - k, " > %s(%.0fms)", nm ? nm : "?", NowMs() - g_stackStart[i]);
    }
    return k;
}

int Stage4ProfHitchText(char* out, int n)
{
    int k = 0;
    for (int i = 0; i < PH_COUNT && k < n - 40; ++i)
        if (g_frm[i] >= 2.0) k += snprintf(out + k, n - k, " %s=%.0f", kPhaseName[i], g_frm[i]);
    for (int j = 0; j < kFnCount && k < n - 60; ++j)
        if (kFn[j].id != PF_RAYHIT && g_frm[kFn[j].id] >= 5.0) k += snprintf(out + k, n - k, " [%s]=%.0f", kFn[j].name, g_frm[kFn[j].id]);
    return k;
}

extern unsigned g_r0BufWalk, g_r0BufMade, g_r0BufBad, g_r0IfZero;
int Stage4ProfCpuText(char* out, int n, double frames)
{
    static double s_prev[PF_COUNT];
    int k = 0;
    out[0] = 0;
    if (frames < 1.0) frames = 1.0;
    for (int i = 0; i < PH_COUNT && k < n - 40; ++i)
    {
        k += snprintf(out + k, n - k, " %s=%.2f", kPhaseName[i], (g_cum[i] - s_prev[i]) / frames);
        s_prev[i] = g_cum[i];
    }
    k += snprintf(out + k, n - k, " |");
    for (int j = 0; j < kFnCount && k < n - 60; ++j)
    {
        const int id = kFn[j].id;
        const double ms = (g_cum[id] - s_prev[id]) / frames;
        s_prev[id] = g_cum[id];
        if (ms >= 0.2) k += snprintf(out + k, n - k, " [%s]=%.2f", kFn[j].name, ms);
    }
    if (k < n - 80)
    {
        k += snprintf(out + k, n - k, " | buf walk=%.0f made=%.1f wrong=%u iface0=%.1f", g_r0BufWalk / frames, g_r0BufMade / frames, g_r0BufBad, g_r0IfZero / frames);
        g_r0BufWalk = g_r0BufMade = g_r0IfZero = 0;
    }
    return k;
}

void Stage4ProfFrame(double simMs)
{
    for (int i = 0; i < PF_COUNT; ++i) g_frm[i] = 0.0;
    if (g_depth == 0)
    {
        const bool thin = g_r0ProfThin && !g_r0ProfAll && !g_r0RProf;
        s_profWeight = thin ? 7 : 1;
        s_profSkip = thin && (g_totFrames % 7) != 0;
    }
    ++g_frames;
    ++g_totFrames;
    g_simSum += simMs;
    g_totSim += simMs;
    if (g_windowStart == 0.0)
    {
        g_windowStart = NowMs();
    }
    if (NowMs() - g_windowStart >= 1000.0)
    {

        EmitWindow("W");
        ResetWindow();
    }
}

void Stage4ProfFlush(void)
{
    EmitWindow("END");
    if (g_totFrames == 0)
    {
        return;
    }
    const double inv = 1.0 / (double)g_totFrames;
    double sum = 0.0;
    for (int p = 0; p < PH_COUNT; ++p)
    {
        sum += g_cum[p];
    }
    const double sim = g_totSim * inv;
    double other = (g_totSim - sum) * inv;
    if (other < 0.0)
    {
        other = 0.0;
    }
    Stage4Log("PROF CUM frames=%u sim=%.2fms/frame | lua %.2f | sound %.2f | input %.2f | ai %.2f | "
              "ent %.2f | hud %.2f | render %.2f | lock %.2f | gui %.2f | other %.2f",
              g_totFrames, sim, g_cum[PH_LUA] * inv, g_cum[PH_SOUND] * inv, g_cum[PH_INPUT] * inv,
              g_cum[PH_AI] * inv, g_cum[PH_ENT] * inv, g_cum[PH_HUD] * inv,
              g_cum[PH_RENDER] * inv, g_cum[PH_LOCK] * inv, g_cum[PH_GUI] * inv, other);
}

int Stage4ProfStatus(char* out, int n)
{
    if (!out || n <= 0)
    {
        return 0;
    }
    out[0] = 0;
    if (g_totFrames == 0)
    {
        return 0;
    }
    const double inv = 1.0 / (double)g_totFrames;
    double sum = 0.0;
    for (int p = 0; p < PH_COUNT; ++p)
    {
        sum += g_cum[p];
    }
    double other = (g_totSim - sum) * inv;
    if (other < 0.0)
    {
        other = 0.0;
    }
    snprintf(out, (size_t)n,
             "frames=%u,sim=%.2fms,lua=%.2f,sound=%.2f,input=%.2f,ai=%.2f,ent=%.2f,hud=%.2f,"
             "render=%.2f,lock=%.2f,gui=%.2f,other=%.2f",
             g_totFrames, g_totSim * inv, g_cum[PH_LUA] * inv, g_cum[PH_SOUND] * inv,
             g_cum[PH_INPUT] * inv, g_cum[PH_AI] * inv, g_cum[PH_ENT] * inv,
             g_cum[PH_HUD] * inv, g_cum[PH_RENDER] * inv, g_cum[PH_LOCK] * inv,
             g_cum[PH_GUI] * inv, other);
    return 1;
}

}

#else

extern "C" int Stage4ProfStackText(char* out, int n) { if (n > 0) out[0] = 0; return 0; }
extern "C" int Stage4ProfCpuText(char* out, int n, double) { if (n > 0) out[0] = 0; return 0; }

#endif

#ifdef STAGE4_PROF

extern "C" unsigned R0ThreadProfNow(void) { return (unsigned)sceKernelGetProcessTimeWide(); }
static struct { const void* table; unsigned us, calls; } g_thr[256];
extern "C" void R0ThreadProfAdd(const void* table, unsigned us)
{
    unsigned h = ((unsigned)(uintptr_t)table >> 3) & 255;
    for (int i = 0; i < 256; ++i, h = (h + 1) & 255)
        if (g_thr[h].table == table || !g_thr[h].table) { g_thr[h].table = table; g_thr[h].us += us; ++g_thr[h].calls; return; }
}

extern "C" { int g_r0AdpcmOld = 0, g_r0SndPassLog = 0; unsigned g_r0SndPass[8]; }
static struct { unsigned n, frames, long8, gaps; double cpu, max, gap; unsigned maxFrames; } s_sp;
static unsigned R0ThrCpuUs(void) { SceKernelThreadInfo i; memset(&i, 0, sizeof(i)); i.size = sizeof(i); return sceKernelGetThreadInfo(sceKernelGetThreadId(), &i) < 0 ? 0u : (unsigned)i.runClocks; }
extern "C" void R0SndMark(int slot) { const unsigned t = R0ThreadProfNow(); if (slot) g_r0SndPass[slot] += t - g_r0SndPass[6]; g_r0SndPass[6] = t; }

#include "SoundFL/source/r0_mixfast.h"
extern "C" { int g_r0MixOld = 0, g_r0MixCheck = 0; }
extern "C" void R0MixCheck(const short* d, const int* m, unsigned n, const int* g, int t0, int t1, unsigned rate)
{
    static int a[4096], b[4096]; static unsigned s_n, s_bad; int ga[2] = { g[0], g[1] }, gb[2] = { g[0], g[1] };
    if (n > 2048) return;
    memcpy(a, m, n * 8); memcpy(b, m, n * 8); R0MixMonoRef(d, a, n, ga, t0, t1, rate); R0MixMono(d, b, n, gb, t0, t1, rate);
    ++s_n; if (memcmp(a, b, n * 8) || ga[0] != gb[0] || ga[1] != gb[1]) ++s_bad;
    if (s_n % 20000 == 0 || (s_bad && s_bad < 5)) Stage4Log("R0MIXCHECK blocks=%u different=%u", s_n, s_bad);
}
static unsigned s_ph[5], s_phT, s_obT, s_obMax, s_obN; static int s_obI;
extern "C" void R0SndPhase(int k) { const unsigned t = R0ThreadProfNow(); if (k) { s_ph[k] += t - s_phT; if (k == 3) ++s_ph[0]; } s_phT = t; }
extern "C" void R0SndObj(int i) { const unsigned t = R0ThreadProfNow(); if (i >= 0) { const unsigned d = t - s_obT; if (d > s_obMax) { s_obMax = d; s_obI = i; } if (d > 500) ++s_obN; } s_obT = t; }
extern "C" unsigned R0SndPassBegin(void) { g_r0SndPass[7] = 0; memset(s_ph, 0, sizeof(s_ph)); s_obMax = s_obN = 0; s_obI = -1; g_r0SndPass[0] = g_r0SndPass[2] = g_r0SndPass[3] = 0; g_r0SndPass[1] = R0ThreadProfNow(); return R0ThrCpuUs(); }
extern "C" void R0SndPassEnd(unsigned begin, int objects)
{
    const unsigned now = R0ThreadProfNow(); const double ms = (R0ThrCpuUs() - begin) / 1000.0, wall = (now - g_r0SndPass[1]) / 1000.0; const unsigned f = g_r0SndPass[0];
    static unsigned s_last; const double gap = s_last ? (now - s_last) / 1000.0 : 0.0; s_last = now;
    ++s_sp.n; s_sp.frames += f; s_sp.cpu += ms; if (ms > s_sp.max) { s_sp.max = ms; s_sp.maxFrames = f; } if (ms > 8.0) ++s_sp.long8; if (gap > s_sp.gap) s_sp.gap = gap; if (gap > 60.0) ++s_sp.gaps;
    if (gap > 60.0 || ms > 8.0 || wall > 25.0)
        Stage4Log("R0SNDPASS t=%.3f s gap=%.1f ms (asleep %.1f, lock %.1f, pass %.1f of which on a core %.1f: decoder %.1f, file %.1f; parameters %.1f, position %.1f, packets %.1f, write %.1f, %u filled; longest object %d %.1f, over 0.5 ms %u) mixed=%u objects=%d decoded=%u frames", now / 1000000.0, gap, g_r0SndPass[4] / 1000.0, g_r0SndPass[5] / 1000.0, wall, ms, g_r0SndPass[2] / 1000.0, g_r0SndPass[3] / 1000.0, s_ph[1] / 1000.0, s_ph[2] / 1000.0, s_ph[3] / 1000.0, s_ph[4] / 1000.0, s_ph[0], s_obI, s_obMax / 1000.0, s_obN, g_r0SndPass[7], objects, f);
    g_r0SndPass[4] = g_r0SndPass[5] = 0; R0SndMark(0);
    if (s_sp.n >= 400) { Stage4Log("R0SNDPASS sum n=%u cpu mean=%.3f max=%.1f ms (%u frames) above8=%u decoded=%u frames longest gap=%.1f ms, over 60 ms %u, old=%d", s_sp.n, s_sp.cpu / s_sp.n, s_sp.max, s_sp.maxFrames, s_sp.long8, s_sp.frames, s_sp.gap, s_sp.gaps, g_r0AdpcmOld); memset(&s_sp, 0, sizeof(s_sp)); }
}
extern "C" { unsigned g_r0SndT[4]; }
extern "C" { extern unsigned g_r0LeafClasses, g_r0LeafUpdates, g_r0LeafParts; }
extern "C" { extern unsigned g_r0TriCopyHit, g_r0TriCopyMiss, g_r0TriCopyBad, g_r0TriCopyPolys; }
extern "C" void R0ThreadProfLine(double nf)
{
    Stage4Log("R0TRICOPY hits=%.1f/f misses=%.1f/f polys=%.0f/f wrong=%u", g_r0TriCopyHit / nf, g_r0TriCopyMiss / nf, g_r0TriCopyPolys / nf, g_r0TriCopyBad);
    g_r0TriCopyHit = g_r0TriCopyMiss = g_r0TriCopyPolys = 0;
    Stage4Log("R0SNDT wait=%.3f voices=%.3f output=%.3f ms/frame longestWait=%.2f ms", g_r0SndT[0] / nf / 1000.0, g_r0SndT[1] / nf / 1000.0, g_r0SndT[2] / nf / 1000.0, g_r0SndT[3] / 1000.0);
    g_r0SndT[0] = g_r0SndT[1] = g_r0SndT[2] = g_r0SndT[3] = 0;
    Stage4Log("R0LEAF classes=%.1f/f updated=%.1f/f leaves=%.0f/f", g_r0LeafClasses / nf, g_r0LeafUpdates / nf, g_r0LeafParts / nf);
    g_r0LeafClasses = g_r0LeafUpdates = g_r0LeafParts = 0;
    if (!g_r0RProf) return;
    char b[900]; int o = 0; b[0] = 0; double all = 0;
    for (int i = 0; i < 256; ++i) all += g_thr[i].us;
    for (int line = 0; line < 2; ++line) { o = 0; b[0] = 0;
    for (int n = 0; n < 22; ++n)
    {
        int m = -1;
        for (int i = 0; i < 256; ++i) if (g_thr[i].us && (m < 0 || g_thr[i].us > g_thr[m].us)) m = i;
        if (m < 0 || o > (int)sizeof(b) - 48) break;
        o += snprintf(b + o, sizeof(b) - o, " %08x=%.3f/%.1f", (unsigned)(uintptr_t)g_thr[m].table, g_thr[m].us / nf / 1000.0, g_thr[m].calls / nf);
        g_thr[m].us = 0;
    }
    Stage4Log("R0OBJ base=%08x all=%.2f |%s", (unsigned)(uintptr_t)&Stage4ProfEnter, all / nf / 1000.0, b);
    }
    for (int i = 0; i < 256; ++i) g_thr[i].us = g_thr[i].calls = 0;
}
#else
extern "C" void R0ThreadProfLine(double) {}
#endif
