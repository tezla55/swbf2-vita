
#include <stdio.h>
#include <string.h>
#include <stdint.h>

extern "C" void Stage4Log(const char* fmt, ...);

#include "r0_names.h"

#define R0_STATE_MAX 320
#define R0_TEX_MAX   512
#define R0_SHADER_MAX 512
#define R0_FVF_MAX   128
#define R0_VFMT_MAX  128

extern "C" int g_r0Shaders = 0;

static unsigned long long s_api[R0_API_COUNT];
static unsigned long long s_drawCalls[4];
static unsigned long long s_drawPrims[4];
static unsigned long long s_drawVerts[4];
static unsigned long long s_stateCalls[R0_STATE_MAX];
static unsigned long long s_stateChanges[R0_STATE_MAX];
static unsigned int s_stateLast[R0_STATE_MAX];
static unsigned char s_stateSeen[R0_STATE_MAX];
static unsigned long long s_stageCalls;
static unsigned long long s_stageChanges;
static unsigned int s_stageLast[16][16];
static unsigned char s_stageSeen[16][16];

struct R0Tex { unsigned w, h; int fmt; unsigned long long n; };
static R0Tex s_tex[R0_TEX_MAX];
static int s_texCount;
static unsigned long long s_texCalls;

struct R0Fmt { unsigned vb, vi; unsigned long long n; };
static R0Fmt s_fmt[R0_VFMT_MAX];
static int s_fmtCount;

struct R0Fvf { unsigned v; unsigned long long n; };
static R0Fvf s_fvf[R0_FVF_MAX];
static int s_fvfCount;

struct R0Sh { unsigned hash; unsigned size; unsigned pipe; unsigned long long n; };
static R0Sh s_vsh[R0_SHADER_MAX];
static R0Sh s_psh[R0_SHADER_MAX];
static int s_vshCount, s_pshCount;
static unsigned long long s_vshCalls, s_pshCalls;
static unsigned s_curPipe;
static unsigned long long s_pipeSeen[16];

static int s_skyR = -1, s_skyG, s_skyB;
static unsigned long long s_traceLines;

static unsigned Fnv1a(const void* p, unsigned n)
{
    const unsigned char* b = (const unsigned char*)p;
    unsigned h = 2166136261u;
    for (unsigned i = 0; i < n; ++i)
    {
        h ^= b[i];
        h *= 16777619u;
    }
    return h;
}

extern "C" {

void R0Api(int idx)
{
    if (idx >= 0 && idx < R0_API_COUNT)
    {
        ++s_api[idx];
    }
}

void R0Draw(int kind, int primType, unsigned prims, unsigned verts)
{
    (void)primType;
    if (kind < 0 || kind > 3)
    {
        kind = 0;
    }
    ++s_drawCalls[kind];
    s_drawPrims[kind] += prims;
    s_drawVerts[kind] += verts;
}

void R0SetState(int state, unsigned value)
{
    if (state < 0 || state >= R0_STATE_MAX)
    {
        return;
    }
    ++s_stateCalls[state];
    if (!s_stateSeen[state] || s_stateLast[state] != value)
    {
        s_stateSeen[state] = 1;
        s_stateLast[state] = value;
        ++s_stateChanges[state];
    }
}

void R0StageState(unsigned stage, int type, unsigned value)
{
    ++s_stageCalls;
    if (stage < 16 && type >= 0 && type < 16)
    {
        if (!s_stageSeen[stage][type] || s_stageLast[stage][type] != value)
        {
            s_stageSeen[stage][type] = 1;
            s_stageLast[stage][type] = value;
            ++s_stageChanges;
        }
    }
}

void R0Fvf(unsigned fvf)
{
    for (int i = 0; i < s_fvfCount; ++i)
    {
        if (s_fvf[i].v == fvf)
        {
            ++s_fvf[i].n;
            return;
        }
    }
    if (s_fvfCount < R0_FVF_MAX)
    {
        s_fvf[s_fvfCount].v = fvf;
        s_fvf[s_fvfCount].n = 1;
        ++s_fvfCount;
    }
}

void R0Texture(unsigned w, unsigned h, int fmt)
{
    ++s_texCalls;
    for (int i = 0; i < s_texCount; ++i)
    {
        if (s_tex[i].w == w && s_tex[i].h == h && s_tex[i].fmt == fmt)
        {
            ++s_tex[i].n;
            return;
        }
    }
    if (s_texCount < R0_TEX_MAX)
    {
        s_tex[s_texCount].w = w;
        s_tex[s_texCount].h = h;
        s_tex[s_texCount].fmt = fmt;
        s_tex[s_texCount].n = 1;
        ++s_texCount;
    }
}

void R0VFormat(unsigned vb, unsigned vi)
{
    for (int i = 0; i < s_fmtCount; ++i)
    {
        if (s_fmt[i].vb == vb && s_fmt[i].vi == vi)
        {
            ++s_fmt[i].n;
            return;
        }
    }
    if (s_fmtCount < R0_VFMT_MAX)
    {
        s_fmt[s_fmtCount].vb = vb;
        s_fmt[s_fmtCount].vi = vi;
        s_fmt[s_fmtCount].n = 1;
        ++s_fmtCount;
    }
}

static void AddShader(R0Sh* table, int* count, unsigned long long* calls,
                      const void* code, unsigned size)
{
    if (!code || !size)
    {
        return;
    }
    ++*calls;
    const unsigned hash = Fnv1a(code, size);
    for (int i = 0; i < *count; ++i)
    {
        if (table[i].hash == hash)
        {
            ++table[i].n;
            return;
        }
    }
    if (*count < R0_SHADER_MAX)
    {
        table[*count].hash = hash;
        table[*count].size = size;
        table[*count].pipe = s_curPipe;
        table[*count].n = 1;
        ++*count;
    }
}

void R0Pipeline(unsigned pipeline)
{
    s_curPipe = pipeline;
    if (pipeline < 16)
    {
        ++s_pipeSeen[pipeline];
    }
}

void R0VShader(const void* code, unsigned size) { AddShader(s_vsh, &s_vshCount, &s_vshCalls, code, size); }
void R0PShader(const void* code, unsigned size) { AddShader(s_psh, &s_pshCount, &s_pshCalls, code, size); }

void R0SkyColor(int r, int g, int b)
{
    if (r < 0) r = 0; if (r > 255) r = 255;
    if (g < 0) g = 0; if (g > 255) g = 255;
    if (b < 0) b = 0; if (b > 255) b = 255;
    s_skyR = r; s_skyG = g; s_skyB = b;
}

void R0Trace(const char* line)
{
    if (!line)
    {
        return;
    }
    if (strncmp(line, "pcRedShader [", 13) == 0 ||
        strncmp(line, "pcRedShaderDef [", 16) == 0 ||
        strncmp(line, "Error: pcRedShader", 18) == 0)
    {
        ++s_traceLines;
        Stage4Log("R0DEV %s", line);
    }
}

static void Dump(unsigned frame, int finalDump)
{
    unsigned long long apiTotal = 0;
    for (int i = 0; i < R0_API_COUNT; ++i)
    {
        apiTotal += s_api[i];
    }
    Stage4Log("R0DEV BEGIN frame=%u final=%d api_total=%llu drawCalls=%llu",
              frame, finalDump, apiTotal,
              s_drawCalls[0] + s_drawCalls[1] + s_drawCalls[2] + s_drawCalls[3]);

    for (int i = 0; i < R0_API_COUNT; ++i)
    {
        if (s_api[i] || finalDump)
        {
            Stage4Log("R0DEV API %s=%llu", kR0ApiNames[i], s_api[i]);
        }
    }
    for (int k = 0; k < 4; ++k)
    {
        Stage4Log("R0DEV DRAW kind=%d calls=%llu prims=%llu verts=%llu",
                  k, s_drawCalls[k], s_drawPrims[k], s_drawVerts[k]);
    }
    for (int i = 0; i < R0_STATE_MAX; ++i)
    {
        if (s_stateCalls[i])
        {
            Stage4Log("R0DEV STATE id=%d calls=%llu changes=%llu last=0x%08x",
                      i, s_stateCalls[i], s_stateChanges[i], s_stateLast[i]);
        }
    }
    Stage4Log("R0DEV STAGESTATE calls=%llu changes=%llu", s_stageCalls, s_stageChanges);
    for (int i = 0; i < s_fvfCount; ++i)
    {
        Stage4Log("R0DEV FVF value=0x%08x n=%llu", s_fvf[i].v, s_fvf[i].n);
    }
    for (int i = 0; i < s_fmtCount; ++i)
    {
        Stage4Log("R0DEV VFORMAT vbuf=0x%08x vinput=0x%08x n=%llu",
                  s_fmt[i].vb, s_fmt[i].vi, s_fmt[i].n);
    }
    Stage4Log("R0DEV TEX calls=%llu distinct=%d", s_texCalls, s_texCount);
    for (int i = 0; i < s_texCount; ++i)
    {
        Stage4Log("R0DEV TEX %ux%u fmt=%d n=%llu",
                  s_tex[i].w, s_tex[i].h, s_tex[i].fmt, s_tex[i].n);
    }
    Stage4Log("R0DEV VSH calls=%llu distinct=%d", s_vshCalls, s_vshCount);
    for (int i = 0; i < s_vshCount; ++i)
    {
        Stage4Log("R0DEV VSH hash=%08x size=%u pipe=%u n=%llu",
                  s_vsh[i].hash, s_vsh[i].size, s_vsh[i].pipe, s_vsh[i].n);
    }
    Stage4Log("R0DEV PSH calls=%llu distinct=%d", s_pshCalls, s_pshCount);
    for (int i = 0; i < s_pshCount; ++i)
    {
        Stage4Log("R0DEV PSH hash=%08x size=%u pipe=%u n=%llu",
                  s_psh[i].hash, s_psh[i].size, s_psh[i].pipe, s_psh[i].n);
    }
    Stage4Log("R0DEV SKY r=%d g=%d b=%d traceLines=%llu", s_skyR, s_skyG, s_skyB, s_traceLines);
    for (int i = 0; i < 16; ++i)
    {
        if (s_pipeSeen[i])
        {
            Stage4Log("R0DEV PIPE id=%d sections=%llu", i, s_pipeSeen[i]);
        }
    }
    Stage4Log("R0DEV END frame=%u", frame);
}

void R0DevlogFrame(unsigned frame)
{
    if (frame == 300 || frame == 900 || frame == 1800 ||
        (frame > 1800 && (frame % 1800) == 0))
    {
        Dump(frame, 0);
    }
}

void R0DevlogEnd(void)
{
    Dump(0, 1);
}

int R0SkyR(void) { return s_skyR; }
int R0SkyG(void) { return s_skyG; }
int R0SkyB(void) { return s_skyB; }

}

#include <stdarg.h>
extern "C" void vgl_prof_log(const char* fmt, ...)
{
    char buf[300];
    va_list ap; va_start(ap, fmt); vsnprintf(buf, sizeof(buf), fmt, ap); va_end(ap);
    size_t n = strlen(buf); while (n && (buf[n - 1] == '\n')) buf[--n] = 0;
    if (buf[0] != '-') Stage4Log("VGLPROF %s", buf);
}
