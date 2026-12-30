extern "C" { extern int vgl_r0_prof; extern unsigned int vgl_r0_t[8]; }

#include <arm_neon.h>
#include <vitaGL.h>
#include <vitashark.h>
#include <psp2/shacccg.h>
#include <psp2/kernel/clib.h>
#include <malloc.h>
#include <psp2/gxm.h>
#include <psp2/io/stat.h>
#include <psp2/io/fcntl.h>
#include <psp2/io/dirent.h>
#include <psp2/display.h>
#include <d3d9.h>
#include <stdio.h>
#include <stdlib.h>
#include <malloc.h>
#include <string.h>
#include <math.h>
#include <vector>
#include <map>
#include <set>
#include <algorithm>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/kernel/sysmem.h>
#include <string>
#include "r0_sm1.h"
#include "RedEngineFL/Graphics/PC/r0_partmask.h"

#include "RedEngineFL/Graphics/PC/pcRedRenderer.h"

extern "C" void Stage4Log(const char* fmt, ...);
extern "C" { extern void (*vgl_r0_log)(const char*, ...); extern int vgl_r0_memguard; extern int vgl_r0_mspace_lock __attribute__((weak)); extern unsigned vgl_r0_mspace_waits __attribute__((weak)); }
int g_r0NoMspLock = 0;
int g_r0MemGuard = 0;
extern "C" int R0SkyR(void);
extern "C" int R0SkyG(void);
extern "C" int R0SkyB(void);

extern "C" int g_r0World = 0;
int g_cullOff = 0;

enum
{
    MT_CLEAR = 1, MT_SETRT, MT_STRETCH, MT_PRESENT, MT_XFORM, MT_VSC, MT_LIGHT, MT_LIGHTEN, MT_RS, MT_TSS,
    MT_SS, MT_TEX, MT_STREAM, MT_IDX, MT_DECL, MT_VS, MT_PS, MT_PSC, MT_VP, MT_DIP, MT_DP, MT_BUF,
    MT_PHASE, MT_SKYPASS, MT_IFACEPASS, MT_WALKMS, MT_MOVIE, MT_FLARE, MT_TGTRGN
};

static int g_mtMode = 2;
static int g_mtActive = 0;
static int g_mtInPlay = 0;

extern "C" { unsigned g_r0WkLo = 0, g_r0WkHi = 0; }
static inline bool R0OnWorker()
{
    const unsigned sp = (unsigned)__builtin_frame_address(0);
    return sp - g_r0WkLo < g_r0WkHi - g_r0WkLo;
}
static inline bool R0MtRec() { return g_mtActive && !g_mtInPlay && !R0OnWorker(); }
static void R0MtRecBuf(int isVB, void* b, unsigned off, unsigned size, const unsigned char* src);
static void R0MtRecHook(unsigned op, unsigned v);
extern "C" void R0FlareSample(void* src, void* dst, int outX, int outY, int inX, int inY);
static unsigned* R0MtPut(unsigned op, unsigned words);
extern "C" { unsigned g_r0FlareLogEvery = 300; }
static int g_flareLog = 0, g_flareLogPosT = 0;
static int g_flareDrainTest = 0; extern "C" void R0SetFlareDrainTest(int v) { g_flareDrainTest = v; }
static int g_flareNoZ = 0;
static int g_stretchFlip = 0; extern "C" void R0SetStretchFlip(int on) { g_stretchFlip = on; }
static int g_flareVis = 0;
extern "C" void R0SetFlareVis(int on) { g_flareVis = on; }
extern "C" void R0SetFlareNoZ(int on) { g_flareNoZ = on; }
static void R0MtDrain();
extern "C" void R0SetMt(int v) { g_mtMode = v; }
extern "C" void R0MtDrainC(void) { R0MtDrain(); }
extern "C" void R0NewWrapFlush(void);
int g_useDebug = 0;
static int g_yFlip = 0;

static int g_r0ItemCount = 0;
extern "C" void R0ThreadProfLine(double nf);
extern "C" { extern unsigned g_r0VfGrid, g_r0VfGridBad, g_r0VfBox, g_r0VfBoxBad; }
extern "C" { void R0FixClkFrame(void); extern int g_r0CpuVerify; extern unsigned g_r0VfN, g_r0VfBad, g_r0VfTiny, g_r0VfPair, g_r0VfPairBad; }
extern "C" { extern unsigned g_r0HpOps, g_r0HpWalk, g_r0HpMax; }
extern "C" int g_r0CpuOld;
static unsigned g_ptrFull = 0;

extern "C" int g_r0ItemFast = 0;
extern "C" int g_r0ItemVerify = 0;
extern "C" void R0SetItemCount(int v) { g_r0ItemCount = v; }
extern "C" void R0SetItemFast(int v) { g_r0ItemFast = v; }
extern "C" void R0SetItemVerify(int v) { g_r0ItemVerify = v; }
extern "C" int R0ItemFast(void) { return g_r0ItemFast; }
extern "C" int R0ItemVerify(void) { return g_r0ItemVerify; }

static unsigned g_mtOpN[64];
static unsigned long long g_mtOpVscRegs;
static unsigned long long g_mtOpPscRegs;
static unsigned long long g_mtOpBufBytes;
static unsigned long long g_mtHash = 1469598103934665603ULL;
static unsigned long long g_mtHashS = 1469598103934665603ULL;
static unsigned long long g_mtHashC = 1469598103934665603ULL;
static unsigned g_mtHashDraws;

extern "C" unsigned g_r0VsMismatch, g_r0VsUploads, g_r0VsRegs, g_r0VsSkips;
extern "C" unsigned g_r0TexHit, g_r0TexMiss;

static inline unsigned long long R0HashMix(unsigned long long h, unsigned v)
{
    h ^= v;
    h *= 1099511628211ULL;
    return h;
}
static unsigned long long R0HashBlock(unsigned long long h, const void* p, unsigned bytes)
{
    const unsigned* w = (const unsigned*)p;
    const unsigned n = bytes / 4;
    for (unsigned i = 0; i < n; ++i)
    {
        h ^= w[i];
        h *= 1099511628211ULL;
    }
    return h;
}

static int g_pfOldPath = 0;
static int g_pfNoTime = 1;
extern "C" void R0SetPerfOld(int v) { g_pfOldPath = v; }
extern "C" void R0SetPerfNoTime(int v) { g_pfNoTime = v; }

static unsigned long long g_glCalls = 0;
static inline unsigned long long R0NowUs(void) { return (unsigned long long)sceKernelGetProcessTimeWide(); }
static inline unsigned long long R0TUs(void) { return g_pfNoTime ? 0ull : R0NowUs(); }

struct R0PerfWin
{
    unsigned long long xlateUs, constUs, texUs, stateUs, drawUs, bufUs, fixedUs; unsigned constRegsDummy_;
    unsigned long long constBytes, bufBytes;
    double walkMs, swapMs;
    unsigned draws, progSw, texBinds, texSkip, constSkip, cNoLoc, cNoReg, cUp, constRegs, uploads;
};
static R0PerfWin g_pw;
static unsigned long long g_idxAll = 0;

static unsigned long long g_winDraws = 0, g_winTris = 0, g_winAlpha = 0, g_winFsCopy = 0;
static unsigned long long g_winIdxPrev = 0, g_winScenesPrev = 0;
static unsigned g_fsCopy = 0;
extern volatile unsigned int vgl_r0_scenes;
static unsigned long long R0DrawClk(void) { return R0TUs(); }
static void R0DrawAdd(unsigned long long t0) { if (!g_pfNoTime) g_pw.drawUs += R0NowUs() - t0; }
static unsigned g_pwFrames = 0;

enum {
    GLC_ENABLE = 0, GLC_DISABLE, GLC_DEPTHFUNC, GLC_DEPTHMASK, GLC_COLORMASK, GLC_BLENDFUNC,
    GLC_BLENDEQ, GLC_FRONTFACE, GLC_STENCILMASK, GLC_STENCILFUNC, GLC_STENCILOP, GLC_USEPROG,
    GLC_U1I, GLC_U1F, GLC_U4F, GLC_U4FV, GLC_BINDTEX, GLC_ACTIVETEX, GLC_TEXPARAM,
    GLC_ENABLEATTR, GLC_DISABLEATTR, GLC_ATTRPTR, GLC_BINDBUF, GLC_BUFFERDATA,
    GLC_DRAW, GLC_CLEAR, GLC_CLEARCOLOR, GLC_COUNT
};
static const char* const kGlcName[GLC_COUNT] = {
    "enable", "disable", "depthFunc", "depthMask", "colorMask", "blendFunc",
    "blendEq", "frontFace", "stencilMask", "stencilFunc", "stencilOp", "useProg",
    "u1i", "u1f", "u4f", "u4fv", "bindTex", "activeTex", "texParam",
    "enableAttr", "disableAttr", "attrPtr", "bindBuf", "bufferData",
    "draw", "clear", "clearColor"
};
static unsigned long long g_glc[GLC_COUNT];
static unsigned long long g_glcPrev[GLC_COUNT];
static int g_glCount = 0;
extern "C" void R0SetGlCount(int v) { g_glCount = v; }

#define glEnable(...) (++g_glCalls, ++g_glc[GLC_ENABLE], glEnable(__VA_ARGS__))
#define glDisable(...) (++g_glCalls, ++g_glc[GLC_DISABLE], glDisable(__VA_ARGS__))
#define glDepthFunc(...) (++g_glCalls, ++g_glc[GLC_DEPTHFUNC], glDepthFunc(__VA_ARGS__))
#define glDepthMask(...) (++g_glCalls, ++g_glc[GLC_DEPTHMASK], glDepthMask(__VA_ARGS__))
#define glColorMask(...) (++g_glCalls, ++g_glc[GLC_COLORMASK], glColorMask(__VA_ARGS__))
#define glBlendFunc(...) (++g_glCalls, ++g_glc[GLC_BLENDFUNC], glBlendFunc(__VA_ARGS__))
#define glBlendEquation(...) (++g_glCalls, ++g_glc[GLC_BLENDEQ], glBlendEquation(__VA_ARGS__))
#define glFrontFace(...) (++g_glCalls, ++g_glc[GLC_FRONTFACE], glFrontFace(__VA_ARGS__))
#define glStencilMask(...) (++g_glCalls, ++g_glc[GLC_STENCILMASK], glStencilMask(__VA_ARGS__))
#define glStencilFuncSeparate(...) (++g_glCalls, ++g_glc[GLC_STENCILFUNC], glStencilFuncSeparate(__VA_ARGS__))
#define glStencilOpSeparate(...) (++g_glCalls, ++g_glc[GLC_STENCILOP], glStencilOpSeparate(__VA_ARGS__))
#define glUseProgram(...) (++g_glCalls, ++g_glc[GLC_USEPROG], glUseProgram(__VA_ARGS__))
#define glUniform1i(...) (++g_glCalls, ++g_glc[GLC_U1I], glUniform1i(__VA_ARGS__))
#define glUniform1f(...) (++g_glCalls, ++g_glc[GLC_U1F], glUniform1f(__VA_ARGS__))
#define glUniform4f(...) (++g_glCalls, ++g_glc[GLC_U4F], glUniform4f(__VA_ARGS__))
#define glUniform4fv(...) (++g_glCalls, ++g_glc[GLC_U4FV], glUniform4fv(__VA_ARGS__))
#define glBindTexture(...) (++g_glCalls, ++g_glc[GLC_BINDTEX], glBindTexture(__VA_ARGS__))
#define glActiveTexture(...) (++g_glCalls, ++g_glc[GLC_ACTIVETEX], glActiveTexture(__VA_ARGS__))
#define glTexParameteri(...) (++g_glCalls, ++g_glc[GLC_TEXPARAM], glTexParameteri(__VA_ARGS__))
#define glEnableVertexAttribArray(...) (++g_glCalls, ++g_glc[GLC_ENABLEATTR], glEnableVertexAttribArray(__VA_ARGS__))
#define glDisableVertexAttribArray(...) (++g_glCalls, ++g_glc[GLC_DISABLEATTR], glDisableVertexAttribArray(__VA_ARGS__))
#define glVertexAttribPointer(...) (++g_glCalls, ++g_glc[GLC_ATTRPTR], glVertexAttribPointer(__VA_ARGS__))
#define glBindBuffer(...) (++g_glCalls, ++g_glc[GLC_BINDBUF], glBindBuffer(__VA_ARGS__))
#define glBufferData(...) (++g_glCalls, ++g_glc[GLC_BUFFERDATA], ++g_pw.uploads, glBufferData(__VA_ARGS__))
static unsigned long long R0DrawClk(void);
static void R0DrawAdd(unsigned long long t0);

static int g_gpuProbe = 0;
extern "C" void R0SetGpuProbe(int v) { g_gpuProbe = v; }
#define R0GPUPROBE() do { if (g_gpuProbe) { glEnable(GL_SCISSOR_TEST); glScissor(0, 0, 8, 8); } } while (0)
static unsigned g_r0VglDraws = 0;
static unsigned g_sceneLogAt = 0;
static unsigned g_sceneLogEvery = 0;
static inline bool R0SceneLogOn(unsigned f) { return g_sceneLogAt && f >= g_sceneLogAt && (g_sceneLogEvery ? (f - g_sceneLogAt) % g_sceneLogEvery == 0 : f < g_sceneLogAt + 2); }

static int g_worldPend = 0;

static float g_drN = 0.0f, g_drF = 1.0f;
static inline void R0DepthRange(float n, float f) { g_drN = n; g_drF = f; glDepthRangef(n, f); }
#define glDepthRangef(n, f) R0DepthRange(n, f)
static void R0PendFlushSlow(void);
#define R0PENDFLUSH() do { if (g_worldPend) R0PendFlushSlow(); } while (0)
#define glDrawElements(...) do { R0PENDFLUSH(); ++g_glCalls; ++g_glc[GLC_DRAW]; ++g_r0VglDraws; R0GPUPROBE(); const unsigned long long r0dt0_ = R0DrawClk(); glDrawElements(__VA_ARGS__); R0DrawAdd(r0dt0_); } while (0)
#define glDrawArrays(...) do { R0PENDFLUSH(); ++g_glCalls; ++g_glc[GLC_DRAW]; R0GPUPROBE(); const unsigned long long r0dt0_ = R0DrawClk(); glDrawArrays(__VA_ARGS__); R0DrawAdd(r0dt0_); } while (0)
#define glClear(...) (++g_glCalls, ++g_glc[GLC_CLEAR], glClear(__VA_ARGS__))
#define glClearColor(...) (++g_glCalls, ++g_glc[GLC_CLEARCOLOR], glClearColor(__VA_ARGS__))

struct R0GlShadow
{
    int cull, frontCw;
    int depthEn, depthFunc, depthMask;
    int blendEn, blendSrc, blendDst, blendOp;
    int colMask;
    int stencilEn, stencilMask, stencilRef, stencilFunc;
    int stencilTwo;
    int stencilOps[2][3];
    GLuint prog;
    int unit;
    GLuint tex[8];
};
static R0GlShadow g_gls;

int g_r0CmpOld = 0;
unsigned g_r0VfConst = 0, g_r0VfConstBad = 0;
int g_r0ConstOld = 0;
int g_r0FlatTex = 0;
typedef unsigned __attribute__((may_alias)) R0U32a;
static inline __attribute__((always_inline)) bool R0Same16(const void* a, const void* b)
{
    const R0U32a* x = (const R0U32a*)a; const R0U32a* y = (const R0U32a*)b;
    return x[0] == y[0] && (((x[1] ^ y[1]) | (x[2] ^ y[2]) | (x[3] ^ y[3])) == 0);
}

int g_r0RecOld = 0, g_r0PlayOld = 0, g_r0RecVerify = 0;
#include <arm_neon.h>
static unsigned g_rvN = 0, g_rvBad = 0;
static inline __attribute__((always_inline)) void R0Pld(const void* p) { __asm__ volatile("pld [%0]" : : "r"(p)); }

static inline __attribute__((always_inline)) void R0Copy16(void* d, const void* a) { vst1q_u8((uint8_t*)d, vld1q_u8((const uint8_t*)a)); }
static void R0CopyAhead(void* dst, const void* src, unsigned n)
{
    uint8_t* d = (uint8_t*)dst; const uint8_t* a = (const uint8_t*)src;
    for (; n >= 32; n -= 32, d += 32, a += 32)
    {
        R0Pld(d + 256); R0Pld(a + 128);
        const uint8x16_t x = vld1q_u8(a), y = vld1q_u8(a + 16);
        vst1q_u8(d, x); vst1q_u8(d + 16, y);
    }
    if (n) memcpy(d, a, n);
}

static inline void R0DiffMask(const float (*o)[4], const float* p, unsigned n, unsigned* m)
{
    static const uint8_t kBit[8] = { 1, 2, 4, 8, 16, 32, 64, 128 };
    m[0] = m[1] = m[2] = 0;
    unsigned i = 0;
    if (n >= 8)
    {
        const uint8x8_t bits = vld1_u8(kBit);
        for (; i + 8 <= n; i += 8)
        {
            const uint8_t* a = (const uint8_t*)o[i]; const uint8_t* b = (const uint8_t*)(p + i * 4);
#define R0_D(k) const uint32x4_t x##k = vreinterpretq_u32_u8(veorq_u8(vld1q_u8(a + k * 16), vld1q_u8(b + k * 16))); const uint32x2_t h##k = vorr_u32(vget_low_u32(x##k), vget_high_u32(x##k))
            R0_D(0); R0_D(1); R0_D(2); R0_D(3); R0_D(4); R0_D(5); R0_D(6); R0_D(7);
#undef R0_D
            const uint32x4_t q0 = vcombine_u32(vpmax_u32(h0, h1), vpmax_u32(h2, h3)), q1 = vcombine_u32(vpmax_u32(h4, h5), vpmax_u32(h6, h7));
            const uint16x8_t w = vcombine_u16(vmovn_u32(vtstq_u32(q0, q0)), vmovn_u32(vtstq_u32(q1, q1)));
            uint8x8_t c = vand_u8(vmovn_u16(w), bits);
            c = vpadd_u8(c, c); c = vpadd_u8(c, c); c = vpadd_u8(c, c);
            unsigned g; __asm__("vmov.32 %0, %P1[0]" : "=r"(g) : "w"(c));
            m[i >> 5] |= (g & 255u) << (i & 31);
        }
    }
    for (; i < n; ++i) if (!R0Same16(o[i], p + i * 4)) m[i >> 5] |= 1u << (i & 31);
}
int g_unifDedup = 1;
static unsigned long long g_unifSkipRegs = 0;
static int g_glCache = 1;
extern "C" void R0SetGlCache(int v) { g_glCache = v; }

static int g_glSafe = 0, g_glSafeDry = 0;
extern "C" void R0SetGlSafe(int v) { g_glSafe = v; }
extern "C" void R0SetGlSafeDry(int v) { g_glSafeDry = v; }
static unsigned g_glSafeHazD = 0, g_glSafeHazS = 0, g_glSafeOff = 0;
static unsigned long long g_glSafeForeign = 0, g_glSafeForeignArr = 0;
static unsigned g_glSafeProgs = 0;
static unsigned g_glSafeProgTot = 0;
static GLuint g_glBoundV = 0xFFFFFFFFu, g_glBoundI = 0xFFFFFFFFu;
struct R0AttrShadow { GLuint buf; long long off; int size; GLenum type; int norm; int stride; unsigned char have; };
static R0AttrShadow g_attrS[16];
static unsigned g_attrOn = 0;
static inline void R0AttrCacheReset(void)
{
    g_attrOn = 0;
    for (int i = 0; i < 16; ++i) g_attrS[i].have = 0;
    g_glBoundV = g_glBoundI = 0xFFFFFFFFu;
}

static inline void R0GlBindBufC(GLenum target, GLuint b)
{
    GLuint& s = (target == GL_ARRAY_BUFFER) ? g_glBoundV : g_glBoundI;
    if (g_glCache) { if (s == b) return; s = b; }
    glBindBuffer(target, b);
}
static void R0GlForeign(void)
{
    if (g_glSafe)
    {
        ++g_glSafeForeign;
        for (int i = 0; i < 16; ++i)
            if (g_attrOn >> i & 1) ++g_glSafeForeignArr;
    }
    memset(&g_gls, 0xFF, sizeof(g_gls));
    R0AttrCacheReset();
}

static inline void R0GlCull(int on, int frontCw)
{
    if (g_pfOldPath || g_gls.cull != on)
    {
        if (on) glEnable(GL_CULL_FACE); else glDisable(GL_CULL_FACE);
        g_gls.cull = on;
    }
    if (g_pfOldPath || g_gls.frontCw != frontCw) { glFrontFace(frontCw ? GL_CW : GL_CCW); g_gls.frontCw = frontCw; }
}
static inline void R0GlDepth(int en, GLenum func, int write)
{
    if (g_pfOldPath || g_gls.depthEn != en)
    {
        if (en) glEnable(GL_DEPTH_TEST); else glDisable(GL_DEPTH_TEST);
        g_gls.depthEn = en;
    }
    if (g_pfOldPath || g_gls.depthFunc != (int)func) { glDepthFunc(func); g_gls.depthFunc = (int)func; }
    if (g_pfOldPath || g_gls.depthMask != write) { glDepthMask(write ? GL_TRUE : GL_FALSE); g_gls.depthMask = write; }
}
static inline void R0GlBlend(int en, GLenum src, GLenum dst, GLenum op)
{
    if (g_pfOldPath || g_gls.blendEn != en)
    {
        if (en) glEnable(GL_BLEND); else glDisable(GL_BLEND);
        g_gls.blendEn = en;
    }
    if (!en) return;
    if (g_pfOldPath || g_gls.blendSrc != (int)src || g_gls.blendDst != (int)dst)
    {
        glBlendFunc(src, dst);
        g_gls.blendSrc = (int)src; g_gls.blendDst = (int)dst;
    }
    if (g_pfOldPath || g_gls.blendOp != (int)op) { glBlendEquation(op); g_gls.blendOp = (int)op; }
}
static inline void R0GlColorMaskBits(int bits)
{
    if (!g_pfOldPath && g_gls.colMask == bits) return;
    glColorMask((bits & 1) != 0, (bits & 2) != 0, (bits & 4) != 0, (bits & 8) != 0);
    g_gls.colMask = bits;
}

int g_r0Cost = 0;
static std::map<unsigned, unsigned> g_psInstr;
static void R0PsInstrNote(unsigned ph, const unsigned char* gxp, unsigned n)
{
    if (n < 72 || memcmp(gxp, "GXP", 3) != 0) return;
    unsigned c; memcpy(&c, gxp + 60, 4);
    unsigned& e = g_psInstr[ph]; if (c > e) e = c;
}
static inline void R0GlUseProg(GLuint p)
{
    if (g_pfOldPath || g_gls.prog != p) { glUseProgram(p); g_gls.prog = p; ++g_pw.progSw; }
}
static inline void R0GlActiveUnit(int k)
{
    if (g_pfOldPath || g_gls.unit != k) { glActiveTexture(GL_TEXTURE0 + k); g_gls.unit = k; }
}
static inline void R0GlBindTex(int k, GLuint t)
{
    if (g_glCache)
    {

        if (g_gls.tex[k] == t) return;
        R0GlActiveUnit(k);
        glBindTexture(GL_TEXTURE_2D, t);
        g_gls.tex[k] = t;
        return;
    }
    R0GlActiveUnit(k);
    if (g_pfOldPath || g_gls.tex[k] != t) { glBindTexture(GL_TEXTURE_2D, t); g_gls.tex[k] = t; }
}

static int g_skyOn = 1;
static int g_fxOn = 3;
static int g_forcePrelit = 0;
static int g_alphaOn = 1;
static unsigned g_alphaDraws = 0;
static void R0SkyFadeHook(unsigned v);
static float g_vpZn = -1.0f, g_vpZf = -1.0f;
static int g_skyReady = 0;
static int g_skyPass = 0;
static int g_skyStars = 1;
extern "C" int R0SkyOn(void) { return g_skyOn; }

static int g_farTerr = 1, g_farLowRes = 0, g_skyPart = 1;
extern "C" int R0FarTerrOn(void) { return g_farTerr; }
extern "C" int R0FarLowRes(void);
extern "C" int R0SkyPartOn(void) { return g_skyPart; }
extern "C" void R0SetPerfSw(int farTerr, int farLowRes, int skyPart) { g_farTerr = farTerr; g_farLowRes = farLowRes; g_skyPart = skyPart; }
extern "C" int R0FxOn(void) { return g_fxOn; }
static int g_noWaterRefl = 0; extern "C" int R0NoWaterRefl(void) { return g_noWaterRefl; } extern "C" void R0SetNoWaterRefl(int v) { g_noWaterRefl = v; }
extern "C" void R0SetSky(int v) { g_skyOn = v; }
extern "C" void R0SetFx(int v) { g_fxOn = v; }
extern "C" void R0SetCullOff(int v) { g_cullOff = v; }
extern "C" void R0SetForcePrelit(int v) { g_forcePrelit = v; }
extern "C" void R0SetAlpha(int v) { g_alphaOn = v; }

static int g_frameWorld = 0;

static int g_skyLate = 0, g_skyLateWant = 1;
extern "C" void R0SetSkyLate(int v) { g_skyLateWant = v; }
extern "C" int R0SkyLateOn(void) { return g_skyLateWant; }
static int g_waterPre = 1; extern "C" int R0WaterPreOn(void) { return g_waterPre; } extern "C" void R0SetWaterPre(int v) { g_waterPre = v; }
extern "C" void R0SetSkyPass(int v) { if (R0MtRec()) { R0MtRecHook(MT_SKYPASS, (unsigned)v); return; }
    if (v == -1) { g_frameWorld = 1; g_skyPass = 1; g_skyLate = 1; glDepthRangef(1.0f, 1.0f); return; }
    if (v == -2) { g_skyPass = 0; g_skyLate = 0; if (g_vpZn >= 0.0f) glDepthRangef(g_vpZn, g_vpZf); else glDepthRangef(0.0f, 1.0f); return; }
    if (v) g_frameWorld = 1; if (v > 1) { R0SkyFadeHook((unsigned)v); return; } g_skyPass = v; }

static int g_skyFade = 1;
extern "C" void R0SetSkyFade(int v) { g_skyFade = v; }
extern "C" int R0SkyFadeOn(void) { return g_skyFade; }
extern "C" void R0SkyFadeBlend(float z) { unsigned u; if (z < 0.01f) z = 0.01f; memcpy(&u, &z, 4); R0SetSkyPass((int)u); }

extern "C" int R0SkyStarsOn(void) { return g_skyStars; }
extern "C" void R0SetSkyStars(int v) { g_skyStars = v; }

static int g_terrainOn = 1;
extern "C" int R0TerrainOn(void) { return g_terrainOn; }
extern "C" void R0SetTerrain(int v) { g_terrainOn = v; }

static int g_farClear = 1;
extern "C" int R0FarClearOn(void) { return g_farClear; }
static int g_idxCheck = 0; static unsigned g_idxChecks = 0, g_idxBad = 0, g_idxLastLog = ~0u;
extern "C" void R0SetIdxCheck(int v) { g_idxCheck = v; }
static int g_cubeSkip = 0;

static int g_r0CubeTexOld = -1;
static int R0CubeTexOldInit()
{
    FILE* f = fopen("ux0:data/swbf2/cubetexold.txt", "rb");
    if (f) fclose(f);
    Stage4Log("R0CUBETEX %s", f ? "OLD (cubetexold.txt): cube maps on plain tex -> white" : "on: plain tex samples bound cube maps with texCUBE");
    return f ? 1 : 0;
}
extern "C" void R0SetCubeSkip(int v) { g_cubeSkip = v; }
static int g_farObj = 1;
extern "C" void R0SetFarObj(int v) { g_farObj = v; }
extern "C" void R0SetFarClear(int v) { g_farClear = v; }

static int g_iface = 1;

static unsigned g_drawTraceFrom = 0;
static int g_ifacePass = 0;
extern "C" void R0SetDrawTrace(unsigned f) { g_drawTraceFrom = f; }

static int g_hudNative = 0;

int g_r0HudWorld = 0;
static int g_hudOnScreen = 0;
static unsigned g_hudPasses = 0, g_hudDraws = 0, g_hudPassDraw0 = 0;
static int g_hudProbe = 0, g_hudProbeFrame = 700;
static void R0HudResolve();
extern "C" void R0SetHudNative(int on) { g_hudNative = on; }
extern "C" void R0SetHudProbe(int f) { g_hudProbe = f > 0 ? 1 : 0; g_hudProbeFrame = f > 0 ? f : 700; }
extern "C" void R0SetIfacePass(int v);

static unsigned g_frame = 0;
extern "C" int R0FarLowRes(void) { return g_farLowRes == 2 ? (int)(g_frame & 1u) : g_farLowRes; }
extern "C" int R0FarObjOn(void) { return g_farObj == 2 ? (int)((g_frame & 1u) == 0u) : g_farObj; }
static int g_r0AlwaysUpload = 0;
#include <psp2/ctrl.h>
extern "C" unsigned R0PadRawButtons(void);
static int g_autoCap = 0;
static int g_tinyMipsOld = 0;
static unsigned g_tinyMipsSkipped = 0;
extern "C" void R0SetTinyMipsOld(int on) { g_tinyMipsOld = on; }
static int g_noMip = 0;
static int g_mipSqOnly = 0;
extern "C" void R0SetMipSqOnly(int on) { g_mipSqOnly = on; }
static int g_texWatchOn = 0;
class R0Texture;
static void R0TexWatchForget(const R0Texture* t);
static int g_mipColor = 0;
extern "C" void R0SetMipColor(int on) { g_mipColor = on; }
static int g_lvl0Only = 0;
extern "C" void R0SetLvl0Only(int on) { g_lvl0Only = on; g_noMip = on; }
extern "C" void R0SetNoMip(int on) { g_noMip = on; }
static int g_noXCache = 0;
static unsigned g_xCacheHits = 0, g_xCacheWrites = 0;
extern "C" void R0SetNoXCache(int on) { g_noXCache = on; }

static int g_zdiag = 0;
static int g_r0ResetOld = 0;
static int g_r0BoneChk = 0;
extern "C" { int g_r0NoOmni = 0; }
extern "C" { int g_r0PatcherMB = 4; }
extern "C" void vglSetupShaderPatcher(uint32_t, uint32_t, uint32_t);
static int g_r0BoneCorrupt = 0;
static int g_r0DrawList = 0;
static unsigned g_r0ClsLog = 0, g_r0ClsSkip = 0; extern unsigned g_frame;
extern "C" void R0SetCls(unsigned logEvery, unsigned skip) { g_r0ClsLog = logEvery; g_r0ClsSkip = skip; }
static void R0ClsAdd(int c, unsigned ps, unsigned prims, int px)
{
    struct E { unsigned ps; int c; unsigned d, t; };
    static E e[48]; static int n = 0; static unsigned f = 0;
    static const char* const nm[12] = { "opaque", "opaque+cube", "opaque+vol", "multiply", "multiply+cube", "multiply+vol", "add", "add+cube", "add+vol", "blend", "blend+cube", "blend+vol" };
    if (f != g_frame)
    {
        if (n && (f % g_r0ClsLog) == 0)
            for (int i = 0; i < n; ++i) Stage4Log("R0CLS f=%u %s ps=%08x draws=%u tris=%u", f, nm[e[i].c], e[i].ps, e[i].d, e[i].t);
        n = 0; f = g_frame;
    }
    if (px < 400 * 200) return;
    int i = 0;
    while (i < n && (e[i].ps != ps || e[i].c != c)) ++i;
    if (i == n) { if (n == 48) return; e[n].ps = ps; e[n].c = c; e[n].d = e[n].t = 0; ++n; }
    ++e[i].d; e[i].t += prims;
}
extern "C" void R0SetDrawList(int on) { g_r0DrawList = on; }
extern "C" void R0SetBoneCorrupt(int f) { g_r0BoneCorrupt = f; }
extern "C" void R0AddCapFrame(unsigned f);
static unsigned g_r0RegFrame[96];
static unsigned g_r0RegDraw[96];

static int g_r0ConstChk = 0;
static int g_r0ConstFull = 0;
static int g_r0ConstBreak = -1;
static int g_brkProg = -1, g_brkStage = 0;
static unsigned long long g_cMiss = 0, g_cFix = 0, g_cBrk = 0;
static unsigned g_cMissLogs = 0, g_cMissCaps = 0;
extern "C" void R0SetConstChk(int on) { g_r0ConstChk = on; }
extern "C" void R0SetConstFull(int on) { g_r0ConstFull = on; }
extern "C" void R0SetConstBreak(int f) { g_r0ConstBreak = f; }

extern "C" int g_r0ForceFade = 0;
extern "C" void R0SetForceFade(int v) { g_r0ForceFade = v; }
extern "C" int R0ForceFade(void) { return g_r0ForceFade; }

static int g_r0BonePrev0 = 0;
extern "C" void R0SetBonePrev0(int on) { g_r0BonePrev0 = on; }
extern const void* g_rrBonePrev __asm__("_ZN11RedRenderer20m_pmBoneMatricesPrevE");
extern const void* g_rrWorldPrev __asm__("_ZN11RedRenderer16m_pmObjWorldPrevE");
static inline void R0BonePrevClear() { if (g_r0BonePrev0) { g_rrBonePrev = 0; if (g_r0BonePrev0 > 1) g_rrWorldPrev = 0; } }

static int g_r0MatOld = 0;
extern "C" void R0SetMatOld(int on) { g_r0MatOld = on; }
static unsigned g_r0MatStraddle = 0;
struct R0Mat16 { float m[16]; };
extern R0Mat16 g_rrMatPool[3062] __asm__("_ZN11RedRenderer14m_amMatrixPoolE");
extern unsigned g_rrMatOff __asm__("_ZN11RedRenderer23m_uiCurMatrixPoolOffsetE");
extern "C" R0Mat16* __real__ZN11RedRenderer24AllocBoneMatricesInCacheEj(unsigned n);
extern "C" R0Mat16* __wrap__ZN11RedRenderer24AllocBoneMatricesInCacheEj(unsigned n)
{
    unsigned off = g_rrMatOff;
    static unsigned s_calls = 0, s_lastFrame = 0, s_maxOff = 0;
    ++s_calls; if (off > s_maxOff) s_maxOff = off;
    if (g_r0BoneChk && g_frame >= s_lastFrame + 1800)
    {
        s_lastFrame = g_frame;
        Stage4Log("R0MATSTAT frame=%u calls=%u off=%u maxoff=%u n=%u straddles=%u", g_frame, s_calls, off, s_maxOff, n, g_r0MatStraddle);
    }
    if (off + n >= 3062)
    {
        if (++g_r0MatStraddle <= 8 || (g_r0MatStraddle & 1023) == 0)
            Stage4Log("R0MATPOOL wrap #%u frame=%u off=%u n=%u overrun=%u%s", g_r0MatStraddle, g_frame, off, n,
                      off + n > 3062 ? off + n - 3062 : 0, g_r0MatOld ? " (retail overrun kept: /r0matold)" : "");
        if (g_r0MatOld) return __real__ZN11RedRenderer24AllocBoneMatricesInCacheEj(n);
        off = 0;
    }
    g_rrMatOff = off + n;
    return &g_rrMatPool[off];
}
extern "C" void R0SetBoneChk(int on) { g_r0BoneChk = on; }
extern "C" void R0SetResetOld(int on) { g_r0ResetOld = on; }
extern "C" void R0SetZDiag(int on) { g_zdiag = on; }
extern unsigned long g_rrCurRS[210] __asm__("_ZN11RedRenderer20m_curRenderStateModeE");
extern int g_rrStackFrame __asm__("_ZN11RedRenderer18m_iStateStackFrameE");
extern unsigned g_rrNumUndo __asm__("_ZN11RedRenderer22m_uiNumRenderStateUndoE");
extern bool stateManagerEnabled_;
static unsigned g_zdDraws = 0, g_zdZOff = 0, g_zdZwOff = 0, g_zdBlend = 0, g_zdAlways = 0, g_zdGreater = 0, g_zdNoCull = 0, g_zdMis = 0;
static void R0ZDiagPresent(const DWORD* rs, unsigned frame)
{
    static const int kS[] = { 7, 14, 15, 19, 20, 22, 23, 25, 27, 52, 168 };
    unsigned mis = 0;
    for (int i = 0; i < (int)(sizeof(kS) / sizeof(kS[0])); ++i) if (g_rrCurRS[kS[i]] != rs[kS[i]]) mis |= 1u << i;
    if (mis) ++g_zdMis;
    if (frame <= 3 || (frame % 300) == 0 || (mis && g_zdMis <= 20))
    {
        char b[512]; int n = 0;
        for (int i = 0; i < (int)(sizeof(kS) / sizeof(kS[0])); ++i)
            n += snprintf(b + n, sizeof(b) - n, " %d:%lu/%lu", kS[i], g_rrCurRS[kS[i]], (unsigned long)rs[kS[i]]);
        Stage4Log("R0ZDIAG frame=%u game/dev%s | stack=%d undo=%u sm=%d mis=%03x misFrames=%u | draws=%u zoff=%u zwoff=%u blend=%u always=%u greater=%u nocull=%u",
                  frame, b, g_rrStackFrame, g_rrNumUndo, (int)stateManagerEnabled_, mis, g_zdMis,
                  g_zdDraws, g_zdZOff, g_zdZwOff, g_zdBlend, g_zdAlways, g_zdGreater, g_zdNoCull);
    }
    g_zdDraws = g_zdZOff = g_zdZwOff = g_zdBlend = g_zdAlways = g_zdGreater = g_zdNoCull = 0;
}
extern "C" void R0SetXCache(int on) { g_noXCache = !on; }
extern "C" void R0SetAutoCap(int on) { g_autoCap = on; }
static int g_r0TexAsyncOld = 0;
static int g_r0ScratchOld = 0;
extern "C" void R0SetScratchOld(int on) { g_r0ScratchOld = on; }
extern "C" void R0SetTexAsyncOld(int on) { g_r0TexAsyncOld = on; }
static int g_r0BufCheck = 0;
static unsigned g_curPsHash = 0, g_curVsHash = 0;
extern "C" void R0SetBufCheck(int on) { g_r0BufCheck = on; }
static unsigned R0Fnv(const unsigned char* d, size_t n);
extern "C" void R0SetAlwaysUpload(int on) { g_r0AlwaysUpload = on; }
static int g_r0Orphan = 0; static unsigned g_r0Orphans = 0;
extern "C" void R0SetOrphan(int on) { g_r0Orphan = on; }
static int g_r0IAlign = 0; static unsigned g_r0Aligned = 0;
extern "C" void R0SetIAlign(int on) { g_r0IAlign = on; }
static int g_r0XDelOld = 1;
extern "C" void R0SetXDelOld(int on) { g_r0XDelOld = on; }

static int g_r0PrevChk = 0;
extern "C" void R0SetPrevChk(int on) { g_r0PrevChk = on; }
extern "C" int R0StaleOn(void) { return g_r0PrevChk; }

static int g_r0UbFix = 0;
extern "C" void R0SetUbFix(int on) { g_r0UbFix = on; }
extern "C" int R0UbOn(void) { return g_r0UbFix; }
static unsigned s_ubN[16];
static unsigned s_ubMax[16];
extern "C" void R0UbNote(int kind, unsigned a, unsigned b)
{
    if (!g_r0UbFix) return;
    const int k = kind & 15;
    const unsigned n = ++s_ubN[k];
    if (n == 1u || n == 10u || n == 100u || n == 1000u || a > s_ubMax[k])
    {
        if (a > s_ubMax[k]) s_ubMax[k] = a;
        Stage4Log("R0UBSTAT kind=%d a=%u b=%u n=%u", kind, a, b, n);
    }
}

extern "C" void R0UbCensus(unsigned bones, unsigned segs)
{
    static unsigned s_ubBones = 0, s_ubSegs = 0;
    if (!g_r0UbFix) return;
    if (bones <= s_ubBones && segs <= s_ubSegs) return;
    if (bones > s_ubBones) s_ubBones = bones;
    if (segs > s_ubSegs) s_ubSegs = segs;
    Stage4Log("R0UBSTAT kind=7 maxBones=%u maxSegs=%u", s_ubBones, s_ubSegs);
}

enum { R0FP_MAX = 3072 };
struct R0FpRec
{
    unsigned wh;
    unsigned bh;
    unsigned short frame;
    unsigned short nb;
    unsigned char where;
    unsigned char valid;
};
static R0FpRec s_fp[R0FP_MAX];
static unsigned s_fpQ[4], s_fpDraw, s_fpDangleW, s_fpDangleB, s_fpSkipW, s_fpSkipB;
static unsigned s_fpStaleW, s_fpStaleB, s_fpOutPool, s_fpOutLogged, s_fpDLogged, s_fpSLogged;
static unsigned s_fpLight, s_fpLightFrame, s_fpLightMax, s_fpFrameSeen = ~0u;
static unsigned R0FpHashMat(const float* m) { return R0Fnv((const unsigned char*)m, 16 * sizeof(float)); }
static unsigned R0FpHashBones(const float* b, unsigned nb)
{

    unsigned h = 2166136261u, seen[3];
    seen[0] = 0; seen[1] = nb / 2u; seen[2] = nb ? nb - 1u : 0u;
    for (int s = 0; s < 3; ++s)
    {
        if (s && seen[s] == seen[s - 1]) continue;
        h ^= R0Fnv((const unsigned char*)(b + seen[s] * 16u), 16 * sizeof(float));
        h *= 16777619u;
    }
    return (h ^ nb) * 16777619u;
}
static unsigned R0FpWhere(const void* p)
{
    const unsigned char* q = (const unsigned char*)p;
    if (q >= (const unsigned char*)g_rrMatPool && q < (const unsigned char*)(g_rrMatPool + 3062)) return 0;
    char here;
    const long d = (long)(q - (const unsigned char*)&here);
    if (d > -262144L && d < 262144L) return 2;
    return 3;
}
extern "C" void R0FpQueue(int idx, const void* world, const void* bones, unsigned nb, unsigned flags)
{
    if (!g_r0PrevChk) return;
    if (g_frame != s_fpFrameSeen)
    {
        s_fpFrameSeen = g_frame;
        if (s_fpLightFrame > s_fpLightMax) s_fpLightMax = s_fpLightFrame;
        s_fpLightFrame = 0;
        if ((g_frame % 600) == 0)
            Stage4Log("R0FPSTAT frame=%u draws=%u skipW=%u skipB=%u dangleW=%u dangleB=%u staleW=%u staleB=%u outpool=%u q[pool/heap/stack/over]=%u/%u/%u/%u lightAlloc=%u lightMax=%u",
                      g_frame, s_fpDraw, s_fpSkipW, s_fpSkipB, s_fpDangleW, s_fpDangleB, s_fpStaleW, s_fpStaleB,
                      s_fpOutPool, s_fpQ[0], s_fpQ[2], s_fpQ[1], s_fpQ[3], s_fpLight, s_fpLightMax);
    }
    if (idx < 0 || idx >= R0FP_MAX) { ++s_fpQ[1]; return; }
    R0FpRec& r = s_fp[idx];
    r.valid = 0;
    if (!world) { ++s_fpQ[3]; return; }
    r.where = (unsigned char)R0FpWhere(world);
    ++s_fpQ[r.where == 0 ? 0 : (r.where == 2 ? 1 : 2)];
    if (r.where != 0)
    {
        ++s_fpOutPool;
        if (s_fpOutLogged < 10)
        {
            ++s_fpOutLogged;
            Stage4Log("R0FPOUT item=%d ptr=%p where=%u flags=%08x frame=%u t=%.3f,%.3f,%.3f",
                      idx, world, r.where, flags, g_frame,
                      ((const float*)world)[3], ((const float*)world)[7], ((const float*)world)[11]);
        }
    }
    r.wh = R0FpHashMat((const float*)world);
    r.bh = (bones && nb) ? R0FpHashBones((const float*)bones, nb) : 0u;
    r.nb = (unsigned short)(nb > 250u ? 250u : nb);
    r.frame = (unsigned short)(g_frame & 0xFFFFu);
    r.valid = 1;
}
extern "C" void R0FpDraw(int idx, const void* world, const void* bones, unsigned nb, int skipW, int skipB)
{
    if (!g_r0PrevChk) return;
    if (idx < 0 || idx >= R0FP_MAX) return;
    R0FpRec& r = s_fp[idx];
    ++s_fpDraw;
    if (skipW) ++s_fpSkipW;
    if (skipB) ++s_fpSkipB;
    if (!r.valid || !world) return;
    if (R0FpHashMat((const float*)world) != r.wh)
    {
        ++s_fpDangleW;
        if (skipW) ++s_fpStaleW;
        if (s_fpDLogged < 10)
        {
            ++s_fpDLogged;
            Stage4Log("R0FPDANGLE item=%d qframe=%u where=%u skipW=%d ptr=%p now=%.3f,%.3f,%.3f nbt=%u nbnow=%u",
                      idx, r.frame, r.where, skipW, world,
                      ((const float*)world)[3], ((const float*)world)[7], ((const float*)world)[11], r.nb, nb);
        }
    }
    if (bones && nb && r.bh && r.nb && R0FpHashBones((const float*)bones, nb) != r.bh)
    {
        ++s_fpDangleB;
        if (skipB) ++s_fpStaleB;
        if (s_fpSLogged < 10)
        {
            ++s_fpSLogged;
            Stage4Log("R0FPBDANGLE item=%d qframe=%u skipB=%d ptr=%p nbq=%u nbnow=%u",
                      idx, r.frame, skipB, bones, r.nb, nb);
        }
    }
}
extern "C" void R0FpLightAlloc(void)
{
    if (!g_r0PrevChk) return;
    ++s_fpLight;
    ++s_fpLightFrame;
}

static int g_r0NoFree = 0;
static int g_r0TexNew = 0;
static int g_r0SyncAll = 0;
static unsigned g_texNewNames = 0;
extern "C" void R0SetNoFree(int on) { g_r0NoFree = on; }
extern "C" void R0SetTexNew(int on) { g_r0TexNew = on; }
extern "C" void R0SetSyncAll(int on)
{
    g_r0SyncAll = on;
    if (!on) return;
    g_r0Orphan = 1;
    g_r0NoFree = 1;
    g_r0TexNew = 1;
    g_r0XDelOld = 0;
}
static unsigned g_skipPsList[32];
static unsigned g_skipPsN = 0;
static unsigned g_skipPs = 0;
static unsigned g_isolateFrom = 0;
static bool SkipPs(unsigned h)
{
    if (g_isolateFrom)
    {
        if (g_frame < g_isolateFrom) return false;
        const unsigned k = (g_frame - g_isolateFrom) / 10;
        return k < g_skipPsN && g_skipPsList[k] == h;
    }
    for (unsigned i = 0; i < g_skipPsN; ++i) if (g_skipPsList[i] == h) return true;
    return false;
}
extern "C" void R0SetIsolate(unsigned f) { g_isolateFrom = f; }

static unsigned g_isoDrawFrom = 0, g_isoOrd = 0, g_isoBlock = 1;
static unsigned g_isoOff = 0;
extern "C" void R0SetIsoBlock(unsigned b) { g_isoBlock = b ? b : 1; }
extern "C" void R0SetIsoOff(unsigned o) { g_isoOff = o; }
extern "C" void R0SetIsoDraw(unsigned f) { g_isoDrawFrom = f; }
static bool SkipThisDraw(unsigned psHash)
{
    if (!g_isoDrawFrom) return g_skipPs && SkipPs(psHash);
    if (!g_skipPsN || psHash != g_skipPsList[0]) return false;
    const unsigned ord = g_isoOrd++;
    if (g_frame < g_isoDrawFrom) return false;
    if (ord < g_isoOff) return false;
    return (ord - g_isoOff) / g_isoBlock == (g_frame - g_isoDrawFrom) / 10;
}
static int g_ifaceNoDraw = 0;
extern "C" void R0SetSkipPs(unsigned h) { if (g_skipPsN < 32) g_skipPsList[g_skipPsN++] = h; g_skipPs = 1; }
extern "C" void R0SetIfaceNoDraw(int v) { g_ifaceNoDraw = v; }
extern "C" int R0IfaceOn(void) { return g_iface; }
extern "C" void R0SetIface(int v) { g_iface = v; }

static unsigned g_listOff = 0;
extern "C" int R0ListOn(int n) { return !(g_listOff & (1u << n)); }
extern "C" void R0SetListOff(int n) { g_listOff |= 1u << n; }

static int g_flat = 0;
static int g_colMajor = 1;
static int g_diag = 0;
static int g_trace = 0;

static int g_idx = 0;
static int g_one = -1;

static int g_skipLo = 0, g_skipHi = 0;
static int g_noCap = 0;
static int g_capFrame = 0;
static unsigned g_capList[128];
static int g_capListN = 0;
extern "C" void R0AddCapFrame(unsigned f) { if (g_capListN < (int)(sizeof(g_capList) / sizeof(g_capList[0]))) g_capList[g_capListN++] = f; }
static unsigned g_haloWide = 0;
int g_r0HaloSplit = 1;
int g_r0HaloOld = 0;
int g_r0SunClear = 1;
static GLuint g_sunFbo = 0;
static GLuint g_flareIntFbo[2] = { 0, 0 };
static int g_clearProbe = 0;
static int g_capProbe = 0;

static double g_walkMs = 0.0;
static double g_swapMs = 0.0;
extern "C" double Stage2NowMs(void);

static void* g_dispBuf = 0;

static volatile int g_dcWant = 0, g_dcReady = 0;
static unsigned g_dcFrame = 0;
static char g_dcPath[96];
static unsigned char* g_dcBuf = 0;
static int g_capDisp = 0;
extern "C" { int g_r0DepthSort = 0; }
extern "C" int R0DepthSort(void) { return g_r0DepthSort; }
extern "C" void R0SetDepthSort(int v) { g_r0DepthSort = v; }
extern "C" { int g_r0ATLast = 1; }
extern "C" int R0ATLast(void) { return g_r0ATLast; }
extern "C" void R0SetATLast(int v) { g_r0ATLast = v; }
extern "C" { int g_r0ATDepth = 0; }
extern "C" int R0ATDepth(void) { return g_r0ATDepth; }
extern "C" void R0SetATDepth(int v) { g_r0ATDepth = v; }

static int g_farLateWant = 1, g_farLateDefer = 0, g_farLateStreak = 0, g_farLateFails = 0;
static unsigned g_farStartPush = 0;
extern "C" unsigned R0TranspPushes(void);
extern "C" void R0SetFarLate(int v) { g_farLateWant = v; }
extern "C" int R0FarLateFrame(void) { return g_farLateWant && g_farLateStreak >= 30; }
extern "C" void R0SetFarLateDefer(int v) { g_farLateDefer = v; }

static int g_farHalf = 0;
extern "C" void R0SetFarHalf(int v) { g_farHalf = v; }
extern "C" int R0FarHalfOn(void);
extern "C" int R0FarLateDefer(void) { return g_farLateDefer; }
extern "C" float R0FarLateK(void) { return 0.996f; }
static int g_farPassActive = 0;
extern "C" int R0FarPassActive(void) { return g_farPassActive; }
extern "C" void R0FarStartMark(void) { g_farStartPush = R0TranspPushes(); g_farPassActive = 1; }
extern "C" unsigned R0FarStartPushes(void) { return g_farStartPush; }
extern "C" void R0FarLateObserve(int clean)
{
    g_farPassActive = 0;
    if (clean) { if (g_farLateStreak < 1000000) ++g_farLateStreak; if (g_farLateStreak == 30 && g_farLateWant) Stage4Log("R0FARLATE on (30 clean far passes)"); }
    else { if (g_farLateStreak >= 30 || g_farLateFails < 5) Stage4Log("R0FARLATE far pass queued a transparent item - retail order (fail %d)", g_farLateFails + 1); g_farLateStreak = 0; ++g_farLateFails; }
}
extern "C" void R0SetCapDisp(int v) { g_capDisp = v; }
static void R0DisplayCb(void* fb)
{
    g_dispBuf = fb;
    if (g_dcWant && !g_dcReady && g_dcBuf && fb)
    {
        memcpy(g_dcBuf, fb, (size_t)960 * 544 * 4);
        g_dcWant = 0; g_dcReady = 1;
    }
}
static void R0DispCapRequest(const char* path)
{
    if (!g_dcBuf) g_dcBuf = (unsigned char*)malloc((size_t)960 * 544 * 4);
    if (!g_dcBuf || g_dcWant || g_dcReady) return;
    snprintf(g_dcPath, sizeof(g_dcPath), "%s", path);
    g_dcFrame = g_frame;
    g_dcWant = 1;
}
static void R0DispCapPoll()
{
    if (!g_dcReady) return;
    unsigned char hdr[18];
    memset(hdr, 0, sizeof(hdr));
    hdr[2] = 2; hdr[12] = (unsigned char)(960 & 0xFF); hdr[13] = (unsigned char)(960 >> 8);
    hdr[14] = (unsigned char)(544 & 0xFF); hdr[15] = (unsigned char)(544 >> 8); hdr[16] = 32; hdr[17] = 0x28;
    FILE* f = fopen(g_dcPath, "wb");
    if (f)
    {
        static unsigned char row[960 * 4];
        fwrite(hdr, 1, sizeof(hdr), f);
        for (int y = 0; y < 544; ++y)
        {
            const unsigned char* src = g_dcBuf + (size_t)y * 960 * 4;
            for (int x = 0; x < 960; ++x)
            { row[x*4+0] = src[x*4+2]; row[x*4+1] = src[x*4+1]; row[x*4+2] = src[x*4+0]; row[x*4+3] = 255; }
            fwrite(row, 1, sizeof(row), f);
        }
        fclose(f);
    }
    Stage4Log("R0DISPCAP %s requested=%u written=%u %s", g_dcPath, g_dcFrame, g_frame, f ? "ok" : "open failed");
    g_dcReady = 0;
}
static const char* volatile g_where = "boot";
extern "C" void R0SetFlat(int v) { g_flat = v; }
extern "C" void R0SetColMajor(int v) { g_colMajor = v; }
extern "C" void R0SetDiag(int v) { g_diag = v; }
extern "C" void R0SetIdx(int v) { g_idx = v; }
extern "C" void R0SetOne(int v) { g_one = v; }
extern "C" void R0SetSkip(int lo, int hi) { g_skipLo = lo; g_skipHi = hi; }

static int g_wedgeFrame = -1;
static int g_wedgeList[64];
static int g_wedgeN = 0;
extern "C" void R0SetWedge(int f) { g_wedgeFrame = f; }
extern "C" void R0AddWedge(int f) { if (g_wedgeN < 64) g_wedgeList[g_wedgeN++] = f; }
static bool WedgeWanted(unsigned f)
{
    if (g_wedgeFrame >= 0 && (int)f == g_wedgeFrame) return true;
    for (int i = 0; i < g_wedgeN; ++i) if (g_wedgeList[i] == (int)f) return true;
    return false;
}
static void LogLong(const char* tag, const std::string& s);

extern "C" int R0TraceOn(void) { return g_trace; }
extern "C" void R0SetTrace(int v) { g_trace = v; }
extern "C" void R0SetNoCap(int v) { g_noCap = v; }
extern "C" void R0SetCapFrame(int v) { g_capFrame = v; }
extern "C" void R0SetClearProbe(int v) { g_clearProbe = v; }
extern "C" void R0SetCapProbe(int v) { g_capProbe = v; }
static GLuint g_whiteTex = 0;
static void DrawTestQuad();
static void DrawTestQuadOld();static void DrawTestQuadOld(GLuint prog, const char* tag);

extern "C" void R0SetWhere(const char* s)
{
    if (s) g_where = s;
}

#define R0_W 960
#define R0_H 544
#define R0_TGA "ux0:data/swbf2/decomp_render.tga"

class R0BackbufferSurface : public FakeD3DSurface
{
public:
    STDMETHOD(GetDesc)(D3DSURFACE_DESC* pDesc)
    {
        if (!pDesc) return 0;
        memset(pDesc, 0, sizeof(*pDesc));
        pDesc->Width = R0_W;
        pDesc->Height = R0_H;
        pDesc->Format = D3DFMT_A8R8G8B8;
        return 0;
    }
};

static bool g_glInit = false;
static bool g_progOk = false;
static GLuint g_prog = 0;
static int g_shark = -2;

struct R0Locs
{
    GLint uw, uvp, uc6, ufog, uuseWorldFog, ufogOn,
          uambTop, uambBot, ud0, ud0d, ud1, ud1d, uc15, uhasNormal, uyFlip, uflat, uprelit,
          tex, useTex, mulVertex, fogColor, alphaTest, alphaRef;
};
static R0Locs g_locs;

static int g_callLog = 1;
static int g_r0callN = 0;
#define R0CALL(...) do { if (g_callLog && g_r0callN < 4000) { ++g_r0callN; Stage4Log(__VA_ARGS__); } } while (0)

static volatile int g_callN = 0;
static const char* volatile g_lastCall = "none";
static char g_lastCallBuf[96] = "none";
static int g_callLogMax = 30000;

extern "C" void R0CallTraceStop(void)
{
    if (!g_callLog) return;
    g_callLog = 0;
    Stage4Log("R0CALLTRACE stopped at the first menu movie (R0C %d of %d)", (int)g_callN, g_callLogMax);
}
static void R0Mark(const char* what)
{
    g_callN = g_callN + 1;

    if (g_pfOldPath)
    {
        strncpy(g_lastCallBuf, what, sizeof(g_lastCallBuf) - 1);
        g_lastCallBuf[sizeof(g_lastCallBuf) - 1] = 0;
        g_lastCall = g_lastCallBuf;
    }
    else g_lastCall = what;
    if (g_callLog && g_callN <= g_callLogMax) Stage4Log("R0C %d %s", (int)g_callN, what);
}

unsigned long long g_texBytes = 0;
static unsigned long long g_texNextLog = 8ull << 20;

static unsigned long long g_texCpuBytes = 0;
static unsigned long long g_texCpuNextLog = 4ull << 20;

extern "C"
{
    extern int __RedCurrHeap;
    extern int maxheaps;
    extern bool isHeapObjInitialized;
    extern unsigned int RedGetHeapFree(int heap);
}

static void* R0Malloc(size_t n, const char* what)
{
    if (n == 0)
    {
        n = 1;
    }
    void* p = malloc(n);
    static int nLog = 0;
    if (++nLog <= 10)
    {
        int h = __RedCurrHeap;
        unsigned freeb = (isHeapObjInitialized && h >= 0 && h < maxheaps)
                             ? RedGetHeapFree(h) : 0xFFFFFFFFu;
        Stage4Log("R0MEM %s %u bytes -> %p (gameHeap=%d free=%u)", what, (unsigned)n, p, h, freeb);
    }
    if (!p)
    {
        int h = __RedCurrHeap;
        unsigned freeb = (isHeapObjInitialized && h >= 0 && h < maxheaps)
                             ? RedGetHeapFree(h) : 0xFFFFFFFFu;
        Stage4Log("R0MEM FAILED %s %u bytes (gameHeap=%d free=%u)", what, (unsigned)n, h, freeb);
    }
    return p;
}

template <class T>
struct R0Alloc
{
    typedef T value_type;
    R0Alloc() {}
    template <class U>
    R0Alloc(const R0Alloc<U>&) {}
    T* allocate(size_t n)
    {
        void* p = R0Malloc(n * sizeof(T), "vector");
        if (!p)
        {
            throw std::bad_alloc();
        }
        return (T*)p;
    }
    void deallocate(T* p, size_t) { free(p); }
    template <class U>
    bool operator==(const R0Alloc<U>&) const { return true; }
    template <class U>
    bool operator!=(const R0Alloc<U>&) const { return false; }
};

typedef std::vector<unsigned char, R0Alloc<unsigned char> > R0Bytes;
typedef std::vector<R0Bytes, R0Alloc<R0Bytes> > R0Levels;
typedef std::vector<float, R0Alloc<float> > R0Floats;

static size_t FormatBpp(unsigned fmt)
{
    switch (fmt)
    {
    case D3DFMT_A8R8G8B8: case D3DFMT_X8R8G8B8: return 4;
    case D3DFMT_A8L8: return 2;
    case D3DFMT_L8: case D3DFMT_A8: return 1;
    case D3DFMT_A4R4G4B4: case D3DFMT_R5G6B5: return 2;
    case D3DFMT_V8U8: return 2;
    default: return 4;
    }
}

static bool FormatCompressed(unsigned fmt)
{
    return fmt == D3DFMT_DXT1 || fmt == D3DFMT_DXT3 || fmt == D3DFMT_DXT5;
}

static size_t LevelBytes(unsigned w, unsigned h, unsigned fmt)
{
    switch (fmt)
    {
    case D3DFMT_DXT1: return (size_t)((w + 3) / 4) * (size_t)((h + 3) / 4) * 8;
    case D3DFMT_DXT3: case D3DFMT_DXT5: return (size_t)((w + 3) / 4) * (size_t)((h + 3) / 4) * 16;
    default: return (size_t)w * (size_t)h * FormatBpp(fmt);
    }
}

static bool FormatKnown(unsigned fmt)
{
    switch (fmt)
    {
    case D3DFMT_DXT1: case D3DFMT_DXT3: case D3DFMT_DXT5:
    case D3DFMT_A8R8G8B8: case D3DFMT_X8R8G8B8:
    case D3DFMT_A8L8: case D3DFMT_L8: case D3DFMT_A8:
    case D3DFMT_A4R4G4B4: case D3DFMT_R5G6B5:
    case D3DFMT_V8U8:
        return true;
    default:
        return false;
    }
}

static int R0MinAlpha(unsigned fmt, const unsigned char* p, size_t n)
{
    int m = 255;
    switch (fmt)
    {
    case D3DFMT_X8R8G8B8: case D3DFMT_R5G6B5: case D3DFMT_L8: return 255;
    case D3DFMT_A8R8G8B8: for (size_t i = 3; i < n; i += 4) if (p[i] < m) m = p[i]; return m;
    case D3DFMT_A8L8: for (size_t i = 1; i < n; i += 2) if (p[i] < m) m = p[i]; return m;
    case D3DFMT_A8: for (size_t i = 0; i < n; ++i) if (p[i] < m) m = p[i]; return m;
    case D3DFMT_A4R4G4B4: for (size_t i = 1; i < n; i += 2) { const int a = (p[i] >> 4) * 17; if (a < m) m = a; } return m;
    case D3DFMT_DXT1:
        for (size_t b = 0; b + 8 <= n; b += 8)
        {
            const unsigned c0 = p[b] | (p[b + 1] << 8), c1 = p[b + 2] | (p[b + 3] << 8);
            if (c0 > c1) continue;
            const unsigned idx = p[b + 4] | (p[b + 5] << 8) | (p[b + 6] << 16) | ((unsigned)p[b + 7] << 24);
            for (int k = 0; k < 16; ++k) if (((idx >> (k * 2)) & 3) == 3) return 0;
        }
        return 255;
    case D3DFMT_DXT3:
        for (size_t b = 0; b + 16 <= n; b += 16)
            for (int k = 0; k < 8; ++k)
            {
                const int lo = (p[b + k] & 15) * 17, hi = (p[b + k] >> 4) * 17;
                if (lo < m) m = lo;
                if (hi < m) m = hi;
            }
        return m;
    case D3DFMT_DXT5:
        for (size_t b = 0; b + 16 <= n; b += 16)
        {
            const int a0 = p[b], a1 = p[b + 1];
            int tab[8]; tab[0] = a0; tab[1] = a1;
            if (a0 > a1) for (int i = 1; i < 7; ++i) tab[i + 1] = ((7 - i) * a0 + i * a1) / 7;
            else { for (int i = 1; i < 5; ++i) tab[i + 1] = ((5 - i) * a0 + i * a1) / 5; tab[6] = 0; tab[7] = 255; }
            unsigned long long bits = 0;
            for (int k = 0; k < 6; ++k) bits |= (unsigned long long)p[b + 2 + k] << (8 * k);
            for (int k = 0; k < 16; ++k) { const int a = tab[(bits >> (3 * k)) & 7]; if (a < m) m = a; }
        }
        return m;
    default: return 0;
    }
}

extern unsigned g_r0LightSegParts, g_r0LightSegCut;
const void* g_r0FlashVt = 0; int g_r0NoFlashPass = 0; unsigned g_r0FlashPasses = 0;
unsigned g_r0LightFewSeen = 0, g_r0LightFewN = 0; static unsigned g_nofogOff = 0, g_nofogAll = 0;
int g_r0LightFewOld = 0;
int g_r0SegFull = 0;
int g_r0FewFull = 0;
int g_r0PartFull = 0;
int g_r0PartCropThr = 120; int g_r0PartMaskAlways = 0; int g_r0PartCropOld = 1;
static unsigned char s_pmA[3][32][32], s_pmC[3][32][32];
struct R0PmRange { unsigned char a, n; };
static R0PmRange s_pmX[3][256], s_pmY[3][256];
static void R0PmRanges(R0PmRange* o, unsigned n, unsigned full, unsigned t)
{
    const float g = 0.75f * (float)(1u << t) * 32.0f / (float)full, c = 32.0f / (float)n;
    for (unsigned x = 0; x < n; ++x)
    {
        const int a = (int)floorf(((float)x - 0.5f) * c - g), b = (int)ceilf(((float)x + 1.5f) * c + g) - 1;
        o[x].a = (unsigned char)(a & 31); o[x].n = (unsigned char)(b - a + 1 > 32 ? 32 : b - a + 1);
    }
}
static inline void R0PmTexel(unsigned L, unsigned x, unsigned y, unsigned char a, unsigned char c)
{
    for (unsigned t = L; t < 3; ++t)
    {
        const R0PmRange& X = s_pmX[t][x]; const R0PmRange& Y = s_pmY[t][y];
        for (unsigned j = 0; j < Y.n; ++j) for (unsigned i = 0; i < X.n; ++i)
        {
            const unsigned yy = (Y.a + j) & 31, xx = (X.a + i) & 31;
            if (s_pmA[t][yy][xx] < a) s_pmA[t][yy][xx] = a;
            if (s_pmC[t][yy][xx] < c) s_pmC[t][yy][xx] = c;
        }
    }
}
static unsigned g_r0PmGen = 0;
static R0PartMask* R0BuildPartMask(unsigned fmt, unsigned w, unsigned h, const R0Levels& lv)
{
    const bool dxt = fmt == D3DFMT_DXT1 || fmt == D3DFMT_DXT3 || fmt == D3DFMT_DXT5;
    if (!(dxt || fmt == D3DFMT_A8R8G8B8 || fmt == D3DFMT_A4R4G4B4 || fmt == D3DFMT_A8L8 || fmt == D3DFMT_L8) || w < 32 || h < 32 || w > 256 || h > 256) return 0;
    if (fmt == D3DFMT_DXT1 && (w > 128 || h > 128)) return 0;
    memset(s_pmA, 0, sizeof(s_pmA)); memset(s_pmC, 0, sizeof(s_pmC));
    for (unsigned L = 0; L < 3 && L < lv.size() && !lv[L].empty(); ++L)
    {
        const unsigned lw = w >> L, lh = h >> L; if (lv[L].size() < LevelBytes(lw, lh, fmt)) return 0;
        for (unsigned t = L; t < 3; ++t) { R0PmRanges(s_pmX[t], lw, w, t); R0PmRanges(s_pmY[t], lh, h, t); }
        const unsigned char* p = lv[L].data();
        if (!dxt)
        {
            for (unsigned y = 0; y < lh; ++y) for (unsigned x = 0; x < lw; ++x)
            {
                unsigned a, c;
                if (fmt == D3DFMT_A8R8G8B8) { const unsigned char* q = p + (y * lw + x) * 4; a = q[3]; c = q[0] > q[1] ? q[0] : q[1]; if (q[2] > c) c = q[2]; }
                else if (fmt == D3DFMT_A8L8) { const unsigned char* q = p + (y * lw + x) * 2; a = q[1]; c = q[0]; }
                else if (fmt == D3DFMT_L8) { a = 255; c = p[y * lw + x]; }
                else { const unsigned char* q = p + (y * lw + x) * 2; const unsigned g = q[0] >> 4, b = q[0] & 15, r = q[1] & 15; a = (q[1] >> 4) * 17; c = (r > g ? (r > b ? r : b) : (g > b ? g : b)) * 17; }
                if (a | c) R0PmTexel(L, x, y, (unsigned char)a, (unsigned char)c);
            }
            continue;
        }
        const unsigned bs = fmt == D3DFMT_DXT1 ? 8 : 16;
        for (unsigned by = 0; by * 4 < lh; ++by) for (unsigned bx = 0; bx * 4 < lw; ++bx, p += bs)
        {
            const unsigned char* q = p + bs - 8;
            const unsigned c0 = q[0] | (q[1] << 8), c1 = q[2] | (q[3] << 8), ci = q[4] | (q[5] << 8) | (q[6] << 16) | ((unsigned)q[7] << 24);
            unsigned m[4], at[8]; unsigned long long ab = 0;
            for (int k = 0; k < 2; ++k)
            {
                const unsigned e = k ? c1 : c0, r = ((e >> 11) * 255 + 30) / 31, g = ((e >> 5 & 63) * 255 + 62) / 63, b = ((e & 31) * 255 + 30) / 31;
                m[k] = r > g ? (r > b ? r : b) : (g > b ? g : b);
            }
            const bool c4 = bs == 16 || c0 > c1;
            m[2] = m[0] > m[1] ? m[0] : m[1]; m[3] = c4 ? m[2] : 0;
            if (fmt == D3DFMT_DXT5)
            {
                at[0] = p[0]; at[1] = p[1];
                if (at[0] > at[1]) for (unsigned i = 1; i < 7; ++i) at[i + 1] = ((7 - i) * at[0] + i * at[1] + 6) / 7;
                else { for (unsigned i = 1; i < 5; ++i) at[i + 1] = ((5 - i) * at[0] + i * at[1] + 4) / 5; at[6] = 0; at[7] = 255; }
                for (int k = 0; k < 6; ++k) ab |= (unsigned long long)p[2 + k] << (8 * k);
            }
            else if (fmt == D3DFMT_DXT3) for (int k = 0; k < 8; ++k) ab |= (unsigned long long)p[k] << (8 * k);
            for (unsigned k = 0; k < 16; ++k)
            {
                const unsigned i2 = (ci >> (2 * k)) & 3, c = m[i2];
                const unsigned a = fmt == D3DFMT_DXT1 ? (c4 || i2 != 3 ? 255u : 0u) : fmt == D3DFMT_DXT3 ? (unsigned)(ab >> (4 * k) & 15) * 17 : at[ab >> (3 * k) & 7];
                if (a | c) R0PmTexel(L, bx * 4 + (k & 3), by * 4 + (k >> 2), (unsigned char)a, (unsigned char)c);
            }
        }
    }
    unsigned low = 0;
    for (int k = 0; k < 1024; ++k) { const unsigned a = s_pmA[0][0][k], c = s_pmC[0][0][k]; if (a * c <= 2 * 255) ++low; }
    if (low < 40) return 0;
    R0PartMask* o = (R0PartMask*)calloc(1, sizeof(R0PartMask)); if (!o) return 0;
    o->gen = ++g_r0PmGen; o->w = w; o->h = h;
    for (int t = 0; t < 3; ++t) for (int k = 0; k < 1024; ++k)
    {
        const unsigned v[2] = { s_pmA[t][0][k], (s_pmA[t][0][k] * s_pmC[t][0][k] + 254u) / 255u };
        for (int d = 0; d < 2; ++d) { unsigned i = 0; while (kR0PartCls[i] < v[d]) ++i; o->cls[d][t][k >> 1] |= (unsigned char)(i << (k & 1 ? 4 : 0)); }
    }
    return o;
}

int g_r0HullTest = 0;
static void R0HullTest(unsigned fmt, unsigned w, unsigned h, R0Levels& lv)
{
    const bool dxt = fmt == D3DFMT_DXT1 || fmt == D3DFMT_DXT3 || fmt == D3DFMT_DXT5;
    if (!(dxt || fmt == D3DFMT_A8R8G8B8 || fmt == D3DFMT_A4R4G4B4) || w < 16 || h < 16 || w > 512 || h > 512 || !lv.size() || lv[0].size() < LevelBytes(w, h, fmt)) return;
    static unsigned char on[512 * 512]; const unsigned char* p = lv[0].data(); const unsigned bs = fmt == D3DFMT_DXT1 ? 8 : 16; unsigned cnt = 0;
    for (unsigned y = 0; y < h; ++y) for (unsigned x = 0; x < w; ++x)
    {
        unsigned a;
        if (fmt == D3DFMT_A8R8G8B8) a = p[(y * w + x) * 4 + 3];
        else if (fmt == D3DFMT_A4R4G4B4) a = (p[(y * w + x) * 2 + 1] >> 4) * 17;
        else
        {
            const unsigned char* q = p + ((y / 4) * ((w + 3) / 4) + x / 4) * bs; const unsigned k = (y & 3) * 4 + (x & 3);
            if (fmt == D3DFMT_DXT1) { const unsigned c0 = q[0] | q[1] << 8, c1 = q[2] | q[3] << 8; a = c0 > c1 || (q[4 + k / 4] >> (2 * (k & 3)) & 3) != 3 ? 255 : 0; }
            else if (fmt == D3DFMT_DXT3) a = (q[k / 2] >> (4 * (k & 1)) & 15) * 17;
            else
            {
                unsigned long long b = 0; for (int i = 0; i < 6; ++i) b |= (unsigned long long)q[2 + i] << (8 * i);
                const unsigned i = b >> (3 * k) & 7, a0 = q[0], a1 = q[1];
                a = i == 0 ? a0 : i == 1 ? a1 : a0 > a1 ? ((8 - i) * a0 + (i - 1) * a1) / 7 : i == 6 ? 0 : i == 7 ? 255 : ((6 - i) * a0 + (i - 1) * a1) / 5;
            }
        }
        on[y * w + x] = a >= 32; cnt += a >= 32;
    }
    if (!cnt || cnt == w * h) return;
    static unsigned char keep[512 * 512]; memset(keep, 0, w * h);
    int x0 = w, x1 = -1, y0 = h, y1 = -1;
    for (unsigned y = 0; y < h; ++y) for (unsigned x = 0; x < w; ++x) if (on[y * w + x]) { if ((int)x < x0) x0 = x; if ((int)x > x1) x1 = x; if ((int)y < y0) y0 = y; if ((int)y > y1) y1 = y; }
    if (g_r0HullTest == 1)
    {

        static float mx[64]; for (int d = 0; d < 64; ++d) mx[d] = -1e9f;
        for (unsigned y = 0; y < h; ++y) for (unsigned x = 0; x < w; ++x) if (on[y * w + x]) for (int d = 0; d < 64; ++d) { const float v = x * cosf(d * 0.09817477f) + y * sinf(d * 0.09817477f); if (v > mx[d]) mx[d] = v; }
        for (unsigned y = 0; y < h; ++y) for (unsigned x = 0; x < w; ++x) { int in = 1; for (int d = 0; d < 64 && in; ++d) if (x * cosf(d * 0.09817477f) + y * sinf(d * 0.09817477f) > mx[d] + 1.0f) in = 0; keep[y * w + x] = in; }
    }
    else if (g_r0HullTest == 5) { for (int y = y0; y <= y1; ++y) memset(keep + y * w + x0, 1, x1 - x0 + 1); }
    else
    {
        const unsigned n = 2u << (g_r0HullTest - 1), cw = w / n, ch = h / n;
        for (unsigned j = 0; j < n; ++j) for (unsigned i = 0; i < n; ++i)
        {
            int any = 0; for (unsigned y = 0; y < ch && !any; ++y) for (unsigned x = 0; x < cw; ++x) if (on[(j * ch + y) * w + i * cw + x]) { any = 1; break; }
            if (any) for (unsigned y = 0; y < ch; ++y) memset(keep + (j * ch + y) * w + i * cw, 1, cw);
        }
    }
    unsigned kc = 0; for (unsigned i = 0; i < w * h; ++i) kc += keep[i];
    Stage4Log("R0HULL %ux%u fmt=%08x set=%.0f%% kept=%.0f%%", w, h, fmt, cnt * 100.0f / (w * h), kc * 100.0f / (w * h));
    for (unsigned L = 0; L < lv.size(); ++L)
    {
        const unsigned lw = (w >> L) ? (w >> L) : 1, lh = (h >> L) ? (h >> L) : 1; if (lv[L].size() < LevelBytes(lw, lh, fmt)) continue;
        unsigned char* o = (unsigned char*)lv[L].data();
        if (!dxt) { for (unsigned y = 0; y < lh; ++y) for (unsigned x = 0; x < lw; ++x) { const int k = keep[(y << L) * w + (x << L)]; if (fmt == D3DFMT_A8R8G8B8) o[(y * lw + x) * 4 + 3] = k ? 255 : 0; else { unsigned char& b = o[(y * lw + x) * 2 + 1]; b = (b & 15) | (k ? 0xF0 : 0); } } continue; }
        for (unsigned by = 0; by * 4 < lh; ++by) for (unsigned bx = 0; bx * 4 < lw; ++bx, o += bs)
        {
            memset(o, 0, fmt == D3DFMT_DXT1 ? 8 : 8); unsigned long long b = 0;
            if (fmt == D3DFMT_DXT1) o[2] = 1;
            if (fmt == D3DFMT_DXT5) { o[0] = 255; o[1] = 0; }
            for (unsigned k = 0; k < 16; ++k)
            {
                unsigned x = (bx * 4 + (k & 3)) << L, y = (by * 4 + (k >> 2)) << L; if (x >= w) x = w - 1; if (y >= h) y = h - 1; const int in = keep[y * w + x];
                if (fmt == D3DFMT_DXT1) { if (!in) o[4 + k / 4] |= 3 << (2 * (k & 3)); }
                else if (fmt == D3DFMT_DXT3) { if (in) o[k / 2] |= 15 << (4 * (k & 1)); }
                else if (!in) b |= 1ull << (3 * k);
            }
            if (fmt == D3DFMT_DXT5) for (int i = 0; i < 6; ++i) o[2 + i] = (unsigned char)(b >> (8 * i));
        }
    }
}

extern int g_r0PartAb;

static int g_rtOn = 0;
static int g_msaa = 2;
extern "C" void R0SetMsaa(int n) { g_msaa = n; }
static unsigned g_pbMB = 32;
extern "C" void R0SetPB(unsigned mb) { g_pbMB = mb; }
static int g_bilin = 0;
extern "C" void R0SetBilin(int v) { g_bilin = v; }

static int g_rtScenes = 0;
extern "C" void R0SetRtScenes(int n) { g_rtScenes = n; }
static int g_rtDepth = 0;

static int g_rtTime = 0;

static int g_rtClip = 0;
static int g_rtSmall = 0;
extern "C" void R0SetRtSmall(int n) { g_rtSmall = n; }
extern "C" void R0SetRtClip(int n) { g_rtClip = n; }
extern "C" void R0SetRtTime(int n) { g_rtTime = n; }
static double g_rtT0 = 0.0, g_rtT1 = 0.0, g_rtFxSum = 0.0, g_rtPresSum = 0.0, g_rtWorldSum = 0.0, g_rtFrameT = 0.0;
static unsigned g_rtTimeN = 0;

static double g_rtSeg[24], g_rtSegT = 0.0; static int g_rtSegK = 0; static char g_rtSegKind[24];
extern "C" void R0SetRtDepth(int n) { g_rtDepth = n; }
extern "C" void R0SetRT(int on) { g_rtOn = on; }

static int g_rtLazy = 1;

static int g_wres = 100, g_wW = R0_W, g_wH = R0_H;
static int g_dynFloor = 0;
extern "C" void R0SetDynRes(int floorPct) { g_dynFloor = floorPct < 40 ? 40 : floorPct > 100 ? 100 : floorPct; g_rtOn = 1; }
static float g_vpScale = 1.0f;

static D3DVIEWPORT9 g_lastVp; static int g_haveVp = 0;
static volatile int g_flipWres = 0;
extern "C" void R0SetWres(int pct)
{
    if (pct < 40) pct = 40; if (pct > 100) pct = 100;
    g_wres = pct; g_wW = (R0_W * pct / 100 + 1) & ~1; g_wH = (R0_H * pct / 100 + 1) & ~1;
    if (pct < 100) g_rtOn = 1;
}
extern "C" void R0SetRtLazy(int on) { g_rtLazy = on; }
extern "C" void vglFramebufferStoreDepth(GLuint fb, int on);
extern "C" void vglFramebufferSkipDepthLoadOnce(GLuint fb, int on);
extern "C" int vglFramebufferSceneActive(GLuint fb);
static int g_rtStoreDepth = 1;
extern "C" void R0SetRtStoreDepth(int on) { g_rtStoreDepth = on; }
static void R0InitRT();
static void R0LazyRT()
{
    if (g_rtOn || !g_rtLazy) return;
    g_rtOn = 1;
    R0InitRT();
    Stage4Log("R0RT lazy on: the game asked for a render target - render targets now active");
}
static GLuint g_worldFbo = 0, g_worldTex = 0, g_worldRb = 0, g_curFbo = 0;

static int g_lazyClear = 1; static GLbitfield g_pendBits = 0; static float g_pendCol[4]; static float g_pendZ = 1.0f;
static int g_clearMerge = 1; static unsigned g_lazyMerge = 0;
extern "C" void R0SetClearMerge(int on) { g_clearMerge = on; }
static unsigned g_lazyDefer = 0, g_lazyFlush = 0, g_lazyNoload = 0;
int g_r0DepthOld = 0; static int g_ddLive = 0; static unsigned g_ddDraws = 0, g_ddViol = 0, g_ddLoads = 0, g_ddStores = 0;
static int g_lastStore = 1; static unsigned g_lastStoreArm = 0;
static int g_inPendFlush = 0, g_noStoreSeen = 0;
extern "C" void R0SetLazyClear(int on) { g_lazyClear = on; }
static GLuint R0BoundFbo(void) { GLint b = 0; glGetIntegerv(GL_FRAMEBUFFER_BINDING, &b); return (GLuint)b; }
static void R0PendFlushSlow(void)
{

    const GLuint bound = R0BoundFbo();
    if (bound != g_worldFbo) return;
    g_worldPend = 0; ++g_lazyFlush; g_inPendFlush = 1;
    GLboolean dm, cm[4]; GLint sm = 0xFF;
    glGetBooleanv(GL_DEPTH_WRITEMASK, &dm); glGetBooleanv(GL_COLOR_WRITEMASK, cm); glGetIntegerv(GL_STENCIL_WRITEMASK, &sm);
    const GLboolean sc = glIsEnabled(GL_SCISSOR_TEST);
    if (sc) glDisable(GL_SCISSOR_TEST);
    glClearColor(g_pendCol[0], g_pendCol[1], g_pendCol[2], g_pendCol[3]); glClearDepthf(g_pendZ);
    glDepthMask(GL_TRUE); glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    if (g_pendBits & GL_STENCIL_BUFFER_BIT) glStencilMask(0xFF);

    const float dn = g_drN, df = g_drF;
    const bool dr = dn != 0.0f || df != 1.0f;
    if (dr) glDepthRangef(0.0f, 1.0f);
    glClear(g_pendBits);
    if (dr) glDepthRangef(dn, df);
    glDepthMask(dm); glColorMask(cm[0], cm[1], cm[2], cm[3]);
    if (g_pendBits & GL_STENCIL_BUFFER_BIT) glStencilMask((GLuint)sm);
    if (sc) glEnable(GL_SCISSOR_TEST);
    g_inPendFlush = 0;
}

static void R0PendFlushForRead(void)
{
    if (!g_worldPend) return;
    const GLuint bound = R0BoundFbo();
    if (bound != g_worldFbo) glBindFramebuffer(GL_FRAMEBUFFER, g_worldFbo);
    R0PendFlushSlow();
    if (bound != g_worldFbo) glBindFramebuffer(GL_FRAMEBUFFER, bound);
}

static bool R0LazyClear(DWORD nRect, GLbitfield bits, const unsigned char* rgba, float Z)
{
    if (!g_worldFbo) return false;
    const GLuint bound = R0BoundFbo();
    if (R0SceneLogOn(g_frame))
        Stage4Log("R0CLEAR f=%u draws=%u n=%lu bits=%x sky=%d bound=%u world=%u active=%d pend=%d scis=%d col=%02x%02x%02x", g_frame, g_r0VglDraws, (unsigned long)nRect, (unsigned)bits,
                  g_skyReady, (unsigned)bound, (unsigned)g_worldFbo, vglFramebufferSceneActive(g_worldFbo), g_worldPend, (int)glIsEnabled(GL_SCISSOR_TEST), rgba[0], rgba[1], rgba[2]);
    if (bound != g_worldFbo) return false;

    if (g_lazyClear && g_clearMerge && g_worldPend && nRect == 0 && bits && !glIsEnabled(GL_SCISSOR_TEST) && !vglFramebufferSceneActive(g_worldFbo))
    {
        if (bits & GL_COLOR_BUFFER_BIT) { g_pendCol[0] = rgba[0] / 255.0f; g_pendCol[1] = rgba[1] / 255.0f; g_pendCol[2] = rgba[2] / 255.0f; g_pendCol[3] = g_skyReady ? 0.0f : 1.0f; }
        if (bits & GL_DEPTH_BUFFER_BIT) g_pendZ = Z;
        g_pendBits |= bits; ++g_lazyMerge;
        return true;
    }
    const bool full = nRect == 0 && (bits & GL_COLOR_BUFFER_BIT) && (bits & GL_DEPTH_BUFFER_BIT) && !glIsEnabled(GL_SCISSOR_TEST);
    if (g_lazyClear && full && !vglFramebufferSceneActive(g_worldFbo))
    {
        if (g_worldPend && (g_pendBits & ~bits)) R0PendFlushSlow();
        g_worldPend = 1; g_pendBits = bits; g_pendZ = Z; ++g_lazyDefer;
        g_pendCol[0] = rgba[0] / 255.0f; g_pendCol[1] = rgba[1] / 255.0f; g_pendCol[2] = rgba[2] / 255.0f; g_pendCol[3] = g_skyReady ? 0.0f : 1.0f;

        const int noload = (bits & GL_STENCIL_BUFFER_BIT) ? 1 : 0;
        vglFramebufferSkipDepthLoadOnce(g_worldFbo, noload);
        if (noload) ++g_lazyNoload;
        return true;
    }
    if (g_worldPend)
    {
        R0PendFlushSlow();
        glClearColor(rgba[0] / 255.0f, rgba[1] / 255.0f, rgba[2] / 255.0f, g_skyReady ? 0.0f : 1.0f); glClearDepthf(Z);
    }
    return false;
}
static int g_rtW = R0_W, g_rtH = R0_H;
static unsigned g_rtBinds = 0, g_rtStretches = 0, g_rtCreated = 0;
static std::map<const void*, int, std::less<const void*>, R0Alloc<std::pair<const void* const, int> > > g_liveRTSurf;

struct R0LockStats
{
    unsigned vbLocks, vbDisc, vbNoOv, vbWhole, vbFirst, ibLocks, ibWhole, texLocks, texCreates,
             bufCreates, releases, maxLock;
    unsigned long long vbBytes, ibBytes;
};
static R0LockStats g_lk;
class R0Texture;
static R0Texture* g_frontRt = 0;

static unsigned g_liveGen = 1;
static std::map<const void*, int, std::less<const void*>, R0Alloc<std::pair<const void* const, int> > > g_liveTex;

static int g_liveVB = 0, g_liveIB = 0;
static unsigned g_texGlNames = 0, g_texGlFreed = 0, g_cubeGlNames = 0, g_cubeGlFreed = 0;
extern "C" unsigned R0DSLive(unsigned* playing);
extern "C" void R0ResLog(const char* tag);

int g_r0RtFreeOld = 0;
struct R0RtDead { GLuint tex, fbo, rb; unsigned frame, kb; };
static R0RtDead g_rtDead[32]; static int g_rtDeadN = 0;
extern "C" unsigned R0FrameNo(void);
static void R0RtDrop(int i)
{
    R0RtDead d = g_rtDead[i];
    for (int k = i + 1; k < g_rtDeadN; ++k) g_rtDead[k - 1] = g_rtDead[k];
    --g_rtDeadN;
    if (d.fbo) glDeleteFramebuffers(1, &d.fbo);
    if (d.rb) glDeleteRenderbuffers(1, &d.rb);
    if (d.tex) glDeleteTextures(1, &d.tex);
}
static void R0RtRetire(GLuint tex, GLuint fbo, GLuint rb, unsigned kb)
{
    if (g_rtDeadN == 32) { glFinish(); R0RtDrop(0); }
    GLint cur = 0; glGetIntegerv(GL_FRAMEBUFFER_BINDING, &cur);
    if ((GLuint)cur == fbo) glBindFramebuffer(GL_FRAMEBUFFER, 0);
    R0RtDead d = { tex, fbo, rb, R0FrameNo(), kb };
    g_rtDead[g_rtDeadN++] = d;
    Stage4Log("R0RTRETIRE tex=%u fbo=%u rb=%u %u KB frame=%u waiting=%d bound=%d", tex, fbo, rb, kb, d.frame, g_rtDeadN, (GLuint)cur == fbo);
}
static void R0RtRetireTick()
{
    int n = 0;
    while (g_rtDeadN && R0FrameNo() - g_rtDead[0].frame >= 16) { R0RtDrop(0); ++n; }
    if (n) R0GlForeign();
}

class R0Texture : public FakeD3DTexture
{
public:
    R0Texture(unsigned width, unsigned height, unsigned format, unsigned levels)
        : FakeD3DTexture(width, height, format)
    {
        nlevels_ = levels ? levels : 1;
        levels_.resize(nlevels_);
        glid_ = 0;
        dirty_ = true;
        uploaded_ = false;
        minA_ = 0;
        partMask_ = 0;
        sunTex_ = false;
        nameHash_ = 0;
        memset(sampHave_, 0, sizeof(sampHave_));
        g_liveTex[this] = 1; ++g_liveGen;
        R0CALL("R0CALL R0Texture ctor %ux%u fmt=%08x nlev=%u this=%p", width, height, format, nlevels_, (void*)this);
    }

    STDMETHOD_(DWORD, GetLevelCount)() { return 1; }

    unsigned FirstTexel() const { unsigned v = 0; memcpy(&v, levels_[0].data(), levels_[0].size() < 4 ? levels_[0].size() : 4); return v; }
    bool HasL0() const { return !levels_.empty() && !levels_[0].empty(); }
    void DumpL0(const char* path)
    {
        if (levels_.empty() || levels_[0].empty()) return;
        FILE* f = fopen(path, "wb"); if (!f) return;
        const size_t n = FormatCompressed(fmt) ? LevelBytes(w, h, fmt) : levels_[0].size();
        unsigned hd[32]; memset(hd, 0, sizeof(hd));
        hd[0] = 0x20534444u; hd[1] = 124; hd[2] = 0x1007 | 0x80000; hd[3] = h; hd[4] = w; hd[5] = (unsigned)n;
        hd[19] = 32; hd[20] = 4; hd[21] = fmt; hd[27] = 0x1000;
        fwrite(hd, 4, 32, f);
        fwrite(levels_[0].data(), 1, n < levels_[0].size() ? n : levels_[0].size(), f);
        fclose(f);
        Stage4Log("R0TEXDUMP %s tex=%p %ux%u fmt=%08x nlevels=%u stored0=%u bytes=%u",
                  path, (void*)this, w, h, fmt, nlevels_, (unsigned)levels_[0].size(), (unsigned)n);
    }
    STDMETHOD(GetLevelDesc)(UINT Level, D3DSURFACE_DESC* pDesc)
    {
        if (!pDesc) return 0;
        memset(pDesc, 0, sizeof(*pDesc));
        unsigned lw = (Level < 32) ? (w >> Level) : 1;
        unsigned lh = (Level < 32) ? (h >> Level) : 1;
        if (!lw) lw = 1;
        if (!lh) lh = 1;
        pDesc->Width = lw;
        pDesc->Height = lh;
        pDesc->Format = (D3DFORMAT)fmt;
        return 0;
    }

    STDMETHOD(LockRect)(UINT Level, D3DLOCKED_RECT* pLockedRect, CONST RECT*, DWORD)
    {
        R0Mark("LockRect");
        ++g_lk.texLocks;
        if (R0MtRec()) R0MtDrain();
        if (!pLockedRect) return 0;
        R0CALL("R0CALL LockRect enter tex=%p level=%u nlev=%u", (void*)this, Level, nlevels_);

        if (Level >= nlevels_) nlevels_ = Level + 1;
        if (levels_.size() < nlevels_) levels_.resize(nlevels_);
        unsigned lw = (Level < 32) ? (w >> Level) : 1; if (!lw) lw = 1;
        unsigned lh = (Level < 32) ? (h >> Level) : 1; if (!lh) lh = 1;
        R0CALL("R0CALL LockRect tex=%p level=%u %ux%u fmt=%08x nlev=%u", (void*)this, Level, lw, lh, fmt, nlevels_);
        R0Bytes& v = levels_[Level];

        const size_t need = LevelBytes(lw, lh, fmt);
        const size_t cap = FormatKnown(fmt) ? need + 1024 : (size_t)lw * lh * 4;
        if (v.size() != cap)
        {
            v.resize(cap);
            g_texCpuBytes += cap;
            if (g_texCpuBytes >= g_texCpuNextLog)
            {
                Stage4Log("R0MEM texture cpu bytes=%llu MB (next at %llu)", g_texCpuBytes >> 20,
                          g_texCpuNextLog >> 20);
                g_texCpuNextLog *= 2;
            }
        }
        pLockedRect->pBits = v.data();
        pLockedRect->Pitch = FormatCompressed(fmt) ? 0 : (INT)(lw * FormatBpp(fmt));
        return 0;
    }

    STDMETHOD(UnlockRect)(UINT Level)
    {

        if (g_texWatchOn && Level < 16 && Level < levels_.size() && !levels_[Level].empty())
        {
            const R0Bytes& v = levels_[Level];
            unsigned hh = 2166136261u;
            for (size_t i = 0; i < v.size(); ++i) { hh ^= v[i]; hh *= 16777619u; }
            srcHash_[Level] = hh; srcHashOk_ |= 1u << Level; srcFrame_[Level] = g_frame;
        }
        dirty_ = true;
        return 0;
    }
    unsigned srcHash_[16];
    unsigned srcFrame_[16];
    unsigned srcHashOk_ = 0;

    STDMETHOD_(ULONG, Release)()
    {
        if (refCount == 1)
        {
            if (R0MtRec()) R0MtDrain();
            ++g_lk.releases;
            for (unsigned i = 0; i < levels_.size(); ++i)
            {
                if (!levels_[i].empty()) g_texCpuBytes -= levels_[i].size();
            }
            if (partMask_) { free(partMask_); partMask_ = 0; }
            R0Levels().swap(levels_);
            nlevels_ = 0;
            g_liveTex.erase(this); ++g_liveGen;
            if (g_frontRt == this) g_frontRt = 0;
            if (g_texWatchOn) R0TexWatchForget(this);

            if (fbo_ && g_glInit && !g_r0NoFree && !g_r0RtFreeOld)
            {

                if (fbo_ == g_curFbo) g_curFbo = 0;
                R0RtRetire(glid_, fbo_, rb_, (unsigned)(w * h * 4) >> 10); if (glid_) ++g_texGlFreed;
                glid_ = 0; fbo_ = 0; rb_ = 0; R0GlForeign();
            }
            if (glid_ && g_glInit && !g_r0NoFree) { glDeleteTextures(1, &glid_); ++g_texGlFreed; }
            glid_ = 0;
            uploaded_ = false;

            if (g_glInit && !g_r0NoFree)
            {
                if (fbo_) { if (fbo_ == g_curFbo) g_curFbo = 0; glDeleteFramebuffers(1, &fbo_); }
                if (rb_) glDeleteRenderbuffers(1, &rb_);
                if (fbo_ || rb_) R0GlForeign();
            }
            fbo_ = 0; rb_ = 0;
        }
        return FakeD3DTexture::Release();
    }

    void UploadLevel(unsigned Level);
    GLuint GlTexture();
    void EnsureRT();
    STDMETHOD(GetSurfaceLevel)(UINT Level, IDirect3DSurface9** ppSurfaceLevel);

    int minA_;
    int flat_ = 0;
    R0PartMask* volatile partMask_;
    bool sunTex_;
    R0Levels levels_;
    unsigned nlevels_;
    GLuint glid_;
    bool dirty_;
    bool uploaded_;
    unsigned nameHash_;
    bool rt_ = false;
    unsigned char warm_ = 0;

    unsigned sampKey_[8];
    unsigned char sampHave_[8];
    GLuint fbo_ = 0, rb_ = 0;
};

static std::map<const void*, int, std::less<const void*>, R0Alloc<std::pair<const void* const, int> > > g_liveCube;

static inline bool R0TexAlive(const void* p) { return g_liveTex.count(p) || g_liveCube.count(p); }
static unsigned g_cubeCreated = 0, g_cubeUploaded = 0;
class R0CubeTexture : public FakeD3DCubeTexture
{
public:
    R0CubeTexture(unsigned edge, unsigned levels, unsigned fmt)
        : FakeD3DCubeTexture((int)edge, (int)(levels ? levels : 1)), fmt_(fmt)
    {
        g_liveCube[this] = 1; ++g_liveGen;
        ++g_cubeCreated;
        Stage4Log("R0CUBE create %p edge=%u levels=%u fmt=%08x", (void*)this, edge, levels, fmt);
    }
    STDMETHOD(LockRect)(D3DCUBEMAP_FACES Face, UINT Level, D3DLOCKED_RECT* pLockedRect, CONST RECT*, DWORD)
    {
        if (R0MtRec()) R0MtDrain();
        if (!pLockedRect) return 0;
        const unsigned e = (unsigned)length;
        unsigned lw = (Level < 32) ? (e >> Level) : 1; if (!lw) lw = 1;
        const size_t need = LevelBytes(lw, lw, fmt_);
        const size_t cap = FormatKnown(fmt_) ? need + 1024 : (size_t)lw * lw * 4;
        R0Bytes& v = (Level == 0 && (unsigned)Face < 6) ? faces_[(unsigned)Face] : scratch_;
        if (v.size() < cap) v.resize(cap);
        pLockedRect->pBits = v.data();
        pLockedRect->Pitch = FormatCompressed(fmt_) ? 0 : (INT)(lw * FormatBpp(fmt_));
        return 0;
    }
    STDMETHOD(UnlockRect)(D3DCUBEMAP_FACES Face, UINT Level)
    {
        if (Level == 0 && (unsigned)Face < 6) { have_ |= 1u << (unsigned)Face; dirty_ = true; }
        return 0;
    }
    STDMETHOD_(ULONG, Release)()
    {
        if (refCount == 1)
        {
            if (R0MtRec()) R0MtDrain();
            for (int f = 0; f < 6; ++f) R0Bytes().swap(faces_[f]);
            R0Bytes().swap(scratch_);
            g_liveCube.erase(this); ++g_liveGen;

            if (glid_ && g_glInit && !g_r0NoFree) { glDeleteTextures(1, &glid_); ++g_cubeGlFreed; }
            glid_ = 0; have_ = 0; dirty_ = false;
        }
        return FakeD3DCubeTexture::Release();
    }
    GLuint GlTexture();
    unsigned fmt_;
    R0Bytes faces_[6];
    R0Bytes scratch_;
    unsigned have_ = 0;
    bool dirty_ = false;
    GLuint glid_ = 0;
};

float g_r0LightReach = 0.0f;
static void R0LightReachFrom(const unsigned char* px, unsigned w, unsigned h, unsigned d)
{
    float far2 = 0.0f; unsigned shell = 0, i = 0;
    for (unsigned z = 0; z < d; ++z) for (unsigned y = 0; y < h; ++y) for (unsigned x = 0; x < w; ++x, ++i)
    {
        const unsigned v = px[i * 4 + 3];
        if (!v) continue;
        if (!x || !y || !z || x + 1 == w || y + 1 == h || z + 1 == d) { if (v > shell) shell = v; }

        const float a = fabsf(2.0f * x + 1.0f - w) / w + 2.0f / w, b = fabsf(2.0f * y + 1.0f - h) / h + 2.0f / h, c = fabsf(2.0f * z + 1.0f - d) / d + 2.0f / d;
        const float r2 = a * a + b * b + c * c; if (r2 > far2) far2 = r2;
    }
    float r = shell ? 0.0f : sqrtf(far2) * 1.02f + 0.01f; if (!shell && r < 1.02f) r = 1.02f;
    static bool s_any = false;
    g_r0LightReach = !s_any ? r : (r == 0.0f || g_r0LightReach == 0.0f) ? 0.0f : r > g_r0LightReach ? r : g_r0LightReach; s_any = true;
    Stage4Log("R0VOL reach=%.3f of the radius (border max %u) used=%.3f", sqrtf(far2), shell, g_r0LightReach);
}
struct R0VolInfo { GLuint gl; unsigned w, h, d; };
static std::map<const void*, R0VolInfo, std::less<const void*>, R0Alloc<std::pair<const void* const, R0VolInfo> > > g_liveVol;

struct R0KindEnt { const void* p; unsigned gen; int kind; };
static R0KindEnt g_kindC[256];
static inline int R0TexKind(const void* p)
{
    if (!p) return 0;
    R0KindEnt& e = g_kindC[(((unsigned)p >> 4) ^ ((unsigned)p >> 12)) & 255u];
    if (e.p == p && e.gen == g_liveGen && !g_r0CpuOld) return e.kind;
    e.p = p; e.gen = g_liveGen;
    return e.kind = g_liveTex.count(p) ? 1 : g_liveCube.count(p) ? 2 : g_liveVol.count(p) ? 3 : 0;
}

extern "C" const R0PartMask* R0TexPartMask(const void* tex)
{
    if (!tex || g_r0PartCropOld || !g_liveTex.count((const R0Texture*)tex)) return 0;
    return ((const R0Texture*)tex)->partMask_;
}
class R0VolumeTexture : public FakeD3DVolumeTexture
{
public:
    R0VolumeTexture(unsigned w, unsigned h, unsigned d, unsigned levels, unsigned fmt)
        : FakeD3DVolumeTexture((int)w, (int)h, (int)d, (int)(levels ? levels : 1), fmt)
    {
        bits = 0;
        R0VolInfo vi = { 0, w, h, d };
        g_liveVol[this] = vi; ++g_liveGen;
        Stage4Log("R0VOL create %p %ux%ux%u levels=%u fmt=%08x", (void*)this, w, h, d, levels, fmt);
    }
    STDMETHOD(GetLevelDesc)(UINT Level, D3DVOLUME_DESC* pDesc)
    {
        if (!pDesc) return 0;
        memset(pDesc, 0, sizeof(*pDesc));
        unsigned lw = (unsigned)width >> Level, lh = (unsigned)height >> Level, ld = (unsigned)depth >> Level;
        pDesc->Width = lw ? lw : 1; pDesc->Height = lh ? lh : 1; pDesc->Depth = ld ? ld : 1;
        pDesc->Format = (D3DFORMAT)format; pDesc->Type = D3DRTYPE_VOLUME;
        return 0;
    }
    STDMETHOD(LockBox)(UINT Level, D3DLOCKED_BOX* pBox, CONST D3DBOX*, DWORD)
    {
        if (R0MtRec()) R0MtDrain();
        if (!pBox) return 0;
        D3DVOLUME_DESC d; GetLevelDesc(Level, &d);
        const size_t bpp = FormatBpp(format);
        const size_t need = (size_t)d.Width * d.Height * d.Depth * bpp + 1024;
        R0Bytes& v = (Level == 0) ? level0_ : scratch_;
        if (v.size() < need) v.resize(need);
        pBox->pBits = v.data();
        pBox->RowPitch = (INT)(d.Width * bpp);
        pBox->SlicePitch = (INT)(d.Width * d.Height * bpp);
        return 0;
    }
    STDMETHOD(UnlockBox)(UINT Level) { if (Level == 0) dirty_ = true; return 0; }
    STDMETHOD_(ULONG, Release)()
    {
        if (refCount == 1)
        {
            if (R0MtRec()) R0MtDrain();
            auto it = g_liveVol.find(this);
            if (it != g_liveVol.end())
            {
                if (it->second.gl && g_glInit && !g_r0NoFree) glDeleteTextures(1, &it->second.gl);
                g_liveVol.erase(it); ++g_liveGen;
            }
            R0Bytes().swap(level0_); R0Bytes().swap(scratch_);
        }
        return FakeD3DVolumeTexture::Release();
    }
    GLuint GlTexture()
    {
        auto it = g_liveVol.find(this);
        if (it == g_liveVol.end()) return 0;
        if (!dirty_) return it->second.gl;
        dirty_ = false;
        const unsigned w = (unsigned)width, h = (unsigned)height, dd = (unsigned)depth;
        const size_t n = (size_t)w * h * dd;
        if (FormatCompressed(format) || level0_.size() < n * FormatBpp(format)) { Stage4Log("R0VOL %p fmt=%08x not uploadable", (void*)this, format); return it->second.gl; }
        R0Bytes rgba(n * 4);
        const unsigned char* src = level0_.data();
        for (size_t i = 0; i < n; ++i)
        {
            unsigned char* o = &rgba[i * 4];
            switch (format)
            {
            case D3DFMT_A8R8G8B8: case D3DFMT_X8R8G8B8:
                o[0] = src[i * 4 + 2]; o[1] = src[i * 4 + 1]; o[2] = src[i * 4]; o[3] = format == D3DFMT_X8R8G8B8 ? 255 : src[i * 4 + 3]; break;
            case D3DFMT_L8: o[0] = o[1] = o[2] = src[i]; o[3] = 255; break;
            case D3DFMT_A8: o[0] = o[1] = o[2] = 0; o[3] = src[i]; break;
            case D3DFMT_A8L8: o[0] = o[1] = o[2] = src[i * 2]; o[3] = src[i * 2 + 1]; break;
            default: o[0] = o[1] = o[2] = o[3] = 255; break;
            }
        }
        R0LightReachFrom(rgba.data(), w, h, dd);
        if (!it->second.gl) glGenTextures(1, &it->second.gl);
        glBindTexture(GL_TEXTURE_2D, it->second.gl);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, (GLsizei)w, (GLsizei)(h * dd), 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        R0GlForeign();
        { unsigned c0 = rgba[0] | rgba[1] << 8 | rgba[2] << 16 | (unsigned)rgba[3] << 24; const size_t mid = ((size_t)(dd / 2) * h * w + (size_t)(h / 2) * w + w / 2) * 4;
          unsigned cm = rgba[mid] | rgba[mid + 1] << 8 | rgba[mid + 2] << 16 | (unsigned)rgba[mid + 3] << 24;
          Stage4Log("R0VOL upload %p %ux%ux%u gl=%u corner=%08x centre=%08x", (void*)this, w, h, dd, it->second.gl, c0, cm); }
        return it->second.gl;
    }
    R0Bytes level0_, scratch_;
    bool dirty_ = false;
};

class R0RTSurface : public FakeD3DSurface
{
public:
    explicit R0RTSurface(R0Texture* t) : tex(t) { g_liveRTSurf[this] = 1; }
    STDMETHOD(GetDesc)(D3DSURFACE_DESC* pDesc)
    {
        if (!pDesc) return 0;
        memset(pDesc, 0, sizeof(*pDesc));
        pDesc->Width = tex->w;
        pDesc->Height = tex->h;
        pDesc->Format = D3DFMT_A8R8G8B8;
        pDesc->Usage = D3DUSAGE_RENDERTARGET;
        pDesc->Pool = D3DPOOL_DEFAULT;
        return 0;
    }
    STDMETHOD_(ULONG, Release)()
    {
        if (refCount == 1) g_liveRTSurf.erase(this);
        return FakeD3DSurface::Release();
    }
    R0Texture* tex;
};

HRESULT R0Texture::GetSurfaceLevel(UINT Level, IDirect3DSurface9** pp)
{
    if (!rt_) return FakeD3DTexture::GetSurfaceLevel(Level, pp);
    if (pp) *pp = new R0RTSurface(this);
    return 0;
}

void R0Texture::EnsureRT()
{
    if (fbo_) return;
    if (!glid_) { glGenTextures(1, &glid_); ++g_texGlNames; }
    glBindTexture(GL_TEXTURE_2D, glid_);
    const int aw = g_rtSmall > 1 ? (int)w / g_rtSmall : (int)w, ah = g_rtSmall > 1 ? (int)h / g_rtSmall : (int)h;
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, aw, ah, 0, GL_RGBA, GL_UNSIGNED_BYTE, 0);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    if (g_rtDepth)
    {
        glGenRenderbuffers(1, &rb_);
        glBindRenderbuffer(GL_RENDERBUFFER, rb_);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, w, h);
    }
    glGenFramebuffers(1, &fbo_);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo_);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, glid_, 0);
    if (rb_) glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, rb_);
    glBindFramebuffer(GL_FRAMEBUFFER, g_curFbo);
    uploaded_ = true; dirty_ = false;
    ++g_rtCreated;
    R0GlForeign();
    Stage4Log("R0RT target %p %ux%u fbo=%u tex=%u", (void*)this, w, h, (unsigned)fbo_, (unsigned)glid_);
}

struct R0TexWatch { R0Texture* t; const unsigned char* p; unsigned n, hash, w, h, fmt, nl, frame; };
static std::vector<R0TexWatch, R0Alloc<R0TexWatch> > g_texWatch;
static unsigned g_texWatchHits = 0;
extern "C" void R0SetTexWatch(int on) { g_texWatchOn = on; }
extern "C" void* vglGetTexDataPointer(GLenum target);
static unsigned R0TexWatchHash(const unsigned char* p, unsigned n)
{
    unsigned h = 2166136261u;
    for (unsigned k = 0; k < 16; ++k)
    {
        const unsigned off = (unsigned)(((unsigned long long)n * k) / 16u) & ~15u;
        for (unsigned i = 0; i < 16 && off + i < n; ++i) { h ^= p[off + i]; h *= 16777619u; }
    }
    return h;
}
static void R0TexWatchCheck(const char* when, const R0Texture* by, unsigned bw, unsigned bh, unsigned bfmt, unsigned bnl, const void* bp)
{
    for (size_t i = 0; i < g_texWatch.size(); ++i)
    {
        R0TexWatch& x = g_texWatch[i];
        const unsigned h = R0TexWatchHash(x.p, x.n);
        if (h == x.hash) continue;
        if (++g_texWatchHits <= 60)
            Stage4Log("R0TEXWATCH %s frame=%u victim %ux%u fmt=%08x nl=%u p=%p n=%u (uploaded f%u) | by %ux%u fmt=%08x nl=%u p=%p", when, g_frame,
                      x.w, x.h, x.fmt, x.nl, (const void*)x.p, x.n, x.frame, bw, bh, bfmt, bnl, bp);
        x.hash = h;
    }
    (void)by;
}
static void R0TexWatchForget(const R0Texture* t)
{
    for (size_t i = 0; i < g_texWatch.size(); ++i)
        if (g_texWatch[i].t == t) { g_texWatch[i] = g_texWatch.back(); g_texWatch.pop_back(); --i; }
}

struct R0RetiredTex { GLuint id; unsigned frame; };
static R0RetiredTex g_retiredTex[16];
static int g_retiredTexN = 0;
static void R0RetireTexPurge()
{
    for (int i = 0; i < g_retiredTexN; )
    {
        if (g_frame - g_retiredTex[i].frame >= 4u)
        {
            if (!g_r0NoFree) { GLuint id = g_retiredTex[i].id; glDeleteTextures(1, &id); }
            g_retiredTex[i] = g_retiredTex[--g_retiredTexN];
        }
        else ++i;
    }
}
static void R0RetireTex(GLuint id)
{
    if (!id) return;
    R0RetireTexPurge();
    if (g_retiredTexN >= 16)
    {
        if (!g_r0NoFree) { GLuint old = g_retiredTex[0].id; glDeleteTextures(1, &old); }
        g_retiredTex[0] = g_retiredTex[--g_retiredTexN];
    }
    g_retiredTex[g_retiredTexN].id = id;
    g_retiredTex[g_retiredTexN].frame = g_frame;
    ++g_retiredTexN;
}

extern "C" void R0HitchAdd(int cat, double ms);
namespace { struct R0HitchScope { int c; SceUInt64 t; explicit R0HitchScope(int cc) : c(cc), t(sceKernelGetProcessTimeWide()) {}
    ~R0HitchScope() { R0HitchAdd(c, (double)(sceKernelGetProcessTimeWide() - t) / 1000.0); } }; }

static SceUInt64 g_r0TexGlUs = 0, g_r0TexFinUs = 0;
namespace { struct R0TexSlow { const R0Texture* tx; bool re; SceUInt64 t;
    R0TexSlow(const R0Texture* p, bool r) : tx(p), re(r), t(sceKernelGetProcessTimeWide()) { g_r0TexGlUs = g_r0TexFinUs = 0; }
    ~R0TexSlow() { const unsigned ms = (unsigned)((sceKernelGetProcessTimeWide() - t) / 1000);
        static unsigned s_n = 0;
        if (ms >= 20 && s_n < 200) { ++s_n; size_t b = 0; for (size_t L = 0; L < tx->levels_.size(); ++L) b += tx->levels_[L].size();
            Stage4Log("R0TEXSLOW %u ms (glTexImage %u, transferFinish %u) %s %ux%u fmt=%08x levels=%u bytes=%u hash=%08x", ms,
                      (unsigned)(g_r0TexGlUs / 1000), (unsigned)(g_r0TexFinUs / 1000), re ? "REUPLOAD" : "first",
                      tx->w, tx->h, (unsigned)tx->fmt, (unsigned)tx->levels_.size(), (unsigned)b, tx->nameHash_); } } }; }

extern "C" int vgl_r0_mip_levels __attribute__((weak));
int g_r0MipRealloc = 0;
int g_r0TexHash = 0;
static void R0TexHashLog(const R0Texture* t)
{
    if (!FormatCompressed(t->fmt)) return;
    sceGxmTransferFinish();
    const unsigned char* p = (const unsigned char*)vglGetTexDataPointer(GL_TEXTURE_2D);
    size_t n = 0; for (unsigned L = 0; L < t->nlevels_ && (t->w >> L) >= 4 && (t->h >> L) >= 4; ++L) n += LevelBytes(t->w >> L, t->h >> L, t->fmt);
    if (p) Stage4Log("R0TEXHASH %08x %ux%u fmt=%08x levels=%u bytes=%u h=%08x", t->nameHash_, t->w, t->h, (unsigned)t->fmt, t->nlevels_, (unsigned)n, R0Fnv(p, n));
}
static unsigned g_warmUsed = 0, g_warmUsedKB = 0;
static unsigned g_lazyTex = 0, g_lazyKB = 0;
static bool g_inTexWarm = false;
static void R0RecordTex(unsigned h);
static unsigned R0TexKB(const R0Texture* t)
{
    unsigned kb = 0;
    for (unsigned L = 0; L < t->nlevels_ && L < 12; ++L) kb += (unsigned)LevelBytes((t->w >> L) ? (t->w >> L) : 1, (t->h >> L) ? (t->h >> L) : 1, t->fmt);
    return kb >> 10;
}

static int R0FlatCheck(R0Texture* t)
{
    if (t->rt_ || (!t->dirty_ && t->uploaded_)) return t->flat_;
    t->flat_ = 0;
    if (t->fmt != D3DFMT_L8 || t->w * t->h > 4096 || !t->levels_.size()) return 0;
    for (size_t L = 0; L < t->levels_.size(); ++L)
    {
        const unsigned lw = (t->w >> L) ? (t->w >> L) : 1, lh = (t->h >> L) ? (t->h >> L) : 1;
        if (t->levels_[L].size() < lw * lh) return 0;
        for (unsigned i = 0; i < lw * lh; ++i) if (t->levels_[L].data()[i] != 0x80) return 0;
    }
    return t->flat_ = 1;
}
GLuint R0Texture::GlTexture()
{
    if (warm_)
    {
        warm_ = 0; ++g_warmUsed; g_warmUsedKB += R0TexKB(this);
    }
    else if (!uploaded_ && !rt_ && !g_inTexWarm) { ++g_lazyTex; g_lazyKB += R0TexKB(this); if (nameHash_) R0RecordTex(nameHash_); }
    if (rt_) { EnsureRT(); return glid_; }

    if (g_r0TexNew && uploaded_ && glid_ && dirty_)
    {
        R0RetireTex(glid_);
        glid_ = 0;
        uploaded_ = false;
        memset(sampHave_, 0, sizeof(sampHave_));
        ++g_texNewNames;
    }
    if (!glid_) { glGenTextures(1, &glid_); ++g_texGlNames; }
    if (dirty_ || !uploaded_)
    {
        R0HitchScope r0hs(4);
        R0TexSlow r0ts(this, uploaded_);
        glBindTexture(GL_TEXTURE_2D, glid_);
        if (FormatCompressed(fmt))
        {

            static unsigned s_irr = 0;
            unsigned maxL = 1; for (unsigned d = (w > h ? w : h); d > 1; d >>= 1) ++maxL;
            unsigned bad = 0, gap = 0, badL = 99;
            for (unsigned L = 0; L < levels_.size(); ++L)
            {
                unsigned lw = (w >> L) ? (w >> L) : 1, lh = (h >> L) ? (h >> L) : 1;
                if (levels_[L].empty()) { if (L < nlevels_) { ++gap; if (badL == 99) badL = L; } continue; }
                if (levels_[L].size() != LevelBytes(lw, lh, fmt)) { ++bad; if (badL == 99) badL = L; }
            }
            if ((bad || gap || nlevels_ > maxL) && s_irr < 200)
            {
                ++s_irr;
                Stage4Log("R0MIPIRR tex=%p %ux%u fmt=%08x nlevels=%u stored=%u max=%u badsize=%u gap=%u firstbad=%u",
                          (void*)this, w, h, fmt, nlevels_, (unsigned)levels_.size(), maxL, bad, gap, badL);
            }
        }
        if (g_r0HullTest && !uploaded_) R0HullTest(fmt, w, h, levels_);
        {
            int m = 255; bool any = false;
            for (unsigned L = 0; L < levels_.size() && m > 0; ++L)
                if (!levels_[L].empty()) { any = true; const int a = R0MinAlpha(fmt, levels_[L].data(), levels_[L].size()); if (a < m) m = a; }

            if (!uploaded_ && !partMask_ && (!g_r0PartCropOld || g_r0PartMaskAlways)) { R0PartMask* pm = R0BuildPartMask(fmt, w, h, levels_); __sync_synchronize(); partMask_ = pm; }
            else if (uploaded_ && partMask_) { memset(partMask_->cls, 0xff, sizeof(partMask_->cls)); __sync_synchronize(); partMask_->gen = ++g_r0PmGen; }
            if (g_r0FlatTex) R0FlatCheck(this);
            if (!uploaded_) minA_ = any ? m : 0;
            else if (any && m < minA_) minA_ = m;
        }
        if (FormatCompressed(fmt) && &vgl_r0_mip_levels && !g_r0MipRealloc)
        {

            int n = 0;
            if (!g_lvl0Only && (!g_mipSqOnly || w == h))
                while (n < (int)levels_.size() && !levels_[n].empty() && (n == 0 || g_tinyMipsOld || ((w >> n) >= 4 && (h >> n) >= 4))) ++n;
            vgl_r0_mip_levels = n;
        }
        for (unsigned L = 0; L < levels_.size(); ++L)
        {
            if (!levels_[L].empty() && (!g_lvl0Only || L == 0) && (!g_mipSqOnly || L == 0 || w == h || !FormatCompressed(fmt))) UploadLevel(L);
        }
        if (g_r0TexHash) R0TexHashLog(this);
        bool mip = nlevels_ > 1;
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, mip ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        if (g_texWatchOn && FormatCompressed(fmt))
        {
            sceGxmTransferFinish();
            const unsigned char* p = (const unsigned char*)vglGetTexDataPointer(GL_TEXTURE_2D);
            R0TexWatchCheck("upload", this, w, h, fmt, nlevels_, p);
            if (p)
            {
                R0TexWatchForget(this);
                R0TexWatch x = { this, p, (unsigned)LevelBytes(w, h, fmt), 0, w, h, fmt, nlevels_, g_frame };
                x.hash = R0TexWatchHash(p, x.n);
                g_texWatch.push_back(x);
            }
        }
        dirty_ = false;
        uploaded_ = true;
        memset(sampHave_, 0, sizeof(sampHave_));

        R0GlForeign();
    }
    return glid_;
}

static void R0ToRgba(unsigned fmt, const unsigned char* src, size_t npix, unsigned char* dst)
{
    const size_t bpp = FormatBpp(fmt);
    if (!g_r0MipRealloc)
    {
        unsigned* d = (unsigned*)dst;
        const unsigned* s4 = (const unsigned*)src; const unsigned short* s2 = (const unsigned short*)src;
        switch (fmt)
        {
        case D3DFMT_A8R8G8B8: for (size_t i = 0; i < npix; ++i) { const unsigned v = s4[i]; d[i] = (v & 0xFF00FF00u) | ((v >> 16) & 0xFF) | ((v & 0xFF) << 16); } return;
        case D3DFMT_X8R8G8B8: for (size_t i = 0; i < npix; ++i) { const unsigned v = s4[i]; d[i] = 0xFF000000u | (v & 0xFF00u) | ((v >> 16) & 0xFF) | ((v & 0xFF) << 16); } return;
        case D3DFMT_L8: for (size_t i = 0; i < npix; ++i) d[i] = 0xFF000000u | src[i] * 0x010101u; return;
        case D3DFMT_A4R4G4B4: for (size_t i = 0; i < npix; ++i) { const unsigned v = s2[i]; d[i] = ((v >> 8) & 0xF) * 17u | (((v >> 4) & 0xF) * 17u) << 8 | ((v & 0xF) * 17u) << 16 | (((v >> 12) & 0xF) * 17u) << 24; } return;
        case D3DFMT_R5G6B5:
        {
            unsigned r[32], g[64], b[32];
            for (unsigned k = 0; k < 32; ++k) { r[k] = k * 255 / 31; b[k] = r[k] << 16 | 0xFF000000u; }
            for (unsigned k = 0; k < 64; ++k) g[k] = (k * 255 / 63) << 8;
            for (size_t i = 0; i < npix; ++i) { const unsigned v = s2[i]; d[i] = r[v >> 11] | g[(v >> 5) & 0x3F] | b[v & 0x1F]; }
            return;
        }
        default: break;
        }
    }
    for (size_t i = 0; i < npix; ++i)
    {
        const unsigned char* s = src + i * bpp;
        unsigned char* d = dst + i * 4;
        switch (fmt)
        {
        case D3DFMT_A8R8G8B8: case D3DFMT_X8R8G8B8:
            d[0] = s[2]; d[1] = s[1]; d[2] = s[0];
            d[3] = (fmt == D3DFMT_X8R8G8B8) ? 255 : s[3];
            break;
        case D3DFMT_A8L8: d[0] = d[1] = d[2] = s[0]; d[3] = s[1]; break;
        case D3DFMT_L8: d[0] = d[1] = d[2] = s[0]; d[3] = 255; break;
        case D3DFMT_A8: d[0] = d[1] = d[2] = 255; d[3] = s[0]; break;

        case D3DFMT_V8U8: d[0] = (unsigned char)(s[0] ^ 0x80); d[1] = (unsigned char)(s[1] ^ 0x80); d[2] = 255; d[3] = 255; break;
        case D3DFMT_A4R4G4B4:
        {
            unsigned pp = (unsigned)s[0] | ((unsigned)s[1] << 8);
            d[0] = (unsigned char)(((pp >> 8) & 0xF) * 17);
            d[1] = (unsigned char)(((pp >> 4) & 0xF) * 17);
            d[2] = (unsigned char)((pp & 0xF) * 17);
            d[3] = (unsigned char)(((pp >> 12) & 0xF) * 17);
            break;
        }
        case D3DFMT_R5G6B5:
        {
            unsigned pp = (unsigned)s[0] | ((unsigned)s[1] << 8);
            d[0] = (unsigned char)(((pp >> 11) & 0x1F) * 255 / 31);
            d[1] = (unsigned char)(((pp >> 5) & 0x3F) * 255 / 63);
            d[2] = (unsigned char)((pp & 0x1F) * 255 / 31);
            d[3] = 255;
            break;
        }
        default:
            d[0] = d[1] = d[2] = s[0]; d[3] = 255;
            break;
        }
    }
}

static GLuint g_blackCube = 0;
GLuint R0CubeTexture::GlTexture()
{
    if (!dirty_ || have_ != 0x3Fu) return glid_;

    if (g_r0TexNew && glid_)
    {
        R0RetireTex(glid_);
        glid_ = 0;
        ++g_texNewNames;
    }
    if (!glid_) { glGenTextures(1, &glid_); ++g_cubeGlNames; }
    glBindTexture(GL_TEXTURE_CUBE_MAP, glid_);
    const unsigned e = (unsigned)length;
    for (unsigned f = 0; f < 6; ++f)
    {
        const GLenum tgt = GL_TEXTURE_CUBE_MAP_POSITIVE_X + f;
        if (FormatCompressed(fmt_))
        {
            const GLenum gfmt = (fmt_ == D3DFMT_DXT1) ? GL_COMPRESSED_RGBA_S3TC_DXT1_EXT
                              : (fmt_ == D3DFMT_DXT3) ? GL_COMPRESSED_RGBA_S3TC_DXT3_EXT
                                                      : GL_COMPRESSED_RGBA_S3TC_DXT5_EXT;
            glCompressedTexImage2D(tgt, 0, gfmt, (GLsizei)e, (GLsizei)e, 0, (GLsizei)LevelBytes(e, e, fmt_), faces_[f].data());
            sceGxmTransferFinish();
        }
        else
        {
            R0Bytes rgba((size_t)e * e * 4);
            R0ToRgba(fmt_, faces_[f].data(), (size_t)e * e, rgba.data());
            glTexImage2D(tgt, 0, GL_RGBA, (GLsizei)e, (GLsizei)e, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
        }
        R0Bytes().swap(faces_[f]);
    }
    R0Bytes().swap(scratch_);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    dirty_ = false;
    R0GlForeign();
    ++g_cubeUploaded;
    Stage4Log("R0CUBE upload %p edge=%u fmt=%08x gl=%u (uploaded=%u of %u)", (void*)this, e, fmt_, glid_, g_cubeUploaded, g_cubeCreated);
    return glid_;
}

static unsigned g_texGlErr = 0, g_texGlErrLast = 0;
static void R0TexErrCheck(const char* what, unsigned w, unsigned h, unsigned fmt, unsigned lvl)
{
    const GLenum e = glGetError();
    if (e == GL_NO_ERROR) return;
    ++g_texGlErr; g_texGlErrLast = (unsigned)e;
    if (g_texGlErr <= 40) Stage4Log("R0TEXERR %s err=%04x %ux%u fmt=%08x lvl=%u n=%u frame=%u", what, (unsigned)e, w, h, fmt, lvl, g_texGlErr, g_frame);
}
void R0Texture::UploadLevel(unsigned Level)
{
    if (Level >= levels_.size()) return;
    R0Bytes& v = levels_[Level];
    if (v.empty()) { return; }
    {
        g_texBytes += LevelBytes(w >> Level, h >> Level, fmt);
        if (g_texBytes >= g_texNextLog)
        {
            Stage4Log("R0WORLD texture bytes uploaded=%llu MB (next at %llu)",
                      g_texBytes >> 20, g_texNextLog >> 20);
            g_texNextLog *= 2;
        }
    }
    if (g_texWatchOn && Level < 16 && (srcHashOk_ & (1u << Level)))
    {
        unsigned hh = 2166136261u;
        for (size_t i = 0; i < v.size(); ++i) { hh ^= v[i]; hh *= 16777619u; }
        if (hh != srcHash_[Level])
        {
            static unsigned s_scr = 0;
            if (++s_scr <= 60)
            {

                const unsigned char* d = v.data();
                Stage4Log("R0SRCSCRIBBLE tex=%p %ux%u fmt=%08x lvl=%u/%u buf=%p size=%u unlocked f%u now f%u | %02x%02x%02x%02x %02x%02x%02x%02x %02x%02x%02x%02x %02x%02x%02x%02x %02x%02x%02x%02x %02x%02x%02x%02x %02x%02x%02x%02x %02x%02x%02x%02x",
                          (void*)this, w, h, fmt, Level, nlevels_, (const void*)d, (unsigned)v.size(), srcFrame_[Level], g_frame,
                          d[0], d[1], d[2], d[3], d[4], d[5], d[6], d[7], d[8], d[9], d[10], d[11], d[12], d[13], d[14], d[15],
                          d[16], d[17], d[18], d[19], d[20], d[21], d[22], d[23], d[24], d[25], d[26], d[27], d[28], d[29], d[30], d[31]);
            }
        }
        srcHashOk_ &= ~(1u << Level);
    }
    if (g_drawTraceFrom && w <= 4 && h <= 4 && Level == 0)
        Stage4Log("FRAMETU tex=%p name=%08x %ux%u f%x nlev=%u size=%u px %02x %02x %02x %02x", (void*)this, nameHash_, w, h, fmt, nlevels_,
                  (unsigned)v.size(), v[0], v[1], v[2], v[3]);
    if (!glid_) glGenTextures(1, &glid_);
    glBindTexture(GL_TEXTURE_2D, glid_);
    unsigned lw = (Level < 32) ? (w >> Level) : 1; if (!lw) lw = 1;
    unsigned lh = (Level < 32) ? (h >> Level) : 1; if (!lh) lh = 1;
    if (FormatCompressed(fmt) && Level > 0 && (lw < 4 || lh < 4) && !g_tinyMipsOld)
    {

        ++g_tinyMipsSkipped;
    }
    else if (FormatCompressed(fmt))
    {
        GLenum gfmt = (fmt == D3DFMT_DXT1) ? GL_COMPRESSED_RGBA_S3TC_DXT1_EXT
                    : (fmt == D3DFMT_DXT3) ? GL_COMPRESSED_RGBA_S3TC_DXT3_EXT
                                           : GL_COMPRESSED_RGBA_S3TC_DXT5_EXT;
        if (g_mipColor && Level > 0)
        {

            static const unsigned short kCol[4] = { 0xF81F, 0x07FF, 0xFFE0, 0xFFFF };
            const unsigned short c = kCol[Level < 4 ? Level - 1 : 3];
            const size_t bs = (fmt == D3DFMT_DXT1) ? 8 : 16, nb = LevelBytes(lw, lh, fmt) / bs;
            unsigned char* b = v.data();
            for (size_t i = 0; i < nb && (i + 1) * bs <= v.size(); ++i, b += bs)
            {
                unsigned char* cb = b;
                if (bs == 16)
                {
                    if (fmt == D3DFMT_DXT5) { b[0] = 255; b[1] = 255; memset(b + 2, 0, 6); }
                    else memset(b, 0xFF, 8);
                    cb = b + 8;
                }
                cb[0] = (unsigned char)c; cb[1] = (unsigned char)(c >> 8); cb[2] = cb[0]; cb[3] = cb[1];
                memset(cb + 4, 0, 4);
            }
        }
        { const SceUInt64 tq = sceKernelGetProcessTimeWide();
        glCompressedTexImage2D(GL_TEXTURE_2D, (GLint)Level, gfmt, (GLsizei)lw, (GLsizei)lh,
                               0, (GLsizei)LevelBytes(lw, lh, fmt), v.data());
        g_r0TexGlUs += sceKernelGetProcessTimeWide() - tq; }

        { const SceUInt64 tq = sceKernelGetProcessTimeWide();
        if (!g_r0TexAsyncOld || Level == 0) sceGxmTransferFinish();
        g_r0TexFinUs += sceKernelGetProcessTimeWide() - tq; }
        R0TexErrCheck("dxt", lw, lh, fmt, Level);
    }
    else
    {
        R0Bytes rgba((size_t)lw * lh * 4);
        R0ToRgba(fmt, v.data(), (size_t)lw * lh, rgba.data());
        { const SceUInt64 tq = sceKernelGetProcessTimeWide();
        glTexImage2D(GL_TEXTURE_2D, (GLint)Level, GL_RGBA, (GLsizei)lw, (GLsizei)lh, 0,
                     GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
        g_r0TexGlUs += sceKernelGetProcessTimeWide() - tq; }
        R0TexErrCheck("rgba", lw, lh, fmt, Level);
    }

    if (g_texCpuBytes >= v.size()) g_texCpuBytes -= v.size();
    R0Bytes().swap(v);
    uploaded_ = true;
    dirty_ = true;
}

class R0VertexBuffer : public FakeD3DVertexBuffer
{
public:
    R0VertexBuffer(unsigned length) : FakeD3DVertexBuffer(length)
    {
        data_.resize(length);
        bits = data_.data();
        dirty_ = 1;
    }

    STDMETHOD(Lock)(UINT OffsetToLock, UINT SizeToLock, void** ppbData, DWORD Flags)
    {
        R0Mark("VBLock");
        {
            ++g_lk.vbLocks;
            if (Flags & D3DLOCK_DISCARD) ++g_lk.vbDisc;
            if (Flags & D3DLOCK_NOOVERWRITE) ++g_lk.vbNoOv;
            if (SizeToLock == 0) ++g_lk.vbWhole;
            if (lockFrame_ != g_frame || locks_ == 0) ++g_lk.vbFirst;
            const unsigned n = SizeToLock ? SizeToLock : (unsigned)data_.size() - (OffsetToLock < data_.size() ? OffsetToLock : 0);
            g_lk.vbBytes += n; if (n > g_lk.maxLock) g_lk.maxLock = n;
        }
        lockOff_ = OffsetToLock; lockSize_ = SizeToLock; lockFlags_ = Flags; lockFrame_ = g_frame; ++locks_;
        if (!ppbData || OffsetToLock > data_.size()) return 0;
        R0CALL("R0CALL VBLock vb=%p off=%u size=%u", (void*)this, OffsetToLock, (unsigned)data_.size());

        if (R0MtRec() && (mtRef_ || !front_.empty()))
        {
            if (front_.size() != data_.size()) front_ = data_;

            {
                const unsigned lo = OffsetToLock, hi0 = SizeToLock ? OffsetToLock + SizeToLock : (unsigned)front_.size();
                const unsigned hi = hi0 > front_.size() ? (unsigned)front_.size() : hi0;
                if (!mtNest_) { mtLo_ = lo; mtHi_ = hi; }
                else { if (lo < mtLo_) mtLo_ = lo; if (hi > mtHi_) mtHi_ = hi; }
                ++mtNest_;
            }
            mtLocked_ = 1;
            *ppbData = front_.data() + OffsetToLock;
            return 0;
        }
        mtLocked_ = 0; mtNest_ = 0;
        *ppbData = data_.data() + OffsetToLock;
        return 0;
    }

    STDMETHOD(Unlock)()
    {
        if (mtLocked_ && R0MtRec() && mtLo_ < front_.size())
        {
            if (mtNest_ > 1) { --mtNest_; ++unlocks_; return 0; }
            mtNest_ = 0;
            const unsigned n = mtHi_ > mtLo_ ? mtHi_ - mtLo_ : 0;
            mtLocked_ = 0;
            if (n) R0MtRecBuf(1, this, mtLo_, n, front_.data() + mtLo_);
            ++unlocks_;
            return 0;
        }
        mtLocked_ = 0; mtNest_ = 0;
        ++dirty_; ++unlocks_; return 0;
    }

    STDMETHOD_(ULONG, Release)()
    {
        if (refCount == 1)
        {
            if (R0MtRec()) R0MtDrain();
            ++g_lk.releases;
            --g_liveVB;
            bits = 0; R0Bytes().swap(data_); R0Bytes().swap(front_);

            if (glbuf_) { if (!g_r0NoFree) glDeleteBuffers(1, &glbuf_); glbuf_ = 0; }
            for (size_t i = 0; i < slices_.size(); ++i)
                if (!g_r0NoFree) glDeleteBuffers(1, &slices_[i].buf);
            slices_.clear();
        }
        return FakeD3DVertexBuffer::Release();
    }

    R0Bytes data_;
    R0Bytes front_;
    unsigned char mtRef_ = 0, mtLocked_ = 0;
    unsigned mtLo_ = 0, mtHi_ = 0, mtNest_ = 0;
    unsigned dirty_;
    unsigned lockOff_ = 0, lockSize_ = 0, lockFlags_ = 0, lockFrame_ = 0, locks_ = 0, unlocks_ = 0, upHash_ = 0;

    GLuint glbuf_ = 0;
    unsigned glver_ = ~0u;
    unsigned uploads_ = 0;

    struct Slice { size_t start, len; GLuint buf; unsigned ver; };
    std::vector<Slice, R0Alloc<Slice> > slices_;
};

class R0IndexBuffer : public FakeD3DIndexBuffer
{
public:
    R0IndexBuffer(unsigned length, D3DFORMAT format) : FakeD3DIndexBuffer(length)
    {
        data_.resize(length);
        bits = data_.data();
        fmt_ = format;
        dirty_ = 1;
    }

    STDMETHOD(Lock)(UINT OffsetToLock, UINT SizeToLock, void** ppbData, DWORD Flags)
    {
        R0Mark("IBLock");
        {
            ++g_lk.ibLocks;
            if (SizeToLock == 0) ++g_lk.ibWhole;
            g_lk.ibBytes += SizeToLock ? SizeToLock : (unsigned)data_.size();
        }
        lockOff_ = OffsetToLock; lockSize_ = SizeToLock; lockFlags_ = Flags; lockFrame_ = g_frame; ++locks_;
        if (!ppbData || OffsetToLock > data_.size()) return 0;
        R0CALL("R0CALL IBLock ib=%p off=%u size=%u", (void*)this, OffsetToLock, (unsigned)data_.size());
        if (R0MtRec() && (mtRef_ || !front_.empty()))
        {
            if (front_.size() != data_.size()) front_ = data_;

            {
                const unsigned lo = OffsetToLock, hi0 = SizeToLock ? OffsetToLock + SizeToLock : (unsigned)front_.size();
                const unsigned hi = hi0 > front_.size() ? (unsigned)front_.size() : hi0;
                if (!mtNest_) { mtLo_ = lo; mtHi_ = hi; }
                else { if (lo < mtLo_) mtLo_ = lo; if (hi > mtHi_) mtHi_ = hi; }
                ++mtNest_;
            }
            mtLocked_ = 1;
            *ppbData = front_.data() + OffsetToLock;
            return 0;
        }
        mtLocked_ = 0; mtNest_ = 0;
        *ppbData = data_.data() + OffsetToLock;
        return 0;
    }

    STDMETHOD(Unlock)()
    {
        if (mtLocked_ && R0MtRec() && mtLo_ < front_.size())
        {
            if (mtNest_ > 1) { --mtNest_; ++unlocks_; return 0; }
            mtNest_ = 0;
            const unsigned n = mtHi_ > mtLo_ ? mtHi_ - mtLo_ : 0;
            mtLocked_ = 0;
            if (n) R0MtRecBuf(0, this, mtLo_, n, front_.data() + mtLo_);
            ++unlocks_;
            return 0;
        }
        mtLocked_ = 0; mtNest_ = 0;
        ++dirty_; ++unlocks_; return 0;
    }

    STDMETHOD_(ULONG, Release)()
    {
        if (refCount == 1) { if (R0MtRec()) R0MtDrain(); ++g_lk.releases; --g_liveIB; bits = 0; R0Bytes().swap(data_); R0Bytes().swap(front_); }
        return FakeD3DIndexBuffer::Release();
    }

    R0Bytes data_;
    R0Bytes front_;
    unsigned char mtRef_ = 0, mtLocked_ = 0;
    unsigned mtLo_ = 0, mtHi_ = 0, mtNest_ = 0;
    D3DFORMAT fmt_;
    unsigned dirty_;
    unsigned lockOff_ = 0, lockSize_ = 0, lockFlags_ = 0, lockFrame_ = 0, locks_ = 0, unlocks_ = 0, upHash_ = 0;
    GLuint glbuf_ = 0;
    unsigned glver_ = ~0u;
    unsigned uploads_ = 0;
};

struct R0ElemAttr { unsigned off; unsigned short type; unsigned char n, cnt, norm; };
struct R0ElemEnt { unsigned decl, vh, inUse, sig; int elem[16], vtype[16]; int na; R0ElemAttr at[16]; };
class R0Decl : public FakeD3DVertexDeclaration
{
public:
    unsigned id_ = NextId();
    static unsigned NextId() { static unsigned s_n = 0; return ++s_n; }
    R0Decl(const D3DVERTEXELEMENT9* e)
    {
        hasNormal_ = false;
        hasSkin_ = false;
        hasPosT_ = false;
        for (int i = 0; i < 16; ++i)
        {
            if (e[i].Stream == 0xFF || e[i].Type == D3DDECLTYPE_UNUSED) break;
            elems.push_back(e[i]);
            if (e[i].Usage == D3DDECLUSAGE_NORMAL) hasNormal_ = true;
            if (e[i].Usage == D3DDECLUSAGE_BLENDWEIGHT ||
                e[i].Usage == D3DDECLUSAGE_BLENDINDICES) hasSkin_ = true;
            if (e[i].Usage == D3DDECLUSAGE_POSITIONT) hasPosT_ = true;
        }

        static unsigned s_declLogs = 0;
        if (hasSkin_ && s_declLogs < 40)
        {
            ++s_declLogs;
            char buf[400]; int o = 0;
            for (size_t i = 0; i < elems.size() && o < 360; ++i)
                o += snprintf(buf + o, sizeof(buf) - o, " s%u@%u u%u.%u t%u", elems[i].Stream, elems[i].Offset,
                              elems[i].Usage, elems[i].UsageIndex, elems[i].Type);
            Stage4Log("R0DECL %p n=%u%s", (void*)this, (unsigned)elems.size(), buf);
        }
    }

    STDMETHOD(GetDeclaration)(D3DVERTEXELEMENT9* pElement, UINT* pNumElements)
    {
        if (pNumElements) *pNumElements = (UINT)elems.size();
        if (pElement)
            for (size_t i = 0; i < elems.size(); ++i) pElement[i] = elems[i];
        return 0;
    }

    STDMETHOD_(ULONG, Release)()
    {
        if (refCount == 1 && R0MtRec()) R0MtDrain();
        return FakeD3DVertexDeclaration::Release();
    }

    std::vector<D3DVERTEXELEMENT9, R0Alloc<D3DVERTEXELEMENT9> > elems;
    bool hasNormal_, hasSkin_, hasPosT_;
};

static unsigned g_holdDraws = 0;
static unsigned g_draws = 0, g_tris = 0, g_skippedSkin = 0, g_skipped2d = 0,
                g_skippedNoDecl = 0, g_skippedNoBuf = 0, g_cacheAdds = 0;
static unsigned g_skipPrim[8] = {0};
static float g_fogCol[4] = {0, 0, 0, 1};

static unsigned R0ShaderLen(const DWORD* f)
{

    unsigned i = 1;
    for (; i < 65536; ++i)
    {
        const DWORD t = f[i];
        if (t == 0x0000FFFFu) return i + 1;
        if ((t & 0xFFFFu) == 0xFFFEu) i += (t >> 16) & 0x7FFFu;
    }
    return 0;
}
static unsigned R0Fnv(const unsigned char* d, size_t n)
{
    unsigned h = 2166136261u;
    for (size_t i = 0; i < n; ++i) { h ^= d[i]; h *= 16777619u; }
    return h;
}
static void R0ForgetShader(const void* p);
template <class I>
class R0Shader : public I
{
public:
    explicit R0Shader(const DWORD* f) : ref_(1)
    {
        const unsigned n = f ? R0ShaderLen(f) : 0;
        code.assign(f, f + n);
        hash = n ? R0Fnv((const unsigned char*)f, (size_t)n * 4) : 0;
    }
    STDMETHOD(QueryInterface)(REFIID, void** pp) { if (pp) *pp = this; ++ref_; return 0; }
    STDMETHOD_(ULONG, AddRef)() { return ++ref_; }
    STDMETHOD_(ULONG, Release)() { const ULONG r = --ref_; if (!r) { if (R0MtRec()) R0MtDrain(); R0ForgetShader(this); delete this; } return r; }
    STDMETHOD(GetDevice)(IDirect3DDevice9** pp) { if (pp) *pp = 0; return 0; }
    STDMETHOD(GetFunction)(void* p, UINT* sz)
    {
        if (sz) *sz = (UINT)(code.size() * 4);
        if (p && !code.empty()) memcpy(p, code.data(), code.size() * 4);
        return 0;
    }
    std::vector<DWORD, R0Alloc<DWORD> > code;
    unsigned hash;
    int scanned = 0;
    R0Sm1VsInfo scan;
private:
    ULONG ref_;
};
typedef R0Shader<IDirect3DVertexShader9> R0VShader;
typedef R0Shader<IDirect3DPixelShader9> R0PShader;

struct R0CacheEntry
{
    GLuint vbo, ibo;
    unsigned icount;

    unsigned vbdirty, ibdirty;
};

static std::map<unsigned long long, R0CacheEntry, std::less<unsigned long long>,
                R0Alloc<std::pair<const unsigned long long, R0CacheEntry> > > g_cache;

static float g_lastVcol[4] = {0, 0, 0, 0};
static unsigned g_lastNv = 0;

static int g_lightsThisDraw = 0;

static void R0NoteShader(R0VShader* v, R0PShader* p);
extern "C" void R0PadTick(unsigned frame);

static void R0BindTarget(IDirect3DSurface9* pSurf);
static void R0BindTargetTex(R0Texture* t);
static void R0StretchTex(R0Texture* s, const RECT* sr, R0Texture* d, const RECT* dr);
static R0Texture* R0SurfTexFind(IDirect3DSurface9* s);

static int g_rtVpOld = 0;
extern "C" void R0SetRtVpOld(int v) { g_rtVpOld = v; }
static IDirect3DSurface9* R0FrontTarget(void);
static void R0InitRT();
static void R0PresentWorld();

extern "C" void R0SysMemLog(const char* tag)
{
    struct mallinfo mi = mallinfo();
    SceKernelFreeMemorySizeInfo fm; memset(&fm, 0, sizeof(fm)); fm.size = sizeof(fm);
    const int rc = sceKernelGetFreeMemorySize(&fm);
    Stage4Log("R0SYSMEM %s frame=%u newlib used=%uKB arena=%uKB | sysfree rc=0x%08X size=%d user=%d (0x%08X) cdram=%d (0x%08X) phycont=%d (0x%08X)", tag, g_frame,
              (unsigned)(mi.uordblks >> 10), (unsigned)(mi.arena >> 10), (unsigned)rc, fm.size, fm.size_user, (unsigned)fm.size_user,
              fm.size_cdram, (unsigned)fm.size_cdram, fm.size_phycont, (unsigned)fm.size_phycont);
}

extern "C" void R0MemLogTag(const char* tag)
{
    Stage4Log("R0VMEM %s frame=%u freeKB vram=%u ram=%u phycont=%u budget=%u", tag, g_frame,
              (unsigned)(vglMemFree(VGL_MEM_VRAM) >> 10), (unsigned)(vglMemFree(VGL_MEM_RAM) >> 10),
              (unsigned)(vglMemFree(VGL_MEM_PHYCONT) >> 10), (unsigned)(vglMemFree(VGL_MEM_BUDGET) >> 10));
    R0SysMemLog(tag);
}
static void R0AfterSwapRT();
static void R0Stretch(IDirect3DSurface9* pSrc, const RECT* sr, IDirect3DSurface9* pDst, const RECT* dr);
static int g_stretchLog = 0;
extern "C" { extern int g_r0BlurDbg; }
extern "C" void R0SetStretchLog(int v) { g_stretchLog = v; }

static void R0XProgsForgetVersions(void);
class R0Device : public FakeD3DDevice
{
public:
    R0Device()
    {
        regAny_ = 1;
        for (int i = 0; i < 8; ++i) preVer_[i] = 1;
        R0XProgsForgetVersions();
        memset(regs_, 0, sizeof(regs_));
        g_c16writes = 0;
        memset(haveLight_, 0, sizeof(haveLight_));
        memset(lightOn_, 0, sizeof(lightOn_));
        SetDefaultStates();
        memset(pregs_, 0, sizeof(pregs_));
        memset(texs_, 0, sizeof(texs_));
        curTex_ = 0; curVB_ = 0; curIB_ = 0; curDecl_ = 0;
        vbOffset_ = vbStride_ = 0;
        worldFromRegs_ = false;
        haveView_ = haveProj_ = false;
        for (int i = 0; i < 16; ++i) world_[i] = (i % 5) == 0 ? 1.0f : 0.0f;
    }

    void SetDefaultStates()
    {
        memset(rstates_, 0, sizeof(rstates_));
        memset(tstates_, 0, sizeof(tstates_));
        memset(sstates_, 0, sizeof(sstates_));
        rstates_[D3DRS_ZENABLE] = D3DZB_TRUE;
        rstates_[D3DRS_ZWRITEENABLE] = TRUE;
        rstates_[D3DRS_CULLMODE] = D3DCULL_CCW;
        rstates_[D3DRS_ZFUNC] = D3DCMP_LESSEQUAL;
        rstates_[D3DRS_ALPHABLENDENABLE] = FALSE;
        rstates_[D3DRS_SRCBLEND] = D3DBLEND_SRCALPHA;
        rstates_[D3DRS_DESTBLEND] = D3DBLEND_INVSRCALPHA;
        rstates_[D3DRS_ALPHATESTENABLE] = FALSE;
        rstates_[D3DRS_ALPHAFUNC] = D3DCMP_ALWAYS;
        rstates_[D3DRS_FOGENABLE] = FALSE;
        rstates_[D3DRS_COLORWRITEENABLE] = 0xF;
        rstates_[D3DRS_BLENDOP] = D3DBLENDOP_ADD;
        rstates_[D3DRS_STENCILENABLE] = FALSE;
        rstates_[D3DRS_STENCILFUNC] = rstates_[D3DRS_CCW_STENCILFUNC] = D3DCMP_ALWAYS;
        rstates_[D3DRS_STENCILFAIL] = rstates_[D3DRS_STENCILZFAIL] = rstates_[D3DRS_STENCILPASS] = D3DSTENCILOP_KEEP;
        rstates_[D3DRS_CCW_STENCILFAIL] = rstates_[D3DRS_CCW_STENCILZFAIL] = rstates_[D3DRS_CCW_STENCILPASS] = D3DSTENCILOP_KEEP;
        rstates_[D3DRS_STENCILMASK] = rstates_[D3DRS_STENCILWRITEMASK] = 0xFFFFFFFF;
        rstates_[D3DRS_ALPHAFUNC] = D3DCMP_ALWAYS;
        tstates_[0][D3DTSS_COLOROP] = D3DTOP_MODULATE;
        tstates_[0][D3DTSS_COLORARG1] = D3DTA_TEXTURE;
        tstates_[0][D3DTSS_COLORARG2] = D3DTA_DIFFUSE;
        for (int i = 1; i < 8; ++i) tstates_[i][D3DTSS_COLOROP] = D3DTOP_DISABLE;
    }

    STDMETHOD(Reset)(D3DPRESENT_PARAMETERS*)
    {
        Stage4Log("R0RESET device Reset: D3D default states%s (ZENABLE was %u)", g_r0ResetOld ? " NOT restored (/r0resetold)" : " restored",
                  (unsigned)rstates_[D3DRS_ZENABLE]);
        if (!g_r0ResetOld) SetDefaultStates();
        return 0;
    }

    STDMETHOD(CreateTexture)(UINT Width, UINT Height, UINT Levels, DWORD Usage, D3DFORMAT Format,
                             D3DPOOL, IDirect3DTexture9** ppTexture, HANDLE*)
    {
        R0CALL("R0CALL CreateTexture %ux%u levels=%u fmt=%08x", Width, Height, Levels, (unsigned)Format);
        if (ppTexture)
        {
            ++g_lk.texCreates;
            R0Texture* t = new R0Texture(Width, Height, (unsigned)Format, Levels);
            if ((g_rtOn || g_rtLazy) && (Usage & D3DUSAGE_RENDERTARGET)) t->rt_ = true;
            *ppTexture = t;
        }
        return 0;
    }

    STDMETHOD(CreateCubeTexture)(UINT EdgeLength, UINT Levels, DWORD, D3DFORMAT Format, D3DPOOL,
                                 IDirect3DCubeTexture9** ppCubeTexture, HANDLE*)
    {
        if (ppCubeTexture) *ppCubeTexture = new R0CubeTexture(EdgeLength, Levels, (unsigned)Format);
        return 0;
    }
    STDMETHOD(CreateVolumeTexture)(UINT Width, UINT Height, UINT Depth, UINT Levels, DWORD, D3DFORMAT Format, D3DPOOL,
                                   IDirect3DVolumeTexture9** ppVolumeTexture, HANDLE*)
    {
        if (ppVolumeTexture) *ppVolumeTexture = new R0VolumeTexture(Width, Height, Depth, Levels, (unsigned)Format);
        return 0;
    }

    STDMETHOD(CreateVertexBuffer)(UINT Length, DWORD, DWORD, D3DPOOL,
                                  IDirect3DVertexBuffer9** ppVB, HANDLE*)
    {
        R0CALL("R0CALL CreateVertexBuffer %u", Length);
        ++g_lk.bufCreates;
        if (ppVB) { *ppVB = new R0VertexBuffer(Length); ++g_liveVB; }
        return 0;
    }

    STDMETHOD(CreateIndexBuffer)(UINT Length, DWORD, D3DFORMAT Format, D3DPOOL,
                                 IDirect3DIndexBuffer9** ppIB, HANDLE*)
    {
        R0CALL("R0CALL CreateIndexBuffer %u fmt=%08x", Length, (unsigned)Format);
        ++g_lk.bufCreates;
        if (ppIB) { *ppIB = new R0IndexBuffer(Length, Format); ++g_liveIB; }
        return 0;
    }

    STDMETHOD(CreateVertexDeclaration)(CONST D3DVERTEXELEMENT9* pElements,
                                       IDirect3DVertexDeclaration9** ppDecl)
    {
        R0CALL("R0CALL CreateVertexDeclaration");
        if (ppDecl) *ppDecl = new R0Decl(pElements);
        return 0;
    }

    STDMETHOD(BeginScene)() { return 0; }
    STDMETHOD(EndScene)() { return 0; }

    STDMETHOD(Clear)(DWORD nRect, CONST D3DRECT* pRects, DWORD Flags, D3DCOLOR Color, float Z, DWORD)
    {
        R0Mark("Clear");
        if (g_drawTraceFrom && g_frame >= g_drawTraceFrom && g_frame < g_drawTraceFrom + 8)
            Stage4Log("FRAMECLEAR f=%u after=%u n=%lu flags=%lx col=%08lx z=%.3f r0=%ld,%ld,%ld,%ld", g_frame, g_draws, (unsigned long)nRect,
                      (unsigned long)Flags, (unsigned long)Color, Z, pRects ? (long)pRects[0].x1 : -1L, pRects ? (long)pRects[0].y1 : -1L,
                      pRects ? (long)pRects[0].x2 : -1L, pRects ? (long)pRects[0].y2 : -1L);
        if (!g_glInit) return 0;
        R0GlForeign();
        unsigned char rgba[4];
        if (g_r0Cost) Color = 0;
        rgba[0] = (unsigned char)(Color & 0xFF);
        rgba[1] = (unsigned char)((Color >> 8) & 0xFF);
        rgba[2] = (unsigned char)((Color >> 16) & 0xFF);
        rgba[3] = (unsigned char)((Color >> 24) & 0xFF);
        GLbitfield bits = 0;
        if (Flags & D3DCLEAR_TARGET) bits |= GL_COLOR_BUFFER_BIT;
        if (Flags & D3DCLEAR_ZBUFFER) bits |= GL_DEPTH_BUFFER_BIT;
        if (Flags & D3DCLEAR_STENCIL) bits |= GL_STENCIL_BUFFER_BIT;
        if (Flags & D3DCLEAR_TARGET) glClearColor(rgba[0] / 255.0f, rgba[1] / 255.0f, rgba[2] / 255.0f, g_skyReady ? 0.0f : 1.0f);

        if ((Flags & D3DCLEAR_TARGET) && !g_r0HaloOld && g_curFbo && (g_curFbo == g_flareIntFbo[0] || g_curFbo == g_flareIntFbo[1])) glClearColor(rgba[0] / 255.0f, rgba[1] / 255.0f, rgba[2] / 255.0f, rgba[3] / 255.0f);

        if ((Flags & D3DCLEAR_TARGET) && g_r0SunClear && g_sunFbo && g_curFbo == g_sunFbo) glClearColor(rgba[0] / 255.0f, rgba[1] / 255.0f, rgba[2] / 255.0f, rgba[3] / 255.0f);
        glClearDepthf(Z);

        if (R0LazyClear(nRect, bits, rgba, Z)) return 0;
        if (bits & GL_DEPTH_BUFFER_BIT) glDepthMask(GL_TRUE);
        if (bits & GL_COLOR_BUFFER_BIT) glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        if (bits & GL_STENCIL_BUFFER_BIT) glStencilMask(0xFF);
        glClear(bits);
        return 0;
    }

    STDMETHOD(GetRenderTarget)(DWORD, IDirect3DSurface9** ppRenderTarget)
    {
        if (ppRenderTarget) *ppRenderTarget = R0FrontTarget();
        return 0;
    }
    STDMETHOD(GetBackBuffer)(UINT, UINT, D3DBACKBUFFER_TYPE, IDirect3DSurface9** ppBackBuffer)
    {
        if (ppBackBuffer) *ppBackBuffer = new R0BackbufferSurface;
        return 0;
    }
    STDMETHOD(SetRenderTarget)(DWORD idx, IDirect3DSurface9* pSurf)
    {
        R0Mark("SetRenderTarget");
        if (idx == 0) g_frontRt = R0SurfTexFind(pSurf);
        if (idx == 0 && !g_rtOn && g_glInit && R0SurfTexFind(pSurf)) R0LazyRT();
        if (idx == 0 && g_rtOn && g_glInit) R0BindTarget(pSurf);
        return 0;
    }
    STDMETHOD(SetDepthStencilSurface)(IDirect3DSurface9*) { return 0; }
    STDMETHOD(StretchRect)(IDirect3DSurface9* pSrc, CONST RECT* pSrcRect, IDirect3DSurface9* pDst,
                           CONST RECT* pDstRect, D3DTEXTUREFILTERTYPE)
    {
        R0Mark("StretchRect");

        if (!g_rtOn && g_glInit && !R0SurfTexFind(pSrc) && R0SurfTexFind(pDst)) R0LazyRT();
        if (g_rtOn && g_glInit) R0Stretch(pSrc, pSrcRect, pDst, pDstRect);
        return 0;
    }

    STDMETHOD(Present)(CONST RECT*, CONST RECT*, HWND, CONST RGNDATA*)
    {
        R0Mark("Present");
        if (g_zdiag) R0ZDiagPresent(rstates_, g_frame + 1);
        PresentFrame();
        return 0;
    }

    STDMETHOD(SetTransform)(D3DTRANSFORMSTATETYPE State, CONST D3DMATRIX* pMatrix)
    {
        R0Mark("SetTransform");
        if (!pMatrix) return 0;
        if (State == D3DTS_WORLD)
        {
            for (int r = 0; r < 4; ++r)
                for (int c = 0; c < 4; ++c)
                    world_[r * 4 + c] = pMatrix->m[r][c];

        }
        else if (State == D3DTS_VIEW) { view_ = *pMatrix; haveView_ = true; }
        else if (State == D3DTS_PROJECTION) { proj_ = *pMatrix; haveProj_ = true; }
        return 0;
    }

    STDMETHOD(GetTransform)(D3DTRANSFORMSTATETYPE State, D3DMATRIX* pMatrix)
    {
        if (!pMatrix) return 0;
        memset(pMatrix, 0, sizeof(*pMatrix));
        if (State == D3DTS_WORLD)
            for (int r = 0; r < 4; ++r)
                for (int c = 0; c < 4; ++c)
                    pMatrix->m[r][c] = world_[r * 4 + c];
        else if (State == D3DTS_VIEW) *pMatrix = view_;
        else if (State == D3DTS_PROJECTION) *pMatrix = proj_;
        return 0;
    }

    STDMETHOD(SetVertexShaderConstantF)(UINT StartRegister, CONST float* pData, UINT Vector4fCount)
    {
        R0Mark("SetVertexShaderConstantF");

        if (g_r0BoneChk)
            for (UINT i = 0; i < Vector4fCount && StartRegister + i < 96; ++i) { g_r0RegFrame[StartRegister + i] = g_frame + 1; g_r0RegDraw[StartRegister + i] = g_draws; }
        if (g_r0BoneChk && pData)
        {
            static unsigned s_boneLogs = 0;
            for (UINT i = 0; i < Vector4fCount && s_boneLogs < 200; ++i)
                for (int k = 0; k < 4; ++k)
                {
                    const float f = pData[i * 4 + k];
                    if (!(f == f) || f > 1.0e5f || f < -1.0e5f)
                    {
                        ++s_boneLogs;
                        Stage4Log("R0BONE frame=%u c%u.%d=%g start=%u n=%u vs=%08x row=%g,%g,%g,%g", g_frame, StartRegister + i, k, f,
                                  StartRegister, Vector4fCount, curVS_ ? curVS_->hash : 0u,
                                  pData[i * 4], pData[i * 4 + 1], pData[i * 4 + 2], pData[i * 4 + 3]);
                        break;
                    }
                }
        }
        if (StartRegister <= 24 && StartRegister + Vector4fCount > 19)
            g_lightsThisDraw = 1;

        if (StartRegister <= 18 && StartRegister + Vector4fCount > 18)
        {
            ++g_c16writes;
            if (g_c16writes <= 3)
            {
                const unsigned r16 = (StartRegister <= 16) ? (16 - StartRegister) : 0;
                const unsigned r17 = (StartRegister <= 17) ? (17 - StartRegister) : 0;
                const unsigned r18 = (StartRegister <= 18) ? (18 - StartRegister) : 0;
                Stage4Log("R0C16 write#%u start=%u n=%u c16=%.2f,%.2f,%.2f,%.2f c17=%.2f,%.2f,%.2f,%.2f c18=%.2f,%.2f,%.2f,%.2f",
                          g_c16writes, StartRegister, Vector4fCount,
                          pData[r16 * 4], pData[r16 * 4 + 1], pData[r16 * 4 + 2], pData[r16 * 4 + 3],
                          pData[r17 * 4], pData[r17 * 4 + 1], pData[r17 * 4 + 2], pData[r17 * 4 + 3],
                          pData[r18 * 4], pData[r18 * 4 + 1], pData[r18 * 4 + 2], pData[r18 * 4 + 3]);
            }
        }
        if (StartRegister <= 16 && StartRegister + Vector4fCount > 18)
            worldFromRegs_ = true;
        for (UINT i = 0; i < Vector4fCount && StartRegister + i < 96; ++i)
        {

            if (g_r0CmpOld ? memcmp(regs_[StartRegister + i], pData + i * 4, 16) != 0 : !R0Same16(regs_[StartRegister + i], pData + i * 4))
            {
                memcpy(regs_[StartRegister + i], pData + i * 4, 16);
                ++regAny_;
            }
            regStamp_[StartRegister + i] = g_draws + 1;
        }
        return 0;
    }

    STDMETHOD(SetLight)(DWORD Index, CONST D3DLIGHT9* pLight)
    {
        R0Mark("SetLight");
        if (Index < 8 && pLight) { lights_[Index] = *pLight; haveLight_[Index] = 1; }
        return 0;
    }
    STDMETHOD(LightEnable)(DWORD Index, BOOL Enable)
    {
        R0Mark("LightEnable");
        if (Index < 8) lightOn_[Index] = Enable ? 1 : 0;
        return 0;
    }

    STDMETHOD(SetRenderState)(D3DRENDERSTATETYPE State, DWORD Value)
    {
        R0Mark("SetRenderState");
        if ((unsigned)State < 256) rstates_[State] = Value;
        return 0;
    }
    STDMETHOD(GetRenderState)(D3DRENDERSTATETYPE State, DWORD* pValue)
    {
        if (pValue) *pValue = ((unsigned)State < 256) ? rstates_[State] : 0;
        return 0;
    }
    STDMETHOD(SetTextureStageState)(DWORD Stage, D3DTEXTURESTAGESTATETYPE Type, DWORD Value)
    {
        R0Mark("SetTextureStageState");
        if (Stage < 8 && (unsigned)Type < 32) tstates_[Stage][Type] = Value;
        return 0;
    }
    STDMETHOD(GetTextureStageState)(DWORD Stage, D3DTEXTURESTAGESTATETYPE Type, DWORD* pValue)
    {
        if (pValue) *pValue = (Stage < 8 && (unsigned)Type < 32) ? tstates_[Stage][Type] : 0;
        return 0;
    }
    STDMETHOD(SetSamplerState)(DWORD Sampler, D3DSAMPLERSTATETYPE Type, DWORD Value)
    {
        R0Mark("SetSamplerState");
        if (Sampler < 8 && (unsigned)Type < 16) sstates_[Sampler][Type] = Value;
        return 0;
    }
    STDMETHOD(GetSamplerState)(DWORD Sampler, D3DSAMPLERSTATETYPE Type, DWORD* pValue)
    {
        if (pValue) *pValue = (Sampler < 8 && (unsigned)Type < 16) ? sstates_[Sampler][Type] : 0;
        return 0;
    }

    STDMETHOD(SetTexture)(DWORD Stage, IDirect3DBaseTexture9* pTexture)
    {
        R0Mark("SetTexture");
        if (Stage == 0) curTex_ = (R0Texture*)pTexture;
        if (Stage < 4) texs_[Stage] = (R0Texture*)pTexture;
        return 0;
    }

    STDMETHOD(GetTexture)(DWORD Stage, IDirect3DBaseTexture9** ppTexture)
    {
        if (!ppTexture) return 0;
        IDirect3DBaseTexture9* t = (Stage < 4) ? (IDirect3DBaseTexture9*)texs_[Stage] : 0;
        if (t && !R0TexAlive(t)) t = 0;
        if (t) t->AddRef();
        *ppTexture = t;
        return 0;
    }

    STDMETHOD(SetStreamSource)(UINT Stream, IDirect3DVertexBuffer9* pStreamData,
                               UINT OffsetInBytes, UINT Stride)
    {
        R0Mark("SetStreamSource");
        if (Stream == 0)
        {
            curVB_ = (R0VertexBuffer*)pStreamData;
            vbOffset_ = OffsetInBytes;
            vbStride_ = Stride;
        }
        return 0;
    }
    STDMETHOD(SetIndices)(IDirect3DIndexBuffer9* pIndexData)
    {
        R0Mark("SetIndices");
        curIB_ = (R0IndexBuffer*)pIndexData;
        return 0;
    }
    STDMETHOD(SetVertexDeclaration)(IDirect3DVertexDeclaration9* pDecl)
    {
        R0Mark("SetVertexDeclaration");
        curDecl_ = (R0Decl*)pDecl;
        return 0;
    }
    STDMETHOD(SetVertexShader)(IDirect3DVertexShader9* p) { R0Mark("SetVertexShader"); curVS_ = (R0VShader*)p; return 0; }
    STDMETHOD(SetPixelShader)(IDirect3DPixelShader9* p) { R0Mark("SetPixelShader"); curPS_ = (R0PShader*)p; return 0; }

    STDMETHOD(CreateQuery)(D3DQUERYTYPE Type, IDirect3DQuery9** pp)
    {
        if (pp) *pp = 0;
        return Type == D3DQUERYTYPE_OCCLUSION ? D3DERR_NOTAVAILABLE : 0;
    }
    STDMETHOD(CreateVertexShader)(CONST DWORD* f, IDirect3DVertexShader9** pp)
    { R0VShader* s = new R0VShader((const DWORD*)f); R0NoteShader(s, 0); if (pp) *pp = s; return 0; }
    STDMETHOD(CreatePixelShader)(CONST DWORD* f, IDirect3DPixelShader9** pp)
    { R0PShader* s = new R0PShader((const DWORD*)f); R0NoteShader(0, s); if (pp) *pp = s; return 0; }

    STDMETHOD(SetPixelShaderConstantF)(UINT StartRegister, CONST float* pData, UINT Vector4fCount)
    {
        for (UINT i = 0; i < Vector4fCount && StartRegister + i < 8; ++i)
        {
            if (!R0Same16(pregs_[StartRegister + i], pData + i * 4))
            {
                memcpy(pregs_[StartRegister + i], pData + i * 4, 16);
                ++preVer_[StartRegister + i];
            }
        }
        return 0;
    }
    R0VShader* curVS_ = 0;
    R0PShader* curPS_ = 0;

    STDMETHOD(SetViewport)(CONST D3DVIEWPORT9* pViewport)
    {
        R0Mark("SetViewport");
        if (pViewport) { g_lastVp = *pViewport; g_haveVp = 1; }
        if (pViewport && g_glInit)
        {

            { float zn = pViewport->MinZ, zf = pViewport->MaxZ;
              if (!(zn >= 0.0f && zf <= 1.0f && zn < zf)) { zn = 0.0f; zf = 1.0f; }
              if (zn != g_vpZn || zf != g_vpZf) { glDepthRangef(zn, zf); g_vpZn = zn; g_vpZf = zf; } }
            if (g_vpScale != 1.0f)
            {
                const float k = g_vpScale;
                const int x0 = (int)(pViewport->X * k + 0.5f), x1 = (int)((pViewport->X + pViewport->Width) * k + 0.5f);
                const int y0 = (int)(pViewport->Y * k + 0.5f), y1 = (int)((pViewport->Y + pViewport->Height) * k + 0.5f);
                glViewport(x0, g_rtH - y1, x1 - x0, y1 - y0);
            }
            else
            glViewport((GLint)pViewport->X, (GLint)(g_rtH - (int)pViewport->Y - (int)pViewport->Height),
                       (GLsizei)pViewport->Width, (GLsizei)pViewport->Height);
        }
        return 0;
    }

    STDMETHOD(DrawIndexedPrimitive)(D3DPRIMITIVETYPE Type, INT BaseVertexIndex, UINT MinVertexIndex,
                                    UINT NumVertices, UINT startIndex, UINT primCount)
    {
        R0Mark("DrawIndexedPrimitive");
        DrawIndexed(Type, BaseVertexIndex, MinVertexIndex, NumVertices, startIndex, primCount);
        if (!R0OnWorker()) R0BonePrevClear();
        return 0;
    }
    STDMETHOD(DrawPrimitive)(D3DPRIMITIVETYPE Type, UINT StartVertex, UINT PrimitiveCount)
    {
        R0Mark("DrawPrimitive");
        ++g_draws; ++g_holdDraws;
        if (Type != D3DPT_TRIANGLELIST && Type != D3DPT_TRIANGLESTRIP)
        {
            if (g_drawTraceFrom && g_frame >= g_drawTraceFrom && g_frame < g_drawTraceFrom + 8)
                Stage4Log("FRAMESKIPPRIM f=%u n=%u type=%d prims=%u", g_frame, g_draws, (int)Type, PrimitiveCount);
            ++g_skipPrim[Type & 7];
            return 0;
        }
        DrawArray(Type, StartVertex, PrimitiveCount);
        return 0;
    }

    void SetRTTex(DWORD idx, R0Texture* t) { R0Mark("SetRenderTarget"); if (idx == 0 && !g_rtOn && g_glInit && t) R0LazyRT(); if (idx == 0 && g_rtOn && g_glInit) R0BindTargetTex(t); }
    void StretchTex(R0Texture* s, const RECT* sr, R0Texture* d, const RECT* dr)
    {
        R0Mark("StretchRect");
        if (!g_rtOn && g_glInit && !s && d) R0LazyRT();
        if (g_rtOn && g_glInit) R0StretchTex(s, sr, d, dr);
    }
    void DrawIndexed(D3DPRIMITIVETYPE Type, int baseVertex, unsigned minVertex,
                     unsigned numVertices, unsigned startIndex, unsigned primCount);
    void DrawArray(D3DPRIMITIVETYPE Type, unsigned startVertex, unsigned primCount);

    bool DrawPosT(D3DPRIMITIVETYPE Type, bool indexed, int baseVertex, unsigned numVertices,
                  unsigned startIndex, unsigned startVertex, unsigned primCount);
    bool XlateDraw(D3DPRIMITIVETYPE Type, bool indexed, int baseVertex, unsigned startIndex,
                   unsigned startVertex, unsigned primCount, unsigned vertexEnd);
    bool DecodeVertices(unsigned baseVertex, unsigned numVertices, R0Floats& out,
                        const char** why);
    void PresentFrame();

    DWORD rstates_[256];
    DWORD tstates_[8][32];
    DWORD sstates_[8][16];
    float regs_[96][4];

    unsigned regAny_;
    unsigned regStamp_[96] = {};
    float pregs_[8][4];
    unsigned preVer_[8];
    R0Texture* texs_[4];
    unsigned g_c16writes;
    float world_[16];
    bool worldFromRegs_;
    D3DMATRIX view_, proj_;
    bool haveView_, haveProj_;
    D3DLIGHT9 lights_[8];
    int haveLight_[8];
    int lightOn_[8];
    R0Texture* curTex_;
    R0VertexBuffer* curVB_;
    R0IndexBuffer* curIB_;
    R0Decl* curDecl_;
    unsigned vbOffset_, vbStride_;
};

static int g_atPreProbe = 0;
static unsigned g_apGap = 0xFFFFFFFFu;
static void CaptureTgaTo(const char* path, const char* what)
{
    R0HitchScope r0hs(5);
    static unsigned char* buf = 0;
    unsigned char hdr[18];
    FILE* f;
    if (!buf)
    {
        buf = (unsigned char*)malloc(R0_W * R0_H * 4);
        if (!buf) { Stage4Log("R0WORLD capture: no buffer"); return; }
    }
    glFinish();

    GLint boundFbo = -1;
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &boundFbo);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glReadPixels(0, 0, R0_W, R0_H, GL_RGBA, GL_UNSIGNED_BYTE, buf);
    glReadPixels(0, 0, R0_W, R0_H, GL_RGBA, GL_UNSIGNED_BYTE, buf);
    glBindFramebuffer(GL_FRAMEBUFFER, (GLuint)(boundFbo > 0 ? boundFbo : 0));

    const unsigned char* src = buf;
    {
        GLenum e = glGetError();
        if (e) Stage4Log("R0WORLD capture readback glError 0x%04x (%s)", (unsigned)e, what);
    }
    Stage4Log("R0WORLD capture readback %s fbo=%d disp=%d", what, (int)boundFbo, g_dispBuf ? 1 : 0);
    if (g_atPreProbe)
    {

        unsigned n = 0;
        for (unsigned i = 0; i < R0_W * R0_H; ++i)
        {
            const unsigned char* q = buf + (size_t)i * 4;
            if (q[0] > 250 && q[1] < 8 && q[2] > 250) ++n;
        }
        g_apGap = n;
        Stage4Log("R0ATPRE probe frame=%u magenta=%u of %u", g_frame, n, (unsigned)(R0_W * R0_H));
    }
    memset(hdr, 0, sizeof(hdr));
    hdr[2] = 2;
    hdr[12] = (unsigned char)(R0_W & 0xFF);
    hdr[13] = (unsigned char)(R0_W >> 8);
    hdr[14] = (unsigned char)(R0_H & 0xFF);
    hdr[15] = (unsigned char)(R0_H >> 8);
    hdr[16] = 32;
    hdr[17] = 0x28;
    f = fopen(path, "wb");
    if (!f) { Stage4Log("R0WORLD capture: open failed"); return; }
    fwrite(hdr, 1, sizeof(hdr), f);
    for (int y = R0_H - 1; y >= 0; --y)
    {
        const unsigned char* row = buf + (size_t)y * R0_W * 4;
        for (int x = 0; x < R0_W; ++x)
        {
            unsigned char bgra[4];
            bgra[0] = row[x * 4 + 2];
            bgra[1] = row[x * 4 + 1];
            bgra[2] = row[x * 4 + 0];
            bgra[3] = row[x * 4 + 3];
            fwrite(bgra, 1, 4, f);
        }
    }
    fclose(f);
    Stage4Log("R0WORLD capture %s (%s) frame=%u draws=%u tris=%u", path, what, g_frame, g_draws, g_tris);
}

static void CaptureTga()
{
    CaptureTgaTo(R0_TGA, "swap");
}

bool R0Device::DecodeVertices(unsigned baseVertex, unsigned numVertices,
                              R0Floats& out, const char** why)
{
    out.clear();
    *why = "ok";
    if (!curVB_ || !curDecl_ || !vbStride_) { *why = "no stream/decl"; return false; }
    if (curDecl_->hasPosT_) { *why = "POSITIONT"; return false; }
    if (curDecl_->hasSkin_) { *why = "skinned"; return false; }

    int iPos = -1, iNrm = -1, iUv = -1, iCol = -1;
    unsigned nrmType = 0;
    for (size_t i = 0; i < curDecl_->elems.size(); ++i)
    {
        const D3DVERTEXELEMENT9& e = curDecl_->elems[i];
        if (e.Usage == D3DDECLUSAGE_POSITION && iPos < 0) iPos = (int)i;
        else if (e.Usage == D3DDECLUSAGE_NORMAL && iNrm < 0) { iNrm = (int)i; nrmType = e.Type; }
        else if (e.Usage == D3DDECLUSAGE_TEXCOORD && e.UsageIndex == 0 && iUv < 0) iUv = (int)i;
        else if (e.Usage == D3DDECLUSAGE_COLOR && e.UsageIndex == 0 && iCol < 0) iCol = (int)i;
    }
    if (iPos < 0) { *why = "no POSITION"; return false; }
    if (g_diag && g_frame == 0 && g_draws <= 4)
    {
        Stage4Log("R0DECL draw=%u elems=%u pos=%d nrm=%d uv=%d col=%d stride=%u",
                  g_draws, (unsigned)curDecl_->elems.size(), iPos, iNrm, iUv, iCol, vbStride_);
        for (size_t i = 0; i < curDecl_->elems.size() && i < 6; ++i)
        {
            const D3DVERTEXELEMENT9& e = curDecl_->elems[i];
            Stage4Log("R0DECL   e%u usage=%u idx=%u type=%u off=%u",
                      (unsigned)i, (unsigned)e.Usage, (unsigned)e.UsageIndex,
                      (unsigned)e.Type, (unsigned)e.Offset);
        }
    }

    const unsigned char* base = curVB_->data_.data();
    const size_t bytes = curVB_->data_.size();
    const size_t vstart = (size_t)vbOffset_ + (size_t)baseVertex * vbStride_;
    if (vstart + (size_t)numVertices * vbStride_ > bytes)
    {
        *why = "out of range";
        return false;
    }

    const float* c12 = regs_[12];
    const float* c13 = regs_[13];
    const float* c14 = regs_[14];
    const bool compressed = (c12[0] > 1.5f);
    const bool shortUv = (c12[2] < 0.9f);

    out.resize((size_t)numVertices * 12);
    float* o = out.data();
    for (unsigned v = 0; v < numVertices; ++v, o += 12)
    {
        const unsigned char* p = base + vstart + (size_t)v * vbStride_;
        {
            const D3DVERTEXELEMENT9& e = curDecl_->elems[iPos];
            const unsigned char* q = p + e.Offset;
            float x = 0, y = 0, z = 0;
            if (compressed && e.Type == D3DDECLTYPE_SHORT4)
            {
                const short* s = (const short*)q;
                x = s[0] * c13[0] + c14[0];
                y = s[1] * c13[1] + c14[1];
                z = s[2] * c13[2] + c14[2];
            }
            else if (e.Type == D3DDECLTYPE_FLOAT3)
            {
                memcpy(&x, q, 4); memcpy(&y, q + 4, 4); memcpy(&z, q + 8, 4);
            }
            else if (e.Type == D3DDECLTYPE_SHORT2)
            {
                const short* s = (const short*)q;
                x = s[0] * c13[0] + c14[0];
                y = s[1] * c13[1] + c14[1];
            }
            o[0] = x; o[1] = y; o[2] = z;
        }
        if (iNrm >= 0)
        {
            const D3DVERTEXELEMENT9& e = curDecl_->elems[iNrm];
            const unsigned char* q = p + e.Offset;
            float x = 0, y = 1, z = 0;
            if (nrmType == D3DDECLTYPE_D3DCOLOR)
            {
                x = (q[2] / 255.0f) * 2.0f - 1.0f;
                y = (q[1] / 255.0f) * 2.0f - 1.0f;
                z = (q[0] / 255.0f) * 2.0f - 1.0f;
            }
            else if (nrmType == D3DDECLTYPE_FLOAT3)
            {
                memcpy(&x, q, 4); memcpy(&y, q + 4, 4); memcpy(&z, q + 8, 4);
            }
            o[3] = x; o[4] = y; o[5] = z;
        }
        else { o[3] = 0; o[4] = 1; o[5] = 0; }

        o[6] = o[7] = 0.0f;
        if (iUv >= 0)
        {
            const D3DVERTEXELEMENT9& e = curDecl_->elems[iUv];
            const unsigned char* q = p + e.Offset;
            if (shortUv && e.Type == D3DDECLTYPE_SHORT2)
            {
                const short* s = (const short*)q;
                o[6] = s[0] * c12[2];
                o[7] = s[1] * c12[2];
            }
            else if (e.Type == D3DDECLTYPE_FLOAT2)
            {
                memcpy(&o[6], q, 4); memcpy(&o[7], q + 4, 4);
            }
        }
        if (iCol >= 0)
        {
            const unsigned char* q = p + curDecl_->elems[iCol].Offset;
            o[8] = q[2] / 255.0f; o[9] = q[1] / 255.0f; o[10] = q[0] / 255.0f; o[11] = q[3] / 255.0f;
        }
        else o[8] = o[9] = o[10] = o[11] = 1.0f;
    }
    return true;
}

int g_r0PoolStat = 0;

int g_r0PoolCapKB = 0;
static unsigned long long g_r0PoolDynBytes = 0, g_r0PoolStatBytes = 0;
static unsigned long long s_poolUsedSum = 0;
static uint32_t s_poolUsedMax = 0, s_poolOverMax = 0, s_poolN = 0;
static unsigned s_poolOver = 0;

static void R0PoolCount(size_t bytes, GLenum usage)
{
    if (!g_r0PoolStat) return;
    if (g_r0ScratchOld || usage == GL_DYNAMIC_DRAW || usage == GL_STREAM_DRAW) g_r0PoolDynBytes += bytes;
    else g_r0PoolStatBytes += bytes;
}

static void R0PoolSample()
{
    extern uint8_t *circular_data_pool[5], *circular_data_pool_ptr[5];
    extern uint32_t circular_data_pool_size; extern uint8_t gxm_display_buffer_count; extern int vgl_circular_idx;
    const int nb = gxm_display_buffer_count ? (int)gxm_display_buffer_count : 1;
    const uint32_t cap = circular_data_pool_size / (uint32_t)nb;
    const int ci = (vgl_circular_idx >= 0 && vgl_circular_idx < nb) ? vgl_circular_idx : 0;
    const uint32_t u = (uint32_t)(circular_data_pool_ptr[ci] - circular_data_pool[ci]);
    s_poolUsedSum += u; ++s_poolN;
    if (u > s_poolUsedMax) s_poolUsedMax = u;
    if (u > cap) { ++s_poolOver; if (u - cap > s_poolOverMax) s_poolOverMax = u - cap; }
}

static void R0PoolReport()
{
    extern uint32_t circular_data_pool_size; extern uint8_t gxm_display_buffer_count;
    if (!s_poolN) return;
    const int nb = gxm_display_buffer_count ? (int)gxm_display_buffer_count : 1;
    Stage4Log("R0POOLSTAT frame=%u bufs=%d capKB=%u usedAvgKB=%u usedMaxKB=%u overFrames=%u/%u overMaxKB=%u dynKB/f=%u staticKB/f=%u",
              g_frame, nb, (circular_data_pool_size / (uint32_t)nb) / 1024,
              (uint32_t)(s_poolUsedSum / s_poolN) / 1024, s_poolUsedMax / 1024,
              s_poolOver, s_poolN, s_poolOverMax / 1024,
              (uint32_t)(g_r0PoolDynBytes / 150), (uint32_t)(g_r0PoolStatBytes / 150));
    s_poolUsedSum = 0; s_poolN = 0; s_poolUsedMax = 0; s_poolOver = 0; s_poolOverMax = 0;
    g_r0PoolDynBytes = 0; g_r0PoolStatBytes = 0;
}

static void UploadFloatVbo(GLuint& id, const void* data, size_t bytes, GLenum usage = GL_DYNAMIC_DRAW)
{
    if (!id) glGenBuffers(1, &id);
    glBindBuffer(GL_ARRAY_BUFFER, id);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)bytes, data, g_r0ScratchOld ? GL_DYNAMIC_DRAW : usage);
    R0PoolCount(bytes, usage);
}

static void UploadIndexVbo(GLuint& id, const void* data, size_t bytes, GLenum usage = GL_DYNAMIC_DRAW)
{
    if (!id) glGenBuffers(1, &id);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, id);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, (GLsizeiptr)bytes, data, g_r0ScratchOld ? GL_DYNAMIC_DRAW : usage);
    R0PoolCount(bytes, usage);
}

static inline void StoreMat(float out[16], int r, int c, float v)
{
    if (g_colMajor) out[c * 4 + r] = v;
    else out[r * 4 + c] = v;
}

static void BuildWorld(R0Device* dev, float out[16])
{
    if (!dev->worldFromRegs_)
    {
        if (g_colMajor)
        {
            for (int r = 0; r < 4; ++r)
                for (int c = 0; c < 4; ++c) out[c * 4 + r] = dev->world_[r * 4 + c];
        }
        else memcpy(out, dev->world_, sizeof(float) * 16);
        return;
    }
    for (int r = 0; r < 4; ++r)
    {
        StoreMat(out, r, 0, dev->regs_[16][r]);
        StoreMat(out, r, 1, dev->regs_[17][r]);
        StoreMat(out, r, 2, dev->regs_[18][r]);
    }

    StoreMat(out, 3, 0, dev->regs_[16][3]);
    StoreMat(out, 3, 1, dev->regs_[17][3]);
    StoreMat(out, 3, 2, dev->regs_[18][3]);
    StoreMat(out, 3, 3, 1.0f);
}

static void BuildViewProj(R0Device* dev, float out[16])
{
    for (int r = 0; r < 4; ++r)
        for (int c = 0; c < 4; ++c)
            StoreMat(out, r, c, dev->regs_[2 + c][r]);
}

static void ClipCensus(R0Device* dev, const float* verts, unsigned nv, unsigned drawNo)
{
    float W[4][4], V[4][4];
    if (!dev->worldFromRegs_)
    {
        for (int i = 0; i < 4; ++i)
            for (int j = 0; j < 4; ++j) W[i][j] = dev->world_[i * 4 + j];
    }
    else
    {
        for (int i = 0; i < 4; ++i)
            for (int j = 0; j < 4; ++j)
                W[i][j] = (i < 3) ? ((j < 3) ? dev->regs_[16 + j][i] : 0.0f)
                                  : ((j < 3) ? dev->regs_[16 + j][3] : 1.0f);
    }
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 4; ++j) V[i][j] = dev->regs_[2 + j][i];

    unsigned inA = 0, inB = 0, wnegA = 0, wnegB = 0;
    unsigned inC = 0, inD = 0;
    float zminA = 1e9f, zmaxA = -1e9f, zminB = 1e9f, zmaxB = -1e9f;
    for (unsigned vi = 0; vi < nv; ++vi)
    {
        const float* p = verts + (size_t)vi * 12;

        float wv[4], wc[4];
        for (int k = 0; k < 4; ++k)
        {
            wv[k] = p[0] * W[0][k] + p[1] * W[1][k] + p[2] * W[2][k] + 1.0f * W[3][k];
            wc[k] = W[k][0] * p[0] + W[k][1] * p[1] + W[k][2] * p[2] + W[k][3];
        }
        float ca[4], cb[4], cc[4], cd[4];
        for (int j = 0; j < 4; ++j)
        {
            ca[j] = wv[0] * V[0][j] + wv[1] * V[1][j] + wv[2] * V[2][j] + wv[3] * V[3][j];
            cb[j] = wv[0] * V[j][0] + wv[1] * V[j][1] + wv[2] * V[j][2] + wv[3] * V[j][3];
            cc[j] = wc[0] * V[j][0] + wc[1] * V[j][1] + wc[2] * V[j][2] + wc[3] * V[j][3];
            cd[j] = wc[0] * V[0][j] + wc[1] * V[1][j] + wc[2] * V[2][j] + wc[3] * V[3][j];
        }
        if (ca[3] > 1e-6f)
        {
            const float z = ca[2] / ca[3];
            if (z < zminA) zminA = z;
            if (z > zmaxA) zmaxA = z;
            if (fabsf(ca[0]) <= ca[3] && fabsf(ca[1]) <= ca[3] && z >= 0.0f && z <= 1.0f) ++inA;
        }
        else ++wnegA;
        if (cb[3] > 1e-6f)
        {
            const float z = cb[2] / cb[3];
            if (z < zminB) zminB = z;
            if (z > zmaxB) zmaxB = z;
            if (fabsf(cb[0]) <= cb[3] && fabsf(cb[1]) <= cb[3] && z >= 0.0f && z <= 1.0f) ++inB;
        }
        else ++wnegB;
        if (cc[3] > 1e-6f && fabsf(cc[0]) <= cc[3] && fabsf(cc[1]) <= cc[3] &&
            cc[2] >= 0.0f && cc[2] <= cc[3]) ++inC;
        if (cd[3] > 1e-6f && fabsf(cd[0]) <= cd[3] && fabsf(cd[1]) <= cd[3] &&
            cd[2] >= 0.0f && cd[2] <= cd[3]) ++inD;
    }
    Stage4Log("R0CLIP draw=%u nv=%u A(Wrow,Vrow)=%u z=%.3f..%.3f | B(Wrow,Vcol)=%u z=%.3f..%.3f | C(Wcol,Vcol)=%u | D(Wcol,Vrow)=%u | w<=0 %u/%u",
              drawNo, nv, inA, zminA, zmaxA, inB, zminB, zmaxB, inC, inD, wnegA, wnegB);
    if (drawNo == 1)
        Stage4Log("R0CLIP W row3 %.2f %.2f %.2f | W col3 %.2f %.2f %.2f | V row3 %.3f %.3f %.3f %.3f | V col3 %.3f %.3f %.3f %.3f",
                  W[3][0], W[3][1], W[3][2], W[0][3], W[1][3], W[2][3],
                  V[3][0], V[3][1], V[3][2], V[3][3], V[0][3], V[1][3], V[2][3], V[3][3]);
}

static void WedgeCensus(R0Device* dev, int type, int baseVertex, unsigned nv, unsigned startIndex,
                        unsigned prims, unsigned drawNo, int indexed)
{
    std::vector<float, R0Alloc<float> > verts;
    const char* why = "";
    const bool ok = dev->DecodeVertices((unsigned)(baseVertex < 0 ? 0 : baseVertex), nv, verts, &why);
    int posType = -1, posOff = -1;
    if (dev->curDecl_)
        for (size_t i = 0; i < dev->curDecl_->elems.size(); ++i)
            if (dev->curDecl_->elems[i].Usage == D3DDECLUSAGE_POSITION) { posType = dev->curDecl_->elems[i].Type; posOff = dev->curDecl_->elems[i].Offset; break; }
    float W[4][4], V[4][4];
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 4; ++j)
        {
            W[i][j] = (i < 3) ? ((j < 3) ? dev->regs_[16 + j][i] : 0.0f) : ((j < 3) ? dev->regs_[16 + j][3] : 1.0f);
            V[i][j] = dev->regs_[2 + j][i];
        }
    unsigned centre = 0, wneg = 0, inside = 0, zero = 0;
    float xmin = 1e9f, xmax = -1e9f, ymin = 1e9f, ymax = -1e9f;
    const unsigned n = ok ? nv : 0;
    for (unsigned vi = 0; vi < n; ++vi)
    {
        const float* p = verts.data() + (size_t)vi * 12;
        if (p[0] == 0.0f && p[1] == 0.0f && p[2] == 0.0f) ++zero;
        float wv[4], c[4];
        for (int k = 0; k < 4; ++k) wv[k] = p[0] * W[0][k] + p[1] * W[1][k] + p[2] * W[2][k] + W[3][k];
        for (int j = 0; j < 4; ++j) c[j] = wv[0] * V[0][j] + wv[1] * V[1][j] + wv[2] * V[2][j] + wv[3] * V[3][j];
        if (c[3] <= 1e-6f) { ++wneg; continue; }
        const float x = c[0] / c[3], y = c[1] / c[3];
        if (fabsf(x) < 0.02f && fabsf(y) < 0.02f) ++centre;
        if (fabsf(x) <= 1.0f && fabsf(y) <= 1.0f) ++inside;
        if (x < xmin) xmin = x; if (x > xmax) xmax = x; if (y < ymin) ymin = y; if (y > ymax) ymax = y;
    }
    const float* v0 = (ok && nv) ? verts.data() : 0;

    float emax = 0.0f, emed = 0.0f, ndcmax = 0.0f, dmax = 0.0f, d90 = 0.0f, eout = 0.0f, wratio = 0.0f;
    unsigned ebig = 0, ebad = 0, icount = 0, imin = 0xffffffffu, imax = 0, vout = 0, wbad = 0;
    {
        std::vector<float, R0Alloc<float> > edges;

        std::vector<float, R0Alloc<float> > dx, dy, dz;
        const size_t isz = (dev->curIB_ && dev->curIB_->fmt_ == D3DFMT_INDEX32) ? 4 : 2;
        const unsigned nidx = (type == D3DPT_TRIANGLESTRIP) ? prims + 2 : prims * 3;
        if (ok && nv && indexed && dev->curIB_)
        {
            const unsigned char* ib = dev->curIB_->data_.data();
            const size_t ibbytes = dev->curIB_->data_.size();
            icount = nidx;
            edges.reserve(nidx);

            std::vector<unsigned, R0Alloc<unsigned> > refs;
            refs.reserve(nidx);
            for (unsigned t = 0;; ++t)
            {
                const unsigned first = (type == D3DPT_TRIANGLESTRIP) ? t : t * 3;
                if (type == D3DPT_TRIANGLESTRIP ? (first + 2 >= nidx) : (first + 3 > nidx)) break;
                bool oob = false;
                unsigned ii[3];
                for (int k = 0; k < 3; ++k)
                {
                    const size_t at = ((size_t)startIndex + first + k) * isz;
                    if (at + isz > ibbytes) { oob = true; break; }
                    ii[k] = (isz == 4) ? *(const unsigned*)(ib + at) : *(const unsigned short*)(ib + at);
                    if (ii[k] < imin) imin = ii[k];
                    if (ii[k] > imax) imax = ii[k];
                }
                if (oob) break;
                for (int k = 0; k < 3; ++k)
                    if (ii[k] < nv) { refs.push_back(ii[k]); dx.push_back(verts[(size_t)ii[k] * 12]); dy.push_back(verts[(size_t)ii[k] * 12 + 1]); dz.push_back(verts[(size_t)ii[k] * 12 + 2]); }
            }
            if (refs.size() >= 3)
            {
                std::sort(dx.begin(), dx.end()); std::sort(dy.begin(), dy.end()); std::sort(dz.begin(), dz.end());
                const float mx = dx[dx.size() / 2], my = dy[dy.size() / 2], mz = dz[dz.size() / 2];
                std::vector<float, R0Alloc<float> > dist(nv, 0.0f);
                std::vector<unsigned char, R0Alloc<unsigned char> > outv(nv, 0);
                std::vector<float, R0Alloc<float> > all;
                all.reserve(nv);
                for (unsigned v = 0; v < nv; ++v)
                {
                    const float* p = verts.data() + (size_t)v * 12;
                    const float ax = p[0] - mx, ay = p[1] - my, az = p[2] - mz;
                    dist[v] = sqrtf(ax * ax + ay * ay + az * az);
                    all.push_back(dist[v]);
                }
                std::sort(all.begin(), all.end());
                d90 = all[all.size() * 9 / 10];
                const float thr = fmaxf(8.0f * d90, 30.0f);
                for (unsigned v = 0; v < nv; ++v)
                    if (dist[v] > thr) { outv[v] = 1; ++vout; if (dist[v] > dmax) dmax = dist[v]; }

                float mmx = 1e-6f, mmy = 1e-6f, mmz = 1e-6f;
                float mnx = 1e30f, mny = 1e30f, mnz = 1e30f, mxx = -1e30f, mxy = -1e30f, mxz = -1e30f;
                float wnx = 1e30f, wny = 1e30f, wnz = 1e30f, wxx = -1e30f, wxy = -1e30f, wxz = -1e30f;
                for (size_t i = 0; i < refs.size(); ++i)
                {
                    const float* p = verts.data() + (size_t)refs[i] * 12;
                    float wv[4];
                    for (int m = 0; m < 4; ++m) wv[m] = p[0] * W[0][m] + p[1] * W[1][m] + p[2] * W[2][m] + W[3][m];
                    if (p[0] < mnx) mnx = p[0]; if (p[0] > mxx) mxx = p[0];
                    if (p[1] < mny) mny = p[1]; if (p[1] > mxy) mxy = p[1];
                    if (p[2] < mnz) mnz = p[2]; if (p[2] > mxz) mxz = p[2];
                    if (wv[0] < wnx) wnx = wv[0]; if (wv[0] > wxx) wxx = wv[0];
                    if (wv[1] < wny) wny = wv[1]; if (wv[1] > wxy) wxy = wv[1];
                    if (wv[2] < wnz) wnz = wv[2]; if (wv[2] > wxz) wxz = wv[2];
                }
                mmx = mxx - mnx; mmy = mxy - mny; mmz = mxz - mnz;
                const float mmax = fmaxf(mmx, fmaxf(mmy, mmz));
                const float wmax = fmaxf(wxx - wnx, fmaxf(wxy - wny, wxz - wnz));
                if (mmax > 1e-4f)
                {
                    wratio = wmax / mmax;
                    if (wratio > 10.0f || wratio < 0.1f) ++wbad;
                }

                for (unsigned t = 0; t < refs.size(); t += 3)
                {
                    if (t + 2 >= refs.size()) break;
                    const unsigned ii[3] = { refs[t], refs[t + 1], refs[t + 2] };
                    bool touch = outv[ii[0]] || outv[ii[1]] || outv[ii[2]];
                    for (int k = 0; k < 3; ++k)
                    {
                        const float* a = verts.data() + (size_t)ii[k] * 12;
                        const float* b = verts.data() + (size_t)ii[(k + 1) % 3] * 12;
                        const float ex = a[0] - b[0], ey = a[1] - b[1], ez = a[2] - b[2];
                        const float e = sqrtf(ex * ex + ey * ey + ez * ez);
                        if (!(e == e) || e > 1e7f) { ++ebad; continue; }
                        edges.push_back(e);
                        if (touch && e > eout) eout = e;
                    }

                    float q[3][2]; bool qok = true;
                    for (int k = 0; k < 3; ++k)
                    {
                        const float* p = verts.data() + (size_t)ii[k] * 12;
                        float wv[4], c[4];
                        for (int m = 0; m < 4; ++m) wv[m] = p[0] * W[0][m] + p[1] * W[1][m] + p[2] * W[2][m] + W[3][m];
                        for (int j = 0; j < 4; ++j) c[j] = wv[0] * V[0][j] + wv[1] * V[1][j] + wv[2] * V[2][j] + wv[3] * V[3][j];
                        if (c[3] <= 1e-6f) { qok = false; break; }
                        q[k][0] = c[0] / c[3]; q[k][1] = c[1] / c[3];
                    }
                    if (qok)
                        for (int k = 0; k < 3; ++k)
                        {
                            const float ex = q[k][0] - q[(k + 1) % 3][0], ey = q[k][1] - q[(k + 1) % 3][1];
                            const float e = sqrtf(ex * ex + ey * ey);
                            if (e == e && e > ndcmax) ndcmax = e;
                        }
                }
            }
        }
        if (!edges.empty())
        {
            std::vector<float, R0Alloc<float> > sorted(edges);
            for (size_t i = 0; i < sorted.size(); ++i) emax = sorted[i] > emax ? sorted[i] : emax;

            std::sort(sorted.begin(), sorted.end());
            emed = sorted[sorted.size() / 2];
            const float thr = fmaxf(8.0f * emed, 30.0f);
            for (size_t i = 0; i < edges.size(); ++i) if (edges[i] > thr) ++ebig;
        }
    }

    unsigned a0min = 0, a0max = 0, a0bad = 0, sout = 0; float sdmax = 0.0f; int a0rel = 0;
    if (indexed && ok == false && dev->curVS_ && dev->curDecl_ && dev->curIB_ && dev->curVB_)
    {
        int eIdx = -1;
        for (size_t i = 0; i < dev->curDecl_->elems.size(); ++i)
            if (dev->curDecl_->elems[i].Usage == D3DDECLUSAGE_BLENDINDICES) { eIdx = (int)i; break; }
        if (eIdx >= 0)
        {
            R0Sm1VsInfo svi;
            R0Sm1ScanVS((const unsigned*)dev->curVS_->code.data(), &svi);
            a0rel = svi.relative ? 1 : 0;
            if (a0rel)
            {
                static unsigned s_skinVsLogged = 0;
                if (s_skinVsLogged < 4)
                {
                    ++s_skinVsLogged;
                    R0Sm1VsInfo vi4; int vt4[16];
                    for (int n = 0; n < 16; ++n) vt4[n] = -1;
                    R0Sm1ScanVS((const unsigned*)dev->curVS_->code.data(), &vi4);
                    for (int n = 0; n < 16; ++n)
                    {
                        if (vi4.inUsage[n] < 0) continue;
                        for (size_t i = 0; i < dev->curDecl_->elems.size(); ++i)
                        {
                            const D3DVERTEXELEMENT9& e = dev->curDecl_->elems[i];
                            if (e.Usage == vi4.inUsage[n] && e.UsageIndex == vi4.inIndex[n]) { vt4[n] = e.Type; break; }
                        }
                    }
                    R0Sm1VsInfo vi5;
                    const std::string src = R0Sm1TranslateVS((const unsigned*)dev->curVS_->code.data(), vt4, &vi5);
                    LogLong("R0SKINVS", src);
                }
                const size_t isz = (dev->curIB_->fmt_ == D3DFMT_INDEX32) ? 4 : 2;
                const unsigned char* ib = dev->curIB_->data_.data();
                const size_t ibbytes = dev->curIB_->data_.size();
                const unsigned nidx = (type == D3DPT_TRIANGLESTRIP) ? prims + 2 : prims * 3;
                const int byteAt = (dev->curDecl_->elems[eIdx].Type == D3DDECLTYPE_UBYTE4) ? 0 : 2;
                a0min = 255;
                for (unsigned q = 0; q < nidx; ++q)
                {
                    const size_t at = ((size_t)startIndex + q) * isz;
                    if (at + isz > ibbytes) break;
                    const unsigned ix = (isz == 4) ? *(const unsigned*)(ib + at) : *(const unsigned short*)(ib + at);
                    const size_t va = (size_t)dev->vbOffset_ + (size_t)baseVertex * dev->vbStride_
                                    + (size_t)ix * dev->vbStride_ + dev->curDecl_->elems[eIdx].Offset;
                    if (va + 4 > dev->curVB_->data_.size()) continue;
                    const unsigned b = dev->curVB_->data_.data()[va + byteAt];
                    const unsigned a0 = (unsigned)(int)floorf(b / 255.0f * dev->regs_[1][3] + 0.5f);
                    if (a0 < a0min) a0min = a0;
                    if (a0 > a0max) a0max = a0;

                    for (int bb = 0; bb < 4; ++bb)
                    {
                        if (bb == byteAt) continue;
                        const unsigned b2 = dev->curVB_->data_.data()[va + bb];
                        const unsigned a2 = (unsigned)(int)floorf(b2 / 255.0f * dev->regs_[1][3] + 0.5f);
                        if (a2 > a0max) a0max = a2;
                        if (a2 > 42) ++a0bad;
                    }

                    if (a0 > 42) ++a0bad;
                }
                if (a0min == 255) a0min = 0;

                std::vector<float, R0Alloc<float> > tx, ty, tz, td;
                {
                    const int byteAt2 = byteAt;
                    int ePos = -1;
                    for (size_t i = 0; i < dev->curDecl_->elems.size(); ++i)
                        if (dev->curDecl_->elems[i].Usage == D3DDECLUSAGE_POSITION) { ePos = (int)i; break; }
                    for (unsigned q = 0; q < nidx; ++q)
                    {
                        const size_t at = ((size_t)startIndex + q) * isz;
                        if (at + isz > ibbytes) break;
                        const unsigned ix = (isz == 4) ? *(const unsigned*)(ib + at) : *(const unsigned short*)(ib + at);
                        const size_t va = (size_t)dev->vbOffset_ + (size_t)baseVertex * dev->vbStride_
                                        + (size_t)ix * dev->vbStride_;
                        if (ePos < 0 || va + dev->curDecl_->elems[ePos].Offset + 8 > dev->curVB_->data_.size()) continue;
                        const short* sp = (const short*)(dev->curVB_->data_.data() + va + dev->curDecl_->elems[ePos].Offset);
                        const float r0[3] = { sp[0] * dev->regs_[13][0] + dev->regs_[14][0],
                                              sp[1] * dev->regs_[13][1] + dev->regs_[14][1],
                                              sp[2] * dev->regs_[13][2] + dev->regs_[14][2] };
                        const size_t ia = va + dev->curDecl_->elems[eIdx].Offset;
                        const unsigned b2 = dev->curVB_->data_.data()[ia + byteAt2];
                        const unsigned a2 = (unsigned)(int)floorf(b2 / 255.0f * dev->regs_[1][3] + 0.5f);
                        float r3[3];
                        for (int k = 0; k < 3; ++k)
                        {
                            const float* cr = dev->regs_[(51 + a2 + k) % 96];
                            r3[k] = r0[0] * cr[0] + r0[1] * cr[1] + r0[2] * cr[2] + cr[3];
                        }
                        tx.push_back(r3[0]); ty.push_back(r3[1]); tz.push_back(r3[2]);
                    }
                    if (tx.size() >= 3)
                    {
                        std::vector<float, R0Alloc<float> > sx(tx), sy(ty), sz(tz);
                        std::sort(sx.begin(), sx.end()); std::sort(sy.begin(), sy.end()); std::sort(sz.begin(), sz.end());
                        const float mx2 = sx[sx.size() / 2], my2 = sy[sy.size() / 2], mz2 = sz[sz.size() / 2];
                        for (size_t i = 0; i < tx.size(); ++i)
                            td.push_back(sqrtf((tx[i]-mx2)*(tx[i]-mx2) + (ty[i]-my2)*(ty[i]-my2) + (tz[i]-mz2)*(tz[i]-mz2)));
                        std::vector<float, R0Alloc<float> > sd(td);
                        std::sort(sd.begin(), sd.end());
                        const float s90 = sd[sd.size() * 9 / 10];
                        const float sthr = fmaxf(8.0f * s90, 30.0f);
                        for (size_t i = 0; i < td.size(); ++i)
                            if (td[i] > sthr) { ++sout; if (td[i] > sdmax) sdmax = td[i]; }
                    }
                }
            }
        }
    }
    Stage4Log("R0WEDGE d=%u %s t=%d vs=%08x ps=%08x nv=%u prims=%u si=%u pos=t%d@%d stride=%u dec=%s c12=%.4g,%.4g,%.4g c13=%.4g,%.4g,%.4g c14=%.4g,%.4g,%.4g Wt=%.1f,%.1f,%.1f wr=%d ze=%u st=%u cw=%x centre=%u zero=%u wneg=%u in=%u ndc x%.2f..%.2f y%.2f..%.2f v0=%.2f,%.2f,%.2f ic=%u ix=%u..%u emax=%.2f emed=%.2f ebig=%u ebad=%u ndce=%.2f vout=%u d90=%.2f dmax=%.2f eout=%.2f ibend=%u wrat=%.2f wbad=%u rel=%d a0=%u..%u a0bad=%u sout=%u sdmax=%.2f",
              drawNo, indexed ? "IX" : "AR", type, dev->curVS_ ? dev->curVS_->hash : 0u, dev->curPS_ ? dev->curPS_->hash : 0u,
              nv, prims, startIndex, posType, posOff, dev->vbStride_, ok ? "ok" : why,
              dev->regs_[12][0], dev->regs_[12][1], dev->regs_[12][2],
              dev->regs_[13][0], dev->regs_[13][1], dev->regs_[13][2],
              dev->regs_[14][0], dev->regs_[14][1], dev->regs_[14][2],
              W[3][0], W[3][1], W[3][2], (int)dev->worldFromRegs_,
              (unsigned)dev->rstates_[D3DRS_ZENABLE], (unsigned)dev->rstates_[D3DRS_STENCILENABLE],
              (unsigned)dev->rstates_[D3DRS_COLORWRITEENABLE],
              centre, zero, wneg, inside, xmin, xmax, ymin, ymax,
              v0 ? v0[0] : 0.0f, v0 ? v0[1] : 0.0f, v0 ? v0[2] : 0.0f,
              icount, imin, imax, emax, emed, ebig, ebad, ndcmax, vout, d90, dmax, eout,
              (unsigned)((startIndex + icount) * ((dev->curIB_ && dev->curIB_->fmt_ == D3DFMT_INDEX32) ? 4 : 2)),
              wratio, wbad, a0rel, a0min, a0max, a0bad, sout, sdmax);

    if (vout > 0 || ebad > 0 || a0bad > 0 || sout > 0 || wbad > 0)
    {
        static unsigned s_cgLogged[64];
        static unsigned s_cgN = 0;
        const unsigned vh = dev->curVS_ ? dev->curVS_->hash : 0u, ph = dev->curPS_ ? dev->curPS_->hash : 0u;
        Stage4Log("R0BAD d=%u vs=%08x ps=%08x nv=%u prims=%u si=%u ic=%u ix=%u..%u stride=%u vboff=%u base=%d emax=%.2f emed=%.2f ebig=%u ebad=%u vout=%u d90=%.2f dmax=%.2f eout=%.2f wrat=%.2f wbad=%u a0=%u..%u a0bad=%u sout=%u sdmax=%.2f",
                  drawNo, vh, ph, nv, prims, startIndex, icount, imin, imax, dev->vbStride_, (unsigned)dev->vbOffset_,
                  baseVertex, emax, emed, ebig, ebad, vout, d90, dmax, eout, wratio, wbad, a0min, a0max, a0bad, sout, sdmax);
        if (dev->curDecl_)
            for (size_t i = 0; i < dev->curDecl_->elems.size(); ++i)
            {
                const D3DVERTEXELEMENT9& e = dev->curDecl_->elems[i];
                Stage4Log("R0BADDECL d=%u e%u stream=%u off=%u type=%u usage=%u uidx=%u",
                          drawNo, (unsigned)i, (unsigned)e.Stream, (unsigned)e.Offset, (unsigned)e.Type,
                          (unsigned)e.Usage, (unsigned)e.UsageIndex);
            }
        bool seen = false;
        const unsigned sig = (vh * 2654435761u) ^ ph;
        for (unsigned i = 0; i < s_cgN; ++i) if (s_cgLogged[i] == sig) { seen = true; break; }
        if (!seen && s_cgN < 64)
        {
            s_cgLogged[s_cgN++] = sig;
            if (dev->curVS_ && dev->curPS_)
            {
                int vtype[16];
                for (int n = 0; n < 16; ++n) vtype[n] = -1;
                R0Sm1VsInfo vi2;
                R0Sm1ScanVS((const unsigned*)dev->curVS_->code.data(), &vi2);
                for (int n = 0; n < 16; ++n)
                {
                    if (vi2.inUsage[n] < 0) continue;
                    for (size_t i = 0; i < dev->curDecl_->elems.size(); ++i)
                    {
                        const D3DVERTEXELEMENT9& e = dev->curDecl_->elems[i];
                        if (e.Usage == vi2.inUsage[n] && e.UsageIndex == vi2.inIndex[n]) { vtype[n] = e.Type; break; }
                    }
                }
                R0Sm1VsInfo vi3;
                R0Sm1PsInfo pi3;
                const std::string vsrc = R0Sm1TranslateVS((const unsigned*)dev->curVS_->code.data(), vtype, &vi3);
                const std::string psrc = R0Sm1TranslatePS((const unsigned*)dev->curPS_->code.data(), &pi3);
                LogLong("R0BADVS", vsrc);
                LogLong("R0BADPS", psrc);
            }
        }
    }
}

static unsigned g_atcRanges[16][2];
static int g_atcRangesN = 0;
extern "C" void R0AtcAddRange(unsigned a, unsigned b)
{
    if (g_atcRangesN < 16) { g_atcRanges[g_atcRangesN][0] = a; g_atcRanges[g_atcRangesN][1] = b; ++g_atcRangesN; }
}
static bool AtcWanted(unsigned f)
{
    for (int i = 0; i < g_atcRangesN; ++i)
        if (f >= g_atcRanges[i][0] && f <= g_atcRanges[i][1]) return true;
    return false;
}

struct R0AtcName { unsigned h; char n[64]; };
static R0AtcName g_atcNames[2048];
static int g_atcNamesN = 0;
extern "C" void R0TexRegName(unsigned h, const char* n)
{
    if (!h || !n) return;
    for (int i = 0; i < g_atcNamesN; ++i) if (g_atcNames[i].h == h) return;
    if (g_atcNamesN >= (int)(sizeof(g_atcNames) / sizeof(g_atcNames[0]))) return;
    g_atcNames[g_atcNamesN].h = h;
    size_t k = 0;
    for (; n[k] && k < sizeof(g_atcNames[0].n) - 1; ++k) g_atcNames[g_atcNamesN].n[k] = n[k];
    g_atcNames[g_atcNamesN].n[k] = 0;
    ++g_atcNamesN;
}
extern "C" void R0TexBindName(void* tex, unsigned h)
{
    if (tex && g_liveTex.count(tex)) ((R0Texture*)tex)->nameHash_ = h;
}
static const char* AtcName(unsigned h)
{
    if (!h) return "-";
    for (int i = 0; i < g_atcNamesN; ++i) if (g_atcNames[i].h == h) return g_atcNames[i].n;
    return "?";
}
struct R0AtcTex { unsigned hash; unsigned draws, tris; double sumPx; float x0, y0, x1, y1; };
struct R0AtcDraw { unsigned no, tex, vs, ps, tris; float px; unsigned char strip, blend; };
static R0AtcTex g_atcTex[256];
static int g_atcTexN = 0;
static R0AtcDraw g_atcDraw[4096];
static int g_atcDrawN = 0;
static unsigned g_atcFrame = 0xffffffffu;
static unsigned g_atcIfaceAT = 0;
static double g_atcSumPx = 0.0;
static unsigned g_atcTris = 0;

static float AtcBoxPx(float x0, float y0, float x1, float y1)
{
    const float cx0 = fmaxf(x0, -1.0f), cx1 = fminf(x1, 1.0f);
    const float cy0 = fmaxf(y0, -1.0f), cy1 = fminf(y1, 1.0f);
    if (cx1 <= cx0 || cy1 <= cy0) return 0.0f;
    return (cx1 - cx0) * 0.5f * 960.0f * (cy1 - cy0) * 0.5f * 544.0f;
}

static void AtCensus(R0Device* dev, int type, int baseVertex, unsigned nv, unsigned startIndex,
                     unsigned prims, unsigned drawNo, int indexed)
{
    if (!g_atcRangesN) return;
    const unsigned fr = g_frame + 1;
    if (!AtcWanted(fr)) return;
    const bool needAT = g_alphaOn && dev->rstates_[D3DRS_ALPHATESTENABLE] && dev->rstates_[D3DRS_ALPHAFUNC] != D3DCMP_ALWAYS;
    if (!needAT) return;
    if (g_ifacePass) { ++g_atcIfaceAT; return; }
    if (g_atcFrame != fr)
    {
        g_atcFrame = fr;
        g_atcTexN = 0; g_atcDrawN = 0; g_atcIfaceAT = 0; g_atcSumPx = 0.0; g_atcTris = 0;
    }
    unsigned texh = 0;
    if (dev->curTex_ && g_liveTex.count((const void*)dev->curTex_)) texh = dev->curTex_->nameHash_;

    std::vector<float, R0Alloc<float> > verts;
    const char* why = "";
    const bool ok = nv && dev->DecodeVertices((unsigned)(baseVertex < 0 ? 0 : baseVertex), nv, verts, &why);

    float W[4][4], V[4][4];
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 4; ++j)
        {
            W[i][j] = (i < 3) ? ((j < 3) ? dev->regs_[16 + j][i] : 0.0f)
                              : ((j < 3) ? dev->regs_[16 + j][3] : 1.0f);
            V[i][j] = dev->regs_[2 + j][i];
        }
    float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f;
    unsigned nproj = 0;
    if (ok)
    {
        unsigned nloop = nv;
        const unsigned char* ib = 0;
        size_t isz = 0, ibbytes = 0;
        if (indexed && dev->curIB_)
        {
            ib = dev->curIB_->data_.data();
            ibbytes = dev->curIB_->data_.size();
            isz = (dev->curIB_->fmt_ == D3DFMT_INDEX32) ? 4 : 2;
            nloop = (type == D3DPT_TRIANGLESTRIP) ? prims + 2 : prims * 3;
        }
        for (unsigned t = 0; t < nloop; ++t)
        {
            unsigned vi = t;
            if (ib)
            {
                const size_t at = ((size_t)startIndex + t) * isz;
                if (at + isz > ibbytes) break;
                vi = (isz == 4) ? *(const unsigned*)(ib + at) : *(const unsigned short*)(ib + at);
                if (vi >= nv) continue;
            }
            const float* p = verts.data() + (size_t)vi * 12;
            float wv[4], c[4];
            for (int k = 0; k < 4; ++k) wv[k] = p[0] * W[0][k] + p[1] * W[1][k] + p[2] * W[2][k] + W[3][k];
            for (int j = 0; j < 4; ++j) c[j] = wv[0] * V[0][j] + wv[1] * V[1][j] + wv[2] * V[2][j] + wv[3] * V[3][j];
            if (c[3] <= 1e-6f) continue;
            const float x = c[0] / c[3], y = c[1] / c[3];
            if (x < x0) x0 = x; if (x > x1) x1 = x;
            if (y < y0) y0 = y; if (y > y1) y1 = y;
            ++nproj;
        }
    }
    const float px = nproj ? AtcBoxPx(x0, y0, x1, y1) : 0.0f;
    g_atcTris += prims;
    g_atcSumPx += px;
    if (g_atcDrawN < (int)(sizeof(g_atcDraw) / sizeof(g_atcDraw[0])))
    {
        R0AtcDraw& d = g_atcDraw[g_atcDrawN++];
        d.no = drawNo; d.tex = texh; d.tris = prims; d.px = px;
        d.vs = dev->curVS_ ? dev->curVS_->hash : 0u;
        d.ps = dev->curPS_ ? dev->curPS_->hash : 0u;
        d.strip = (unsigned char)(type == D3DPT_TRIANGLESTRIP);
        d.blend = (unsigned char)(dev->rstates_[D3DRS_ALPHABLENDENABLE] ? 1 : 0);
    }
    int ti = -1;
    for (int i = 0; i < g_atcTexN; ++i) if (g_atcTex[i].hash == texh) { ti = i; break; }
    if (ti < 0 && g_atcTexN < (int)(sizeof(g_atcTex) / sizeof(g_atcTex[0])))
    {
        ti = g_atcTexN++;
        R0AtcTex& r = g_atcTex[ti];
        r.hash = texh; r.draws = 0; r.tris = 0; r.sumPx = 0.0;
        r.x0 = 1e9f; r.y0 = 1e9f; r.x1 = -1e9f; r.y1 = -1e9f;
    }
    if (ti >= 0)
    {
        R0AtcTex& r = g_atcTex[ti];
        ++r.draws; r.tris += prims; r.sumPx += px;
        if (nproj)
        {
            if (x0 < r.x0) r.x0 = x0;
            if (x1 > r.x1) r.x1 = x1;
            if (y0 < r.y0) r.y0 = y0;
            if (y1 > r.y1) r.y1 = y1;
        }
    }
}

static void AtcDump(unsigned f)
{
    if (g_atcFrame != f) return;
    if (!g_atcTexN && !g_atcDrawN && !g_atcIfaceAT) return;
    {

        static int s_once = 0;
        if (!s_once) { s_once = 1; Stage4Log("R0ATCN names=%d first=%s", g_atcNamesN, g_atcNamesN ? g_atcNames[0].n : "-"); }
    }
    Stage4Log("R0ATC frame=%u atdraws=%u tris=%u bboxpx=%.0f tex=%d ifaceAT=%u",
              f, g_atcDrawN, g_atcTris, g_atcSumPx, g_atcTexN, g_atcIfaceAT);
    for (int i = 1; i < g_atcTexN; ++i)
        for (int j = i; j > 0; --j)
        {
            const float a = AtcBoxPx(g_atcTex[j - 1].x0, g_atcTex[j - 1].y0, g_atcTex[j - 1].x1, g_atcTex[j - 1].y1);
            const float b = AtcBoxPx(g_atcTex[j].x0, g_atcTex[j].y0, g_atcTex[j].x1, g_atcTex[j].y1);
            if (a >= b) break;
            R0AtcTex tmp = g_atcTex[j]; g_atcTex[j] = g_atcTex[j - 1]; g_atcTex[j - 1] = tmp;
        }
    for (int i = 0; i < g_atcTexN; ++i)
    {
        const R0AtcTex& r = g_atcTex[i];
        Stage4Log("R0ATCT frame=%u tex=%08x name=%s draws=%u tris=%u bboxpx=%.0f unionpx=%.0f",
                  f, r.hash, AtcName(r.hash), r.draws, r.tris, r.sumPx,
                  AtcBoxPx(r.x0, r.y0, r.x1, r.y1));
    }
    for (int i = 1; i < g_atcDrawN; ++i)
        for (int j = i; j > 0 && g_atcDraw[j - 1].px < g_atcDraw[j].px; --j)
        {
            R0AtcDraw tmp = g_atcDraw[j]; g_atcDraw[j] = g_atcDraw[j - 1]; g_atcDraw[j - 1] = tmp;
        }
    for (int i = 0; i < g_atcDrawN; ++i)
    {
        const R0AtcDraw& d = g_atcDraw[i];
        Stage4Log("R0ATCD frame=%u d=%u tex=%08x name=%s vs=%08x ps=%08x strip=%u blend=%u tris=%u px=%.0f",
                  f, d.no, d.tex, AtcName(d.tex), d.vs, d.ps, (unsigned)d.strip, (unsigned)d.blend, d.tris, d.px);
    }
    g_atcFrame = 0xffffffffu;
    g_atcTexN = 0; g_atcDrawN = 0; g_atcIfaceAT = 0; g_atcSumPx = 0.0; g_atcTris = 0;
}

static int g_ps2Cull = 0, g_ps2Prop = 0, g_pcLow = 0;
extern "C" void R0SetPs2Cull(int v) { g_ps2Cull = v; }
extern "C" void R0SetPs2Prop(int v) { g_ps2Prop = v; }
extern "C" void R0SetPcLow(int v) { g_pcLow = v; }
extern "C" int R0Ps2Cull(void) { return g_ps2Cull; }
extern "C" int R0Ps2Prop(void) { return g_ps2Prop; }
extern "C" int R0PcLow(void) { return g_pcLow; }

static void IndexCensus(R0Device* dev, const float* verts, unsigned nv,
                        const unsigned short* idx, unsigned icount,
                        int type, int baseVertex, unsigned numVertices,
                        unsigned startIndex, unsigned primCount,
                        unsigned ibBytes, unsigned drawNo)
{
    float W[4][4], V[4][4], out[16];
    BuildWorld(dev, out);

    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 4; ++j) W[i][j] = g_colMajor ? out[j * 4 + i] : out[i * 4 + j];
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 4; ++j) V[i][j] = dev->regs_[2 + j][i];

    unsigned imin = 0xffff, imax = 0, oob = 0, wneg = 0, refs = 0;
    unsigned inRR = 0, inRC = 0, inCR = 0, inCC = 0, wposRR = 0;
    float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f;
    float mx0 = 1e9f, mx1 = -1e9f, my0 = 1e9f, my1 = -1e9f, mz0 = 1e9f, mz1 = -1e9f;
    float wx0 = 1e9f, wx1 = -1e9f, wy0 = 1e9f, wy1 = -1e9f, wz0 = 1e9f, wz1 = -1e9f;
    for (unsigned t = 0; t < icount; ++t)
    {
        const unsigned i = idx[t];
        if (i < imin) imin = i;
        if (i > imax) imax = i;
        if (i >= nv) { ++oob; continue; }
        ++refs;
        const float* p = verts + (size_t)i * 12;
        if (p[0] < mx0) mx0 = p[0];
        if (p[0] > mx1) mx1 = p[0];
        if (p[1] < my0) my0 = p[1];
        if (p[1] > my1) my1 = p[1];
        if (p[2] < mz0) mz0 = p[2];
        if (p[2] > mz1) mz1 = p[2];
        float wv[4], wc[4];
        for (int k = 0; k < 4; ++k)
            wv[k] = p[0] * W[0][k] + p[1] * W[1][k] + p[2] * W[2][k] + W[3][k];
        for (int j = 0; j < 4; ++j)
            wc[j] = wv[0] * V[j][0] + wv[1] * V[j][1] + wv[2] * V[j][2] + wv[3] * V[j][3];

        {
            float colW[4], colV[4], rr[4], rc[4], cr[4], cc[4];
            for (int k = 0; k < 4; ++k)
                colW[k] = W[k][0] * p[0] + W[k][1] * p[1] + W[k][2] * p[2] + W[k][3];
            for (int j = 0; j < 4; ++j)
            {
                rr[j] = wv[0] * V[0][j] + wv[1] * V[1][j] + wv[2] * V[2][j] + wv[3] * V[3][j];
                rc[j] = V[j][0] * wv[0] + V[j][1] * wv[1] + V[j][2] * wv[2] + V[j][3] * wv[3];
                cr[j] = colW[0] * V[0][j] + colW[1] * V[1][j] + colW[2] * V[2][j] + colW[3] * V[3][j];
                cc[j] = V[j][0] * colW[0] + V[j][1] * colW[1] + V[j][2] * colW[2] + V[j][3] * colW[3];
            }
            if (rr[3] > 1e-5f)
            {
                ++wposRR;
                if (fabsf(rr[0]) <= rr[3] && fabsf(rr[1]) <= rr[3] && rr[2] >= 0 && rr[2] <= rr[3]) ++inRR;
            }
            if (rc[3] > 1e-5f && fabsf(rc[0]) <= rc[3] && fabsf(rc[1]) <= rc[3]) ++inRC;
            if (cr[3] > 1e-5f && fabsf(cr[0]) <= cr[3] && fabsf(cr[1]) <= cr[3]) ++inCR;
            if (cc[3] > 1e-5f && fabsf(cc[0]) <= cc[3] && fabsf(cc[1]) <= cc[3]) ++inCC;
        }
        if (wv[0] < wx0) wx0 = wv[0];
        if (wv[0] > wx1) wx1 = wv[0];
        if (wv[1] < wy0) wy0 = wv[1];
        if (wv[1] > wy1) wy1 = wv[1];
        if (wv[2] < wz0) wz0 = wv[2];
        if (wv[2] > wz1) wz1 = wv[2];
        if (wc[3] > 1e-6f)
        {
            const float x = wc[0] / wc[3], y = wc[1] / wc[3];
            if (x < x0) x0 = x;
            if (x > x1) x1 = x;
            if (y < y0) y0 = y;
            if (y > y1) y1 = y;
        }
        else ++wneg;
    }
    if (imin == 0xffff) imin = 0;

    float maxEdge = 0.0f;
    unsigned bigTris = 0, tris = 0;
    for (unsigned t = 0; t + 2 < icount; ++t)
    {
        const unsigned a = idx[t], b = idx[t + 1], c = idx[t + 2];
        if (a >= nv || b >= nv || c >= nv) continue;
        const float* pa = verts + (size_t)a * 12;
        const float* pb = verts + (size_t)b * 12;
        const float* pc = verts + (size_t)c * 12;
        const float e0 = sqrtf((pb[0]-pa[0])*(pb[0]-pa[0]) + (pb[1]-pa[1])*(pb[1]-pa[1]) + (pb[2]-pa[2])*(pb[2]-pa[2]));
        const float e1 = sqrtf((pc[0]-pb[0])*(pc[0]-pb[0]) + (pc[1]-pb[1])*(pc[1]-pb[1]) + (pc[2]-pb[2])*(pc[2]-pb[2]));
        const float e2 = sqrtf((pc[0]-pa[0])*(pc[0]-pa[0]) + (pc[1]-pa[1])*(pc[1]-pa[1]) + (pc[2]-pa[2])*(pc[2]-pa[2]));
        const float e = fmaxf(e0, fmaxf(e1, e2));
        if (e > maxEdge) maxEdge = e;
        if (e > 20.0f) ++bigTris;
        ++tris;
    }

    float maxArea = 0.0f;
    unsigned coverC = 0, area25 = 0, area50 = 0;
    unsigned bi0 = 0, bi1 = 0, bi2 = 0;
    float bp0[3] = {0, 0, 0}, bp1[3] = {0, 0, 0}, bp2[3] = {0, 0, 0};
    for (unsigned t = 0; t + 2 < icount; ++t)
    {
        const unsigned ia = idx[t], ib = idx[t + 1], ic = idx[t + 2];
        if (ia >= nv || ib >= nv || ic >= nv) continue;
        const unsigned ii[3] = {ia, ib, ic};
        float q[3][2];
        int wok = 1;
        for (int k = 0; k < 3; ++k)
        {
            const float* p = verts + (size_t)ii[k] * 12;
            float wv[4];
            for (int m = 0; m < 4; ++m)
                wv[m] = p[0] * W[0][m] + p[1] * W[1][m] + p[2] * W[2][m] + W[3][m];
            float rr[4];
            for (int j = 0; j < 4; ++j)
                rr[j] = wv[0] * V[0][j] + wv[1] * V[1][j] + wv[2] * V[2][j] + wv[3] * V[3][j];
            if (rr[3] <= 1e-5f) { wok = 0; break; }
            q[k][0] = rr[0] / rr[3];
            q[k][1] = rr[1] / rr[3];
        }
        if (!wok) continue;
        const float ar = fabsf((q[1][0]-q[0][0])*(q[2][1]-q[0][1]) -
                               (q[2][0]-q[0][0])*(q[1][1]-q[0][1])) * 0.5f;

        if (ar > 0.5f) ++area25;
        if (ar > 1.0f) ++area50;

        {
            float d0 = (q[1][1]-q[2][1])*(0.0f-q[2][0]) + (q[2][0]-q[1][0])*(0.0f-q[2][1]);
            float d1 = (q[2][1]-q[0][1])*(0.0f-q[0][0]) + (q[0][0]-q[2][0])*(0.0f-q[0][1]);
            float d2 = (q[0][1]-q[1][1])*(0.0f-q[1][0]) + (q[1][0]-q[0][0])*(0.0f-q[1][1]);
            const bool neg = (d0 < 0 || d1 < 0 || d2 < 0);
            const bool pos = (d0 > 0 || d1 > 0 || d2 > 0);
            if (!(neg && pos)) ++coverC;
        }
        if (ar > maxArea)
        {
            maxArea = ar; bi0 = ia; bi1 = ib; bi2 = ic;
            memcpy(bp0, verts + (size_t)ia * 12, sizeof(bp0));
            memcpy(bp1, verts + (size_t)ib * 12, sizeof(bp1));
            memcpy(bp2, verts + (size_t)ic * 12, sizeof(bp2));
        }
    }
    float lsum = 0.0f;
    for (int r = 19; r <= 24; ++r) lsum += dev->regs_[r][0] + dev->regs_[r][1] + dev->regs_[r][2];
    unsigned nz = 0, nref = 0;
    for (unsigned t = 0; t < icount; ++t)
    {
        const unsigned i = idx[t];
        if (i >= nv) continue;
        const float* p = verts + (size_t)i * 12;
        ++nref;
        if (p[3]*p[3] + p[4]*p[4] + p[5]*p[5] < 1e-6f) ++nz;
    }
    Stage4Log("R0COVER f=%u d=%u tris=%u centre=%u a>0.5=%u a>1.0=%u maxA=%.3f i=%u,%u,%u tex=%d lsum=%.2f nz=%u/%u vc=%.2f,%.2f,%.2f,%.2f p0=%.1f,%.1f,%.1f p1=%.1f,%.1f,%.1f p2=%.1f,%.1f,%.1f",
              g_frame, drawNo, tris, coverC, area25, area50, maxArea, bi0, bi1, bi2,
              dev->curTex_ ? 1 : 0, lsum, nz, nref,
              g_lastVcol[0], g_lastVcol[1], g_lastVcol[2], g_lastVcol[3],
              bp0[0], bp0[1], bp0[2], bp1[0], bp1[1], bp1[2], bp2[0], bp2[1], bp2[2]);
    Stage4Log("R0IDX d=%u type=%d base=%d mv=%u nv=%u si=%u pc=%u ic=%u ib=%u ix=%u..%u oob=%u refs=%u clipneg=%u ndc=%.2f..%.2f,%.2f..%.2f wT=%.2f,%.2f,%.2f wregs=%d c16=%u cam=%.1f,%.1f,%.1f idx0=%u,%u,%u,%u,%u,%u",
              drawNo, type, baseVertex, numVertices, nv, startIndex, primCount, icount, ibBytes,
              imin, imax, oob, refs, wneg, x0, x1, y0, y1,
              out[3], out[7], out[11], dev->worldFromRegs_ ? 1 : 0, dev->g_c16writes,
              dev->regs_[6][0], dev->regs_[6][1], dev->regs_[6][2],
              icount > 0 ? idx[0] : 0, icount > 1 ? idx[1] : 0, icount > 2 ? idx[2] : 0,
              icount > 3 ? idx[3] : 0, icount > 4 ? idx[4] : 0, icount > 5 ? idx[5] : 0);
    Stage4Log("R0BOX d=%u phase=%s model=%.2f..%.2f,%.2f..%.2f,%.2f..%.2f world=%.2f..%.2f,%.2f..%.2f,%.2f..%.2f",
              drawNo, g_where,
              mx0, mx1, my0, my1, mz0, mz1,
              wx0, wx1, wy0, wy1, wz0, wz1);
    Stage4Log("R0CONV d=%u refs=%u wpos=%u RR=%u RC=%u CR=%u CC=%u",
              drawNo, refs, wposRR, inRR, inRC, inCR, inCC);
    Stage4Log("R0EDGE d=%u tris=%u maxEdge=%.2f bigTris=%u", drawNo, tris, maxEdge, bigTris);
}

static void DrawPrepare(R0Device* dev)
{
    R0GlForeign();
    const unsigned numVertices = g_lastNv;
    const float* vcol0 = g_lastVcol;
    float world[16], vp[16];
    BuildWorld(dev, world);
    BuildViewProj(dev, vp);

    glUseProgram(g_prog);

    glUniformMatrix4fv(g_locs.uw, 1, g_colMajor ? GL_FALSE : GL_TRUE, world);
    glUniformMatrix4fv(g_locs.uvp, 1, g_colMajor ? GL_FALSE : GL_TRUE, vp);
    {
        static GLint locC[7] = { -2 };
        static const int regC[7] = { 2, 3, 4, 5, 16, 17, 18 };
        static const char* nameC[7] = { "Uc2", "Uc3", "Uc4", "Uc5", "Uc16", "Uc17", "Uc18" };
        if (locC[0] == -2)
            for (int k = 0; k < 7; ++k) locC[k] = glGetUniformLocation(g_prog, nameC[k]);
        for (int k = 0; k < 7; ++k) glUniform4fv(locC[k], 1, dev->regs_[regC[k]]);
    }
    glUniform4f(g_locs.uc6, dev->regs_[6][0], dev->regs_[6][1], dev->regs_[6][2], dev->regs_[6][3]);
    glUniform4f(g_locs.ufog, dev->regs_[7][0], dev->regs_[7][1], dev->regs_[7][2], dev->regs_[7][3]);
    const bool worldFog = !(dev->regs_[7][2] == 0.0f && dev->regs_[7][3] == 1.0f);
    glUniform1f(g_locs.uuseWorldFog, worldFog ? 1.0f : 0.0f);
    const bool nearFogValid = !(dev->regs_[7][0] == 0.0f && dev->regs_[7][1] == 1.0f);
    glUniform1f(g_locs.ufogOn, dev->rstates_[D3DRS_FOGENABLE] ? 1.0f : 0.0f);
    glUniform4f(g_locs.uambTop, dev->regs_[19][0], dev->regs_[19][1], dev->regs_[19][2], dev->regs_[19][3]);
    glUniform4f(g_locs.uambBot, dev->regs_[20][0], dev->regs_[20][1], dev->regs_[20][2], dev->regs_[20][3]);
    glUniform4f(g_locs.ud0, dev->regs_[21][0], dev->regs_[21][1], dev->regs_[21][2], dev->regs_[21][3]);
    glUniform4f(g_locs.ud0d, dev->regs_[22][0], dev->regs_[22][1], dev->regs_[22][2], dev->regs_[22][3]);
    glUniform4f(g_locs.ud1, dev->regs_[23][0], dev->regs_[23][1], dev->regs_[23][2], dev->regs_[23][3]);
    glUniform4f(g_locs.ud1d, dev->regs_[24][0], dev->regs_[24][1], dev->regs_[24][2], dev->regs_[24][3]);
    glUniform4f(g_locs.uc15, dev->regs_[15][0], dev->regs_[15][1], dev->regs_[15][2], dev->regs_[15][3]);
    glUniform1f(g_locs.uhasNormal, (dev->curDecl_ && dev->curDecl_->hasNormal_) ? 1.0f : 0.0f);
    glUniform1f(g_locs.uyFlip, g_yFlip ? 1.0f : 0.0f);
    glUniform1f(g_locs.uflat, g_flat ? 1.0f : 0.0f);
    {

        float s = 0.0f;
        for (int r = 19; r <= 24; ++r) s += dev->regs_[r][0] + dev->regs_[r][1] + dev->regs_[r][2];
        glUniform1f(g_locs.uprelit, (g_forcePrelit || s <= 0.0f) ? 1.0f : 0.0f);
    }
    glUniform4f(g_locs.fogColor, g_fogCol[0], g_fogCol[1], g_fogCol[2], 1.0f);

    DWORD cull = dev->rstates_[D3DRS_CULLMODE];
    if (g_cullOff || g_skyPass) glDisable(GL_CULL_FACE);
    else
    {
        glEnable(GL_CULL_FACE);

        if (cull == D3DCULL_CW) glFrontFace(GL_CCW);
        else glFrontFace(GL_CW);
        if (cull == D3DCULL_NONE) glDisable(GL_CULL_FACE);
    }
    if (dev->rstates_[D3DRS_ZENABLE] || g_skyLate) glEnable(GL_DEPTH_TEST);
    else glDisable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glDepthMask((dev->rstates_[D3DRS_ZWRITEENABLE] && !g_skyLate) ? GL_TRUE : GL_FALSE);
    if (dev->rstates_[D3DRS_ALPHABLENDENABLE]) { glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); }
    else glDisable(GL_BLEND);

    DWORD op = dev->tstates_[0][D3DTSS_COLOROP];
    bool useTex = dev->curTex_ && op != D3DTOP_DISABLE && g_liveTex.count((const void*)dev->curTex_);
    bool mulVertex = (op != D3DTOP_SELECTARG1);
    glActiveTexture(GL_TEXTURE0);

    glBindTexture(GL_TEXTURE_2D, useTex ? dev->curTex_->GlTexture() : g_whiteTex);
    glUniform1i(g_locs.tex, 0);
    glUniform1f(g_locs.alphaTest, (g_alphaOn && dev->rstates_[D3DRS_ALPHATESTENABLE]) ? 1.0f : 0.0f);
    if (g_alphaOn && dev->rstates_[D3DRS_ALPHATESTENABLE]) ++g_alphaDraws;
    glUniform1f(g_locs.alphaRef, (dev->rstates_[D3DRS_ALPHAREF] & 0xFF) / 255.0f);
    if (g_flat)
    {

        glDisable(GL_DEPTH_TEST);
        glDisable(GL_CULL_FACE);
        glDisable(GL_BLEND);
        useTex = false;
        glUniform1f(g_locs.useTex, 0.0f);
        glUniform1f(g_locs.alphaTest, 0.0f);
    }
    if (g_diag && g_frame == 0 && g_draws <= 2 && !g_flat)
        Stage4Log("R0STATE draw=%u cull=%u cullOn=%d depth=%d alphaTest=%u ref=%u blend=%u texFmt=%u texW=%u texH=%u verts=%u texPtr=%p vcol0=%.2f %.2f %.2f %.2f",
                  g_draws, (unsigned)dev->rstates_[D3DRS_CULLMODE], (int)g_cullOff,
                  (int)dev->rstates_[D3DRS_ZENABLE], (unsigned)dev->rstates_[D3DRS_ALPHATESTENABLE],
                  (unsigned)(dev->rstates_[D3DRS_ALPHAREF] & 0xFF), (unsigned)dev->rstates_[D3DRS_ALPHABLENDENABLE],
                  useTex ? dev->curTex_->fmt : 0u, useTex ? dev->curTex_->w : 0u, useTex ? dev->curTex_->h : 0u,
                  numVertices, (void*)dev->curTex_, vcol0[0], vcol0[1], vcol0[2], vcol0[3]);
}

static unsigned g_r0SliceAt = 0xFFFFu;
extern "C" void R0SetSliceAt(unsigned n) { g_r0SliceAt = n; }

struct R0DrawTrace
{
    bool on;
    unsigned n;
    R0DrawTrace(R0Device* d, int indexed, D3DPRIMITIVETYPE type, unsigned prims, unsigned nv, unsigned drawNo)
        : on(g_drawTraceFrom && g_frame >= g_drawTraceFrom && g_frame < g_drawTraceFrom + 8), n(drawNo)
    {
        if (on)
            Stage4Log("FRAMEDRAW f=%u n=%u iface=%d idx=%d type=%d prims=%u nv=%u vs=%08x ps=%08x posT=%d", g_frame, n,
                      g_ifacePass, indexed, (int)type, prims, nv, d->curVS_ ? d->curVS_->hash : 0u,
                      d->curPS_ ? d->curPS_->hash : 0u, d->curDecl_ ? (int)d->curDecl_->hasPosT_ : -1);
        if (on)
            Stage4Log("FRAMEST n=%u z=%.3f..%.3f zen=%u zw=%u zf=%u bl=%u %u/%u at=%u fog=%u col=%08x | c7 %.5f %.5f %.5f %.5f c8 %.5f %.5f %.3f | p0 %.2f %.2f %.2f %.2f p1 %.2f %.2f %.2f %.2f | tex %p %ux%u",
                      n, g_lastVp.MinZ, g_lastVp.MaxZ, (unsigned)d->rstates_[D3DRS_ZENABLE], (unsigned)d->rstates_[D3DRS_ZWRITEENABLE], (unsigned)d->rstates_[D3DRS_ZFUNC],
                      (unsigned)d->rstates_[D3DRS_ALPHABLENDENABLE], (unsigned)d->rstates_[D3DRS_SRCBLEND], (unsigned)d->rstates_[D3DRS_DESTBLEND],
                      (unsigned)d->rstates_[D3DRS_ALPHATESTENABLE], (unsigned)d->rstates_[D3DRS_FOGENABLE], (unsigned)d->rstates_[D3DRS_FOGCOLOR],
                      d->regs_[7][0], d->regs_[7][1], d->regs_[7][2], d->regs_[7][3], d->regs_[8][0], d->regs_[8][1], d->regs_[8][2],
                      d->pregs_[0][0], d->pregs_[0][1], d->pregs_[0][2], d->pregs_[0][3], d->pregs_[1][0], d->pregs_[1][1], d->pregs_[1][2], d->pregs_[1][3],
                      (void*)d->curTex_, d->curTex_ ? d->curTex_->w : 0u, d->curTex_ ? d->curTex_->h : 0u);
        if (on) TraceTex(d, n);
        if (on)
            Stage4Log("FRAMELT n=%u pos %.0f %.0f %.0f amb %.2f %.2f %.2f / %.2f %.2f %.2f sun %.2f %.2f %.2f dir %.2f %.2f %.2f sun2 %.2f %.2f %.2f c25 %.2f %.2f %.2f c15 %.2f %.2f %.2f %.2f",
                      n, d->regs_[16][3], d->regs_[17][3], d->regs_[18][3],
                      d->regs_[19][0], d->regs_[19][1], d->regs_[19][2], d->regs_[20][0], d->regs_[20][1], d->regs_[20][2],
                      d->regs_[21][0], d->regs_[21][1], d->regs_[21][2], d->regs_[22][0], d->regs_[22][1], d->regs_[22][2],
                      d->regs_[23][0], d->regs_[23][1], d->regs_[23][2], d->regs_[25][0], d->regs_[25][1], d->regs_[25][2],
                      d->regs_[15][0], d->regs_[15][1], d->regs_[15][2], d->regs_[15][3]);
    }
    static void TraceTex(R0Device* d, unsigned n);
    ~R0DrawTrace() { if (on) Stage4Log("FRAMEDRAW f=%u n=%u done", g_frame, n); }
};
void R0DrawTrace::TraceTex(R0Device* d, unsigned n)
{
    char b[400]; int o = 0; b[0] = 0;
    for (int i = 0; i < 4; ++i)
    {
        const void* t = i ? (const void*)d->texs_[i] : (const void*)d->curTex_;
        const bool live = t && g_liveTex.count(t);
        const R0Texture* r = live ? (const R0Texture*)t : 0;
        unsigned px = 0;
        if (r && r->HasL0()) px = r->FirstTexel();
        o += snprintf(b + o, sizeof(b) - o, " | %d %p %s %08x %ux%u f%x px %08x", i, t, !t ? "none" : live ? "live" : "other",
                      r ? r->nameHash_ : 0u, r ? r->w : 0u, r ? r->h : 0u, r ? r->fmt : 0u, px);
        if (o >= (int)sizeof(b) - 90) break;
    }
    Stage4Log("FRAMETX n=%u%s | c33 %.2f %.2f %.2f c34 %.2f %.2f %.2f %.2f c39 %.2f c40 %.2f %.2f %.2f %.2f c41 %.4f %.4f %.4f %.4f", n, b,
              d->regs_[33][0], d->regs_[33][1], d->regs_[33][2], d->regs_[34][0], d->regs_[34][1], d->regs_[34][2], d->regs_[34][3], d->regs_[39][0],
              d->regs_[40][0], d->regs_[40][1], d->regs_[40][2], d->regs_[40][3], d->regs_[41][0], d->regs_[41][1], d->regs_[41][2], d->regs_[41][3]);
}

static int g_holdPresent = 0; static unsigned g_holdFrames = 0; static double g_holdStart = 0.0;
extern "C" void R0HoldPresent(void)
{
    if (g_holdPresent) return;
    g_holdPresent = 1; g_holdFrames = 0; g_holdStart = Stage2NowMs();
}
static int g_loadScr = 1;
extern "C" void R0SetLoadScr(int v) { g_loadScr = v; }
static unsigned g_posTDraws = 0;
extern "C" { extern int g_r0BlurDbg; }
static int g_postRt = 0;
extern "C" void R0SetPostRt(int v) { g_postRt = v; }
static GLuint g_progPosT = 0;
static GLint g_ptArg[4] = { -1, -1, -1, -1 }, g_ptTexA = -1, g_ptDiff = -1;
static GLint g_ptCmode = -1, g_ptAmode = -1, g_ptTex = -1, g_ptAT = -1, g_ptARef = -1;

static const char* kPosTVertCg = R"(
float4 main(float4 aPos : POSITION, float2 aUV : TEXCOORD0, float4 aColor : COLOR,
    out float2 vUV : TEXCOORD0, out float4 vD0 : COLOR) : POSITION
{
    vUV = aUV;
    vD0 = aColor;
    return aPos;
}
)";

static const char* kPosTFragCg = R"(
uniform sampler2D Utex;
uniform float4 Uarg0;
uniform float4 Uarg1;
uniform float4 Uarg2;
uniform float4 Uarg3;
uniform float4 UtexA;
uniform float4 Udiff;
uniform float Ucmode;
uniform float Uamode;
uniform float UalphaTest;
uniform float UalphaRef;

float4 Mix4(float mode, float4 a, float4 b)
{
    if (mode < 0.5f) return a;
    if (mode < 1.5f) return b;
    if (mode < 2.5f) return a * b;
    if (mode < 3.5f) return a + b;
    if (mode < 4.5f) return float4(1.0f, 1.0f, 1.0f, 1.0f);
    return a * b * 2.0f;
}
float4 main(float2 vUV : TEXCOORD0, float4 vD0 : COLOR) : COLOR
{
    float4 t = tex2D(Utex, vUV);
    float4 a = UtexA.x > 0.5f ? t : (Udiff.x > 0.5f ? vD0 : Uarg0);
    float4 b = UtexA.y > 0.5f ? t : (Udiff.y > 0.5f ? vD0 : Uarg1);
    float4 c = UtexA.z > 0.5f ? t : (Udiff.z > 0.5f ? vD0 : Uarg2);
    float4 d = UtexA.w > 0.5f ? t : (Udiff.w > 0.5f ? vD0 : Uarg3);
    float4 cc = Mix4(Ucmode, a, b);
    float4 ac = Mix4(Uamode, c, d);
    float4 o = float4(cc.rgb, ac.a);
    if (UalphaTest > 0.5f && o.a < UalphaRef) discard;
    return o;
}
)";

static int PosTMixMode(DWORD op)
{
    switch (op)
    {
    case D3DTOP_SELECTARG1: return 0;
    case D3DTOP_SELECTARG2: return 1;
    case D3DTOP_ADD: return 3;
    case D3DTOP_DISABLE: return 4;
    case D3DTOP_MODULATE2X: return 5;
    default: return 2;
    }
}

extern "C" { extern void* gxm_color_surfaces_addr[]; extern unsigned int gxm_front_buffer_index; SceGxmTexture* vglGetGxmTexture(GLenum target); }
static const void* g_prevFrameTex = 0;
static GLuint g_prevGl = 0, g_progPrev = 0;
static GLint g_pvTex = -1, g_pvMask = -1, g_pvAmt = -1;
static unsigned g_prevDraws = 0;
void R0SetPrevFrameTexCpp(void* t) { g_prevFrameTex = t; }
static const char* kPrevVertCg = R"(
float4 main(float4 aPos : POSITION, float2 aUV : TEXCOORD0, out float2 vUV : TEXCOORD0, out float2 vM : TEXCOORD1) : POSITION
{
    vUV = aUV;
    vM = float2(aPos.x * 0.5f + 0.5f, 0.5f - aPos.y * 0.5f);
    return aPos;
}
)";
static const char* kPrevFragCg = R"(
uniform sampler2D Utex;
uniform sampler2D Umask;
uniform float4 Uamt;
float4 main(float2 vUV : TEXCOORD0, float2 vM : TEXCOORD1) : COLOR
{
    return float4(tex2D(Utex, vUV).rgb * Uamt.rgb, Uamt.a * tex2D(Umask, vM).a);
}
)";

static bool R0DrawPrevFrame(const float* v, unsigned nv, bool strip, DWORD tf, R0Texture* mask, GLuint base)
{
    if (!g_progPrev) return true;
    R0GlForeign();
    glUseProgram(g_progPrev);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, mask ? mask->GlTexture() : g_whiteTex);
    glActiveTexture(GL_TEXTURE0);
    if (!g_prevGl)
    {
        static const unsigned kBlack[64] = { 0 };
        glGenTextures(1, &g_prevGl);
        glBindTexture(GL_TEXTURE_2D, g_prevGl);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 8, 8, 0, GL_RGBA, GL_UNSIGNED_BYTE, kBlack);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    }
    glBindTexture(GL_TEXTURE_2D, base ? base : g_prevGl);
    SceGxmTexture* g = base ? 0 : vglGetGxmTexture(GL_TEXTURE_2D);
    if (g)
    {
        {
            static float s_ema = -1.0f; static unsigned s_dark = 0, s_n = 0;
            const unsigned* px = (const unsigned*)gxm_color_surfaces_addr[gxm_front_buffer_index];
            unsigned sum = 0;
            for (int yy = 0; yy < 9; ++yy) for (int xx = 0; xx < 16; ++xx)
            { const unsigned c = px[(size_t)(40 + yy * 50) * 960 + 30 + xx * 56]; sum += (c & 255) + (c >> 8 & 255) + (c >> 16 & 255); }
            const float m = sum / (144.0f * 3.0f);
            if (s_ema >= 0.0f && m < s_ema * 0.7f && s_dark++ < 200)
                Stage4Log("R0MBDARK frame=%u front=%u mean=%.1f ema=%.1f", g_frame, gxm_front_buffer_index, m, s_ema);
            s_ema = s_ema < 0.0f ? m : s_ema * 0.9f + m * 0.1f;
            if ((++s_n % 600) == 0) Stage4Log("R0MBDARK stat n=%u dark=%u ema=%.1f", s_n, s_dark, s_ema);
        }
        sceGxmTextureInitLinear(g, gxm_color_surfaces_addr[gxm_front_buffer_index], SCE_GXM_TEXTURE_FORMAT_A8B8G8R8, R0_W, R0_H, 0);
        sceGxmTextureSetMinFilter(g, SCE_GXM_TEXTURE_FILTER_LINEAR);
        sceGxmTextureSetMagFilter(g, SCE_GXM_TEXTURE_FILTER_LINEAR);
        sceGxmTextureSetUAddrMode(g, SCE_GXM_TEXTURE_ADDR_CLAMP);
        sceGxmTextureSetVAddrMode(g, SCE_GXM_TEXTURE_ADDR_CLAMP);
    }
    glUniform1i(g_pvTex, 0);
    glUniform1i(g_pvMask, 1);
    glUniform4f(g_pvAmt, ((tf >> 16) & 255) / 255.0f, ((tf >> 8) & 255) / 255.0f, (tf & 255) / 255.0f, (tf >> 24) / 255.0f);
    glDisable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    static GLuint s_vbo = 0;
    UploadFloatVbo(s_vbo, v, nv * 10 * sizeof(float));
    glBindBuffer(GL_ARRAY_BUFFER, s_vbo);
    for (int a = 1; a < 8; ++a) glDisableVertexAttribArray(a);
    glEnableVertexAttribArray(0);
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, 40, (const void*)0);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 40, (const void*)16);
    glDrawArrays(strip ? GL_TRIANGLE_STRIP : GL_TRIANGLES, 0, nv);
    glDepthMask(GL_TRUE);
    if (base) { static unsigned n; if ((n++ % 300) == 0) Stage4Log("R0SCOPE draw=%u frame=%u tf=%08x mask=%d err=0x%04x", n, g_frame, (unsigned)tf, mask ? 1 : 0, (unsigned)glGetError()); }
    else if ((g_prevDraws++ % 300) == 0)
        Stage4Log("R0MBLUR draw=%u frame=%u amount=%.2f mask=%d err=0x%04x", g_prevDraws, g_frame, (tf >> 24) / 255.0, mask ? 1 : 0, (unsigned)glGetError());
    return true;
}

extern "C" { unsigned g_r0MovieSerial = 0; int g_r0MovieFill = 0; int g_r0MovieBg = 0; int g_r0MovieFull = 0; }
extern "C" int R0MovieFrame(const unsigned char** y, const unsigned char** u, const unsigned char** v, int* w, int* h);
static const char* kMovieVertCg = R"(
float4 main(float4 aPos : POSITION, float2 aUV : TEXCOORD0, out float2 vUV : TEXCOORD0) : POSITION
{
    vUV = aUV;
    return aPos;
}
)";
static const char* kMovieFragCg = R"(
uniform sampler2D Uy;
uniform sampler2D Uu;
uniform sampler2D Uv;
uniform float4 Ur;
float4 main(float2 vUV : TEXCOORD0) : COLOR
{
    float y = (tex2D(Uy, vUV).r - Ur.x) * Ur.y;
    float u = (tex2D(Uu, vUV).r - 0.5f) * Ur.z;
    float v = (tex2D(Uv, vUV).r - 0.5f) * Ur.z;
    return float4(saturate(y + 1.5960f * v), saturate(y - 0.3918f * u - 0.8130f * v), saturate(y + 2.0172f * u), 1.0f);
}
)";
static bool CompileCg(GLuint sh, const char* src, const char* what);
extern "C" void R0MovieDraw(void)
{
    if (R0MtRec()) { R0MtRecHook(MT_MOVIE, 0); return; }
    static GLuint prog = 0, tex[3] = { 0, 0, 0 }, vbo = 0;
    static GLint uy = -1, uu = -1, uv = -1, ur = -1;
    static int failed = 0, tw = 0, th = 0, haveFrame = 0;
    static unsigned draws = 0;
    if (failed) return;
    if (!prog)
    {
        const GLuint vs = glCreateShader(GL_CG_VERTEX_SHADER_EXT), fs = glCreateShader(GL_CG_FRAGMENT_SHADER_EXT);
        if (!CompileCg(vs, kMovieVertCg, "movie vertex") || !CompileCg(fs, kMovieFragCg, "movie fragment")) { failed = 1; return; }
        prog = glCreateProgram();
        glAttachShader(prog, vs);
        glAttachShader(prog, fs);
        glBindAttribLocation(prog, 0, "aPos");
        glBindAttribLocation(prog, 2, "aUV");
        glLinkProgram(prog);
        GLint linked = 0;
        glGetProgramiv(prog, GL_LINK_STATUS, &linked);
        if (!linked) { Stage4Log("IGMOVIE program failed to link"); failed = 1; prog = 0; return; }
        uy = glGetUniformLocation(prog, "Uy");
        uu = glGetUniformLocation(prog, "Uu");
        uv = glGetUniformLocation(prog, "Uv");
        ur = glGetUniformLocation(prog, "Ur");
        glGenTextures(3, tex);
        for (int i = 0; i < 3; ++i)
        {
            glBindTexture(GL_TEXTURE_2D, tex[i]);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        }
    }
    R0GlForeign();
    const unsigned char *py = 0, *pu = 0, *pv = 0;
    int w = 0, h = 0;
    static unsigned s_serial = 0; static bool s_whole = false;
    static unsigned s_drawSerial = 0;
    if (s_drawSerial != g_r0MovieSerial)
    {

        s_drawSerial = g_r0MovieSerial;
        if (haveFrame) Stage4Log("R0MOVIEFIRST new movie, last picture of the one before dropped");
        haveFrame = 0;
    }
    {

        static unsigned long long s_lastTick = 0;
        const unsigned long long now = R0NowUs();
        if (!g_r0MovieBg && now - s_lastTick > 1000000ull)
        {
            s_lastTick = now;
            sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DISABLE_OLED_DIMMING);
        }
    }
    if (R0MovieFrame(&py, &pu, &pv, &w, &h) && py && w > 0 && h > 0)
    {
        const unsigned char* planes[3] = { py, pu, pv };
        for (int i = 0; i < 3; ++i)
        {
            const int pw = i ? w / 2 : w, ph = i ? h / 2 : h;
            glBindTexture(GL_TEXTURE_2D, tex[i]);
            if (w != tw || h != th) glTexImage2D(GL_TEXTURE_2D, 0, GL_LUMINANCE, pw, ph, 0, GL_LUMINANCE, GL_UNSIGNED_BYTE, planes[i]);
            else glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, pw, ph, GL_LUMINANCE, GL_UNSIGNED_BYTE, planes[i]);
        }
        tw = w; th = h; haveFrame = 1;

        if (s_serial != g_r0MovieSerial) { s_serial = g_r0MovieSerial; s_whole = false; }
        const int cut = (int)(((float)h - (float)w * R0_H / R0_W) * 0.5f);
        if (!s_whole && !g_r0MovieFill && cut > 8)
        {
            int lit = 0;
            for (int k = 1; k <= 3; ++k)
            {
                const unsigned char *a = py + (cut * k / 4) * w, *b = py + (h - 1 - cut * k / 4) * w;
                for (int x = 0; x < w; x += 4) lit += (a[x] > 48) + (b[x] > 48);
            }
            if (lit >= 8) { s_whole = true; Stage4Log("R0MOVIEFILL movie %dx%d has a picture in the rows to be cut (%d) - shown whole", w, h, lit); }
        }
    }
    glDisable(GL_SCISSOR_TEST);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    if (!haveFrame) return;
    float sx = 1.0f, sy = 1.0f;
    const float va = (float)tw / (float)th, sa = (float)R0_W / (float)R0_H;
    if (va > sa) sy = sa / va; else sx = va / sa;
    if (g_r0MovieBg && va > sa) { sx = va / sa; sy = 1.0f; }

    {
        static int s_old = -1;
        if (s_old < 0)
        {
            FILE* f = fopen("ux0:data/swbf2/moviefillold.txt", "rb");
            if (f) fclose(f);
            s_old = f ? 1 : 0;
            Stage4Log("R0MOVIEFILL fill the screen width with 4:3 movies: %s", s_old ? "OFF (moviefillold.txt)" : "on");
        }
        if (!s_old && !s_whole && va < sa && va > 1.2f && va < 1.45f)
        {
            static int s_fillW = 0, s_fillH = 0;
            if (s_fillW != tw || s_fillH != th)
            {
                s_fillW = tw; s_fillH = th;
                Stage4Log("R0MOVIEFILL movie %dx%d on %dx%d: shown rows %.0f of %d", tw, th, R0_W, R0_H,
                          (float)th * va / sa, th);
            }
            sx = 1.0f;
            sy = sa / va;
        }
    }
    const float q[] = {
        -sx, -sy, 0.0f, 1.0f, 0.0f, 1.0f,
         sx, -sy, 0.0f, 1.0f, 1.0f, 1.0f,
        -sx,  sy, 0.0f, 1.0f, 0.0f, 0.0f,
         sx,  sy, 0.0f, 1.0f, 1.0f, 0.0f,
    };
    glUseProgram(prog);
    for (int i = 2; i >= 0; --i) { glActiveTexture(GL_TEXTURE0 + i); glBindTexture(GL_TEXTURE_2D, tex[i]); }
    glUniform1i(uy, 0);
    glUniform1i(uu, 1);
    glUniform1i(uv, 2);
    if (g_r0MovieFull) glUniform4f(ur, 0.0f, 1.0f, 0.8784f, 0.0f);
    else glUniform4f(ur, 0.0625f, 1.1644f, 1.0f, 0.0f);
    glDisable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    glDisable(GL_CULL_FACE);
    glDisable(GL_BLEND);
    UploadFloatVbo(vbo, q, sizeof(q));
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    for (int a = 1; a < 8; ++a) glDisableVertexAttribArray(a);
    glEnableVertexAttribArray(0);
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, 24, (const void*)0);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 24, (const void*)16);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    glDepthMask(GL_TRUE);
    if ((draws++ % 120) == 0) Stage4Log("IGMOVIE draw=%u %dx%d err=0x%04x", draws, tw, th, (unsigned)glGetError());
}

static int g_flareClr2 = 1; extern "C" void R0SetFlareClr2(int on) { g_flareClr2 = on; }
static bool StageSamplesTex(DWORD op, DWORD a1, DWORD a2)
{
    if (op == D3DTOP_DISABLE) return false;
    if (op == D3DTOP_SELECTARG1) return (a1 & 0x0F) == D3DTA_TEXTURE;
    if (op == D3DTOP_SELECTARG2) return (a2 & 0x0F) == D3DTA_TEXTURE;
    return (a1 & 0x0F) == D3DTA_TEXTURE || (a2 & 0x0F) == D3DTA_TEXTURE;
}
bool R0Device::DrawPosT(D3DPRIMITIVETYPE Type, bool indexed, int baseVertex, unsigned numVertices,
                        unsigned startIndex, unsigned startVertex, unsigned primCount)
{
    if (!g_progPosT) return false;

    if ((!g_flareClr2 || StageSamplesTex(tstates_[0][D3DTSS_COLOROP], tstates_[0][D3DTSS_COLORARG1], tstates_[0][D3DTSS_COLORARG2]) ||
         StageSamplesTex(tstates_[0][D3DTSS_ALPHAOP], tstates_[0][D3DTSS_ALPHAARG1], tstates_[0][D3DTSS_ALPHAARG2])) &&
        !g_postRt && curTex_ && curTex_ != g_prevFrameTex && g_liveTex.count((const void*)curTex_) && curTex_->rt_ &&
        !(tstates_[1][D3DTSS_ALPHAOP] == D3DTOP_MODULATE && tstates_[1][D3DTSS_COLOROP] == D3DTOP_SELECTARG1 && texs_[1]))
        return false;
    const bool strip = (Type == D3DPT_TRIANGLESTRIP);
    const unsigned count = strip ? primCount + 2 : primCount * 3;
    const unsigned vbase = indexed ? (unsigned)baseVertex : 0u;
    const unsigned nv = indexed ? numVertices : (startVertex + count);
    if (!curVB_ || !curDecl_ || !vbStride_ || !nv) return false;

    int iPos = -1, iUv = -1, iCol = -1;
    unsigned posType = 0, uvType = 0, colType = 0;
    for (size_t i = 0; i < curDecl_->elems.size(); ++i)
    {
        const D3DVERTEXELEMENT9& e = curDecl_->elems[i];
        if (e.Usage == D3DDECLUSAGE_POSITIONT && iPos < 0) { iPos = (int)i; posType = e.Type; }
        else if (e.Usage == D3DDECLUSAGE_TEXCOORD && e.UsageIndex == 0 && iUv < 0) { iUv = (int)i; uvType = e.Type; }
        else if (e.Usage == D3DDECLUSAGE_COLOR && e.UsageIndex == 0 && iCol < 0) { iCol = (int)i; colType = e.Type; }
    }
    if (iPos < 0 || (posType != D3DDECLTYPE_FLOAT4 && posType != D3DDECLTYPE_FLOAT3)) return false;

    const unsigned char* base = curVB_->data_.data();
    const size_t bytes = curVB_->data_.size();
    const size_t vstart = (size_t)vbOffset_ + (size_t)vbase * vbStride_;
    if (vstart + (size_t)nv * vbStride_ > bytes) return false;

    const float k = g_vpScale > 0.0f ? g_vpScale : 1.0f;
    float vpx = 0.0f, vpy = 0.0f, vpw = (float)g_rtW / k, vph = (float)g_rtH / k;
    if (g_haveVp)
    {
        vpx = g_lastVp.X; vpy = g_lastVp.Y;
        vpw = g_lastVp.Width; vph = g_lastVp.Height;
    }
    if (vpw < 1.0f) vpw = 1.0f;
    if (vph < 1.0f) vph = 1.0f;

    std::vector<float, R0Alloc<float> > v;
    v.resize((size_t)nv * 10);
    float* o = v.data();
    for (unsigned i = 0; i < nv; ++i, o += 10)
    {
        const unsigned char* p = base + vstart + (size_t)i * vbStride_;
        const unsigned char* q = p + curDecl_->elems[iPos].Offset;
        float x = 0, y = 0, z = 0, rhw = 1.0f;
        memcpy(&x, q, 4);
        memcpy(&y, q + 4, 4);
        memcpy(&z, q + 8, 4);
        if (posType == D3DDECLTYPE_FLOAT4) memcpy(&rhw, q + 12, 4);
        if (rhw == 0.0f) rhw = 1.0f;
        const float w = 1.0f / rhw;
        o[0] = ((x - vpx) * (2.0f / vpw) - 1.0f) * w;
        o[1] = (1.0f - (y - vpy) * (2.0f / vph)) * w;
        o[2] = (2.0f * z - 1.0f) * w;
        o[3] = w;
        float u = 0.0f, vv = 0.0f;
        if (iUv >= 0)
        {
            const unsigned char* r = p + curDecl_->elems[iUv].Offset;
            if (uvType == D3DDECLTYPE_FLOAT2) { memcpy(&u, r, 4); memcpy(&vv, r + 4, 4); }
            else if (uvType == D3DDECLTYPE_FLOAT3 || uvType == D3DDECLTYPE_FLOAT4) { memcpy(&u, r, 8); }
        }
        o[4] = u; o[5] = vv;
        float cr = 1.0f, cg = 1.0f, cb = 1.0f, ca = 1.0f;
        if (iCol >= 0 && colType == D3DDECLTYPE_D3DCOLOR)
        {
            const unsigned char* r = p + curDecl_->elems[iCol].Offset;
            cb = r[0] / 255.0f; cg = r[1] / 255.0f; cr = r[2] / 255.0f; ca = r[3] / 255.0f;
        }
        o[6] = cr; o[7] = cg; o[8] = cb; o[9] = ca;
    }

    if (!g_r0HaloOld && !indexed && g_vpScale < 1.0f && g_curFbo == g_worldFbo && (rstates_[D3DRS_COLORWRITEENABLE] & 0xF) == 8 && !rstates_[D3DRS_ALPHABLENDENABLE] &&
        !StageSamplesTex(tstates_[0][D3DTSS_ALPHAOP], tstates_[0][D3DTSS_ALPHAARG1], tstates_[0][D3DTSS_ALPHAARG2]) && !(rstates_[D3DRS_TEXTUREFACTOR] >> 24))
    {
        const unsigned per = strip ? 4 : 6;
        for (unsigned b = startVertex; b + per <= startVertex + count; b += per)
        {
            float* q = v.data() + (size_t)b * 10; float cx = 0.0f, cy = 0.0f;
            float x0 = 9e9f, x1 = -9e9f, y0 = 9e9f, y1 = -9e9f;
            for (unsigned i = 0; i < per; ++i) { const float* r = q + i * 10; if (r[0] < x0) x0 = r[0]; if (r[0] > x1) x1 = r[0]; if (r[1] < y0) y0 = r[1]; if (r[1] > y1) y1 = r[1]; }
            cx = (x0 + x1) * 0.5f; cy = (y0 + y1) * 0.5f;
            for (unsigned i = 0; i < per; ++i) { float* r = q + i * 10; r[0] += (r[0] < cx ? -2.0f : 2.0f) / vpw; r[1] += (r[1] < cy ? -2.0f : 2.0f) / vph; }
            ++g_haloWide;
        }
    }

    {

        static unsigned s_ndcLog = 0;
        if (nv >= 3 && (s_ndcLog < 6 || (s_ndcLog % 600) == 0))
        {
            float x0 = 9e9f, x1 = -9e9f, y0 = 9e9f, y1 = -9e9f;
            for (unsigned i = 0; i < nv; ++i)
            {
                const float* q = v.data() + (size_t)i * 10;
                const float w = q[3] != 0.0f ? q[3] : 1.0f;
                const float x = q[0] / w, y = q[1] / w;
                if (x < x0) x0 = x; if (x > x1) x1 = x; if (y < y0) y0 = y; if (y > y1) y1 = y;
            }
            Stage4Log("R0POST ndc x=%.2f..%.2f y=%.2f..%.2f scale=%.2f prev=%d frame=%u", x0, x1, y0, y1, k,
                      (g_prevFrameTex && (const void*)curTex_ == g_prevFrameTex) ? 1 : 0, g_frame);
        }
        ++s_ndcLog;
    }
    if (g_prevFrameTex && (const void*)curTex_ == g_prevFrameTex)
        return R0DrawPrevFrame(v.data(), nv, strip, rstates_[D3DRS_TEXTUREFACTOR], g_liveTex.count((const void*)texs_[1]) ? texs_[1] : 0, 0);

    if (tstates_[1][D3DTSS_ALPHAOP] == D3DTOP_MODULATE && tstates_[1][D3DTSS_COLOROP] == D3DTOP_SELECTARG1 &&
        texs_[1] && g_liveTex.count((const void*)texs_[1]) && curTex_ && g_liveTex.count((const void*)curTex_))
        return R0DrawPrevFrame(v.data(), nv, strip, rstates_[D3DRS_TEXTUREFACTOR], texs_[1], curTex_->GlTexture());

    float arg[4][4];
    float isTex[4] = { 0, 0, 0, 0 }, isDiff[4] = { 0, 0, 0, 0 };
    {
        const DWORD rs[4] =
        {
            tstates_[0][D3DTSS_COLORARG1], tstates_[0][D3DTSS_COLORARG2],
            tstates_[0][D3DTSS_ALPHAARG1], tstates_[0][D3DTSS_ALPHAARG2]
        };
        const DWORD tf = rstates_[D3DRS_TEXTUREFACTOR];
        for (int a = 0; a < 4; ++a)
        {
            arg[a][0] = arg[a][1] = arg[a][2] = arg[a][3] = 1.0f;
            switch (rs[a] & 0x0F)
            {
            case D3DTA_TEXTURE: isTex[a] = 1.0f; break;
            case D3DTA_TFACTOR:
                arg[a][0] = ((tf >> 16) & 0xFF) / 255.0f;
                arg[a][1] = ((tf >> 8) & 0xFF) / 255.0f;
                arg[a][2] = (tf & 0xFF) / 255.0f;
                arg[a][3] = ((tf >> 24) & 0xFF) / 255.0f;
                break;
            case D3DTA_DIFFUSE:
            case D3DTA_CURRENT:
                isDiff[a] = 1.0f;
                break;
            default: break;
            }
        }
    }
    const int cmode = PosTMixMode(tstates_[0][D3DTSS_COLOROP]);
    const int amode = PosTMixMode(tstates_[0][D3DTSS_ALPHAOP]);
    const bool useTex = curTex_ && tstates_[0][D3DTSS_COLOROP] != D3DTOP_DISABLE &&
                        g_liveTex.count((const void*)curTex_) != 0;

    if (g_stretchLog && (g_frame % 300) == 0 && curTex_)
    {
        float u0 = 9e9f, u1 = -9e9f, v0 = 9e9f, v1 = -9e9f;
        for (unsigned i = 0; i < nv; ++i) { const float* q = v.data() + (size_t)i * 10; if (q[4] < u0) u0 = q[4]; if (q[4] > u1) u1 = q[4]; if (q[5] < v0) v0 = q[5]; if (q[5] > v1) v1 = q[5]; }
        Stage4Log("R0POSTT f=%u tex=%p live=%d rt=%d %dx%d useTex=%d cop=%u aop=%u a1=%u a2=%u cmode=%d amode=%d tf=%08x blend=%u uv=%.3f..%.3f,%.3f..%.3f nv=%u cm=%x",
                  g_frame, (void*)curTex_, (int)g_liveTex.count((const void*)curTex_), g_liveTex.count((const void*)curTex_) ? (int)curTex_->rt_ : -1,
                  g_liveTex.count((const void*)curTex_) ? (int)curTex_->w : -1, g_liveTex.count((const void*)curTex_) ? (int)curTex_->h : -1, (int)useTex,
                  (unsigned)tstates_[0][D3DTSS_COLOROP], (unsigned)tstates_[0][D3DTSS_ALPHAOP], (unsigned)tstates_[0][D3DTSS_COLORARG1], (unsigned)tstates_[0][D3DTSS_COLORARG2],
                  cmode, amode, (unsigned)rstates_[D3DRS_TEXTUREFACTOR], (unsigned)rstates_[D3DRS_ALPHABLENDENABLE], u0, u1, v0, v1, nv, (unsigned)(rstates_[D3DRS_COLORWRITEENABLE] & 0xF));
        for (unsigned i = (indexed ? 0u : startVertex); i < nv && i < (indexed ? 0u : startVertex) + 4; ++i) { const float* q = v.data() + (size_t)i * 10;
            Stage4Log("R0POSTT  v%u clip=%.3f,%.3f,%.3f,%.3f uv=%.3f,%.3f col=%.2f,%.2f,%.2f,%.2f", i, q[0], q[1], q[2], q[3], q[4], q[5], q[6], q[7], q[8], q[9]); }
        Stage4Log("R0POSTT  indexed=%d strip=%d vbase=%u vbOff=%u stride=%u", (int)indexed, (int)strip, (unsigned)vbase, (unsigned)vbOffset_, (unsigned)vbStride_);
        if (g_liveTex.count((const void*)curTex_) && curTex_->rt_)
        {
            unsigned char px[4] = { 9, 9, 9, 9 };
            const int rx = (int)(0.12f * curTex_->w), ry = (int)(0.12f * curTex_->h);
            glFinish();
            glBindFramebuffer(GL_FRAMEBUFFER, curTex_->fbo_);
            glReadPixels(rx, ry, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, px); glReadPixels(rx, ry, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, px);
            glBindFramebuffer(GL_FRAMEBUFFER, g_curFbo);
            Stage4Log("R0POSTT  texpix(%d,%d)=%u,%u,%u,%u glid=%u fbo=%u gltex=%u", rx, ry, px[0], px[1], px[2], px[3], (unsigned)curTex_->glid_, (unsigned)curTex_->fbo_, (unsigned)curTex_->GlTexture());
        }
    }
    if (g_r0BlurDbg == 4 && useTex && curTex_->rt_)
    {
        const unsigned f0 = indexed ? 0u : startVertex;
        return R0DrawPrevFrame(v.data() + (size_t)f0 * 10, indexed ? nv : count, strip, rstates_[D3DRS_TEXTUREFACTOR], 0, curTex_->GlTexture());
    }

    R0GlForeign();
    glUseProgram(g_progPosT);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, (useTex && !(g_r0BlurDbg == 3 && curTex_->rt_)) ? curTex_->GlTexture() : g_whiteTex);
    glUniform1i(g_ptTex, 0);
    for (int a = 0; a < 4; ++a)
    {
        glUniform4f(g_ptArg[a], arg[a][0], arg[a][1], arg[a][2], arg[a][3]);

    }
    glUniform4f(g_ptTexA, isTex[0], isTex[1], isTex[2], isTex[3]);
    glUniform4f(g_ptDiff, isDiff[0], isDiff[1], isDiff[2], isDiff[3]);
    glUniform1f(g_ptCmode, (float)cmode);
    glUniform1f(g_ptAmode, (float)amode);
    const bool at = g_alphaOn && rstates_[D3DRS_ALPHATESTENABLE];
    glUniform1f(g_ptAT, at ? 1.0f : 0.0f);
    glUniform1f(g_ptARef, (rstates_[D3DRS_ALPHAREF] & 0xFF) / 255.0f);
    if (at) ++g_alphaDraws;
    if (rstates_[D3DRS_ZENABLE] || g_skyLate) glEnable(GL_DEPTH_TEST); else glDisable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glDepthMask((rstates_[D3DRS_ZWRITEENABLE] && !g_skyLate) ? GL_TRUE : GL_FALSE);
    const DWORD cull = rstates_[D3DRS_CULLMODE];
    if (cull == D3DCULL_NONE || g_cullOff || g_skyPass) glDisable(GL_CULL_FACE);
    else
    {
        glEnable(GL_CULL_FACE);
        if (cull == D3DCULL_CW) glFrontFace(GL_CCW); else glFrontFace(GL_CW);
    }
    if (rstates_[D3DRS_ALPHABLENDENABLE]) { glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); }
    else glDisable(GL_BLEND);

    {
        const int cm = (int)(rstates_[D3DRS_COLORWRITEENABLE] & 0xF);
        glColorMask((cm & 1) != 0, (cm & 2) != 0, (cm & 4) != 0, (cm & 8) != 0);
        if (g_flareLogPosT && cm != 0xF) { static unsigned n; if ((n++ % 120) == 0) Stage4Log("FLAREOCC posT cm=%x a1=%u a2=%u c1=%u tex=%p live=%d tf=%08x blend=%u src=%u dst=%u z=%u zfunc=%u tss0=%u/%u nv=%u", cm, (unsigned)tstates_[0][D3DTSS_ALPHAARG1], (unsigned)tstates_[0][D3DTSS_ALPHAARG2], (unsigned)tstates_[0][D3DTSS_COLORARG1], (void*)curTex_, curTex_ ? (int)g_liveTex.count((const void*)curTex_) : -1, (unsigned)rstates_[D3DRS_TEXTUREFACTOR], (unsigned)rstates_[D3DRS_ALPHABLENDENABLE], (unsigned)rstates_[D3DRS_SRCBLEND], (unsigned)rstates_[D3DRS_DESTBLEND], (unsigned)rstates_[D3DRS_ZENABLE], (unsigned)rstates_[D3DRS_ZFUNC], (unsigned)tstates_[0][D3DTSS_COLOROP], (unsigned)tstates_[0][D3DTSS_ALPHAOP], nv); }
    }

    static GLuint s_posTVbo = 0, s_posTIbo = 0;

    const unsigned firstV = indexed ? 0u : startVertex;
    if (firstV) UploadFloatVbo(s_posTVbo, v.data() + (size_t)firstV * 10, (size_t)count * 10 * sizeof(float));
    else UploadFloatVbo(s_posTVbo, v.data(), v.size() * sizeof(float));
    glBindBuffer(GL_ARRAY_BUFFER, s_posTVbo);
    const GLsizei stride = 10 * sizeof(float);
    glEnableVertexAttribArray(0);
    glDisableVertexAttribArray(1);
    glEnableVertexAttribArray(2);
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, stride, (const void*)0);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, stride, (const void*)(4 * sizeof(float)));
    glVertexAttribPointer(3, 4, GL_FLOAT, GL_FALSE, stride, (const void*)(6 * sizeof(float)));
    if (indexed && curIB_)
    {

        const unsigned isz = (curIB_->fmt_ == D3DFMT_INDEX32) ? 4u : 2u;
        const size_t ibBytes = curIB_->data_.size();
        if ((size_t)(startIndex + count) * isz > ibBytes) return false;
        UploadIndexVbo(s_posTIbo, curIB_->data_.data() + (size_t)startIndex * isz, (size_t)count * isz);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, s_posTIbo);
        glDrawElements(strip ? GL_TRIANGLE_STRIP : GL_TRIANGLES, (GLsizei)count,
                       isz == 4 ? GL_UNSIGNED_INT : GL_UNSIGNED_SHORT, (const void*)0);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    }
    else
        glDrawArrays(strip ? GL_TRIANGLE_STRIP : GL_TRIANGLES, 0, (GLsizei)count);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    g_tris += primCount;
    ++g_posTDraws; ++g_holdDraws;
    R0Mark("DrawPosT drawn");
    return true;
}

extern "C" { extern SceGxmContext* gxm_context; }
int g_r0LcBad = 0;
int g_r0LightClipOld = 0; static bool g_r0LightClipSkip = false;
static unsigned g_lcDraws = 0, g_lcSkipped = 0; static double g_lcArea = 0.0;
static bool R0LightClipOn(unsigned v)
{
    if (g_r0LightClipOld || g_curFbo != g_worldFbo || g_worldPend || !vglFramebufferSceneActive(g_worldFbo) || glIsEnabled(GL_SCISSOR_TEST)) return false;
    const float kx = g_rtW / 255.0f, ky = g_rtH / 255.0f;
    int x0 = (int)((v & 255u) * kx), y0 = (int)((v >> 8 & 255u) * ky), x1 = (int)((v >> 16 & 255u) * kx) + 1, y1 = (int)((v >> 24) * ky) + 1;
    if (x1 > g_rtW) x1 = g_rtW; if (y1 > g_rtH) y1 = g_rtH;
    ++g_lcDraws;
    if (g_r0LcBad) { x1 = x0 + 2; y1 = y0 + 2; }
    if (x1 <= x0 + 1 || y1 <= y0 + 1) { g_r0LightClipSkip = true; ++g_lcSkipped; return true; }
    g_lcArea += (double)(x1 - x0) * (y1 - y0) / ((double)g_rtW * g_rtH);
    sceGxmSetRegionClip(gxm_context, SCE_GXM_REGION_CLIP_OUTSIDE, x0, y0, x1 - 1, y1 - 1);
    return true;
}
static void R0LightClipOff()
{
    if (g_r0LightClipSkip) { g_r0LightClipSkip = false; return; }
    sceGxmSetRegionClip(gxm_context, SCE_GXM_REGION_CLIP_OUTSIDE, 0, 0, g_rtW - 1, g_rtH - 1);
}
int g_r0NoopOld = 0; static unsigned g_noopDraws = 0;
static inline bool R0NoopDraw(const DWORD* rs)
{
    return rs[D3DRS_SRCBLEND] == D3DBLEND_ZERO && rs[D3DRS_DESTBLEND] == D3DBLEND_ONE && rs[D3DRS_ALPHABLENDENABLE]
        && (rs[D3DRS_BLENDOP] == D3DBLENDOP_ADD || rs[D3DRS_BLENDOP] == 0) && !rs[D3DRS_SEPARATEALPHABLENDENABLE]
        && !(rs[D3DRS_ZENABLE] && rs[D3DRS_ZWRITEENABLE]) && !rs[D3DRS_STENCILENABLE];
}
void R0Device::DrawIndexed(D3DPRIMITIVETYPE Type, int baseVertex, unsigned minVertex,
                           unsigned numVertices, unsigned startIndex, unsigned primCount)
{
    ++g_draws; ++g_holdDraws;
    const unsigned drawNo = g_draws;
    R0DrawTrace trace_(this, 1, Type, primCount, numVertices, drawNo);
    if (g_r0Cost && g_curFbo != g_worldFbo) return;
    if (!g_r0NoopOld && R0NoopDraw(rstates_)) { ++g_noopDraws; g_lightsThisDraw = 0; return; }
    if ((g_ifaceNoDraw && g_ifacePass) || (curPS_ && (SkipThisDraw(curPS_->hash) || (g_skipPs && !g_isoDrawFrom && curVS_ && SkipPs(curVS_->hash))))) return;
    if (g_one >= 0 && (int)drawNo != g_one) { g_lightsThisDraw = 0; return; }
    if (g_skipHi >= g_skipLo && g_skipHi > 0 && (int)drawNo >= g_skipLo && (int)drawNo <= g_skipHi)
    { g_lightsThisDraw = 0; return; }
    if (!g_glInit || !g_progOk || !curIB_ || !curVB_ || !curDecl_) { ++g_skippedNoDecl; g_lightsThisDraw = 0; return; }
    if (Type != D3DPT_TRIANGLELIST && Type != D3DPT_TRIANGLESTRIP)
    {
        ++g_skipPrim[(unsigned)Type & 7];
        g_lightsThisDraw = 0;
        return;
    }

    const bool strip = (Type == D3DPT_TRIANGLESTRIP);
    if (WedgeWanted(g_frame))
        WedgeCensus(this, (int)Type, baseVertex, numVertices, startIndex, primCount, drawNo, 1);
    if (g_atcRangesN)
        AtCensus(this, (int)Type, baseVertex, numVertices, startIndex, primCount, drawNo, 1);
    if (curDecl_->hasPosT_ && (g_loadScr || (g_prevFrameTex && (const void*)curTex_ == g_prevFrameTex)) && DrawPosT(Type, true, baseVertex, numVertices, startIndex, 0, primCount))
    {
        g_lightsThisDraw = 0;
        return;
    }
    if (XlateDraw(Type, true, baseVertex, startIndex, 0, primCount, minVertex + numVertices)) { g_lightsThisDraw = 0; return; }
    if (g_glCache) R0GlForeign();

    unsigned long long key = (unsigned long long)(size_t)curVB_ * 1000003ull;
    key ^= (unsigned long long)(size_t)curDecl_ << 17;
    key ^= (unsigned long long)(unsigned)baseVertex << 33;
    key ^= (unsigned long long)numVertices << 7;
    key ^= (unsigned long long)(size_t)curIB_ << 43;
    key ^= (unsigned long long)vbOffset_ << 13;

    key ^= (unsigned long long)startIndex << 21;

    std::map<unsigned long long, R0CacheEntry, std::less<unsigned long long>,
             R0Alloc<std::pair<const unsigned long long, R0CacheEntry> > >::iterator it =
        g_cache.find(key);
    const unsigned vbd = curVB_->dirty_, ibd = curIB_->dirty_;
    if (it == g_cache.end() || it->second.vbdirty != vbd || it->second.ibdirty != ibd)
    {
        const char* why = "";
        std::vector<float, R0Alloc<float> > verts;
        R0Mark("DrawIndexed decode");
        if (!DecodeVertices((unsigned)baseVertex, numVertices, verts, &why))
        {
            if (!strcmp(why, "skinned")) ++g_skippedSkin;
            else if (!strcmp(why, "POSITIONT")) ++g_skipped2d;
            else ++g_skippedNoDecl;
            g_lightsThisDraw = 0;
            return;
        }
        g_lastNv = numVertices;
        if (!verts.empty()) { for (int k = 0; k < 4; ++k) g_lastVcol[k] = verts[(size_t)8 + k]; }
        if (g_diag && g_frame == 0 && g_draws <= 6)
        {
            ClipCensus(this, verts.data(), numVertices, g_draws);
            R0Mark("census");
            if (g_draws <= 2)
                if (g_draws == 1) Stage4Log("R0LOCS uw=%d uvp=%d uflat=%d err=0x%04x", (int)g_locs.uw, (int)g_locs.uvp, (int)g_locs.uflat, (unsigned)glGetError());
        Stage4Log("R0LIGHT draw=%u tex=%p normal=%d ambTop %.2f %.2f %.2f | ambBot %.2f %.2f %.2f | d0 %.2f %.2f %.2f dir %.2f %.2f %.2f | d1 %.2f %.2f %.2f dir %.2f %.2f %.2f",
                          g_draws, (void*)curTex_, curDecl_->hasNormal_ ? 1 : 0,
                          regs_[19][0], regs_[19][1], regs_[19][2],
                          regs_[20][0], regs_[20][1], regs_[20][2],
                          regs_[21][0], regs_[21][1], regs_[21][2],
                          regs_[22][0], regs_[22][1], regs_[22][2],
                          regs_[23][0], regs_[23][1], regs_[23][2],
                          regs_[24][0], regs_[24][1], regs_[24][2]);
        }
        const unsigned short* idx = (const unsigned short*)curIB_->data_.data();
        const size_t icount = strip ? (size_t)primCount + 2 : (size_t)primCount * 3;        if (((size_t)startIndex + icount) * 2 > curIB_->data_.size())
        {
            ++g_skippedNoBuf;
            return;
        }
        if (g_idx && (g_frame <= 2 || g_frame == 30) && drawNo <= 400)
            IndexCensus(this, verts.data(), numVertices, idx + startIndex, (unsigned)icount,
                        (int)Type, baseVertex, numVertices, startIndex, primCount,
                        (unsigned)curIB_->data_.size(), drawNo);
        R0Mark("DrawIndexed upload");
        if (it == g_cache.end())
        {
            R0CacheEntry c;
            memset(&c, 0, sizeof(c));
            c.icount = (unsigned)icount;
            R0Mark("DrawIndexed cache insert");
            g_cache[key] = c;
            ++g_cacheAdds;
            it = g_cache.find(key);
        }
        it->second.icount = (unsigned)icount;
        it->second.vbdirty = vbd;
        it->second.ibdirty = ibd;

        UploadFloatVbo(it->second.vbo, verts.data(), verts.size() * sizeof(float), GL_STATIC_DRAW);
        UploadIndexVbo(it->second.ibo, idx + startIndex, icount * sizeof(unsigned short), GL_STATIC_DRAW);
    }

    R0Mark("DrawIndexed prepare");
    DrawPrepare(this);
    R0Mark("DrawIndexed bind");
    glBindBuffer(GL_ARRAY_BUFFER, it->second.vbo);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, it->second.ibo);
    const GLsizei stride = 12 * sizeof(float);
    glEnableVertexAttribArray(0);
    glEnableVertexAttribArray(1);
    glEnableVertexAttribArray(2);
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, (const void*)0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride, (const void*)(3 * sizeof(float)));
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, stride, (const void*)(6 * sizeof(float)));
    glVertexAttribPointer(3, 4, GL_FLOAT, GL_FALSE, stride, (const void*)(8 * sizeof(float)));
    glDrawElements(strip ? GL_TRIANGLE_STRIP : GL_TRIANGLES, (GLsizei)it->second.icount,
                   GL_UNSIGNED_SHORT, 0);
    g_lightsThisDraw = 0;
    R0Mark("DrawIndexed drawn");
    g_tris += primCount;
    if (g_useDebug)
        Stage4Log("R0WORLD draw vb=%p base=%d nv=%u ib=%p start=%u prims=%u tex=%p",
                  (void*)curVB_, baseVertex, numVertices, (void*)curIB_, startIndex, primCount,
                  (void*)curTex_);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
}

void R0Device::DrawArray(D3DPRIMITIVETYPE Type, unsigned startVertex, unsigned primCount)
{
    R0DrawTrace trace_(this, 0, Type, primCount, startVertex, g_draws);
    if (g_r0Cost && g_curFbo != g_worldFbo) return;
    if (!g_r0NoopOld && R0NoopDraw(rstates_)) { ++g_noopDraws; g_lightsThisDraw = 0; return; }
    if ((g_ifaceNoDraw && g_ifacePass) || (curPS_ && (SkipThisDraw(curPS_->hash) || (g_skipPs && !g_isoDrawFrom && curVS_ && SkipPs(curVS_->hash))))) return;

    if (!g_glInit || !g_progOk || !curVB_ || !curDecl_) { ++g_skippedNoDecl; g_lightsThisDraw = 0; return; }
    const bool strip = (Type == D3DPT_TRIANGLESTRIP);
    const unsigned count = strip ? primCount + 2 : primCount * 3;
    if (WedgeWanted(g_frame))
        WedgeCensus(this, (int)Type, 0, startVertex + count, startVertex, primCount, g_draws + 1, 0);
    if (g_atcRangesN)
        AtCensus(this, (int)Type, 0, startVertex + count, startVertex, primCount, g_draws + 1, 0);
    if (curDecl_->hasPosT_ && (g_loadScr || (g_prevFrameTex && (const void*)curTex_ == g_prevFrameTex)) && DrawPosT(Type, false, 0, 0, 0, startVertex, primCount))
    {
        g_lightsThisDraw = 0;
        return;
    }
    if (XlateDraw(Type, false, 0, 0, startVertex, primCount, startVertex + count)) { g_lightsThisDraw = 0; return; }
    if (g_glCache) R0GlForeign();
    const char* why = "";
    R0Floats verts;
    R0Mark("DrawArray decode");
    if (!DecodeVertices(0, startVertex + count, verts, &why))
    {
        if (!strcmp(why, "skinned")) ++g_skippedSkin;
        else if (!strcmp(why, "POSITIONT")) ++g_skipped2d;
        else ++g_skippedNoDecl;
        g_lightsThisDraw = 0;
        return;
    }
    static GLuint s_vbo = 0;
    R0Mark("DrawArray upload");
    UploadFloatVbo(s_vbo, verts.data(), verts.size() * sizeof(float));
    R0Mark("DrawArray prepare");
    DrawPrepare(this);
    glBindBuffer(GL_ARRAY_BUFFER, s_vbo);
    const GLsizei stride = 12 * sizeof(float);
    glEnableVertexAttribArray(0);
    glEnableVertexAttribArray(1);
    glEnableVertexAttribArray(2);
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, (const void*)0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride, (const void*)(3 * sizeof(float)));
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, stride, (const void*)(6 * sizeof(float)));
    glVertexAttribPointer(3, 4, GL_FLOAT, GL_FALSE, stride, (const void*)(8 * sizeof(float)));
    glDrawArrays(strip ? GL_TRIANGLE_STRIP : GL_TRIANGLES, (GLint)startVertex, (GLsizei)count);
    g_lightsThisDraw = 0;
    R0Mark("DrawArray drawn");
    g_tris += primCount;
}

static bool CompileCg(GLuint sh, const char* src, const char* what);
static void SharkRestart();

static int g_sharkLogs = 0;
static void R0SharkLog(const char* msg, shark_log_level lvl, int line)
{
    if (lvl == SHARK_LOG_ERROR && ++g_sharkLogs <= 200) Stage4Log("R0SHARK line=%d %s", line, msg ? msg : "");
}
static int g_xlate = 0;
static int g_xlateTest = 0;
extern "C" void R0SetXlate(int v) { g_xlate = v; }
extern "C" void R0SetXlateTest(int v) { g_xlateTest = v; }
extern "C" void R0SetXlateIdxSel(int v) { g_r0Sm1IndexSelect = v; }
extern int g_r0Sm1Clamp;
extern int g_r0Sm1NoAlpha;
extern int g_r0Sm1AlphaOnly;
extern int g_r0Sm1AlphaFuncK;
extern int g_r0Sm1Early;
static int g_atSpecial = 1;
extern "C" void R0SetATSpecial(int v) { g_atSpecial = v; }
static int g_xBuildAFunc = 0;

static int g_texDump = 0;
extern "C" void R0SetTexDump(int v) { g_texDump = v; }
static int g_cap30 = 1;
extern "C" void R0SetCap30(int on) { g_cap30 = on; }
static int g_skipAT = 0;
extern "C" void R0SetSkipAT(int v) { g_skipAT = v; }
static int g_fadeLog = 0;
extern "C" void R0SetFadeLog(int v) { g_fadeLog = v; }
static int g_atOpaque = 0;
extern "C" void R0SetATOpaque(int v) { g_atOpaque = v; }
static int g_atCheap = 0;
extern "C" void R0SetATCheap(int v) { g_atCheap = v; }
static int g_xBuildAlphaOnly = 0;

static int g_atPre = 0;
extern "C" void R0SetATPre(int v) { g_atPre = v; }

static int g_atPreFail = 0;
extern "C" void R0SetATPreFail(int v) { g_atPreFail = v; }
extern int g_r0Sm1ProbeMagenta;
extern "C" void R0SetATPreProbe(int v) { g_atPreProbe = v; g_r0Sm1ProbeMagenta = v; }
static int g_atPreCheck = 0;
extern "C" void R0SetATPreCheck(int v) { g_atPreCheck = v; if (v) { g_atPre = 1; g_atPreProbe = 1; g_r0Sm1ProbeMagenta = 1; } }
static int g_preMode = 0;
static unsigned g_cntPre = 0, g_cntPre2 = 0;
static int g_noDiscardVar = 1;
static int g_xBuildNoAlpha = 0;
extern int g_r0Sm1NoFog, g_r0Sm1FogOn; extern unsigned g_r0Sm1FlatMask, g_r0Sm1FlatCol; int g_r0NoFogOld = 0, g_r0FogOnBake = 1, g_r0PsHalf = 0; extern int g_r0Sm1Half;
extern int g_r0Sm1StaticFlip; extern unsigned g_r0Sm1FlipMask; extern unsigned g_r0Sm1CubeMask; extern unsigned g_r0Sm1SignedMask; extern unsigned g_r0Sm1VolMask; extern unsigned g_r0Sm1VolDH[4];
static unsigned g_xBuildFlip = 0;
extern unsigned g_r0Sm1ProjMask; static unsigned g_xBuildProj = 0;
extern "C" void R0SetStaticFlip(int v) { g_r0Sm1StaticFlip = v; }
static int g_r0NoProj = 0; extern "C" void R0SetNoProj(int v) { g_r0NoProj = v; }
extern "C" void R0SetDiscardAll(int v) { g_noDiscardVar = !v; }

static int g_atlCensus = 0;
extern "C" void R0SetAtlCensus(int v) { g_atlCensus = v; }
struct R0AtlRow { unsigned ps, vs, draws, pass, blend, tris; int minA; unsigned func, ref; };
static R0AtlRow g_atlRows[128]; static int g_atlN = 0;
static void R0AtlCount(unsigned ps, unsigned vs, int minA, unsigned func, unsigned ref, bool blend, unsigned tris)
{
    if (g_frame + 1 != 1500) return;
    const bool pass = minA >= 0 && ((func == D3DCMP_GREATER && minA > ref + 1) || (func == D3DCMP_GREATEREQUAL && minA > ref));
    int i = 0;
    for (; i < g_atlN; ++i) if (g_atlRows[i].ps == ps && g_atlRows[i].vs == vs && g_atlRows[i].func == func && g_atlRows[i].ref == ref) break;
    if (i == g_atlN) { if (g_atlN >= 128) return; R0AtlRow z = { ps, vs, 0, 0, 0, 0, 999, func, ref }; g_atlRows[g_atlN++] = z; }
    R0AtlRow& r = g_atlRows[i];
    ++r.draws; r.tris += tris; if (pass) ++r.pass; if (blend) ++r.blend; if (minA < r.minA) r.minA = minA;
}
static void R0AtlPrint()
{
    unsigned d = 0, ps = 0;
    for (int i = 0; i < g_atlN; ++i) { d += g_atlRows[i].draws; ps += g_atlRows[i].pass; }
    Stage4Log("R0ATL frame=%u atDraws=%u texCannotFail=%u rows=%d", g_frame, d, ps, g_atlN);
    for (int i = 0; i < g_atlN; ++i)
        Stage4Log("R0ATL ps=%08x vs=%08x func=%u ref=%u draws=%u pass=%u blend=%u tris=%u minA=%d", g_atlRows[i].ps, g_atlRows[i].vs,
                  g_atlRows[i].func, g_atlRows[i].ref, g_atlRows[i].draws, g_atlRows[i].pass, g_atlRows[i].blend, g_atlRows[i].tris, g_atlRows[i].minA);
    g_atlN = 0;
}
static unsigned g_cntMaskPartial = 0, g_cntDstAlpha = 0, g_cntNoAT = 0, g_cntAT = 0;
static unsigned g_cntMaskOpaque = 0, g_cntMaskOpaqueAT = 0, g_cntMaskAlphaOnly = 0;
static int g_maskFull = 0;
extern "C" void R0SetMaskFull(int v) { g_maskFull = v; }
extern "C" void R0SetXClamp(int v) { g_r0Sm1Clamp = v; }
extern int g_r0Sm1IdxDbg;
extern "C" void R0SetXIdxDbg(int v) { g_r0Sm1IdxDbg = v; }
static unsigned g_xDraws = 0, g_xFallNoShader = 0, g_xFallPosT = 0, g_xFallCube = 0, g_xFallFail = 0,
                g_xFallElem = 0, g_xCompiles = 0, g_xCompileFails = 0;
static unsigned long long g_xUploadBytes = 0;
static unsigned g_xSlices = 0;
static std::vector<R0VShader*, R0Alloc<R0VShader*> > g_allVS;
static std::vector<R0PShader*, R0Alloc<R0PShader*> > g_allPS;
static void R0NoteShader(R0VShader* v, R0PShader* p)
{
    if (v) g_allVS.push_back(v);
    if (p) g_allPS.push_back(p);
}
static void R0ForgetShader(const void* p)
{
    for (size_t i = 0; i < g_allVS.size(); ++i)
        if ((const void*)g_allVS[i] == p) { g_allVS[i] = g_allVS.back(); g_allVS.pop_back(); return; }
    for (size_t i = 0; i < g_allPS.size(); ++i)
        if ((const void*)g_allPS[i] == p) { g_allPS[i] = g_allPS.back(); g_allPS.pop_back(); return; }
}

struct R0ConstShadow { float v[96][4]; unsigned char ok[96]; };

struct R0XProg
{
    GLuint prog;
    bool ok;
    GLint locC;
    GLint locPc[8];
    GLint locS[4];
    GLint locBem[4];
    GLint locFlip[4];
    GLint locFogColor, locFogOn, locAlphaFunc, locAlphaRef;
    R0Sm1PsInfo pi;

    unsigned batchVer;
    unsigned pcVer[8];
    unsigned lastFogColor;
    int lastFogOn, lastAlphaFunc;
    unsigned lastAlphaRef;
    float lastFlip[4];
    unsigned char uHave;
    unsigned char sampSet;

    unsigned declaredMask, usedMask, missMask;
    unsigned vh, ph;
    R0ConstShadow* cs;
    unsigned recStamp;
    R0XProg* share;
    int jobId;
};
static std::map<unsigned long long, R0XProg, std::less<unsigned long long>,
                R0Alloc<std::pair<const unsigned long long, R0XProg> > > g_xprogs;
struct R0ProgEnt { unsigned long long key; R0XProg* x; R0XProg* e; };

int g_r0ProgShare = 1;
static std::map<unsigned long long, R0XProg*, std::less<unsigned long long>, R0Alloc<std::pair<const unsigned long long, R0XProg*> > > g_byText;
static unsigned g_progsOwn = 0, g_progsShared = 0;
static unsigned R0ProgCount() { return g_r0ProgShare ? g_progsOwn : (unsigned)g_xprogs.size(); }
static bool R0ShareFind(R0XProg& x, unsigned long long k)
{
    auto it = g_byText.find(k);
    if (it == g_byText.end() || !it->second->ok || it->second->share || it->second->declaredMask != x.declaredMask || memcmp(&it->second->pi, &x.pi, sizeof(x.pi))) return false;
    x.share = it->second; x.prog = it->second->prog; x.ok = true; ++g_progsShared; return true;
}
static R0ProgEnt g_progC[512];
static void R0XProgsForgetVersions(void)
{
    for (auto& e : g_xprogs)
    {
        e.second.batchVer = 0;
        for (int k = 0; k < 8; ++k) e.second.pcVer[k] = 0;
    }
}

static void LogLong(const char* tag, const std::string& s)
{

    size_t p = 0;
    int line = 1;
    while (p < s.size())
    {
        size_t e = s.find('\n', p);
        if (e == std::string::npos) e = s.size();
        Stage4Log("%s %3d| %s", tag, line++, s.substr(p, e - p).c_str());
        p = e + 1;
    }
}

static std::map<unsigned long long, GLuint, std::less<unsigned long long>,
                R0Alloc<std::pair<const unsigned long long, GLuint> > > g_xshaders;
static GLuint XShader(GLenum kind, unsigned long long key, const std::string& src, const char* what)
{
    auto it = g_xshaders.find(key);
    if (it != g_xshaders.end()) return it->second;
    GLuint sh = glCreateShader(kind);
    const int before = g_sharkLogs;
    if (!CompileCg(sh, src.c_str(), what))
    {
        if (g_xCompileFails < 6 || g_sharkLogs == before) LogLong(kind == GL_CG_VERTEX_SHADER_EXT ? "R0XVS" : "R0XPS", src);
        ++g_xCompileFails;
        glDeleteShader(sh);
        sh = 0;
    }
    g_xshaders[key] = sh;
    return sh;
}

int g_r0NoShipCache = 0;
unsigned g_r0ShipCacheHits = 0;
extern "C" unsigned R0FrameNo(void);
static const char* kXArmed = "ux0:data/swbf2/xpack.armed";
static const char* kXPackCard = "ux0:data/swbf2/xpack2.bin";
static const char* kXCombosCard = "ux0:data/swbf2/xcombos.bin";
static const char* kXCombos3Card = "ux0:data/swbf2/xcombos3.bin";
static const char* kXTexCard = "ux0:data/swbf2/xtex3.bin";
static void R0XCacheGuardBoot()
{
    static bool s_done = false;
    if (s_done || g_noXCache) return;
    s_done = true;

    unsigned char died = 0;
    SceUID f = sceIoOpen(kXArmed, SCE_O_RDONLY, 0);
    if (f >= 0)
    {
        if (sceIoRead(f, &died, 1) != 1) died = 1;
        sceIoClose(f);
        sceIoRemove(kXPackCard);
        Stage4Log("R0XPACK previous run ended with the cache armed (%u in a row) - card pack dropped%s", died,
                  died >= 2 ? ", uncached this boot" : "");
        if (died >= 2) { g_noXCache = 1; sceIoRemove(kXArmed); return; }
    }
    ++died;
    f = sceIoOpen(kXArmed, SCE_O_WRONLY | SCE_O_CREAT | SCE_O_TRUNC, 0666);
    if (f >= 0) { sceIoWrite(f, &died, 1); sceIoClose(f); }
}
static void R0XCacheGuardDisarm()
{
    static bool s_done = false;
    if (s_done || g_noXCache) return;
    s_done = true;
    sceIoRemove(kXArmed);
    Stage4Log("R0XCACHE disarmed (stable)");
}

struct R0XCacheHdr { unsigned magic, len, sum, pad; };
static const unsigned kR0XMagic = 0x32435852u;
static unsigned R0XSum(const unsigned char* p, size_t n)
{
    unsigned h = 2166136261u;
    for (size_t i = 0; i < n; ++i) h = (h ^ p[i]) * 16777619u;
    return h;
}

static bool R0XBlobSane(const unsigned char* p, size_t n, size_t* hdrOut = 0, unsigned* vlOut = 0, unsigned* flOut = 0)
{
    for (size_t hdr = 4; hdr + 8 <= n && hdr <= 4 + 8 * 32; hdr += 8)
    {
        unsigned vl; memcpy(&vl, p + hdr, 4);
        if (vl == 0 || hdr + 4 + (size_t)vl + 4 > n) continue;
        unsigned fl; memcpy(&fl, p + hdr + 4 + vl, 4);
        if (fl != 0 && hdr + 4 + (size_t)vl + 4 + fl == n)
        {
            if (hdrOut) *hdrOut = hdr;
            if (vlOut) *vlOut = vl;
            if (flOut) *flOut = fl;
            return true;
        }
    }
    return false;
}
static bool XProgLocs(R0XProg& x);

struct R0XPackRec { unsigned magic, len; unsigned long long key; unsigned sum, pad; };
static const unsigned kR0XPackMagic = 0x31505852u;
struct R0XPackEnt { SceUID fd; unsigned off, len, sum; int ship; };
static std::map<unsigned long long, R0XPackEnt, std::less<unsigned long long>, R0Alloc<std::pair<const unsigned long long, R0XPackEnt> > > g_xpack;
static SceUID g_xpackW = -1;
static unsigned g_xpackEnd = 0;
static void R0XPackLoad(const char* path, int ship)
{
    const SceUID fd = sceIoOpen(path, SCE_O_RDONLY, 0);
    if (fd < 0) return;
    const SceOff size = sceIoLseek(fd, 0, SCE_SEEK_END);

    static unsigned char s_buf[128 << 10];
    unsigned base = 0, have = 0, off = 0, n = 0;
    sceIoLseek(fd, 0, SCE_SEEK_SET);
    while (off + sizeof(R0XPackRec) <= (unsigned)size)
    {
        if (off < base || off + sizeof(R0XPackRec) > base + have)
        {
            const int r = sceIoPread(fd, s_buf, sizeof(s_buf), off);
            if (r < (int)sizeof(R0XPackRec)) break;
            base = off; have = (unsigned)r;
        }
        R0XPackRec h;
        memcpy(&h, s_buf + (off - base), sizeof(h));
        const unsigned body = off + sizeof(h);
        if (h.magic != kR0XPackMagic || h.len < 64 || h.len > (250u << 10) || body + ((h.len + 3) & ~3u) > (unsigned)size) break;
        R0XPackEnt e = { fd, body, h.len, h.sum, ship };
        g_xpack[h.key] = e;
        ++n;
        off = body + ((h.len + 3) & ~3u);
    }
    if (!ship) g_xpackEnd = off;
    Stage4Log("R0XPACK %s: %u programs, %u of %u bytes", path, n, off, (unsigned)size);
}
static void R0XPackInit()
{
    static bool s_done = false;
    if (s_done) return;
    s_done = true;
    R0XPackLoad(kXPackCard, 0);
    if (!g_r0NoShipCache) R0XPackLoad("app0:xpack.bin", 1);
}

struct R0XWrite { R0XWrite* next; int kind; unsigned n; unsigned char d[1]; };
static R0XWrite* g_xwHead = 0; static R0XWrite* g_xwTail = 0;
static SceUID g_xwMtx = -1, g_xwTid = -1;
static int R0XWriter(SceSize, void*)
{
    for (;;)
    {
        sceKernelLockMutex(g_xwMtx, 1, NULL);
        R0XWrite* w = g_xwHead;
        if (w) { g_xwHead = w->next; if (!g_xwHead) g_xwTail = 0; }
        sceKernelUnlockMutex(g_xwMtx, 1);
        if (!w) { sceKernelDelayThread(100 * 1000); continue; }
        if (w->kind == 0)
        {
            if (g_xpackW < 0) g_xpackW = sceIoOpen(kXPackCard, SCE_O_WRONLY | SCE_O_CREAT, 0666);

            if (g_xpackW >= 0 && sceIoPwrite(g_xpackW, w->d, w->n, g_xpackEnd) == (int)w->n) { g_xpackEnd += w->n; ++g_xCacheWrites; }
        }
        else
        {
            const SceUID f = sceIoOpen(w->kind == 3 ? kXTexCard : w->kind == 2 ? kXCombos3Card : kXCombosCard, SCE_O_WRONLY | SCE_O_CREAT | SCE_O_APPEND, 0666);
            if (f >= 0) { sceIoWrite(f, w->d, w->n); sceIoClose(f); }
        }
        free(w);
    }
    return 0;
}
static void R0XPost(int kind, const void* a, unsigned an, const void* b, unsigned bn)
{
    if (g_xwTid < 0)
    {
        g_xwMtx = sceKernelCreateMutex("r0xw", 0, 0, NULL);
        static bool s_tried = false;
        if (s_tried) return;
        s_tried = true;

        g_xwTid = g_xwMtx >= 0 ? sceKernelCreateThread("r0xw", R0XWriter, 191, 0x4000, 0, 0, NULL) : -1;
        const int rc = g_xwTid >= 0 ? sceKernelStartThread(g_xwTid, 0, NULL) : g_xwTid;
        Stage4Log("R0XPACK writer thread %08x start %08x", (unsigned)g_xwTid, (unsigned)rc);
        if (rc < 0) { g_xwTid = -1; return; }
    }
    const unsigned n = (an + bn + 3) & ~3u;
    R0XWrite* w = (R0XWrite*)calloc(1, sizeof(R0XWrite) + n);
    if (!w) return;
    w->kind = kind; w->n = kind ? an + bn : n;
    memcpy(w->d, a, an); if (bn) memcpy(w->d + an, b, bn);
    sceKernelLockMutex(g_xwMtx, 1, NULL);
    if (g_xwTail) g_xwTail->next = w; else g_xwHead = w;
    g_xwTail = w;
    sceKernelUnlockMutex(g_xwMtx, 1);
}

static struct { SceUID fd; unsigned char* p; unsigned n; } g_xwPack[2] = { { -1, 0, 0 }, { -1, 0, 0 } };
static int R0XPackRead(SceUID fd, void* dst, unsigned len, unsigned off)
{
    for (int i = 0; i < 2; ++i)
        if (g_xwPack[i].p && g_xwPack[i].fd == fd && off + len <= g_xwPack[i].n) { memcpy(dst, g_xwPack[i].p + off, len); return (int)len; }
    return sceIoPread(fd, dst, len, off);
}
static bool R0XPackInMem(SceUID fd, unsigned end)
{
    for (int i = 0; i < 2; ++i) if (g_xwPack[i].p && g_xwPack[i].fd == fd && end <= g_xwPack[i].n) return true;
    return false;
}
int g_warmOld = 0;
static int g_xWarming = 0;
static unsigned g_xImported = 0;

int g_r0ImportOld = 0;
static bool R0XImportOld(unsigned long long k)
{
    if (!g_r0ImportOld) return false;
    char path[96];
    snprintf(path, sizeof(path), "ux0:data/swbf2/xc2/%016llx.bin", k);
    const SceUID fd = sceIoOpen(path, SCE_O_RDONLY, 0);
    if (fd < 0) return false;
    static unsigned char s_old[256 << 10];
    const int n = sceIoRead(fd, s_old, sizeof(s_old));
    const R0XCacheHdr* h = (const R0XCacheHdr*)s_old;
    if (n < (int)sizeof(R0XCacheHdr) + 64 || h->magic != kR0XMagic || h->len != n - sizeof(R0XCacheHdr) ||
        h->sum != R0XSum(s_old + sizeof(R0XCacheHdr), h->len)) { sceIoClose(fd); return false; }
    R0XPackEnt e = { fd, (unsigned)sizeof(R0XCacheHdr), h->len, h->sum, 0 };
    g_xpack[k] = e;
    R0XPackRec r; memset(&r, 0, sizeof(r));
    r.magic = kR0XPackMagic; r.len = h->len; r.key = k; r.sum = h->sum;
    R0XPost(0, &r, sizeof(r), s_old + sizeof(R0XCacheHdr), h->len);
    ++g_xImported;
    return true;
}
static SceUInt64 g_xtTrans = 0, g_xtRead = 0, g_xtGl = 0;

extern "C" int32_t compiler_fastmath, compiler_fastprecision, compiler_fastint;
extern "C" shark_opt compiler_opts;
extern "C" void (*vgl_r0_shark_lock)(int on);
int g_r0SyncSh = 0;
static int g_r0AsyncAllowed = 0;
static int g_r0AsyncFinishing = 0;
static SceUID g_sharkMtx = -1;
static unsigned g_asyncQueued = 0, g_asyncDone = 0, g_asyncSkips = 0;
static SceUID g_cgTid = -1;
static void R0SharkLock(int on)
{
    if (g_sharkMtx < 0) return;
    if (!on) { sceKernelUnlockMutex(g_sharkMtx, 1); return; }
    if (sceKernelTryLockMutex(g_sharkMtx, 1) >= 0) return;

    const SceUInt64 t0 = sceKernelGetProcessTimeWide();
    sceKernelLockMutex(g_sharkMtx, 1, NULL);
    if (sceKernelGetThreadId() != g_cgTid)
    {
        const double ms = (double)(sceKernelGetProcessTimeWide() - t0) / 1000.0;
        R0HitchAdd(2, ms);
        if (ms >= 20.0) Stage4Log("R0ASYNCSH render thread waited %.0f ms for the compiler lock", ms);
    }
}

struct R0Var { unsigned noAT, alphaOnly, afk, flipBits, projMask, volDH[4]; };
static R0Var g_xBuildVar;
extern int g_r0ShKeyOld;
static void R0VarSet(const R0Var& v)
{
    g_xBuildVar = v;
    g_r0Sm1NoAlpha = g_xBuildNoAlpha = (int)v.noAT;
    g_r0Sm1AlphaOnly = g_xBuildAlphaOnly = (int)v.alphaOnly;
    g_r0Sm1AlphaFuncK = g_xBuildAFunc = (int)v.afk;
    g_xBuildFlip = v.flipBits;
    g_r0Sm1FlipMask = v.flipBits & 15; g_r0Sm1CubeMask = v.flipBits >> 8 & 15;
    g_r0Sm1VolMask = v.flipBits >> 12 & 15; g_r0Sm1SignedMask = v.flipBits >> 16 & 15; g_r0Sm1NoFog = v.flipBits >> 20 & 1;
    g_r0Sm1FlatMask = v.flipBits >> 21 & 15; g_r0Sm1FlatCol = 0xFF808080u; g_r0Sm1FogOn = v.flipBits >> 25 & 1; g_r0Sm1Half = v.flipBits >> 26 & 1;
    for (int k = 0; k < 4; ++k) g_r0Sm1VolDH[k] = v.volDH[k];
    g_r0Sm1ProjMask = g_xBuildProj = v.projMask;
}
static void R0VarClear() { R0Var z; memset(&z, 0, sizeof(z)); R0VarSet(z); }
static unsigned long long R0XKey(unsigned vh, unsigned ph, unsigned sig);
static unsigned long long R0VarKey(unsigned vh, unsigned ph, unsigned sig, const R0Var& v)
{
    unsigned long long vol = 0;
    if ((v.flipBits >> 12 & 15) && !g_r0ShKeyOld)
        for (int k = 0; k < 4; ++k) vol = (vol ^ v.volDH[k]) * 1099511628211ull;
    return vol ^ ((unsigned long long)v.projMask * 0xC2B2AE3D27D4EB4Full) ^ ((unsigned long long)v.flipBits * 0x9E3779B97F4A7C15ull) ^
           R0XKey(vh, ph, sig) ^ (v.noAT ? 0xA5A5000000000001ull : 0ull) ^ (v.alphaOnly ? 0x5A5A000000000002ull : 0ull) ^
           ((unsigned long long)v.afk * 0x0F0F000000000100ull);
}
struct R0CgJob
{
    volatile int state;
    std::string vsrc, psrc;
    unsigned long long vk, pk;
    int needV, needP;
    std::vector<unsigned char> vbin, fbin;
    int vOk, pOk;
    unsigned vh, ph, sig, inUse, declared;
    R0Var var; unsigned outMask;
    int vtype[16];
    double t0, ms;

    int rd, rdN; SceUID rdFd; unsigned rdOff, rdLen; unsigned long long rdKey;
};

static void R0CgJobDrop(R0CgJob& b)
{
    std::string().swap(b.vsrc); std::string().swap(b.psrc);
    std::vector<unsigned char>().swap(b.vbin); std::vector<unsigned char>().swap(b.fbin);
}
static const int kCgJobs = 24;
static R0CgJob g_cgJobs[kCgJobs];
static SceUID g_cgMtx = -1;
static void R0SharkLogCb(const char* msg, shark_log_level lvl, int line)
{
    static unsigned s_n = 0;
    if ((int)lvl > 0 && s_n++ < 60) Stage4Log("R0SHARK lvl=%d line=%d %s", (int)lvl, line, msg ? msg : "");
}

int g_r0ShaMemOld = 0;
static volatile int g_r0ShaFill = -1;
static volatile unsigned g_shaN = 0, g_shaBytes = 0, g_shaMax = 0, g_shaFail = 0, g_shaOut = 0, g_shaNow = 0, g_shaPeak = 0;
static const unsigned kShaArea = 6u * 1024 * 1024;
static unsigned char* g_shaArea = 0; static SceClibMspace g_shaSpace = 0;
static void* R0ShaMalloc(unsigned int n)
{
    void* p = g_shaSpace ? sceClibMspaceMalloc(g_shaSpace, n) : 0;
    if (p) { g_shaNow += sceClibMspaceMallocUsableSize(p); if (g_shaNow > g_shaPeak) g_shaPeak = g_shaNow; }
    else
    {
        if (g_shaOut++ < 4) Stage4Log("R0SHAMEM own area full (%u KB used), %u bytes from the heap", g_shaNow >> 10, n);
        p = malloc(n);
        if (!p) { if (g_shaFail++ < 8) Stage4Log("R0SHAMEM no memory for %u bytes", n); return 0; }
    }
    memset(p, g_r0ShaFill < 0 ? 0 : g_r0ShaFill, n);
    ++g_shaN; g_shaBytes += n; if (n > g_shaMax) g_shaMax = n;
    return p;
}
static void R0ShaFree(void* p)
{
    if (!p) return;
    if (g_shaArea && (unsigned char*)p >= g_shaArea && (unsigned char*)p < g_shaArea + kShaArea)
    {
        g_shaNow -= sceClibMspaceMallocUsableSize(p);
        sceClibMspaceFree(g_shaSpace, p);
        return;
    }
    free(p);
}
static void R0ShaMemInit()
{
    if (g_r0ShaMemOld) return;
    if (!g_shaArea)
    {
        g_shaArea = (unsigned char*)memalign(4096, kShaArea);
        if (g_shaArea) g_shaSpace = sceClibMspaceCreate(g_shaArea, kShaArea);
    }
    const int rc = sceShaccCgSetDefaultAllocator(R0ShaMalloc, R0ShaFree);
    Stage4Log("R0SHAMEM on rc=%08x area=%p space=%p", rc, g_shaArea, g_shaSpace);
}
static bool R0CgCompile(const std::string& src, int frag, std::vector<unsigned char>& out)
{
    R0SharkLock(1);
    { static int s_cb = 0; if (!s_cb) { s_cb = 1; shark_install_log_cb(R0SharkLogCb); } }
    uint32_t size = (uint32_t)src.size();
    SceGxmProgram* p = shark_compile_shader_extended(src.c_str(), &size, frag ? SHARK_FRAGMENT_SHADER : SHARK_VERTEX_SHADER,
                                                     compiler_opts, compiler_fastmath, compiler_fastprecision, compiler_fastint);
    bool ok = p && size > 0;
    if (ok) { out.assign(4 + size, 0); memcpy(&out[4], p, size); }
    shark_clear_output();
    R0SharkLock(0);
    return ok;
}

int g_r0PsTest = 0, g_r0PsFill = 0;
static void R0PsTest()
{
    for (int i = 0; i < 100; ++i)
    {
        char path[64]; snprintf(path, sizeof(path), "ux0:data/swbf2/pstest/%02d.cg", i);
        FILE* f = fopen(path, "rb"); if (!f) break;
        std::string src; char buf[1024]; size_t n; while ((n = fread(buf, 1, sizeof(buf), f)) > 0) src.append(buf, n); fclose(f);
        std::vector<unsigned char> out; unsigned c = 0;
        { extern int g_r0PsFill;
          static const int kF[] = { -1, 0xFF, 0x01, 0xA5, 0xCC, 0x04, 0x7F, 0x80 };
          for (int k = 0; g_r0PsFill && k < 8 * 4; ++k)
          {
              std::vector<unsigned char> o2; g_r0ShaFill = kF[k & 7]; g_shaN = g_shaBytes = g_shaMax = 0;
              Stage4Log("R0PSFILL %02d run=%d fill=%d", i, k, g_r0ShaFill); sceKernelDelayThread(120000);
              const bool k2 = R0CgCompile(src, 1, o2); unsigned h = 2166136261u; for (unsigned char q : o2) h = (h ^ q) * 16777619u;
              Stage4Log("R0PSFILL %02d run=%d ok=%d bytes=%u hash=%08x blocks=%u max=%u peakKB=%u leftKB=%u heap=%u", i, k, (int)k2, (unsigned)o2.size(), h, g_shaN, g_shaMax, g_shaPeak >> 10, g_shaNow >> 10, g_shaOut);
          }
          g_r0ShaFill = -1; }
        const bool ok = R0CgCompile(src, 1, out);
        if (ok) { memcpy(&c, &out[4 + 60], 4); }
        Stage4Log("R0PSTEST %02d ok=%d instr=%u bytes=%u", i, (int)ok, c, (unsigned)out.size());
    }
}

int g_r0PackSync = 0;
static SceUID g_rdTid = -1;
static int R0RdWorker(SceSize, void*)
{
    for (;;)
    {
        int j = -1;
        sceKernelLockMutex(g_cgMtx, 1, NULL);
        for (int i = 0; i < kCgJobs; ++i) if (g_cgJobs[i].state == 4) { j = i; g_cgJobs[i].state = 5; break; }
        sceKernelUnlockMutex(g_cgMtx, 1);
        if (j < 0) { sceKernelDelayThread(500); continue; }
        R0CgJob& b = g_cgJobs[j];
        const double t0 = Stage2NowMs();
        b.vbin.resize(b.rdLen);
        b.rdN = sceIoPread(b.rdFd, b.vbin.data(), b.rdLen, b.rdOff);
        b.ms = Stage2NowMs() - t0;
        __sync_synchronize();
        b.state = 3;
    }
    return 0;
}
static bool R0RdReady()
{
    static int s_failed = 0;
    if (g_r0PackSync || s_failed) return false;
    if (g_rdTid >= 0) return true;
    const SceUID t = sceKernelCreateThread("r0rdw", R0RdWorker, 0x10000100 + 10, 64 * 1024, 0, 0, NULL);
    if (t < 0 || sceKernelStartThread(t, 0, NULL) < 0) { s_failed = 1; Stage4Log("R0PACKASYNC worker failed 0x%08x", (unsigned)t); return false; }
    g_rdTid = t;
    Stage4Log("R0PACKASYNC worker started");
    return true;
}

int g_r0ShaStress = 0;
static void R0ShaStressStep()
{
    static std::string* src = 0; static unsigned n = 0, wrong = 0, first = 0;
    if (!src)
    {
        src = new std::string; char buf[1024]; size_t k;
        FILE* f = fopen("ux0:data/swbf2/pstest/00.cg", "rb"); if (!f) { g_r0ShaStress = 0; Stage4Log("R0SHASTRESS no file"); return; }
        while ((k = fread(buf, 1, sizeof(buf), f)) > 0) src->append(buf, k); fclose(f);
        Stage4Log("R0SHASTRESS on, text %u bytes, old memory=%d", (unsigned)src->size(), g_r0ShaMemOld);
    }
    std::vector<unsigned char> o; const bool ok = R0CgCompile(*src, 1, o);
    unsigned h = 2166136261u; for (unsigned char q : o) h = (h ^ q) * 16777619u;
    if (!n++) first = h; else if (h != first || !ok) ++wrong;
    if (n % 10 == 1) Stage4Log("R0SHASTRESS n=%u wrong=%u hash=%08x KB=%u heap=%u", n, wrong, h, g_shaNow >> 10, g_shaOut);
    sceKernelDelayThread(3000);
}
static R0CgJob* g_rdJob = 0;
static int R0CgWorker(SceSize, void*)
{

    for (;;)
    {
        int j = -1;
        sceKernelLockMutex(g_cgMtx, 1, NULL);
        for (int i = 0; i < kCgJobs; ++i) if (g_cgJobs[i].state == 1) { j = i; g_cgJobs[i].state = 2; break; }
        sceKernelUnlockMutex(g_cgMtx, 1);
        if (j < 0 && g_r0ShaStress) { R0ShaStressStep(); continue; }
        if (j < 0) { sceKernelDelayThread(2000); continue; }
        R0CgJob& b = g_cgJobs[j];
        const double t0 = Stage2NowMs();
        b.vOk = b.needV ? R0CgCompile(b.vsrc, 0, b.vbin) : 1;
        b.pOk = b.needP ? R0CgCompile(b.psrc, 1, b.fbin) : 1;
        b.ms = Stage2NowMs() - t0;
        __sync_synchronize();
        b.state = 3;
    }
    return 0;
}
static bool R0AsyncReady()
{
    if (g_r0SyncSh) return false;
    if (g_cgTid >= 0) return true;
    static int s_failed = 0;
    if (s_failed) return false;
    g_cgMtx = sceKernelCreateMutex("r0cgq", 0, 0, NULL);
    if (g_sharkMtx < 0) g_sharkMtx = sceKernelCreateMutex("r0shark", SCE_KERNEL_MUTEX_ATTR_RECURSIVE, 0, NULL);

    const SceUID t = (g_cgMtx >= 0 && g_sharkMtx >= 0) ? sceKernelCreateThread("r0cgw", R0CgWorker, 0x10000100 + 30, 256 * 1024, 0, 0, NULL) : -1;
    if (t < 0 || sceKernelStartThread(t, 0, NULL) < 0) { s_failed = 1; Stage4Log("R0ASYNCSH worker failed 0x%08x - compiling on the render thread", (unsigned)t); return false; }
    g_cgTid = t;
    vgl_r0_shark_lock = R0SharkLock;
    Stage4Log("R0ASYNCSH worker started");
    return true;
}
static int g_r0AsyncVtype[16];

int g_r0ShKeyOld = 0;
static unsigned long long R0XTextKey(const std::string& s, int frag)
{
    unsigned long long h = 1469598103934665603ull;
    for (size_t i = 0; i < s.size(); ++i) h = (h ^ (unsigned char)s[i]) * 1099511628211ull;
    h ^= h >> 31;
    return frag ? h & ~(1ull << 63) : h | 1ull << 63;
}
static unsigned long long R0XVsKey(unsigned vh, unsigned sig)
{
    const unsigned long long k = ((unsigned long long)vh << 32) | sig;
    if (!g_r0Sm1OutMask) return k | 1ull << 63;
    unsigned long long h = 1469598103934665603ull;
    h = (h ^ k) * 1099511628211ull; h ^= h >> 29;
    h = (h ^ g_r0Sm1OutMask) * 0xBF58476D1CE4E5B9ull; h ^= h >> 31;
    return h | 1ull << 63;
}
static unsigned long long R0XPsKey(unsigned ph)
{
    return (unsigned long long)(ph ^ ((g_xBuildFlip >> 16 & 15u) * 0x9E3779B1u)) | (g_xBuildNoAlpha ? 1ull << 62 : 0ull) | (g_xBuildAlphaOnly ? 1ull << 61 : 0ull) | ((unsigned long long)g_xBuildAFunc << 56) | ((unsigned long long)(g_xBuildFlip & 15) << 52) | ((g_xBuildFlip & 16) ? 1ull << 60 : 0ull) | ((unsigned long long)(g_xBuildProj & 0xfff) << 32) | ((unsigned long long)((g_xBuildFlip >> 8) & 255) << 44);
}
int g_r0WarmMake = 0;
static int g_xWarmMiss = 0;
int g_r0AsyncFullOld = 0;
static int g_asyncFull = 0;
static unsigned g_asyncFullAt = ~0u, g_asyncFullSkips = 0;
static unsigned long long g_linkText = 0;
static bool LinkXProg(R0XProg& x, const std::string& vsrc, const std::string& psrc, unsigned vh, unsigned ph,
                      const unsigned inUse, unsigned sig = 0, unsigned declared = 0)
{

    x.declaredMask = declared;
    x.usedMask = inUse;
    x.vh = vh; x.ph = ph;

    unsigned long long k = 1469598103934665603ull;
    R0XCacheGuardBoot();
    if (!g_noXCache)
    {
        for (size_t i = 0; i < vsrc.size(); ++i) k = (k ^ (unsigned char)vsrc[i]) * 1099511628211ull;
        k = (k ^ 0xA5u) * 1099511628211ull;
        for (size_t i = 0; i < psrc.size(); ++i) k = (k ^ (unsigned char)psrc[i]) * 1099511628211ull;
        k = (k ^ inUse) * 1099511628211ull;
        g_linkText = k;
        if (g_r0ProgShare && R0ShareFind(x, k)) return true;
        R0XPackInit();
        auto pe = g_xpack.find(k);
        const bool imported = pe == g_xpack.end() && g_xWarming && R0XImportOld(k);
        if (imported) pe = g_xpack.find(k);
        if (pe != g_xpack.end())
        {
            static unsigned char s_bin[256 << 10];
            const SceUInt64 rt0 = sceKernelGetProcessTimeWide();
            const R0XPackEnt e = pe->second;
            const bool haveRd = g_rdJob && g_rdJob->rdKey == k && g_rdJob->rdFd == e.fd && g_rdJob->rdOff == e.off && g_rdJob->rdLen == e.len;
            if (!haveRd && !imported && g_r0AsyncAllowed && !g_r0AsyncFinishing && !g_xWarming && !R0XPackInMem(e.fd, e.off + e.len) && R0AsyncReady() && R0RdReady())
            {
                int j = -1;
                sceKernelLockMutex(g_cgMtx, 1, NULL);
                for (int i = 0; i < kCgJobs; ++i) if (g_cgJobs[i].state == 0) { j = i; break; }
                if (j >= 0)
                {
                    R0CgJob& b = g_cgJobs[j];
                    b.vsrc = vsrc; b.psrc = psrc; b.vk = b.pk = 0; b.needV = b.needP = 0;
                    b.vbin.clear(); b.fbin.clear(); b.vOk = b.pOk = 0;
                    b.vh = vh; b.ph = ph; b.sig = sig; b.inUse = inUse; b.declared = declared;
                    b.var = g_xBuildVar; b.outMask = g_r0Sm1OutMask;
                    for (int i = 0; i < 16; ++i) b.vtype[i] = g_r0AsyncVtype[i];
                    b.rd = 1; b.rdN = 0; b.rdFd = e.fd; b.rdOff = e.off; b.rdLen = e.len; b.rdKey = k;
                    b.t0 = Stage2NowMs();
                    __sync_synchronize();
                    b.state = 4;
                }
                sceKernelUnlockMutex(g_cgMtx, 1);
                if (j >= 0) { ++g_asyncQueued; x.jobId = j + 1; x.prog = 0; x.ok = false; return false; }
                g_asyncFull = 1; return false;
            }
            const int n = haveRd ? g_rdJob->rdN : R0XPackRead(e.fd, s_bin, e.len, e.off);
            g_xtRead += sceKernelGetProcessTimeWide() - rt0;
            if (imported) { sceIoClose(e.fd); g_xpack.erase(pe); }
            const unsigned char* body = haveRd ? g_rdJob->vbin.data() : s_bin;
            size_t bh = 0; unsigned vl = 0, fl = 0;
            const bool good = n == (int)e.len && R0XSum(body, e.len) == e.sum && R0XBlobSane(body, e.len, &bh, &vl, &fl);
            if (!good) { Stage4Log("R0XCACHE reject %016llx (n=%d)", k, n); if (!imported) g_xpack.erase(pe); }
            else if (e.ship) ++g_r0ShipCacheHits;
            if (good)
            {

                const GLuint cvs = glCreateShader(GL_CG_VERTEX_SHADER_EXT);
                const GLuint cfs = glCreateShader(GL_CG_FRAGMENT_SHADER_EXT);
                glShaderBinary(1, &cvs, 0, body + bh + 4, (GLsizei)vl);
                glShaderBinary(1, &cfs, 0, body + bh + 8 + vl, (GLsizei)fl);
                if (!g_r0Cost) R0PsInstrNote(ph, body + bh + 8 + vl + 4, fl - 4);
                x.prog = glCreateProgram();
                glAttachShader(x.prog, cvs);
                glAttachShader(x.prog, cfs);
                for (int a = 0; a < 16; ++a)
                    if (inUse >> a & 1) { char nm[8]; snprintf(nm, sizeof(nm), "v%d", a); glBindAttribLocation(x.prog, a, nm); }
                glLinkProgram(x.prog);

                if (g_r0XDelOld) { glDeleteShader(cvs); glDeleteShader(cfs); }
                GLint linked = 0;
                glGetProgramiv(x.prog, GL_LINK_STATUS, &linked);
                if (linked) { ++g_xCacheHits; return XProgLocs(x); }
                Stage4Log("R0XCACHE bad entry %016llx (relink failed) - recompiling", k);
                glDeleteProgram(x.prog); x.prog = 0;
            }
        }
    }

    if (g_xWarming && !g_r0WarmMake) { g_xWarmMiss = 1; return false; }
    {

        const unsigned long long vk = g_r0ShKeyOld ? R0XVsKey(vh, sig) : R0XTextKey(vsrc, 0);
        const unsigned long long pk = g_r0ShKeyOld ? R0XPsKey(ph) : R0XTextKey(psrc, 1);
        const int needV = g_xshaders.find(vk) == g_xshaders.end();
        const int needP = g_xshaders.find(pk) == g_xshaders.end();
        if ((needV || needP) && g_r0AsyncAllowed && !g_r0AsyncFinishing && R0AsyncReady())
        {
            int j = -1;
            sceKernelLockMutex(g_cgMtx, 1, NULL);
            for (int i = 0; i < kCgJobs; ++i) if (g_cgJobs[i].state == 0) { j = i; break; }
            if (j >= 0)
            {
                R0CgJob& b = g_cgJobs[j];
                b.vsrc = vsrc; b.psrc = psrc; b.vk = vk; b.pk = pk; b.needV = needV; b.needP = needP;
                b.vbin.clear(); b.fbin.clear(); b.vOk = b.pOk = 0; b.rd = 0;
                b.vh = vh; b.ph = ph; b.sig = sig; b.inUse = inUse; b.declared = declared;
                b.var = g_xBuildVar; b.outMask = g_r0Sm1OutMask;
                for (int n = 0; n < 16; ++n) b.vtype[n] = g_r0AsyncVtype[n];
                b.t0 = Stage2NowMs();
                b.state = 1;
            }
            sceKernelUnlockMutex(g_cgMtx, 1);
            if (j >= 0)
            {
                ++g_asyncQueued;
                x.jobId = j + 1; x.prog = 0; x.ok = false;
                Stage4Log("R0ASYNCSH queued #%d vs=%08x ps=%08x needV=%d needP=%d", j, vh, ph, needV, needP);
                return false;
            }

            if (!g_r0AsyncFullOld) { g_asyncFull = 1; return false; }
        }
    }
    char what[64];
    snprintf(what, sizeof(what), "xlate vs %08x", vh);
    const GLuint vs = XShader(GL_CG_VERTEX_SHADER_EXT, g_r0ShKeyOld ? R0XVsKey(vh, sig) : R0XTextKey(vsrc, 0), vsrc, what);
    snprintf(what, sizeof(what), "xlate ps %08x", ph);
    const GLuint fs = XShader(GL_CG_FRAGMENT_SHADER_EXT, g_r0ShKeyOld ? R0XPsKey(ph) : R0XTextKey(psrc, 1), psrc, what);
    bool ok = vs && fs;
    x.prog = 0;
    x.ok = false;
    ++g_xCompiles;
    if (ok)
    {
        x.prog = glCreateProgram();
        glAttachShader(x.prog, vs);
        glAttachShader(x.prog, fs);
        for (int n = 0; n < 16; ++n)
            if (inUse >> n & 1)
            {
                char nm[8];
                snprintf(nm, sizeof(nm), "v%d", n);
                glBindAttribLocation(x.prog, n, nm);
            }
        glLinkProgram(x.prog);
        GLint linked = 0;
        glGetProgramiv(x.prog, GL_LINK_STATUS, &linked);
        ok = linked != 0;
        if (!ok) { Stage4Log("R0XLATE link FAILED vs=%08x ps=%08x", vh, ph); glDeleteProgram(x.prog); x.prog = 0; }
    }
    if (!ok) return false;
    if (!g_noXCache)
    {
        static unsigned char s_out[256 << 10];
        GLsizei len = 0; GLenum fmt = 0;
        glGetProgramBinary(x.prog, (GLsizei)sizeof(s_out), &len, &fmt, s_out);
        if (len > 64 && (size_t)len < (250u << 10) && R0XBlobSane(s_out, (size_t)len))
        {
            R0XPackRec h; memset(&h, 0, sizeof(h));
            h.magic = kR0XPackMagic; h.len = (unsigned)len; h.key = k; h.sum = R0XSum(s_out, (size_t)len);
            R0XPost(0, &h, sizeof(h), s_out, (unsigned)len);
        }
    }
    return XProgLocs(x);
}

static bool XProgLocs(R0XProg& x)
{
    x.ok = true;

    x.missMask = 0;
    const unsigned miss = x.declaredMask & ~x.usedMask;
    if (miss)
    {
        for (int n = 0; n < 16; ++n)
        {
            if (!(miss >> n & 1)) continue;
            char nm[8];
            snprintf(nm, sizeof(nm), "v%d", n);
            const GLint loc = glGetAttribLocation(x.prog, nm);
            if (loc >= 0 && loc < 16) x.missMask |= 1u << loc;
        }
        if (g_glSafe)
        {
            ++g_glSafeProgs;
            Stage4Log("R0GLSAFE program vs=%08x ps=%08x declared=%04x used=%04x miss(vN)=%04x glslots=%04x",
                      x.vh, x.ph, x.declaredMask, x.usedMask, miss, x.missMask);
        }
    }
    if (g_glSafe)
    {

        ++g_glSafeProgTot;
        if (g_glSafeProgTot <= 24)
            Stage4Log("R0GLSAFE mask#%u vs=%08x ps=%08x declared=%04x used=%04x miss=%04x slots=%04x",
                      g_glSafeProgTot, x.vh, x.ph, x.declaredMask, x.usedMask, miss, x.missMask);
    }
    x.locC = glGetUniformLocation(x.prog, "c");
    for (int k = 0; k < 8; ++k)
    {
        char nm[8];
        snprintf(nm, sizeof(nm), "pc%d", k);
        x.locPc[k] = glGetUniformLocation(x.prog, nm);
    }
    for (int k = 0; k < 4; ++k)
    {
        char nm[8];
        snprintf(nm, sizeof(nm), "s%d", k);
        x.locS[k] = glGetUniformLocation(x.prog, nm);
        snprintf(nm, sizeof(nm), "Ubem%d", k);
        x.locBem[k] = glGetUniformLocation(x.prog, nm);
        snprintf(nm, sizeof(nm), "Uflip%d", k);
        x.locFlip[k] = glGetUniformLocation(x.prog, nm);
    }
    x.locFogColor = glGetUniformLocation(x.prog, "UfogColor");
    x.locFogOn = glGetUniformLocation(x.prog, "UfogOn");
    x.locAlphaFunc = glGetUniformLocation(x.prog, "UalphaFunc");
    x.locAlphaRef = glGetUniformLocation(x.prog, "UalphaRef");
    return true;
}

static GLenum GlBlend(DWORD b)
{
    switch (b)
    {
    case D3DBLEND_ZERO: return GL_ZERO;
    case D3DBLEND_ONE: return GL_ONE;
    case D3DBLEND_SRCCOLOR: return GL_SRC_COLOR;
    case D3DBLEND_INVSRCCOLOR: return GL_ONE_MINUS_SRC_COLOR;
    case D3DBLEND_SRCALPHA: return GL_SRC_ALPHA;
    case D3DBLEND_INVSRCALPHA: return GL_ONE_MINUS_SRC_ALPHA;
    case D3DBLEND_DESTALPHA: return GL_DST_ALPHA;
    case D3DBLEND_INVDESTALPHA: return GL_ONE_MINUS_DST_ALPHA;
    case D3DBLEND_DESTCOLOR: return GL_DST_COLOR;
    case D3DBLEND_INVDESTCOLOR: return GL_ONE_MINUS_DST_COLOR;
    case D3DBLEND_SRCALPHASAT: return GL_SRC_ALPHA_SATURATE;
    default: return GL_ONE;
    }
}

static GLenum GlCmpFunc(DWORD f)
{
    switch (f)
    {
    case D3DCMP_NEVER: return GL_NEVER;
    case D3DCMP_LESS: return GL_LESS;
    case D3DCMP_EQUAL: return GL_EQUAL;
    case D3DCMP_LESSEQUAL: return GL_LEQUAL;
    case D3DCMP_GREATER: return GL_GREATER;
    case D3DCMP_NOTEQUAL: return GL_NOTEQUAL;
    case D3DCMP_GREATEREQUAL: return GL_GEQUAL;
    default: return GL_ALWAYS;
    }
}
static GLenum GlStencilOp(DWORD o)
{
    switch (o)
    {
    case D3DSTENCILOP_ZERO: return GL_ZERO;
    case D3DSTENCILOP_REPLACE: return GL_REPLACE;
    case D3DSTENCILOP_INCRSAT: return GL_INCR;
    case D3DSTENCILOP_DECRSAT: return GL_DECR;
    case D3DSTENCILOP_INVERT: return GL_INVERT;
    case D3DSTENCILOP_INCR: return GL_INCR_WRAP;
    case D3DSTENCILOP_DECR: return GL_DECR_WRAP;
    default: return GL_KEEP;
    }
}

static void GlAttrType(unsigned t, int* n, GLenum* type, GLboolean* norm)
{
    *norm = GL_FALSE;
    switch (t)
    {
    case D3DDECLTYPE_FLOAT1: *n = 1; *type = GL_FLOAT; break;
    case D3DDECLTYPE_FLOAT2: *n = 2; *type = GL_FLOAT; break;
    case D3DDECLTYPE_FLOAT3: *n = 3; *type = GL_FLOAT; break;
    case D3DDECLTYPE_FLOAT4: *n = 4; *type = GL_FLOAT; break;
    case D3DDECLTYPE_D3DCOLOR: *n = 4; *type = GL_UNSIGNED_BYTE; *norm = GL_TRUE; break;
    case D3DDECLTYPE_UBYTE4: *n = 4; *type = GL_UNSIGNED_BYTE; break;
    case D3DDECLTYPE_SHORT2: *n = 2; *type = GL_SHORT; break;
    case D3DDECLTYPE_SHORT4: *n = 4; *type = GL_SHORT; break;
    case D3DDECLTYPE_UBYTE4N: *n = 4; *type = GL_UNSIGNED_BYTE; *norm = GL_TRUE; break;
    case D3DDECLTYPE_SHORT2N: *n = 2; *type = GL_SHORT; *norm = GL_TRUE; break;
    case D3DDECLTYPE_SHORT4N: *n = 4; *type = GL_SHORT; *norm = GL_TRUE; break;
    case D3DDECLTYPE_USHORT2N: *n = 2; *type = GL_UNSIGNED_SHORT; *norm = GL_TRUE; break;
    case D3DDECLTYPE_USHORT4N: *n = 4; *type = GL_UNSIGNED_SHORT; *norm = GL_TRUE; break;
    case D3DDECLTYPE_FLOAT16_2: *n = 2; *type = GL_HALF_FLOAT; break;
    case D3DDECLTYPE_FLOAT16_4: *n = 4; *type = GL_HALF_FLOAT; break;
    default: *n = -1; *type = GL_FLOAT; break;
    }
}

static int g_wrapBug = 0;
extern "C" void R0SetWrapBug(int v) { g_wrapBug = v; }
static void BindStageTexture(R0Device* dev, int k, bool cube)
{
    R0Texture* t = dev->texs_[k];
    if (cube)
    {

        GLuint id = (t && (R0TexKind(t) == 2)) ? ((R0CubeTexture*)(void*)t)->GlTexture() : 0;
        if (!id)
        {
            if (!g_blackCube)
            {
                static const unsigned char black[4] = { 0, 0, 0, 255 };
                glGenTextures(1, &g_blackCube);
                glBindTexture(GL_TEXTURE_CUBE_MAP, g_blackCube);
                for (unsigned f = 0; f < 6; ++f)
                    glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + f, 0, GL_RGBA, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, black);
                glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
                glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
                R0GlForeign();
            }
            id = g_blackCube;
        }
        R0GlActiveUnit(k);
        glBindTexture(GL_TEXTURE_CUBE_MAP, id);
        ++g_pw.texBinds;
        return;
    }
    if (t && (R0TexKind(t) == 3))
    {
        const GLuint vid = ((R0VolumeTexture*)(void*)t)->GlTexture();
        R0GlBindTex(k, vid ? vid : g_whiteTex);
        return;
    }
    static unsigned s_foreign = 0;
    if (t && !(R0TexKind(t) == 1))
    {
        if (s_foreign++ < 20) Stage4Log("R0XLATE stage %d texture %p is not an R0Texture - white (liveCube=%d vs=%08x ps=%08x)", k, (void*)t, (int)(R0TexKind(t) == 2), dev->curVS_ ? dev->curVS_->hash : 0u, dev->curPS_ ? dev->curPS_->hash : 0u);
        t = 0;
    }
    if (!t) { R0GlBindTex(k, g_whiteTex); return; }
    const GLuint id = t->GlTexture();
    R0GlBindTex(k, id);
    const DWORD* ss = dev->sstates_[k];
    GLenum wrap[2];
    for (int a = 0; a < 2; ++a)
    {
        const DWORD m = ss[D3DSAMP_ADDRESSU + a];
        wrap[a] = (m == D3DTADDRESS_MIRROR) ? GL_MIRRORED_REPEAT
                : (m == D3DTADDRESS_CLAMP || m == D3DTADDRESS_BORDER) ? GL_CLAMP_TO_EDGE : GL_REPEAT;
    }
    const bool magPoint = ss[D3DSAMP_MAGFILTER] == D3DTEXF_POINT;
    const bool minPoint = ss[D3DSAMP_MINFILTER] == D3DTEXF_POINT;
    const DWORD mip = ss[D3DSAMP_MIPFILTER];
    GLenum minf;
    if (t->nlevels_ <= 1 || mip == D3DTEXF_NONE || g_noMip) minf = minPoint ? GL_NEAREST : GL_LINEAR;
    else if (mip == D3DTEXF_POINT) minf = minPoint ? GL_NEAREST_MIPMAP_NEAREST : GL_LINEAR_MIPMAP_NEAREST;
    else minf = minPoint ? GL_NEAREST_MIPMAP_LINEAR : (g_bilin ? GL_LINEAR_MIPMAP_NEAREST : GL_LINEAR_MIPMAP_LINEAR);
    const GLenum mag = magPoint ? GL_NEAREST : GL_LINEAR;

    const unsigned key = (unsigned)id * 2654435761u + (unsigned)wrap[0] + (unsigned)wrap[1] * 8u +
                         (unsigned)minf * 64u + (unsigned)mag * 4096u;
    if (!g_pfOldPath && t->sampHave_[0] && t->sampKey_[0] == key) { ++g_pw.texSkip; }
    else
    {

        if (!g_wrapBug) R0GlActiveUnit(k);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrap[0]);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wrap[1]);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, minf);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, mag);
        t->sampKey_[0] = key;
        t->sampHave_[0] = 1;
    }
    if (g_pfOldPath) glActiveTexture(GL_TEXTURE0);
    ++g_pw.texBinds;
}

struct R0VglVbo { void* ptr; int size; };
static void R0GpuCompare(GLuint name, const unsigned char* cpu, size_t n, const char* kind, void* owner)
{
    static unsigned s_logs = 0, s_checks = 0;
    ++s_checks;
    const R0VglVbo* v = (const R0VglVbo*)(uintptr_t)name;
    if (!v || !v->ptr) return;
    const size_t m = (size_t)v->size < n ? (size_t)v->size : n;
    const unsigned char* g = (const unsigned char*)v->ptr;
    size_t first = m, bad = 0;
    for (size_t i = 0; i < m; ++i)
        if (g[i] != cpu[i]) { if (first == m) first = i; ++bad; }
    if ((bad || (size_t)v->size != n) && s_logs < 300)
    {
        ++s_logs;
        Stage4Log("R0GPUDIFF %s buf=%p gpu=%p gsize=%d cpu=%u bad=%u first=%u checks=%u frame=%u ps=%08x vs=%08x",
                  kind, owner, v->ptr, v->size, (unsigned)n, (unsigned)bad, (unsigned)first, s_checks, g_frame,
                  g_curPsHash, g_curVsHash);
    }
}
template <class B>
static void UploadRaw(B* b, GLenum target)
{
    if (b->glbuf_ && b->glver_ == b->dirty_ && !g_r0AlwaysUpload)
    {
        if (g_r0BufCheck && (g_frame % 60u) == 0u)
        {
            const unsigned h = R0Fnv(b->data_.data(), b->data_.size());
            static unsigned s_staleLogs = 0;
            if (h != b->upHash_ && s_staleLogs < 200)
            {
                ++s_staleLogs;
                Stage4Log("R0STALE %s buf=%p bytes=%u ver=%u locks=%u unlocks=%u lastLock off=%u size=%u flags=%x frame=%u now=%u where=%s ps=%08x vs=%08x",
                          target == GL_ARRAY_BUFFER ? "vb" : "ib", (void*)b, (unsigned)b->data_.size(), b->dirty_,
                          b->locks_, b->unlocks_, b->lockOff_, b->lockSize_, b->lockFlags_, b->lockFrame_, g_frame,
                          g_where, g_curPsHash, g_curVsHash);
            }
            b->upHash_ = h;
            R0GpuCompare(b->glbuf_, b->data_.data(), b->data_.size(), target == GL_ARRAY_BUFFER ? "vb" : "ib", (void*)b);
        }
        R0GlBindBufC(target, b->glbuf_);
        return;
    }

    if (b->glbuf_ && g_r0Orphan) { if (!g_r0NoFree) glDeleteBuffers(1, &b->glbuf_); b->glbuf_ = 0; ++g_r0Orphans; }
    if (!b->glbuf_) glGenBuffers(1, &b->glbuf_);
    R0GlBindBufC(target, b->glbuf_);
    ++b->uploads_;
    static unsigned s_bigLogs = 0;
    if (b->data_.size() >= (256u << 10) && s_bigLogs < 60)
    {
        ++s_bigLogs;
        Stage4Log("R0XUP %s buf=%p bytes=%u uploads=%u frame=%u xdraws=%u", target == GL_ARRAY_BUFFER ? "vb" : "ib",
                  (void*)b, (unsigned)b->data_.size(), b->uploads_ + 1, g_frame, g_xDraws);
    }
    R0Mark("XlateDraw upload");

    {
        const unsigned long long u0 = R0TUs();
        glBufferData(target, (GLsizeiptr)b->data_.size(), b->data_.data(),
                     (g_r0ScratchOld && b->uploads_ > 2) ? GL_DYNAMIC_DRAW : GL_STATIC_DRAW);
        g_pw.bufUs += R0TUs() - u0;
    }
    R0Mark("XlateDraw uploaded");
    g_xUploadBytes += b->data_.size();
    b->glver_ = b->dirty_;
    if (g_r0BufCheck) b->upHash_ = R0Fnv(b->data_.data(), b->data_.size());
}

typedef decltype(g_xprogs)::iterator R0XProgIt;
static unsigned g_dumpVsHash = 0;
extern "C" void R0SetDumpVs(unsigned h) { g_dumpVsHash = h; }
extern "C" void R0HitchAdd(int cat, double ms);
static R0XProgIt R0BuildXProg(R0VShader* vs, R0PShader* ps, const int vtype[16], unsigned inUse, unsigned sig, unsigned long long key);
static bool R0AsyncFinish(R0XProg& x);
static unsigned long long R0XKey(unsigned vh, unsigned ph, unsigned sig)
{
    return ((unsigned long long)vh * 1000003ull) ^ ((unsigned long long)ph << 32) ^ (unsigned long long)sig * 0x9E3779B1ull;
}

struct R0XCombo { unsigned vh, ph, sig, inUse; signed char vtype[16]; };
static std::set<unsigned long long, std::less<unsigned long long>, R0Alloc<unsigned long long> > g_comboKeys;
static std::vector<R0XCombo, R0Alloc<R0XCombo> > g_combos;
static bool g_combosLoaded = false;
static unsigned g_warmLinked = 0, g_warmRuns = 0;
static void R0LoadCombos()
{
    if (g_combosLoaded) return;
    g_combosLoaded = true;

    static const char* const kLists[3] = { "app0:xcombos.bin", kXCombosCard, "ux0:data/swbf2/xc2/combos.bin" };
    for (int i = g_r0NoShipCache ? 1 : 0; i < 3; ++i)
    {
        FILE* f = fopen(kLists[i], "rb");
        if (!f) continue;
        R0XCombo c;
        while (fread(&c, sizeof(c), 1, f) == 1)
            if (g_comboKeys.insert(R0XKey(c.vh, c.ph, c.sig)).second) g_combos.push_back(c);
        fclose(f);
    }
    Stage4Log("R0XWARM list %u combos", (unsigned)g_combos.size());
}

struct R0XCombo3 { unsigned magic; char map[4]; unsigned vh, ph, sig, inUse; signed char vtype[16]; R0Var var; };
static const unsigned kCombo3Magic = 0x33435852u;
static volatile int g_warmReq = 0;
static char g_warmMapReq[4];
static char g_warmMap[4];
static unsigned g_warmStamp = 0;
static std::vector<R0XCombo3, R0Alloc<R0XCombo3> > g_combos3;
extern "C" void R0WarmMission(const char* script)
{
    char m[4] = { 0, 0, 0, 0 };
    for (int i = 0; i < 4 && script && script[i]; ++i) m[i] = (char)(script[i] | 0x20);
    memcpy(g_warmMapReq, m, 4);
    __sync_synchronize();
    g_warmReq = 1;
}

int g_r0WarmEndOld = 0;
extern "C" void R0WarmLoadEnd(const char* script) { R0WarmMission(script); if (!g_r0WarmEndOld) g_warmReq = 2; }
static void R0LoadCombos3()
{
    g_comboKeys.clear(); g_combos3.clear();
    static const char* const kLists[2] = { "app0:xcombos3.bin", kXCombos3Card };
    for (int i = g_r0NoShipCache ? 1 : 0; i < 2; ++i)
    {
        FILE* f = fopen(kLists[i], "rb");
        if (!f) continue;
        R0XCombo3 c;
        while (fread(&c, sizeof(c), 1, f) == 1)
        {
            if (c.magic != kCombo3Magic) break;
            if (g_r0NoFogOld && (c.var.flipBits >> 20 & 1)) continue;
            if (g_atSpecial && c.var.afk == 8) continue;
            if (!g_atSpecial && (c.var.afk & 7)) continue;
            if (g_r0FogOnBake && !g_r0NoFogOld && !c.var.alphaOnly && !(c.var.flipBits >> 20 & 1) && !(c.var.flipBits >> 25 & 1)) continue;
            if ((!g_r0FlatTex && (c.var.flipBits >> 21 & 15)) || (!g_r0FogOnBake && (c.var.flipBits >> 25 & 1)) || (!g_r0PsHalf && (c.var.flipBits >> 26 & 1))) continue;
            if (memcmp(c.map, g_warmMap, 4) == 0 && g_comboKeys.insert(R0VarKey(c.vh, c.ph, c.sig, c.var)).second) g_combos3.push_back(c);
        }
        fclose(f);
    }
    Stage4Log("R0XWARM3 map=%.4s list %u programs", g_warmMap, (unsigned)g_combos3.size());
}
static std::set<unsigned long long, std::less<unsigned long long>, R0Alloc<unsigned long long> > g_warmMissed;
static void R0WarmXProgs3()
{
    R0XCacheGuardBoot();
    if (g_noXCache || !g_xlate || !g_warmMap[0] || g_combos3.empty()) return;
    std::map<unsigned, R0VShader*, std::less<unsigned>, R0Alloc<std::pair<const unsigned, R0VShader*> > > vsBy;
    std::map<unsigned, R0PShader*, std::less<unsigned>, R0Alloc<std::pair<const unsigned, R0PShader*> > > psBy;
    for (size_t i = 0; i < g_allVS.size(); ++i) if (!g_allVS[i]->code.empty()) vsBy[g_allVS[i]->hash] = g_allVS[i];
    for (size_t i = 0; i < g_allPS.size(); ++i) if (!g_allPS[i]->code.empty()) psBy[g_allPS[i]->hash] = g_allPS[i];

    {
        bool work = R0ProgCount() < 860;
        if (work)
        {
            work = false;
            for (size_t i = 0; i < g_combos3.size() && !work; ++i)
            {
                const R0XCombo3& c = g_combos3[i];
                const unsigned long long key = R0VarKey(c.vh, c.ph, c.sig, c.var);
                work = g_xprogs.find(key) == g_xprogs.end() && (g_r0ImportOld || !g_warmMissed.count(key)) && vsBy.count(c.vh) && psBy.count(c.ph);
            }
        }
        if (!work)
        {
            ++g_warmRuns;
            Stage4Log("R0XWARM3 run %u map=%.4s nothing to link, pack not read (list %u) programs=%u frame=%u", g_warmRuns, g_warmMap,
                      (unsigned)g_combos3.size(), (unsigned)g_xprogs.size(), R0FrameNo());
            return;
        }
    }
    const SceUInt64 t0 = sceKernelGetProcessTimeWide(), tr0 = g_xtRead, tt0 = g_xtTrans;
    R0XPackInit();
    unsigned packKB = 0;
    {
        const SceUInt64 r0 = sceKernelGetProcessTimeWide();
        SceUID fds[2] = { -1, -1 };
        for (auto& e : g_xpack) if (e.second.fd >= 0) fds[e.second.ship ? 1 : 0] = e.second.fd;
        for (int i = 0; i < 2; ++i)
        {
            if (fds[i] < 0) continue;
            const SceOff size = sceIoLseek(fds[i], 0, SCE_SEEK_END);
            if (size <= 0 || size > (6 << 20)) continue;
            unsigned char* p = (unsigned char*)malloc((size_t)size);
            if (!p) continue;
            if (sceIoPread(fds[i], p, (SceSize)size, 0) != (int)size) { free(p); continue; }
            g_xwPack[i].fd = fds[i]; g_xwPack[i].p = p; g_xwPack[i].n = (unsigned)size; packKB += (unsigned)(size >> 10);
        }
        g_xtRead += sceKernelGetProcessTimeWide() - r0;
    }
    unsigned linked = 0, miss = 0, have = 0, noShader = 0, full = 0;
    for (size_t i = 0; i < g_combos3.size(); ++i)
    {
        const R0XCombo3& c = g_combos3[i];
        const unsigned long long key = R0VarKey(c.vh, c.ph, c.sig, c.var);
        if (g_xprogs.find(key) != g_xprogs.end()) { ++have; continue; }
        if (!g_r0ImportOld && g_warmMissed.count(key)) { ++miss; continue; }
        if (R0ProgCount() >= 860) { ++full; continue; }
        auto v = vsBy.find(c.vh); auto q = psBy.find(c.ph);
        if (v == vsBy.end() || q == psBy.end()) { ++noShader; continue; }
        int vtype[16];
        for (int n = 0; n < 16; ++n) vtype[n] = c.vtype[n];
        g_xWarming = 1;
        R0VarSet(c.var);
        const bool got = R0BuildXProg(v->second, q->second, vtype, c.inUse, c.sig, key) != g_xprogs.end();
        R0VarClear();
        g_xWarming = 0;
        if (got) ++linked; else { ++miss; g_warmMissed.insert(key); }
    }
    for (int i = 0; i < 2; ++i) { free(g_xwPack[i].p); g_xwPack[i].p = 0; g_xwPack[i].fd = -1; }
    ++g_warmRuns; g_warmLinked += linked;
    Stage4Log("R0XWARM3 run %u map=%.4s linked %u (already %u, not in a pack %u, shader not loaded %u, over limit %u) pack=%uKB read=%ums translate=%ums total=%ums programs=%u frame=%u gl=%u shared=%u",
              g_warmRuns, g_warmMap, linked, have, miss, noShader, full, packKB, (unsigned)((g_xtRead - tr0) / 1000), (unsigned)((g_xtTrans - tt0) / 1000),
              (unsigned)((sceKernelGetProcessTimeWide() - t0) / 1000), (unsigned)g_xprogs.size(), R0FrameNo(), R0ProgCount(), g_progsShared);
}
static void R0RecordCombo(unsigned vh, unsigned ph, unsigned sig, unsigned inUse, const int vtype[16], const R0Var& var)
{
    if (g_noXCache) return;
    if (!g_warmOld)
    {
        if (!g_warmMap[0] || !g_comboKeys.insert(R0VarKey(vh, ph, sig, var)).second) return;
        R0XCombo3 c; memset(&c, 0, sizeof(c));
        c.magic = kCombo3Magic; memcpy(c.map, g_warmMap, 4);
        c.vh = vh; c.ph = ph; c.sig = sig; c.inUse = inUse; c.var = var;
        for (int n = 0; n < 16; ++n) c.vtype[n] = (signed char)vtype[n];
        R0XPost(2, &c, sizeof(c), 0, 0);
        return;
    }
    R0LoadCombos();
    if (!g_comboKeys.insert(R0XKey(vh, ph, sig)).second) return;
    R0XCombo c;
    c.vh = vh; c.ph = ph; c.sig = sig; c.inUse = inUse;
    for (int n = 0; n < 16; ++n) c.vtype[n] = (signed char)vtype[n];
    g_combos.push_back(c);
    R0XPost(1, &c, sizeof(c), 0, 0);
}

int g_r0NoTexList = 0;
struct R0XTexRec { char map[4]; unsigned h; };
static std::vector<unsigned, R0Alloc<unsigned> > g_texList;
static std::set<unsigned, std::less<unsigned>, R0Alloc<unsigned> > g_texListed;
static size_t g_texListPos = 0;
static void R0LoadTexList()
{
    g_texList.clear(); g_texListed.clear(); g_texListPos = 0;
    static const char* const kLists[2] = { "app0:xtex3.bin", kXTexCard };
    for (int i = g_r0NoShipCache ? 1 : 0; i < 2; ++i)
        if (FILE* f = fopen(kLists[i], "rb"))
        {
            R0XTexRec r;
            while (fread(&r, sizeof(r), 1, f) == 1)
                if (memcmp(r.map, g_warmMap, 4) == 0 && g_texListed.insert(r.h).second) g_texList.push_back(r.h);
            fclose(f);
        }
    Stage4Log("R0TEXLIST map=%.4s %u textures", g_warmMap, (unsigned)g_texList.size());
}
static void R0RecordTex(unsigned h)
{
    if (!g_warmMap[0] || g_noXCache || !g_texListed.insert(h).second) return;
    R0XTexRec r; memcpy(r.map, g_warmMap, 4); r.h = h;
    R0XPost(3, &r, sizeof(r), 0, 0);
}

int g_r0TexListOnce = 0;
static const unsigned kTexListUs = 6000;
static bool g_texListRun = false;
static unsigned g_tlN = 0, g_tlKB = 0, g_tlMs100 = 0, g_tlFrames = 0, g_tlMax100 = 0;
static void R0WarmTexList(bool start, bool all = false)
{
    if (g_r0NoTexList || g_texList.empty()) { g_texListRun = false; return; }
    if (start) { g_texListRun = true; g_texListPos = 0; g_tlN = g_tlKB = g_tlMs100 = g_tlFrames = g_tlMax100 = 0; }
    if (!g_texListRun) return;
    const SceUInt64 t0 = sceKernelGetProcessTimeWide();
    const unsigned budget = g_r0TexListOnce || all ? 3000000u : kTexListUs;
    std::map<unsigned, R0Texture*, std::less<unsigned>, R0Alloc<std::pair<const unsigned, R0Texture*> > > by;
    for (auto it = g_liveTex.begin(); it != g_liveTex.end(); ++it)
    {
        R0Texture* t = (R0Texture*)const_cast<void*>(it->first);
        if (t->nameHash_ && !t->rt_ && !t->uploaded_ && !t->lockCount) by[t->nameHash_] = t;
    }
    unsigned n = 0, kb = 0, full = 0;
    g_inTexWarm = true;
    size_t i = g_texListPos;
    for (; i < g_texList.size(); ++i)
    {
        if (n && sceKernelGetProcessTimeWide() - t0 > budget) break;
        auto it = by.find(g_texList[i]);
        if (it == by.end()) continue;
        R0Texture* t = it->second;
        bool any = false; for (size_t L = 0; L < t->levels_.size(); ++L) any |= !t->levels_[L].empty();
        if (!any) continue;
        const unsigned k = R0TexKB(t);
        if ((vglMemFree(VGL_MEM_VRAM) >> 10) < 12 * 1024 + k) { full = 1; break; }
        t->GlTexture(); t->warm_ = 1; ++n; kb += k;
    }
    g_inTexWarm = false;
    if (n) { glBindTexture(GL_TEXTURE_2D, 0); R0GlForeign(); }
    g_texListPos = i;
    const unsigned us = (unsigned)(sceKernelGetProcessTimeWide() - t0);
    g_tlN += n; g_tlKB += kb; g_tlMs100 += us / 10; ++g_tlFrames; if (us / 10 > g_tlMax100) g_tlMax100 = us / 10;
    if (!full && i < g_texList.size()) return;
    g_texListRun = false;
    Stage4Log("R0TEXLIST uploaded %u textures %u KB in %u ms over %u frames, longest %u ms%s frame=%u | free KB vram=%u", g_tlN, g_tlKB, g_tlMs100 / 100,
              g_tlFrames, g_tlMax100 / 100, full ? " (stopped: room)" : "", g_frame, (unsigned)(vglMemFree(VGL_MEM_VRAM) >> 10));
}
int g_r0NoTexWarm = 1;
int g_r0TexWarmMs = 3;

static const unsigned kTexWarmMinKB = 12 * 1024;

static void R0WarmTextures(bool force)
{
    if ((g_frame % 900) == 0 && !force) Stage4Log("R0TEXWARM frame=%u warmed and drawn %u textures %u KB, uploaded in a frame %u textures %u KB", g_frame, g_warmUsed, g_warmUsedKB, g_lazyTex, g_lazyKB);
    if (g_r0NoTexWarm) return;
    static bool s_full = false;
    if (force) s_full = false; else if (s_full) return;
    if ((vglMemFree(VGL_MEM_VRAM) >> 10) < kTexWarmMinKB) { s_full = true; return; }
    static unsigned s_tick = 0, s_total = 0, s_kbTotal = 0, s_msTotal = 0;
    static bool s_more = false;
    if (!force && !s_more && (++s_tick % 15) != 0) return;
    const SceUInt64 t0 = sceKernelGetProcessTimeWide();
    const int budgetMs = (force || g_r0TexWarmMs < 3) ? g_r0TexWarmMs : 3;
    const SceUInt64 budget = (SceUInt64)(budgetMs > 0 ? budgetMs : 3) * 1000;
    unsigned n = 0, kb = 0;
    s_more = false;
    for (auto it = g_liveTex.begin(); it != g_liveTex.end(); ++it)
    {
        R0Texture* t = (R0Texture*)const_cast<void*>(it->first);
        if (t->rt_ || t->uploaded_ || t->lockCount) continue;
        size_t bytes = 0;
        for (size_t L = 0; L < t->levels_.size(); ++L) bytes += t->levels_[L].size();
        if (!bytes) continue;
        if (sceKernelGetProcessTimeWide() - t0 >= budget) { s_more = true; break; }
        if ((vglMemFree(VGL_MEM_VRAM) >> 10) < kTexWarmMinKB + (bytes >> 10)) { s_full = true; break; }
        g_inTexWarm = true; t->GlTexture(); g_inTexWarm = false; t->warm_ = 1;
        ++n; kb += (unsigned)(bytes >> 10);
    }
    if (!n) return;
    glBindTexture(GL_TEXTURE_2D, 0);
    R0GlForeign();
    const unsigned ms = (unsigned)((sceKernelGetProcessTimeWide() - t0) / 1000);
    s_total += n; s_kbTotal += kb; s_msTotal += ms;
    if (force || !s_more || ms > 2 * (unsigned)g_r0TexWarmMs + 10)
        Stage4Log("R0TEXWARM +%u textures (%u KB) %u ms%s | total %u textures %u KB %u ms | free KB vram=%u ram=%u phycont=%u", n, kb, ms,
                  s_more ? " (more next frame)" : "", s_total, s_kbTotal, s_msTotal,
                  (unsigned)(vglMemFree(VGL_MEM_VRAM) >> 10), (unsigned)(vglMemFree(VGL_MEM_RAM) >> 10), (unsigned)(vglMemFree(VGL_MEM_PHYCONT) >> 10));
}

static void R0WarmXProgs()
{
    R0XCacheGuardBoot();
    if (g_noXCache || !g_xlate) return;
    R0LoadCombos();
    if (g_combos.empty()) return;
    std::map<unsigned, R0VShader*, std::less<unsigned>, R0Alloc<std::pair<const unsigned, R0VShader*> > > vsBy;
    std::map<unsigned, R0PShader*, std::less<unsigned>, R0Alloc<std::pair<const unsigned, R0PShader*> > > psBy;
    for (size_t i = 0; i < g_allVS.size(); ++i) if (!g_allVS[i]->code.empty()) vsBy[g_allVS[i]->hash] = g_allVS[i];
    for (size_t i = 0; i < g_allPS.size(); ++i) if (!g_allPS[i]->code.empty()) psBy[g_allPS[i]->hash] = g_allPS[i];
    const unsigned t0 = (unsigned)(sceKernelGetProcessTimeWide() / 1000);
    const unsigned compiles0 = g_xCompiles;
    unsigned linked = 0;
    for (size_t i = 0; i < g_combos.size(); ++i)
    {
        const R0XCombo& c = g_combos[i];
        const unsigned long long key = R0XKey(c.vh, c.ph, c.sig);
        if (g_xprogs.find(key) != g_xprogs.end()) continue;
        auto v = vsBy.find(c.vh); auto q = psBy.find(c.ph);
        if (v == vsBy.end() || q == psBy.end()) continue;
        int vtype[16];
        for (int n = 0; n < 16; ++n) vtype[n] = c.vtype[n];
        g_xWarming = 1;
        R0BuildXProg(v->second, q->second, vtype, c.inUse, c.sig, key);
        g_xWarming = 0;
        ++linked;
    }
    ++g_warmRuns; g_warmLinked += linked;
    if (linked)
        Stage4Log("R0XWARM run %u linked %u (translate %u ms, read %u ms, compiles %u, imported %u) in %u ms, programs=%u", g_warmRuns, linked,
                  (unsigned)(g_xtTrans / 1000), (unsigned)(g_xtRead / 1000), g_xCompiles - compiles0, g_xImported, (unsigned)(sceKernelGetProcessTimeWide() / 1000) - t0, (unsigned)g_xprogs.size());
}

static void R0RecordCombo(unsigned vh, unsigned ph, unsigned sig, unsigned inUse, const int vtype[16], const R0Var& var);
static R0XProgIt R0BuildXProg(R0VShader* vs, R0PShader* ps, const int vtype[16], unsigned inUse, unsigned sig, unsigned long long key)
{
    R0XProg x;
    memset(&x, 0, sizeof(x));
    R0Sm1VsInfo vinfo;
    const SceUInt64 tt0 = sceKernelGetProcessTimeWide();

    const std::string psrc = R0Sm1TranslatePS((const unsigned*)ps->code.data(), &x.pi);
    g_r0Sm1OutMask = x.pi.useMask;
    const std::string vsrc = R0Sm1TranslateVS((const unsigned*)vs->code.data(), vtype, &vinfo);
    g_xtTrans += sceKernelGetProcessTimeWide() - tt0;
    Stage4Log("R0XLATE compiling vs=%08x ps=%08x sig=%08x types=%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d where=%s",
              vs->hash, ps->hash, sig, vtype[0], vtype[1], vtype[2], vtype[3], vtype[4], vtype[5],
              vtype[6], vtype[7], vtype[8], vtype[9], vtype[10], g_where);
    { static unsigned s_bem = 0; if (psrc.find("Ubem") != std::string::npos && s_bem++ < 6) { Stage4Log("R0BEMPS vs=%08x ps=%08x where=%s", vs->hash, ps->hash, g_where); LogLong("R0BEMPSRC", psrc); } }
    if (g_xprogs.size() >= 13 && g_xprogs.size() <= 16) { LogLong("R0XVSRC", vsrc); }
    else if ((g_dumpVsHash == 1u && vtype[2] >= 0) || (g_dumpVsHash && vs->hash == g_dumpVsHash)) {
        Stage4Log("R0XVSRCHDR vs=%08x ps=%08x", vs->hash, ps->hash);
        LogLong("R0XVSRC", vsrc); LogLong("R0XPSRC", psrc); }
    if (g_dumpVsHash == 2u) { static std::set<unsigned> s_p; if (s_p.insert(ps->hash).second) { Stage4Log("R0XPSRCHDR ps=%08x", ps->hash); LogLong("R0XPSRC", psrc); } }
    R0Mark("XlateDraw compile");
    if (vinfo.unsupported || x.pi.unsupported || (x.pi.cubeSamplers && g_cubeSkip == 2))
        x.ok = false;
    else
    {

        unsigned declared = 0;
        for (int n = 0; n < 16; ++n)
            if (vinfo.inUsage[n] >= 0) declared |= 1u << n;
        const SceUInt64 r0ht0 = sceKernelGetProcessTimeWide();
        g_xWarmMiss = 0; g_asyncFull = 0;
        LinkXProg(x, vsrc, psrc, vs->hash, ps->hash, inUse, sig, declared);
        R0HitchAdd(2, (double)(sceKernelGetProcessTimeWide() - r0ht0) / 1000.0);
    }
    g_r0Sm1OutMask = 0;
    if (g_xWarming && g_xWarmMiss) { g_xWarmMiss = 0; return g_xprogs.end(); }
    if (g_asyncFull) return g_xprogs.end();
    Stage4Log("R0XLATE prog vs=%08x ps=%08x sig=%08x ok=%d (programs=%u fails=%u) cube=%u",
              vs->hash, ps->hash, sig, (int)x.ok, (unsigned)g_xprogs.size() + 1, g_xCompileFails,
              x.pi.cubeSamplers);
    if (x.ok) R0RecordCombo(vs->hash, ps->hash, sig, inUse, vtype, g_xBuildVar);
    R0XProgIt itNew = g_xprogs.insert(std::make_pair(key, x)).first;
    if (g_r0ProgShare && x.ok && !x.share) { ++g_progsOwn; if (!g_noXCache) g_byText.insert(std::make_pair(g_linkText, &itNew->second)); }
    return itNew;
}

static bool R0AsyncFinish(R0XProg& x)
{
    R0CgJob& b = g_cgJobs[x.jobId - 1];
    if (b.state >= 4)
    {
        static unsigned s_wf = ~0u; static double s_left = 0.0;
        if (s_wf != R0FrameNo()) { s_wf = R0FrameNo(); s_left = 8.0; }
        const double w0 = Stage2NowMs();
        while (b.state >= 4 && Stage2NowMs() - w0 < s_left) sceKernelDelayThread(300);
        s_left -= Stage2NowMs() - w0;
    }
    if (b.state != 3) return false;
    if (!b.rd) { static unsigned s_f = ~0u; if (s_f == R0FrameNo()) return false; s_f = R0FrameNo(); }
    __sync_synchronize();
    if (b.rd)
    {
        const int j = x.jobId - 1;
        x.jobId = 0;
        const R0Var bv = b.var;
        R0VarSet(bv); g_r0Sm1OutMask = b.outMask;
        const int aa = g_r0AsyncAllowed; g_r0AsyncAllowed = 1; for (int n = 0; n < 16; ++n) g_r0AsyncVtype[n] = b.vtype[n];
        g_rdJob = &b; g_asyncFull = 0;
        const bool ok = LinkXProg(x, b.vsrc, b.psrc, b.vh, b.ph, b.inUse, b.sig, b.declared);
        g_rdJob = 0; g_r0AsyncAllowed = aa;
        R0VarClear(); g_r0Sm1OutMask = 0;
        if (g_asyncFull) { g_asyncFull = 0; x.jobId = j + 1; return false; }
        if (ok) R0RecordCombo(b.vh, b.ph, b.sig, b.inUse, b.vtype, bv);
        if (g_r0ProgShare && ok && !x.share) { ++g_progsOwn; g_byText.insert(std::make_pair(g_linkText, &x)); }
        ++g_asyncDone;
        static unsigned s_l = 0; const double w = Stage2NowMs() - b.t0;
        if (s_l++ < 40 || w > 200.0) Stage4Log("R0PACKASYNC frame=%u vs=%08x ps=%08x ok=%d read=%.1fms ready-after=%.0fms", g_frame, b.vh, b.ph, (int)ok, b.ms, w);
        sceKernelLockMutex(g_cgMtx, 1, NULL);
        R0CgJobDrop(b); b.rd = 0; b.state = 0;
        sceKernelUnlockMutex(g_cgMtx, 1);
        return x.ok;
    }
    if (b.needV && g_xshaders.find(b.vk) == g_xshaders.end())
    {
        GLuint sh = 0;
        if (b.vOk) { sh = glCreateShader(GL_CG_VERTEX_SHADER_EXT); glShaderBinary(1, &sh, 0, b.vbin.data(), (GLsizei)b.vbin.size()); }
        else { ++g_xCompileFails; LogLong("R0XVS", b.vsrc); }
        g_xshaders[b.vk] = sh;
    }
    if (b.needP && g_xshaders.find(b.pk) == g_xshaders.end())
    {
        GLuint sh = 0;
        if (b.pOk) { sh = glCreateShader(GL_CG_FRAGMENT_SHADER_EXT); glShaderBinary(1, &sh, 0, b.fbin.data(), (GLsizei)b.fbin.size()); }
        else { ++g_xCompileFails; LogLong("R0XPS", b.psrc); }
        g_xshaders[b.pk] = sh;
    }
    const int j = x.jobId - 1;
    x.jobId = 0;
    const R0Var bv = b.var;
    R0VarSet(bv); g_r0Sm1OutMask = b.outMask;
    g_r0AsyncFinishing = 1;
    const bool ok = LinkXProg(x, b.vsrc, b.psrc, b.vh, b.ph, b.inUse, b.sig, b.declared);
    g_r0AsyncFinishing = 0;
    R0VarClear(); g_r0Sm1OutMask = 0;
    if (ok) R0RecordCombo(b.vh, b.ph, b.sig, b.inUse, b.vtype, bv);
    if (g_r0ProgShare && ok && !x.share && !g_noXCache) { ++g_progsOwn; g_byText.insert(std::make_pair(g_linkText, &x)); }
    ++g_asyncDone;
    Stage4Log("R0ASYNCSH done #%d vs=%08x ps=%08x ok=%d compile=%.0fms ready-after=%.0fms (queued %u done %u skipped draws %u) compilerKB=%u peak=%u heap=%u",
              j, b.vh, b.ph, (int)ok, b.ms, Stage2NowMs() - b.t0, g_asyncQueued, g_asyncDone, g_asyncSkips, g_shaNow >> 10, g_shaPeak >> 10, g_shaOut);
    sceKernelLockMutex(g_cgMtx, 1, NULL);
    R0CgJobDrop(b);
    b.state = 0;
    sceKernelUnlockMutex(g_cgMtx, 1);
    return x.ok;
}

static void R0AsyncReap()
{
    static unsigned s_f = ~0u;
    if (s_f == R0FrameNo()) return;
    s_f = R0FrameNo();
    int any = 0;
    for (int i = 0; i < kCgJobs; ++i) any |= g_cgJobs[i].state == 3;
    if (!any) return;
    for (R0XProgIt it = g_xprogs.begin(); it != g_xprogs.end(); ++it)
        if (it->second.jobId && g_cgJobs[it->second.jobId - 1].state == 3) { R0AsyncFinish(it->second); return; }
}

static int g_r0FlipOn = 0;
bool R0Device::XlateDraw(D3DPRIMITIVETYPE Type, bool indexed, int baseVertex, unsigned startIndex,
                         unsigned startVertex, unsigned primCount, unsigned vertexEnd)
{
    if (rstates_[246] && g_r0NoFlashPass) return true;
    if (rstates_[247] == (g_r0SegFull ? 1u : 2u)) return true;
    if (rstates_[248] == (g_r0FewFull ? 1u : 2u)) return true;
    if (rstates_[249] && g_r0PartFull) { startIndex += primCount * 3; primCount = rstates_[249]; }
    if (!g_xlate) return false;

    if (g_r0DrawList)
    {
        bool want = false;
        for (int i = 0; i < g_capListN; ++i) if (g_capList[i] == g_frame + 1) { want = true; break; }
        if (want)
        {
            int ePos = -1;
            if (curDecl_)
                for (size_t i = 0; i < curDecl_->elems.size(); ++i)
                    if (curDecl_->elems[i].Stream == 0 && curDecl_->elems[i].Usage == D3DDECLUSAGE_POSITION && curDecl_->elems[i].UsageIndex == 0) { ePos = (int)i; break; }
            unsigned dh = 2166136261u, nIdxBad = 0;
            if (curVB_ && vbStride_ && ePos >= 0)
            {
                const unsigned cnt = indexed ? ((Type == D3DPT_TRIANGLESTRIP) ? primCount + 2 : (Type == D3DPT_TRIANGLELIST ? primCount * 3 : primCount + 1)) : 0;
                const unsigned char* vb = curVB_->data_.data(); const size_t vbn = curVB_->data_.size();
                const unsigned po = curDecl_->elems[ePos].Offset;
                for (unsigned k = 0; k < 64; ++k)
                {
                    size_t vo;
                    if (indexed && curIB_)
                    {
                        if (!cnt) break;
                        const unsigned kk = (unsigned)((unsigned long long)k * cnt / 64);
                        const bool i32 = curIB_->fmt_ == D3DFMT_INDEX32;
                        const size_t io = ((size_t)startIndex + kk) * (i32 ? 4 : 2);
                        if (io + (i32 ? 4 : 2) > curIB_->data_.size()) { ++nIdxBad; continue; }
                        const unsigned idx = i32 ? *(const unsigned*)(curIB_->data_.data() + io) : *(const unsigned short*)(curIB_->data_.data() + io);
                        vo = (size_t)vbOffset_ + ((size_t)baseVertex + idx) * vbStride_ + po;
                    }
                    else vo = (size_t)vbOffset_ + ((size_t)startVertex + k * (vertexEnd > startVertex ? (vertexEnd - startVertex) : 1) / 64) * vbStride_ + po;
                    if (vo + 6 > vbn) { ++nIdxBad; continue; }
                    for (int q = 0; q < 6; ++q) dh = (dh ^ vb[vo + q]) * 16777619u;
                }
            }
            Stage4Log("R0DL f=%u d=%u ix=%d t=%d n=%u bv=%d si=%u sv=%u ve=%u vs=%08x ps=%08x tex=%p vb=%p ib=%p str=%u off=%u pt=%d vl=%u/%u il=%u/%u dh=%08x bad=%u blend=%lu z=%lu zw=%lu cull=%lu c16w=%.1f,%.1f,%.1f",
                      g_frame, g_draws, indexed ? 1 : 0, (int)Type, primCount, baseVertex, startIndex, startVertex, vertexEnd,
                      curVS_ ? curVS_->hash : 0u, curPS_ ? curPS_->hash : 0u, (void*)texs_[0], (void*)curVB_, (void*)curIB_, vbStride_, vbOffset_,
                      ePos >= 0 ? (int)curDecl_->elems[ePos].Type : -1,
                      curVB_ ? curVB_->locks_ : 0u, curVB_ ? curVB_->lockFrame_ : 0u, curIB_ ? curIB_->locks_ : 0u, curIB_ ? curIB_->lockFrame_ : 0u,
                      dh, nIdxBad, (unsigned long)rstates_[D3DRS_ALPHABLENDENABLE], (unsigned long)rstates_[D3DRS_ZENABLE], (unsigned long)rstates_[D3DRS_ZWRITEENABLE],
                      (unsigned long)rstates_[D3DRS_CULLMODE], regs_[16][3], regs_[17][3], regs_[18][3]);
            const float fdx = regs_[16][3] - regs_[6][0], fdy = regs_[17][3] - regs_[6][1], fdz = regs_[18][3] - regs_[6][2];
            int wf = 0;
            if (curVS_) for (size_t i = 0; i < curVS_->code.size(); ++i) if (((unsigned)curVS_->code[i] & 0xFFF0FFFFu) == 0xC0000001u) { wf = 1; break; }
            Stage4Log("R0DLFOG d=%u vs=%08x wf=%d on=%lu col=%08lx c7=%.4f,%.4f,%.4f,%.4f dist=%.1f", g_draws, curVS_ ? curVS_->hash : 0u, wf,
                      (unsigned long)rstates_[D3DRS_FOGENABLE], (unsigned long)rstates_[D3DRS_FOGCOLOR],
                      regs_[7][0], regs_[7][1], regs_[7][2], regs_[7][3], sqrtf(fdx * fdx + fdy * fdy + fdz * fdz));
        }
    }
    if (!curVS_ || !curPS_ || curVS_->code.empty() || curPS_->code.empty())
    {
        ++g_xFallNoShader;

        {
            static unsigned s_seen[32]; static int s_nSeen = 0;
            unsigned h = (curVS_ ? curVS_->hash : 0u) ^ (curPS_ ? curPS_->hash * 31u : 7u) ^ (curDecl_ ? (unsigned)curDecl_->elems.size() * 977u : 0u);
            for (int k = 0; k < 4; ++k)
                for (int t = 1; t <= 6; ++t) h = (h ^ tstates_[k][t]) * 16777619u;
            bool seen = false;
            for (int i = 0; i < s_nSeen; ++i) if (s_seen[i] == h) seen = true;
            if (!seen && s_nSeen < 32)
            {
                s_seen[s_nSeen++] = h;
                char buf[900]; int o = 0;
                for (int k = 0; k < 4 && o < 560; ++k)
                    o += snprintf(buf + o, sizeof(buf) - o, " st%d[cop=%lu a1=%lx a2=%lx aop=%lu aa1=%lx aa2=%lx tci=%lx ttf=%lu tex=%d]", k,
                                  tstates_[k][D3DTSS_COLOROP], tstates_[k][D3DTSS_COLORARG1], tstates_[k][D3DTSS_COLORARG2],
                                  tstates_[k][D3DTSS_ALPHAOP], tstates_[k][D3DTSS_ALPHAARG1], tstates_[k][D3DTSS_ALPHAARG2],
                                  tstates_[k][D3DTSS_TEXCOORDINDEX], tstates_[k][D3DTSS_TEXTURETRANSFORMFLAGS],
                                  texs_[k] ? 1 : 0);
                if (curDecl_)
                    for (size_t i = 0; i < curDecl_->elems.size() && o < 580; ++i)
                        o += snprintf(buf + o, sizeof(buf) - o, " e@%u u%u.%u t%u", curDecl_->elems[i].Offset,
                                      curDecl_->elems[i].Usage, curDecl_->elems[i].UsageIndex, curDecl_->elems[i].Type);
                Stage4Log("R0FFPS frame=%u stride=%u pshash=%08x ps=%p pslen=%d vs=%08x tfactor=%08lx blend=%lu src=%lu dst=%lu at=%lu%s", g_frame, vbStride_, curPS_ ? curPS_->hash : 0u, (void*)curPS_, curPS_ ? (int)curPS_->code.size() : -1, curVS_ ? curVS_->hash : 0u,
                          rstates_[D3DRS_TEXTUREFACTOR], rstates_[D3DRS_ALPHABLENDENABLE], rstates_[D3DRS_SRCBLEND],
                          rstates_[D3DRS_DESTBLEND], rstates_[D3DRS_ALPHATESTENABLE], buf);
            }
        }
        return false;
    }
    if (curDecl_->hasPosT_) { ++g_xFallPosT; return false; }
    g_curPsHash = curPS_->hash; g_curVsHash = curVS_->hash;
    if (!curVS_->scanned) { R0Sm1ScanVS((const unsigned*)curVS_->code.data(), &curVS_->scan); curVS_->scanned = 1; }
    const R0Sm1VsInfo& vi = curVS_->scan;

    static R0ElemEnt s_elemC[256];
    R0ElemEnt& ec = s_elemC[(curVS_->hash ^ curDecl_->id_ * 37u) & 255u];
    if (ec.decl != curDecl_->id_ || ec.vh != curVS_->hash || g_r0CpuOld)
    {
    ec.decl = 0;
    int (&elem)[16] = ec.elem; int (&vtype)[16] = ec.vtype;
    unsigned inUse = 0, sig = 2166136261u;
    for (int n = 0; n < 16; ++n)
    {
        elem[n] = -1; vtype[n] = -1;
        if (vi.inUsage[n] < 0) continue;
        for (size_t i = 0; i < curDecl_->elems.size(); ++i)
        {
            const D3DVERTEXELEMENT9& e = curDecl_->elems[i];
            if (e.Usage == vi.inUsage[n] && e.UsageIndex == vi.inIndex[n])
            {
                if (e.Stream != 0) { ++g_xFallElem; return false; }
                elem[n] = (int)i; vtype[n] = e.Type; inUse |= 1u << n;
                break;
            }
        }
        sig = (sig ^ (unsigned)(vtype[n] + 2 + n * 32)) * 16777619u;
    }
    ec.decl = curDecl_->id_; ec.vh = curVS_->hash; ec.inUse = inUse; ec.sig = sig;
    ec.na = 0;
    for (int n = 0; n < 16 && ec.na >= 0; ++n)
    {
        if (!(inUse >> n & 1)) continue;
        const D3DVERTEXELEMENT9& e = curDecl_->elems[elem[n]];
        int cnt; GLenum ty; GLboolean nm; GlAttrType(e.Type, &cnt, &ty, &nm);
        if (cnt < 0) { ec.na = -1; break; }
        R0ElemAttr& at = ec.at[ec.na++]; at.off = e.Offset; at.type = (unsigned short)ty; at.n = (unsigned char)n; at.cnt = (unsigned char)cnt; at.norm = nm ? 1 : 0;
    }
    }
    const int (&elem)[16] = ec.elem; const int (&vtype)[16] = ec.vtype;
    const unsigned inUse = ec.inUse, sig = ec.sig;
    const bool needAT = g_alphaOn && rstates_[D3DRS_ALPHATESTENABLE] && rstates_[D3DRS_ALPHAFUNC] != D3DCMP_ALWAYS;
    const bool noAT = g_noDiscardVar && (!needAT || g_atOpaque || g_preMode == 2);
    if (noAT) ++g_cntNoAT; else ++g_cntAT;
    if (g_atlCensus && needAT && !g_ifacePass) R0AtlCount(curPS_ ? curPS_->hash : 0u, curVS_ ? curVS_->hash : 0u,
        (texs_[0] && (R0TexKind(texs_[0]) == 1)) ? texs_[0]->minA_ : -1, rstates_[D3DRS_ALPHAFUNC], rstates_[D3DRS_ALPHAREF] & 255,
        rstates_[D3DRS_ALPHABLENDENABLE] != 0, primCount);
    if (g_skipAT && needAT) return true;
    if (g_fadeLog && needAT && (g_frame == 800 || g_frame == 801))
        Stage4Log("R0FADE f=%u vs=%08x ps=%08x func=%u ref=%u c1=%g,%g,%g,%g c5=%g,%g,%g,%g c8=%g,%g,%g,%g c7=%g,%g,%g,%g", g_frame,
                  curVS_->hash, curPS_->hash, (unsigned)rstates_[D3DRS_ALPHAFUNC], (unsigned)rstates_[D3DRS_ALPHAREF],
                  regs_[1][0], regs_[1][1], regs_[1][2], regs_[1][3], regs_[5][0], regs_[5][1], regs_[5][2], regs_[5][3],
                  regs_[8][0], regs_[8][1], regs_[8][2], regs_[8][3], regs_[7][0], regs_[7][1], regs_[7][2], regs_[7][3]);
    if (g_atPre && g_preMode == 0 && needAT && g_noDiscardVar && !g_atOpaque && !g_atCheap &&
        rstates_[D3DRS_ZENABLE] && rstates_[D3DRS_ZWRITEENABLE] &&
        (rstates_[D3DRS_ZFUNC] == D3DCMP_LESSEQUAL || rstates_[D3DRS_ZFUNC] == D3DCMP_LESS) &&
        !rstates_[D3DRS_ALPHABLENDENABLE] && !rstates_[D3DRS_STENCILENABLE] &&
        (rstates_[D3DRS_COLORWRITEENABLE] & 0xF) == 0xF)
    {
        g_preMode = 1;
        const bool r = XlateDraw(Type, indexed, baseVertex, startIndex, startVertex, primCount, vertexEnd);
        g_preMode = r ? 2 : 0;
        if (r) ++g_cntPre;
        const bool r2 = XlateDraw(Type, indexed, baseVertex, startIndex, startVertex, primCount, vertexEnd);
        if (r) ++g_cntPre2;
        g_preMode = 0;
        return r2;
    }
    if (g_texDump && (g_texDump == 2 ? (rstates_[D3DRS_ALPHABLENDENABLE] && !rstates_[D3DRS_ZWRITEENABLE] && vbStride_ == 24) : needAT) && texs_[0] && texs_[0]->HasL0())
    {
        static R0Texture* s_seen[24]; static unsigned s_n = 0;
        bool seen = false; for (unsigned i = 0; i < s_n; ++i) if (s_seen[i] == texs_[0]) seen = true;
        if (!seen && s_n < 24)
        {
            if (g_texDump == 2) Stage4Log("R0TEXDUMP %u ps=%08x src=%u dst=%u", s_n, curPS_ ? curPS_->hash : 0u, (unsigned)rstates_[D3DRS_SRCBLEND], (unsigned)rstates_[D3DRS_DESTBLEND]);
            s_seen[s_n] = texs_[0];
            char path[96]; snprintf(path, sizeof(path), "ux0:data/swbf2/r0tex_%02u.dds", s_n);
            texs_[0]->DumpL0(path); ++s_n;
        }
    }
    const bool cheapAT = (g_atCheap || g_preMode == 1) && needAT && !noAT;
    int afk = 0;
    if (g_atSpecial && needAT && !noAT)
        switch (rstates_[D3DRS_ALPHAFUNC])
        {
        case D3DCMP_NEVER: afk = 5; break;
        case D3DCMP_LESS: afk = 3; break;
        case D3DCMP_LESSEQUAL: afk = 4; break;
        case D3DCMP_GREATER: afk = 1; break;
        case D3DCMP_GREATEREQUAL: afk = 2; break;
        default: afk = 0; break;
        }

    if (g_r0Sm1Early && needAT && !noAT && !cheapAT) afk |= 8;
    int tk[4]; for (int k = 0; k < 4; ++k) tk[k] = R0TexKind(texs_[k]);
    unsigned flipMask = 0;
    if (g_r0Sm1StaticFlip)
        for (int k = 0; k < 4; ++k)
            if (tk[k] == 1 && texs_[k]->rt_) flipMask |= 1u << k;
    unsigned cubeMask = 0;
    if (g_r0CubeTexOld < 0) g_r0CubeTexOld = R0CubeTexOldInit();
    if (!g_r0CubeTexOld)
        for (int k = 0; k < 4; ++k)
            if (tk[k] == 2) cubeMask |= 1u << k;
    unsigned volMask = 0, volDH[4] = { 0, 0, 0, 0 };
    for (int k = 0; k < 4; ++k)
        if (tk[k] == 3) { const R0VolInfo& vi = g_liveVol[(const void*)texs_[k]]; volMask |= 1u << k; volDH[k] = vi.d | vi.h << 16; }
    unsigned signedMask = 0;
    for (int k = 0; k < 4; ++k)
        if (tk[k] == 1 && texs_[k]->fmt == D3DFMT_V8U8) signedMask |= 1u << k;
    unsigned flipBits = (g_r0Sm1StaticFlip ? (16u | flipMask) : 0u) | (cubeMask << 8) | (volMask << 12) | (signedMask << 16);
    if (g_r0ClsLog || g_r0ClsSkip)
    {
        static std::map<unsigned, unsigned> s_smp;
        std::map<unsigned, unsigned>::iterator it = s_smp.find(curPS_->hash);
        if (it == s_smp.end())
        {
            unsigned m = 0; const unsigned* t = (const unsigned*)curPS_->code.data(); const size_t nt = curPS_->code.size() * sizeof(curPS_->code[0]) / 4;
            for (size_t q = 1; q + 1 < nt && t[q] != 0x0000FFFFu; ++q)
                if (!(t[q] & 0x80000000u)) { const unsigned op = t[q] & 0xFFFFu; if (op == 0xFFFEu) { q += (t[q] >> 16) & 0x7FFF; continue; } if (op == 0x42 || (op >= 0x43 && op <= 0x56)) m |= 1u << (t[q + 1] & 0x7u); }
            it = s_smp.insert(std::make_pair(curPS_->hash, m)).first;
        }
        const bool bl = rstates_[D3DRS_ALPHABLENDENABLE] != 0;
        const DWORD sb = rstates_[D3DRS_SRCBLEND], db = rstates_[D3DRS_DESTBLEND];
        const int b = !bl ? 0 : (sb == D3DBLEND_DESTCOLOR || db == D3DBLEND_SRCCOLOR) ? 1 : db == D3DBLEND_ONE ? 2 : 3;
        const int c = b * 3 + ((it->second & cubeMask) ? 1 : (it->second & volMask) ? 2 : 0);
        if (g_r0ClsSkip >> c & 1) return true;
        if (g_r0ClsLog) R0ClsAdd(c, curPS_->hash, primCount, g_rtW * g_rtH);
    }
    unsigned projMask = 0;
    if (!g_r0NoProj)
        for (int k = 0; k < 4; ++k)
        {
            const DWORD tf = tstates_[k][D3DTSS_TEXTURETRANSFORMFLAGS];
            if (!(tf & D3DTTFF_PROJECTED)) continue;
            const unsigned n = tf & 7;
            projMask |= (1u | ((n >= 2 && n <= 4) ? (n - 1) : 3u) << 1) << (3 * k);
        }
    if (g_curFbo == g_worldFbo && !cheapAT) { ++g_nofogAll; if (!rstates_[D3DRS_FOGENABLE]) ++g_nofogOff; }
    if (!g_r0NoFogOld && !cheapAT && !rstates_[D3DRS_FOGENABLE]) flipBits |= 1u << 20;
    if (g_r0PsHalf) flipBits |= 1u << 26;
    if (g_r0FogOnBake && !cheapAT && rstates_[D3DRS_FOGENABLE]) flipBits |= 1u << 25;
    if (g_r0FlatTex)
        for (int k = 0; k < 4; ++k)
            if (texs_[k] && !((flipMask | cubeMask | volMask | signedMask) >> k & 1) && R0TexKind(texs_[k]) == 1 && R0FlatCheck(texs_[k])) flipBits |= 1u << (21 + k);
    R0Var var; var.noAT = noAT; var.alphaOnly = cheapAT; var.afk = (unsigned)afk; var.flipBits = flipBits; var.projMask = projMask;
    for (int k = 0; k < 4; ++k) var.volDH[k] = volDH[k];
    const unsigned long long key = R0VarKey(curVS_->hash, curPS_->hash, sig, var);
    if (g_r0FlipOn) R0AsyncReap();
    R0ProgEnt& pe = g_progC[(unsigned)(key ^ (key >> 32)) & 511u];
    if (!pe.x || pe.key != key || g_r0CpuOld)
    {
    auto it = g_xprogs.find(key);
    if (it == g_xprogs.end())
    {
        if (g_asyncFullAt != ~0u)
        {
            if (g_asyncFullAt == g_asyncDone) R0AsyncReap();
            if (g_asyncFullAt == g_asyncDone) { ++g_asyncSkips; ++g_asyncFullSkips; return true; }
            g_asyncFullAt = ~0u;
        }
        R0VarSet(var);
        if (cubeMask) { static unsigned s_cubeTexLogs = 0; if (s_cubeTexLogs++ < 40) Stage4Log("R0CUBETEX build vs=%08x ps=%08x cubeMask=%x", curVS_->hash, curPS_->hash, cubeMask); }
        g_r0AsyncAllowed = 1; for (int n = 0; n < 16; ++n) g_r0AsyncVtype[n] = vtype[n];
        it = R0BuildXProg(curVS_, curPS_, vtype, inUse, sig, key);
        g_r0AsyncAllowed = 0;
        R0VarClear();
        if (it == g_xprogs.end())
        {
            g_asyncFullAt = g_asyncDone; ++g_asyncSkips;
            if (++g_asyncFullSkips <= 5 || g_asyncFullSkips % 5000 == 0) Stage4Log("R0ASYNCFULL frame=%u all %d compile slots busy, draw skipped (skips so far %u)", g_frame, kCgJobs, g_asyncFullSkips);
            return true;
        }
    }
    pe.key = key; pe.e = &it->second; pe.x = it->second.share ? it->second.share : &it->second;
    }
    if (!g_r0PlayOld) { const R0XProg& y = *pe.x; R0Pld(&y.locS[0]); R0Pld(&y.locFogColor); R0Pld(&y.batchVer); R0Pld(&y.lastFogColor); R0Pld(&y.recStamp); }
    if (pe.x->jobId)
    {
        if (!R0AsyncFinish(*pe.x)) { ++g_asyncSkips; return true; }
    }
    if (pe.x->share) pe.x = pe.x->share;
    R0XProg& x = *pe.x;

    if (!x.ok && x.pi.cubeSamplers) { ++g_xFallCube; return true; }
    if (!x.ok) { if (x.pi.cubeSamplers) ++g_xFallCube; else ++g_xFallFail; return false; }

    if (pe.e->recStamp != g_warmStamp) { pe.e->recStamp = g_warmStamp; R0RecordCombo(curVS_->hash, curPS_->hash, sig, inUse, vtype, var); }

    const unsigned long long tEnter = R0TUs();
    R0Mark("XlateDraw state");
    R0GlUseProg(x.prog);

    if (!x.sampSet)
    {
        for (int k = 0; k < 4; ++k)
            if (x.locS[k] != -1) glUniform1i(x.locS[k], k);
        x.sampSet = 1;
    }
    {
        static bool s_verInit = false;
        if (!s_verInit)
        {
            regAny_ = 1;
            for (int i = 0; i < 8; ++i) preVer_[i] = 1;
            s_verInit = true;
        }
    }

    const int nConst = vi.relative ? 96 : (vi.maxConst + 1);

    if (g_r0BoneChk && vi.relative)
    {
        static unsigned s_badLogs = 0, s_drawsChecked = 0, s_bad = 0, s_lastRep = 0;
        ++s_drawsChecked;
        for (int b = 51; b + 2 < 96; b += 3)
        {
            if (g_r0RegFrame[b] != g_frame + 1) continue;
            float worst = 1.0f;
            for (int k = 0; k < 3; ++k)
            {
                const float* r = regs_[b + k];
                const float l = sqrtf(r[0] * r[0] + r[1] * r[1] + r[2] * r[2]);
                if (!(l > 0.5f && l < 2.0f)) { worst = l; break; }
            }
            if (worst != 1.0f)
            {
                ++s_bad;
                if (s_badLogs < 300)
                {
                    ++s_badLogs;
                    const float* r = regs_[b];
                    Stage4Log("R0BONEBAD frame=%u bone=%d len=%g vs=%08x blend=%u c=%g,%g,%g,%g / %g,%g,%g,%g", g_frame, (b - 51) / 3, worst,
                              curVS_ ? curVS_->hash : 0u, (unsigned)rstates_[D3DRS_ALPHABLENDENABLE], r[0], r[1], r[2], r[3],
                              regs_[b + 1][0], regs_[b + 1][1], regs_[b + 1][2], regs_[b + 1][3]);
                }
            }
        }
        if (g_frame >= s_lastRep + 1800) { s_lastRep = g_frame; Stage4Log("R0BONESTAT frame=%u skinnedDraws=%u badTriplets=%u", g_frame, s_drawsChecked, s_bad); }
    }

    if (g_r0BoneChk && vi.relative && indexed && curIB_ && curVB_ && curDecl_ && ((g_frame & 3) == 0 || rstates_[D3DRS_ALPHABLENDENABLE] || (g_r0BoneCorrupt > 0 && (int)g_frame >= g_r0BoneCorrupt)))
    {
        static unsigned s_logs = 0, s_draws = 0, s_size = 0, s_stale = 0, s_rep = 0, s_caps = 0;
        static float s_wp[12288 * 3]; static unsigned char s_wpOk[12288]; static short s_a0[12288]; static unsigned s_vi[12288]; static short s_raw[12288 * 3];
        int ePos = -1, eIdx = -1;
        for (size_t i = 0; i < curDecl_->elems.size(); ++i)
        {
            const D3DVERTEXELEMENT9& e = curDecl_->elems[i];
            if (e.Stream != 0) continue;
            if (e.Usage == D3DDECLUSAGE_POSITION && e.UsageIndex == 0) ePos = (int)i;
            if (e.Usage == D3DDECLUSAGE_BLENDINDICES && e.UsageIndex == 0) eIdx = (int)i;
        }
        const int pt = ePos >= 0 ? (int)curDecl_->elems[ePos].Type : -1;
        if (ePos >= 0 && eIdx >= 0 && (pt == D3DDECLTYPE_SHORT4 || pt == D3DDECLTYPE_FLOAT3) && vbStride_)
        {
            ++s_draws;
            bool selfTest = false;
            if (g_r0BoneCorrupt > 0 && (int)g_frame >= g_r0BoneCorrupt && regs_[1][3] > 3.5f)
            {
                regs_[54][3] += 3.0f; ++regAny_; g_r0BoneCorrupt = -(int)g_frame; selfTest = true;
            }
            const bool i32 = curIB_->fmt_ == D3DFMT_INDEX32;
            const unsigned isz = i32 ? 4u : 2u;
            const unsigned icount = (Type == D3DPT_TRIANGLESTRIP) ? primCount + 2 : primCount * 3;
            const unsigned char* ib = curIB_->data_.data();
            const size_t ibn = curIB_->data_.size();
            const unsigned char* vb = curVB_->data_.data();
            const size_t vbn = curVB_->data_.size();
            const size_t vb0 = (size_t)vbOffset_ + (size_t)baseVertex * vbStride_;
            float mn[3] = { 1e30f, 1e30f, 1e30f }, mx[3] = { -1e30f, -1e30f, -1e30f };
            int staleA0 = -1, maxA0 = -1; unsigned nv = 0;
            const unsigned palDraw = g_r0RegDraw[51];
            const unsigned step = icount > 3000 ? icount / 3000 + 1 : 1;
            for (unsigned k = 0; k < icount; k += step)
            {
                const size_t io = ((size_t)startIndex + k) * isz;
                if (io + isz > ibn) break;
                const unsigned idx = i32 ? *(const unsigned*)(ib + io) : *(const unsigned short*)(ib + io);
                const size_t vo = vb0 + (size_t)idx * vbStride_;
                if (vo + vbStride_ > vbn) continue;
                const unsigned char* q = vb + vo;
                float p[4];
                if (pt == D3DDECLTYPE_SHORT4)
                {
                    const short* sp = (const short*)(q + curDecl_->elems[ePos].Offset);
                    for (int c = 0; c < 4; ++c) p[c] = sp[c] * regs_[13][c] + regs_[14][c];
                }
                else
                {
                    const float* fp = (const float*)(q + curDecl_->elems[ePos].Offset);
                    for (int c = 0; c < 3; ++c) p[c] = fp[c] * regs_[13][c] + regs_[14][c];
                    p[3] = regs_[13][3] + regs_[14][3];
                }
                const unsigned char* bi = q + curDecl_->elems[eIdx].Offset;
                const int a0 = (int)floorf(bi[2] / 255.0f * regs_[1][3] + 0.5f);
                if (a0 > maxA0) maxA0 = a0;
                float r3[4];
                for (int c = 0; c < 3; ++c)
                {
                    int rr = a0 + 51 + c; if (rr < 0) rr = 0; if (rr > 95) rr = 95;
                    const float* cr = regs_[rr];
                    r3[c] = p[0] * cr[0] + p[1] * cr[1] + p[2] * cr[2] + p[3] * cr[3];
                    if (staleA0 < 0 && g_r0RegDraw[rr] < palDraw) staleA0 = a0;
                }
                r3[3] = regs_[0][2];
                ++nv;
                float wp[3];
                for (int c = 0; c < 3; ++c)
                {
                    const float* w = regs_[16 + c];
                    const float v = r3[0] * w[0] + r3[1] * w[1] + r3[2] * w[2] + r3[3] * w[3];
                    wp[c] = v;
                    if (v < mn[c]) mn[c] = v; if (v > mx[c]) mx[c] = v;
                }
                if (step == 1 && k < 12288) { s_wp[k * 3] = wp[0]; s_wp[k * 3 + 1] = wp[1]; s_wp[k * 3 + 2] = wp[2]; s_wpOk[k] = 1; s_a0[k] = (short)a0; s_vi[k] = idx;
                    if (pt == D3DDECLTYPE_SHORT4) { const short* sp = (const short*)(q + curDecl_->elems[ePos].Offset); s_raw[k*3] = sp[0]; s_raw[k*3+1] = sp[1]; s_raw[k*3+2] = sp[2]; } else { s_raw[k*3] = s_raw[k*3+1] = s_raw[k*3+2] = 0; } }
            }

            float edge = 0.0f; unsigned edgeT = 0;
            if (step == 1 && icount <= 12288)
            {
                const bool strip = (Type == D3DPT_TRIANGLESTRIP);
                for (unsigned t = 0; t + 2 < icount; t += strip ? 1 : 3)
                {
                    if (!s_wpOk[t] || !s_wpOk[t + 1] || !s_wpOk[t + 2]) continue;
                    if (s_vi[t] == s_vi[t + 1] || s_vi[t + 1] == s_vi[t + 2] || s_vi[t] == s_vi[t + 2]) continue;
                    const float* a = &s_wp[t * 3]; const float* b = &s_wp[(t + 1) * 3]; const float* c3 = &s_wp[(t + 2) * 3];
                    float e1 = 0, e2 = 0, e3 = 0;
                    for (int c = 0; c < 3; ++c) { e1 += (a[c]-b[c])*(a[c]-b[c]); e2 += (b[c]-c3[c])*(b[c]-c3[c]); e3 += (a[c]-c3[c])*(a[c]-c3[c]); }
                    const float m = fmaxf(e1, fmaxf(e2, e3));
                    if (m > edge) { edge = m; edgeT = t; }
                }
                edge = sqrtf(edge);
            }
            if (step == 1) for (unsigned k = 0; k < icount && k < 12288; ++k) s_wpOk[k] = 0;
            if (selfTest && maxA0 < 3) { regs_[54][3] -= 3.0f; ++regAny_; g_r0BoneCorrupt = -g_r0BoneCorrupt; selfTest = false; }
            const float ext = nv ? fmaxf(mx[0] - mn[0], fmaxf(mx[1] - mn[1], mx[2] - mn[2])) : 0.0f;

            struct Base { const void* vb; unsigned si, prims, n; float edge, ext; };
            static Base s_base[1024];
            unsigned h = ((unsigned)(size_t)curVB_ * 2654435761u ^ startIndex * 40503u ^ primCount) & 1023u;
            Base* bs = 0;
            for (int pr = 0; pr < 16; ++pr, h = (h + 1) & 1023u)
            {
                Base& b = s_base[h];
                if (b.n == 0) { b.vb = curVB_; b.si = startIndex; b.prims = primCount; b.edge = 1e30f; b.ext = 1e30f; bs = &b; break; }
                if (b.vb == curVB_ && b.si == startIndex && b.prims == primCount) { bs = &b; break; }
            }
            bool bigSize = false;
            float box = 0.0f, bedge = 0.0f;
            if (bs && nv)
            {
                if (bs->n >= 3)
                {
                    box = bs->ext; bedge = bs->edge;
                    bigSize = ext > 2.0f * bs->ext + 1.0f || (edge > 0.0f && bs->edge < 1e29f && edge > 2.0f * bs->edge + 0.5f);
                }
                ++bs->n;
                if (ext < bs->ext) bs->ext = ext;
                if (edge > 0.0f && edge < bs->edge) bs->edge = edge;
            }
            const bool stale = staleA0 >= 0;
            if (bigSize) ++s_size;
            if (stale) ++s_stale;
            if (selfTest) Stage4Log("R0SKINSELF ext=%.2f baseExt=%.2f edge=%.2f baseEdge=%.2f n=%u nv=%u icount=%u step=%u maxA0=%d flagged=%d", ext, bs ? bs->ext : -1.f, edge, bs ? bs->edge : -1.f, bs ? bs->n : 0u, nv, icount, step, maxA0, bigSize ? 1 : 0);
            if ((bigSize || stale || selfTest) && s_logs < 300)
            {
                ++s_logs;
                Stage4Log("R0SKINBAD type=%d frame=%u draw=%u size=%d stale=%d ext=%.2f baseExt=%.2f edge=%.2f baseEdge=%.2f nv=%u maxA0=%d staleA0=%d vs=%08x ps=%08x tex=%p blend=%u c1w=%g base=%u si=%u prims=%u vb=%p palDraw=%u now=%u",
                          (int)Type, g_frame, g_draws, bigSize ? 1 : 0, stale ? 1 : 0, ext, box, edge, bedge, nv, maxA0, staleA0,
                          curVS_ ? curVS_->hash : 0u, curPS_ ? curPS_->hash : 0u, (void*)texs_[0],
                          (unsigned)rstates_[D3DRS_ALPHABLENDENABLE], regs_[1][3], baseVertex, startIndex, primCount,
                          (void*)curVB_, palDraw, g_draws);
                if (step == 1 && icount <= 12288 && edge > 0.0f)
                    for (unsigned j = 0; j < 3; ++j)
                    {
                        const unsigned kk = edgeT + j;
                        Stage4Log("R0SKINBAD  tri t=%u v%u idx=%u a0=%d slot=%d raw=%d,%d,%d world=%.2f,%.2f,%.2f", edgeT, j, s_vi[kk], s_a0[kk], s_a0[kk] / 3,
                                  s_raw[kk*3], s_raw[kk*3+1], s_raw[kk*3+2], s_wp[kk*3], s_wp[kk*3+1], s_wp[kk*3+2]);
                    }
                for (int a = 0; a <= maxA0 && a < 45; a += 3)
                {
                    const int rr = 51 + a; if (rr + 2 > 95) break;
                    Stage4Log("R0SKINBAD  slot=%d reg%d draws-ago=%u t=%.2f,%.2f,%.2f x=%.3f,%.3f,%.3f", a / 3, rr, g_draws - g_r0RegDraw[rr],
                              regs_[rr][3], regs_[rr + 1][3], regs_[rr + 2][3], regs_[rr][0], regs_[rr][1], regs_[rr][2]);
                }
                if (s_caps < 6) { ++s_caps; R0AddCapFrame(g_frame + 1); }
            }
            if (g_frame >= s_rep + 1800) { s_rep = g_frame; Stage4Log("R0SKINSTAT frame=%u draws=%u size=%u stale=%u", g_frame, s_draws, s_size, s_stale); }
        }
    }

    if (g_r0BoneChk && indexed && curVB_)
    {
        static unsigned s_n = 0, s_bad = 0, s_logs = 0, s_rep = 0, s_caps = 0;
        float len[3], cs[3];
        for (int r = 0; r < 3; ++r) len[r] = sqrtf(regs_[16 + r][0] * regs_[16 + r][0] + regs_[16 + r][1] * regs_[16 + r][1] + regs_[16 + r][2] * regs_[16 + r][2]);
        for (int r = 0; r < 3; ++r)
        {
            const float* a = regs_[16 + r]; const float* b = regs_[16 + (r + 1) % 3];
            const float d = a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
            const float l = len[r] * len[(r + 1) % 3];
            cs[r] = l > 1e-12f ? fabsf(d) / l : 0.0f;
        }
        struct MB { const void* vb; unsigned si, prims; float l[3]; unsigned nbad, ngood; };
        static MB s_mb[8192];
        unsigned h = ((unsigned)(size_t)curVB_ * 2654435761u ^ startIndex * 9176u ^ primCount) & 8191u;
        MB* mb = 0;
        for (int pr = 0; pr < 32; ++pr, h = (h + 1) & 8191u)
        {
            MB& b = s_mb[h];
            if (!b.vb) { b.vb = curVB_; b.si = startIndex; b.prims = primCount; b.l[0] = len[0]; b.l[1] = len[1]; b.l[2] = len[2]; b.nbad = 0; b.ngood = 0; break; }
            if (b.vb == curVB_ && b.si == startIndex && b.prims == primCount) { mb = &b; break; }
        }
        ++s_n;
        bool bad = cs[0] > 0.2f || cs[1] > 0.2f || cs[2] > 0.2f;
        if (mb) for (int r = 0; r < 3; ++r) if (!(fabsf(len[r] - mb->l[r]) <= 0.25f * mb->l[r] + 1e-4f)) bad = true;
        if (mb) { if (bad) ++mb->nbad; else ++mb->ngood; }
        if (bad && mb && mb->nbad > 8 && mb->nbad * 50 > mb->ngood) bad = false;
        if (bad)
        {
            ++s_bad;
            if (s_logs < 300)
            {
                ++s_logs;
                Stage4Log("R0OBJMAT nbad=%u ngood=%u frame=%u draw=%u len=%.3f,%.3f,%.3f base=%.3f,%.3f,%.3f cos=%.2f,%.2f,%.2f t=%.2f,%.2f,%.2f vs=%08x ps=%08x tex=%p vb=%p si=%u prims=%u blend=%lu",
                          mb ? mb->nbad : 0u, mb ? mb->ngood : 0u, g_frame, g_draws, len[0], len[1], len[2], mb ? mb->l[0] : -1.f, mb ? mb->l[1] : -1.f, mb ? mb->l[2] : -1.f,
                          cs[0], cs[1], cs[2], regs_[16][3], regs_[17][3], regs_[18][3], curVS_ ? curVS_->hash : 0u, curPS_ ? curPS_->hash : 0u,
                          (void*)texs_[0], (void*)curVB_, startIndex, primCount, (unsigned long)rstates_[D3DRS_ALPHABLENDENABLE]);
                if (s_caps < 6) { ++s_caps; R0AddCapFrame(g_frame + 1); }
            }
        }
        if (g_frame >= s_rep + 1800) { s_rep = g_frame; Stage4Log("R0OBJSTAT frame=%u draws=%u bad=%u", g_frame, s_n, s_bad); }
    }

    if (g_r0BoneChk && indexed && curIB_ && curVB_ && curDecl_ && vbStride_ && ((g_frame & 3) == 0 || -g_r0BoneCorrupt == (int)g_frame) &&
        (Type == D3DPT_TRIANGLELIST || Type == D3DPT_TRIANGLESTRIP))
    {
        static unsigned s_n = 0, s_bad = 0, s_new = 0, s_logs = 0, s_rep = 0, s_caps = 0, s_dyn = 0, s_rebase = 0;
        int ePos = -1;
        for (size_t i = 0; i < curDecl_->elems.size(); ++i)
            if (curDecl_->elems[i].Stream == 0 && curDecl_->elems[i].Usage == D3DDECLUSAGE_POSITION && curDecl_->elems[i].UsageIndex == 0) { ePos = (int)i; break; }
        const int pt = ePos >= 0 ? (int)curDecl_->elems[ePos].Type : -1;
        if (curVB_->lockFrame_ + 2 >= g_frame || curIB_->lockFrame_ + 2 >= g_frame) ++s_dyn;
        else if (pt == D3DDECLTYPE_SHORT4 || pt == D3DDECLTYPE_FLOAT3)
        {
            ++s_n;
            const bool i32 = curIB_->fmt_ == D3DFMT_INDEX32;
            const unsigned isz = i32 ? 4u : 2u;
            const bool strip = (Type == D3DPT_TRIANGLESTRIP);
            const unsigned icount = strip ? primCount + 2 : primCount * 3;
            const unsigned char* ib = curIB_->data_.data(); const size_t ibn = curIB_->data_.size();
            unsigned char* vb = curVB_->data_.data(); const size_t vbn = curVB_->data_.size();
            const size_t vb0 = (size_t)vbOffset_ + (size_t)baseVertex * vbStride_;
            const unsigned po = curDecl_->elems[ePos].Offset;

            static int s_selfArmed = 0; unsigned char saved[12]; unsigned char* selfAt = 0;
            if (g_r0BoneCorrupt < 0 && (int)g_frame == -g_r0BoneCorrupt && !s_selfArmed && s_n > 1000 && icount >= 3)
            {
                const size_t io = (size_t)startIndex * isz;
                if (io + isz <= ibn)
                {
                    const unsigned idx = i32 ? *(const unsigned*)(ib + io) : *(const unsigned short*)(ib + io);
                    const size_t vo = vb0 + (size_t)idx * vbStride_ + po;
                    if (vo + 12 <= vbn)
                    {
                        selfAt = vb + vo; memcpy(saved, selfAt, 12); s_selfArmed = 1;
                        if (pt == D3DDECLTYPE_SHORT4) ((short*)selfAt)[0] = (short)(((short*)selfAt)[0] > 0 ? -32000 : 32000);
                        else ((float*)selfAt)[0] += 1000.0f;
                    }
                }
            }
            const unsigned tstep = primCount > 256 ? (primCount / 256 + 1) : 1;
            float edge = 0.0f; unsigned nt = 0; unsigned hsum = 2166136261u;
            const unsigned adv = strip ? 1u : 3u;
            for (unsigned t = 0; t + 2 < icount; t += adv * tstep)
            {
                float v[3][3]; bool ok = true;
                for (int j = 0; j < 3 && ok; ++j)
                {
                    const size_t io = ((size_t)startIndex + t + j) * isz;
                    if (io + isz > ibn) { ok = false; break; }
                    const unsigned idx = i32 ? *(const unsigned*)(ib + io) : *(const unsigned short*)(ib + io);
                    const size_t vo = vb0 + (size_t)idx * vbStride_ + po;
                    if (vo + 12 > vbn) { ok = false; break; }
                    for (int q = 0; q < (pt == D3DDECLTYPE_SHORT4 ? 6 : 12); ++q) hsum = (hsum ^ vb[vo + q]) * 16777619u;
                    hsum = (hsum ^ idx) * 16777619u;
                    if (pt == D3DDECLTYPE_SHORT4) { const short* s = (const short*)(vb + vo); v[j][0] = s[0]; v[j][1] = s[1]; v[j][2] = s[2]; }
                    else { const float* f = (const float*)(vb + vo); v[j][0] = f[0]; v[j][1] = f[1]; v[j][2] = f[2]; }
                }
                if (!ok) { edge = -1.0f; break; }
                if (strip && (memcmp(v[0], v[1], 12) == 0 || memcmp(v[1], v[2], 12) == 0 || memcmp(v[0], v[2], 12) == 0)) continue;
                ++nt;
                for (int a = 0; a < 3; ++a)
                {
                    const int b = (a + 1) % 3;
                    const float d = (v[a][0]-v[b][0])*(v[a][0]-v[b][0]) + (v[a][1]-v[b][1])*(v[a][1]-v[b][1]) + (v[a][2]-v[b][2])*(v[a][2]-v[b][2]);
                    if (d > edge) edge = d;
                }
            }
            if (selfAt) memcpy(selfAt, saved, 12);
            struct SB { const void* vb; const void* ib; unsigned si, prims, bv, vl, il; float edge; unsigned hs; };
            static SB s_sb[16384];
            unsigned h = ((unsigned)(size_t)curVB_ * 2654435761u ^ (unsigned)(size_t)curIB_ * 40503u ^ startIndex * 9176u ^ primCount ^ (unsigned)baseVertex * 31u) & 16383u;
            SB* sb = 0;
            for (int pr = 0; pr < 32; ++pr, h = (h + 1) & 16383u)
            {
                SB& b = s_sb[h];
                if (!b.vb) { b.vb = curVB_; b.ib = curIB_; b.si = startIndex; b.prims = primCount; b.bv = (unsigned)baseVertex; b.vl = curVB_->unlocks_; b.il = curIB_->unlocks_; b.edge = edge; b.hs = hsum; ++s_new; sb = 0; break; }
                if (b.vb == curVB_ && b.ib == curIB_ && b.si == startIndex && b.prims == primCount && b.bv == (unsigned)baseVertex) { sb = &b; break; }
            }
            if (sb && (sb->vl != curVB_->unlocks_ || sb->il != curIB_->unlocks_)) { sb->vl = curVB_->unlocks_; sb->il = curIB_->unlocks_; sb->edge = edge; sb->hs = hsum; sb = 0; ++s_rebase; }
            if (selfAt) Stage4Log("R0MESHSELF frame=%u hadBase=%d edge2=%g base2=%g hash=%08x base=%08x", g_frame, sb ? 1 : 0, edge, sb ? sb->edge : -1.0f, hsum, sb ? sb->hs : 0u);
            if (sb && hsum != sb->hs)
            {
                ++s_bad;
                if (s_logs < 200)
                {
                    ++s_logs;
                    Stage4Log("R0MESHBAD frame=%u draw=%u self=%d hash=%08x/%08x edge2=%g base2=%g nt=%u tstep=%u pt=%d vs=%08x ps=%08x tex=%p vb=%p ib=%p vlocks=%u ilocks=%u si=%u prims=%u bv=%d stride=%u vbOff=%u",
                              g_frame, g_draws, selfAt ? 1 : 0, hsum, sb->hs, edge, sb->edge, nt, tstep, pt, curVS_ ? curVS_->hash : 0u, curPS_ ? curPS_->hash : 0u,
                              (void*)texs_[0], (void*)curVB_, (void*)curIB_, curVB_->locks_, curIB_->locks_, startIndex, primCount, (int)baseVertex, vbStride_, vbOffset_);
                    if (s_caps < 6 && !selfAt) { ++s_caps; R0AddCapFrame(g_frame + 1); }
                }
            }
        }
        if (g_frame >= s_rep + 1800) { s_rep = g_frame; Stage4Log("R0MESHSTAT frame=%u checked=%u new=%u rebased=%u bad=%u lockedThisFrame=%u", g_frame, s_n, s_new, s_rebase, s_bad, s_dyn); }
    }
    if (x.locC < 0) ++g_pw.cNoLoc;
    else if (nConst < 1) ++g_pw.cNoReg;
    if (x.locC < 0 || nConst < 1) {   }
    else
    {
        const int cnt = (g_pfOldPath || g_r0ConstFull || nConst > 96) ? 96 : nConst;

        bool up = g_pfOldPath || g_r0ConstFull || x.batchVer != regAny_;
        R0ConstShadow* sh = 0;
        if (g_r0ConstChk)
        {
            if (!x.cs) { x.cs = new R0ConstShadow(); memset(x.cs, 0, sizeof(*x.cs)); }
            sh = x.cs;
            unsigned diff = 0, first = 0;
            for (int i = 0; i < cnt; ++i)
                if (sh->ok[i] && memcmp(sh->v[i], regs_[i], 16) != 0) { if (!diff) first = (unsigned)i; ++diff; }
            const bool forced = (g_brkStage == 1 && g_brkProg == (int)x.prog);
            if (forced) up = false;
            if (diff && !up)
            {
                ++g_cMiss;
                if (g_cMissLogs < 200)
                {
                    ++g_cMissLogs;
                    const float* a = sh->v[first]; const float* b = regs_[first];
                    Stage4Log("R0CONSTMISS frame=%u draw=%u prog=%u vs=%08x ps=%08x regs=%u/%d first=c%u self=%d old=%.3f,%.3f,%.3f,%.3f new=%.3f,%.3f,%.3f,%.3f obj=%d",
                              g_frame, g_draws, (unsigned)x.prog, x.vh, x.ph, diff, cnt, first, forced ? 1 : 0,
                              a[0], a[1], a[2], a[3], b[0], b[1], b[2], b[3], (first >= 16 && first <= 18) ? 1 : 0);
                }
                if (g_cMissCaps < 4) { ++g_cMissCaps; R0AddCapFrame(g_frame + 1); }
            }
            else if (diff) ++g_cFix;
            if (forced)
            {
                g_brkStage = 2;
                Stage4Log("R0CONSTBRK2 frame=%u self-test fired=%d diff=%u (a forced stale skip was caught)", g_frame, diff ? 1 : 0, diff);
            }
        }
        if (up && g_brkStage == 0 && g_r0ConstBreak >= 0 && (int)g_frame == g_r0ConstBreak)
        {

            g_brkStage = 1; g_brkProg = (int)x.prog;
            x.batchVer = regAny_;
            if (sh) { sh->v[16][0] += 1234.0f; sh->ok[16] = 1; }
            ++g_cBrk;
            Stage4Log("R0CONSTBREAK frame=%u prog=%u vs=%08x ps=%08x cnt=%d regs=%u: this upload is NOT done (self-test)",
                      g_frame, (unsigned)x.prog, x.vh, x.ph, cnt, regAny_);
        }
        else if (up)
        {
            glUniform4fv(x.locC, cnt, &regs_[0][0]);
            x.batchVer = regAny_;
            if (sh)
                for (int i = 0; i < cnt; ++i) { memcpy(sh->v[i], regs_[i], 16); sh->ok[i] = 1; }
            g_pw.constBytes += (unsigned long long)cnt * 16;
            ++g_pw.cUp; g_pw.constRegs += (unsigned)cnt;
        }
        else ++g_pw.constSkip;
    }
    for (int k = 0; k < 8; ++k)
    {
        if (x.locPc[k] == -1 || x.pcVer[k] == preVer_[k]) continue;
        glUniform4fv(x.locPc[k], 1, pregs_[k]);
        x.pcVer[k] = preVer_[k];
        g_pw.constBytes += 16;
    }
    const unsigned long long tConst = R0TUs();
    for (int k = 0; k < 4; ++k)
    {
        if (!(x.pi.samplers >> k & 1)) continue;
        BindStageTexture(this, k, (x.pi.cubeSamplers >> k & 1) != 0);
        if (x.locFlip[k] != -1)
        {
            R0Texture* tt = texs_[k];
            const float fl = (tt && (R0TexKind(tt) == 1) && tt->rt_) ? 1.0f : 0.0f;
            if (!(x.uHave & (1u << (4 + k))) || x.lastFlip[k] != fl)
            {
                glUniform1f(x.locFlip[k], fl);
                x.lastFlip[k] = fl;
                x.uHave |= (unsigned char)(1u << (4 + k));
            }
        }
        if (x.locBem[k] != -1)
        {
            float m[4];
            memcpy(&m[0], &tstates_[k][D3DTSS_BUMPENVMAT00], 4);
            memcpy(&m[1], &tstates_[k][D3DTSS_BUMPENVMAT01], 4);
            memcpy(&m[2], &tstates_[k][D3DTSS_BUMPENVMAT10], 4);
            memcpy(&m[3], &tstates_[k][D3DTSS_BUMPENVMAT11], 4);
            glUniform4fv(x.locBem[k], 1, m);
        }
    }
    const unsigned long long tTex = R0TUs();
    {
        const DWORD fc = rstates_[D3DRS_FOGCOLOR];
        if (!(x.uHave & 1) || x.lastFogColor != fc || g_r0Cost)
        {
            if (g_r0Cost)
            {
                const bool bl = rstates_[D3DRS_ALPHABLENDENABLE] != 0, at = rstates_[D3DRS_ALPHATESTENABLE] != 0;
                const unsigned n = g_psInstr.count(curPS_->hash) ? g_psInstr[curPS_->hash] : 0, h = curPS_->hash;
                if (g_r0Cost >= 3) glUniform4f(x.locFogColor, 4 / 255.0f, bl ? 4 / 255.0f : 0.0f, n * 0.125f / 255.0f, 1.0f);
                else if (g_r0Cost == 1) glUniform4f(x.locFogColor, bl ? 0.0f : 16 / 255.0f, bl ? 8 / 255.0f : 0.0f, n * 0.25f / 255.0f, 1.0f);
                else glUniform4f(x.locFogColor, n * 0.5f / 255.0f, (h & 255) / 255.0f, ((h >> 8) & 255) / 255.0f, 1.0f);
                static std::set<unsigned> s_l; if (s_l.insert(h ^ (bl ? 1u : 0u) ^ (at ? 2u : 0u)).second) Stage4Log("R0PIXCOST ps=%08x id=%04x instr=%u %s", h, h & 0xFFFF, n, bl ? "blend" : at ? "alphatest" : "opaque");
            }
            else
            glUniform4f(x.locFogColor, ((fc >> 16) & 255) / 255.0f, ((fc >> 8) & 255) / 255.0f, (fc & 255) / 255.0f, 1.0f);
            x.lastFogColor = fc;
            x.uHave |= 1;
        }
        const int fon = rstates_[D3DRS_FOGENABLE] ? 1 : 0;
        if (!(x.uHave & 2) || x.lastFogOn != fon)
        {
            glUniform1f(x.locFogOn, fon ? 1.0f : 0.0f);
            x.lastFogOn = fon;
            x.uHave |= 2;
        }
        float af = 0.0f;
        if (g_alphaOn && rstates_[D3DRS_ALPHATESTENABLE])
            switch (rstates_[D3DRS_ALPHAFUNC])
            {
            case D3DCMP_NEVER: af = 5; break;
            case D3DCMP_LESS: af = 3; break;
            case D3DCMP_LESSEQUAL: af = 4; break;
            case D3DCMP_GREATER: af = 1; break;
            case D3DCMP_GREATEREQUAL: af = 2; break;
            default: af = 0; break;
            }
        const int afi = (int)af;
        if (x.locAlphaFunc != -1 && (!(x.uHave & 4) || x.lastAlphaFunc != afi))
        {
            glUniform1f(x.locAlphaFunc, af);
            x.lastAlphaFunc = afi;
            x.uHave |= 4;
        }
        const unsigned ar = rstates_[D3DRS_ALPHAREF] & 0xFF;
        if (x.locAlphaRef != -1 && (!(x.uHave & 8) || x.lastAlphaRef != ar || g_r0Cost >= 3))
        {
            glUniform1f(x.locAlphaRef, g_r0Cost == 3 ? -1.0f : ar / 255.0f);
            x.lastAlphaRef = ar;
            x.uHave |= 8;
        }
    }
    g_pw.xlateUs += tConst - tEnter;
    g_pw.constUs += tConst - tEnter;
    g_pw.texUs += tTex - tConst;

    const unsigned long long tState0 = R0TUs();
    const DWORD cullm = rstates_[D3DRS_CULLMODE];
    if (g_cullOff || g_skyPass || cullm == D3DCULL_NONE) R0GlCull(0, 1);
    else R0GlCull(1, cullm != D3DCULL_CW);
    GLenum df = GL_LEQUAL;
    switch (rstates_[D3DRS_ZFUNC])
    {
    case D3DCMP_LESS: df = GL_LESS; break;
    case D3DCMP_EQUAL: df = GL_EQUAL; break;
    case D3DCMP_GREATER: df = GL_GREATER; break;
    case D3DCMP_GREATEREQUAL: df = GL_GEQUAL; break;
    case D3DCMP_ALWAYS: df = GL_ALWAYS; break;
    case D3DCMP_NEVER: df = GL_NEVER; break;
    default: df = GL_LEQUAL; break;
    }

    const bool flareFill = g_flareLogPosT && g_curPsHash == 0x0cb60b5du && !curTex_;
    if (flareFill)
    {
        if ((g_frame % 300) == 0 && curVB_ && vbStride_)
        {
            const unsigned first = indexed ? (unsigned)baseVertex : startVertex;
            const size_t off = vbOffset_ + (size_t)first * vbStride_;
            char vb[400]; int o = snprintf(vb, sizeof(vb), "FLAREOCC fillvb f=%u type=%d idx=%d base=%d start=%u prims=%u vb=%p size=%u off=%u stride=%u vs=%08x:", g_frame, (int)Type, (int)indexed, baseVertex, startIndex, (unsigned)primCount, (void*)curVB_, (unsigned)curVB_->data_.size(), (unsigned)vbOffset_, vbStride_, g_curVsHash);
            for (int v = 0; v < 3 && off + (v + 1) * vbStride_ <= curVB_->data_.size(); ++v)
            { const short* sp = (const short*)(curVB_->data_.data() + off + v * vbStride_); o += snprintf(vb + o, sizeof(vb) - o, " (%d,%d,%d,%d)", sp[0], sp[1], sp[2], sp[3]); }
            Stage4Log("%s", vb);
        }
        static unsigned n; if ((n++ % 60) == 0) Stage4Log("FLAREOCC fillprog z=%u zfunc=%u zw=%u cm=%x blend=%u src=%u dst=%u at=%u aref=%u afunc=%u cull=%u fbo=%u world=%u noz=%d", (unsigned)rstates_[D3DRS_ZENABLE], (unsigned)rstates_[D3DRS_ZFUNC], (unsigned)rstates_[D3DRS_ZWRITEENABLE], (unsigned)(rstates_[D3DRS_COLORWRITEENABLE] & 0xF), (unsigned)rstates_[D3DRS_ALPHABLENDENABLE], (unsigned)rstates_[D3DRS_SRCBLEND], (unsigned)rstates_[D3DRS_DESTBLEND], (unsigned)rstates_[D3DRS_ALPHATESTENABLE], (unsigned)rstates_[D3DRS_ALPHAREF], (unsigned)rstates_[D3DRS_ALPHAFUNC], (unsigned)rstates_[D3DRS_CULLMODE], (unsigned)g_curFbo, (unsigned)g_worldFbo, g_flareNoZ);
    }
    {
        static unsigned s_fillVs = 0, s_lastF = 0xFFFFFFFFu; static int s_k = 0;
        if (flareFill) s_fillVs = g_curVsHash;
        static unsigned s_after = 0; if (flareFill) s_after = 3;
        const bool flareTex = g_flareLogPosT && !flareFill && s_after && (s_after--, true);
        if ((flareFill || flareTex) && (g_frame % 300) == 0)
        {
            if (s_lastF != g_frame) { s_lastF = g_frame; s_k = 0; }
            if (s_k++ < 8)
            {
                GLint vp[4]; glGetIntegerv(GL_VIEWPORT, vp);
                char b[3000]; int o = snprintf(b, sizeof(b), "FLAREOCC vsc f=%u %s vs=%08x ps=%08x vp=%d,%d,%d,%d", g_frame, flareFill ? "FILL" : "FLARE", g_curVsHash, g_curPsHash, vp[0], vp[1], vp[2], vp[3]);
                for (int r = 0; r < 48 && o < (int)sizeof(b) - 60; ++r) if (r < 9 || regs_[r][0] != 0.0f || regs_[r][1] != 0.0f || regs_[r][2] != 0.0f || regs_[r][3] != 0.0f) o += snprintf(b + o, sizeof(b) - o, " c%d=%.3g,%.3g,%.3g,%.3g", r, regs_[r][0], regs_[r][1], regs_[r][2], regs_[r][3]);
                Stage4Log("%s", b);
            }
        }
    }
    if (g_preMode == 2) R0GlDepth(1, g_atPreFail ? GL_NEVER : GL_EQUAL, 0);
    else if (flareFill && g_flareNoZ) R0GlDepth(0, GL_ALWAYS, 0);
    else
    if (g_skyLate) R0GlDepth(1, GL_LEQUAL, 0);
    else R0GlDepth(rstates_[D3DRS_ZENABLE] ? 1 : 0, df, rstates_[D3DRS_ZWRITEENABLE] && !(g_r0Cost >= 3 && g_r0Cost != 5 && rstates_[D3DRS_ALPHATESTENABLE]) ? 1 : 0);
    if (g_zdiag)
    {
        ++g_zdDraws;
        if (!rstates_[D3DRS_ZENABLE]) ++g_zdZOff;
        if (!rstates_[D3DRS_ZWRITEENABLE]) ++g_zdZwOff;
        if (rstates_[D3DRS_ALPHABLENDENABLE]) ++g_zdBlend;
        if (df == GL_ALWAYS) ++g_zdAlways;
        if (df == GL_GREATER || df == GL_GEQUAL) ++g_zdGreater;
        if (cullm == D3DCULL_NONE) ++g_zdNoCull;
    }

    const int sen = rstates_[D3DRS_STENCILENABLE] ? 1 : 0;
    if (g_pfOldPath || g_gls.stencilEn != sen)
    {
        if (sen) glEnable(GL_STENCIL_TEST); else glDisable(GL_STENCIL_TEST);
        g_gls.stencilEn = sen;
    }
    if (sen)
    {
        const GLint ref = (GLint)rstates_[D3DRS_STENCILREF];
        const GLuint rm = (GLuint)rstates_[D3DRS_STENCILMASK];
        const GLuint wm = (GLuint)rstates_[D3DRS_STENCILWRITEMASK];
        const int two = rstates_[D3DRS_TWOSIDEDSTENCILMODE] ? 1 : 0;
        if (g_pfOldPath || g_gls.stencilMask != (int)wm) { glStencilMask(wm); g_gls.stencilMask = (int)wm; }
        if (g_pfOldPath || g_gls.stencilRef != ref || g_gls.stencilFunc != (int)rstates_[D3DRS_STENCILFUNC] || g_gls.stencilTwo != two)
        {
            glStencilFuncSeparate(GL_FRONT, GlCmpFunc(rstates_[D3DRS_STENCILFUNC]), ref, rm);
            glStencilFuncSeparate(GL_BACK, GlCmpFunc(two ? rstates_[D3DRS_CCW_STENCILFUNC] : rstates_[D3DRS_STENCILFUNC]), ref, rm);
            g_gls.stencilRef = ref; g_gls.stencilFunc = (int)rstates_[D3DRS_STENCILFUNC]; g_gls.stencilTwo = two;
        }
        const int ff = (int)GlStencilOp(rstates_[D3DRS_STENCILFAIL]);
        const int fz = (int)GlStencilOp(rstates_[D3DRS_STENCILZFAIL]);
        const int fp = (int)GlStencilOp(rstates_[D3DRS_STENCILPASS]);
        if (g_pfOldPath || g_gls.stencilOps[0][0] != ff || g_gls.stencilOps[0][1] != fz || g_gls.stencilOps[0][2] != fp)
        {
            glStencilOpSeparate(GL_FRONT, (GLenum)ff, (GLenum)fz, (GLenum)fp);
            g_gls.stencilOps[0][0] = ff; g_gls.stencilOps[0][1] = fz; g_gls.stencilOps[0][2] = fp;
        }
        const int bf = (int)GlStencilOp(two ? rstates_[D3DRS_CCW_STENCILFAIL] : rstates_[D3DRS_STENCILFAIL]);
        const int bz = (int)GlStencilOp(two ? rstates_[D3DRS_CCW_STENCILZFAIL] : rstates_[D3DRS_STENCILZFAIL]);
        const int bp = (int)GlStencilOp(two ? rstates_[D3DRS_CCW_STENCILPASS] : rstates_[D3DRS_STENCILPASS]);
        if (g_pfOldPath || g_gls.stencilOps[1][0] != bf || g_gls.stencilOps[1][1] != bz || g_gls.stencilOps[1][2] != bp)
        {
            glStencilOpSeparate(GL_BACK, (GLenum)bf, (GLenum)bz, (GLenum)bp);
            g_gls.stencilOps[1][0] = bf; g_gls.stencilOps[1][1] = bz; g_gls.stencilOps[1][2] = bp;
        }
    }
    const int ben = rstates_[D3DRS_ALPHABLENDENABLE] ? 1 : 0;
    if (ben)
    {
        const DWORD bo = rstates_[D3DRS_BLENDOP];
        R0GlBlend(1, GlBlend(rstates_[D3DRS_SRCBLEND]), GlBlend(rstates_[D3DRS_DESTBLEND]),
                  bo == D3DBLENDOP_SUBTRACT ? GL_FUNC_SUBTRACT
                : bo == D3DBLENDOP_REVSUBTRACT ? GL_FUNC_REVERSE_SUBTRACT : GL_FUNC_ADD);
    }
    else R0GlBlend(0, GL_ONE, GL_ZERO, GL_FUNC_ADD);
    {
        int cm = (int)(rstates_[D3DRS_COLORWRITEENABLE] & 0xF);
        if (cm != 0xF && cm != 0)
        {
            ++g_cntMaskPartial;
            if (!ben) { ++g_cntMaskOpaque; if (rstates_[D3DRS_ALPHATESTENABLE]) ++g_cntMaskOpaqueAT; }
            if (cm == 0x8) ++g_cntMaskAlphaOnly;
        }
        const DWORD sb = rstates_[D3DRS_SRCBLEND], db = rstates_[D3DRS_DESTBLEND];
        if (rstates_[D3DRS_ALPHABLENDENABLE] && (sb == D3DBLEND_DESTALPHA || sb == D3DBLEND_INVDESTALPHA || db == D3DBLEND_DESTALPHA || db == D3DBLEND_INVDESTALPHA))
        {
            ++g_cntDstAlpha;
            static unsigned s_da = 0;
            if (s_da < 12 && g_frame > 600 && (g_frame % 100) == 0) { ++s_da; Stage4Log("R0DSTALPHA frame=%u draw=%u vs=%08x ps=%08x src=%u dst=%u cm=%x prims=%u fbo=%u world=%u", g_frame, g_draws, curVS_->hash, curPS_->hash, (unsigned)sb, (unsigned)db, cm, primCount, (unsigned)g_curFbo, (unsigned)g_worldFbo); }
        }
        if (g_maskFull && cm == 0x7) cm = 0xF;
        if (g_flareLogPosT && cm == 0x8) { static unsigned n; if ((n++ % 120) == 0) Stage4Log("FLAREOCC fill cm=%x z=%u zfunc=%u zw=%u blend=%u src=%u dst=%u at=%u cull=%u fbo=%u world=%u", cm, (unsigned)rstates_[D3DRS_ZENABLE], (unsigned)rstates_[D3DRS_ZFUNC], (unsigned)rstates_[D3DRS_ZWRITEENABLE], (unsigned)rstates_[D3DRS_ALPHABLENDENABLE], (unsigned)rstates_[D3DRS_SRCBLEND], (unsigned)rstates_[D3DRS_DESTBLEND], (unsigned)rstates_[D3DRS_ALPHATESTENABLE], (unsigned)rstates_[D3DRS_CULLMODE], (unsigned)g_curFbo, (unsigned)g_worldFbo); }
        if (g_preMode == 1) cm = g_atPreProbe ? 0xF : 0;
        if (flareFill && g_flareVis) { cm = 0xF; R0GlBlend(0, GL_ONE, GL_ZERO, GL_FUNC_ADD); }
        if (g_r0Cost && cm)
        {
            const bool op = !ben && !rstates_[D3DRS_ALPHATESTENABLE];
            if (g_r0Cost >= 3) { cm = rstates_[D3DRS_ALPHATESTENABLE] ? 7 : 0; R0GlBlend(1, GL_ONE, GL_ONE, GL_FUNC_ADD); }
            else if (g_r0Cost == 1) { cm = op ? 0 : 7; R0GlBlend(1, GL_ONE, GL_ONE, GL_FUNC_ADD); }
            else { cm = (op || !ben) ? 7 : 0; R0GlBlend(0, GL_ONE, GL_ZERO, GL_FUNC_ADD); }
        }
        R0GlColorMaskBits(cm);

        if (g_r0BoneChk)
        {
            static unsigned s_vol = 0, s_zf = 0, s_col = 0, s_logs = 0, s_rep = 0;
            if (rstates_[D3DRS_STENCILENABLE])
            {
                const DWORD ops[6] = { rstates_[D3DRS_STENCILPASS], rstates_[D3DRS_STENCILZFAIL], rstates_[D3DRS_STENCILFAIL],
                                       rstates_[D3DRS_CCW_STENCILPASS], rstates_[D3DRS_CCW_STENCILZFAIL], rstates_[D3DRS_CCW_STENCILFAIL] };
                bool vol = false, zf = false;
                for (int k = 0; k < 6; ++k)
                    if (ops[k] == D3DSTENCILOP_INCRSAT || ops[k] == D3DSTENCILOP_DECRSAT || ops[k] == D3DSTENCILOP_INCR || ops[k] == D3DSTENCILOP_DECR)
                    { vol = true; if (k == 1 || k == 4) zf = true; }
                if (vol)
                {
                    ++s_vol; if (zf) ++s_zf;
                    if (cm != 0)
                    {
                        ++s_col;
                        if (s_logs < 100)
                        {
                            ++s_logs;
                            Stage4Log("R0SVCOLOR frame=%u cm=%x zfail=%d vs=%08x ps=%08x zen=%u zwrite=%u zfunc=%u two=%u ops=%u,%u,%u/%u,%u,%u blend=%u",
                                      g_frame, cm, zf ? 1 : 0, curVS_ ? curVS_->hash : 0u, curPS_ ? curPS_->hash : 0u,
                                      (unsigned)rstates_[D3DRS_ZENABLE], (unsigned)rstates_[D3DRS_ZWRITEENABLE], (unsigned)rstates_[D3DRS_ZFUNC],
                                      (unsigned)rstates_[D3DRS_TWOSIDEDSTENCILMODE], (unsigned)ops[0], (unsigned)ops[1], (unsigned)ops[2],
                                      (unsigned)ops[3], (unsigned)ops[4], (unsigned)ops[5], (unsigned)rstates_[D3DRS_ALPHABLENDENABLE]);
                        }
                    }
                }
            }
            if (g_frame >= s_rep + 1800) { s_rep = g_frame; Stage4Log("R0SVSTAT frame=%u volumeDraws=%u zfail=%u colourWrites=%u", g_frame, s_vol, s_zf, s_col); }
        }
    }
    g_pw.constRegsDummy_ = 0; g_pw.fixedUs += R0TUs() - tState0;

    if (g_wedgeFrame >= 0 && (int)g_frame == g_wedgeFrame && vi.relative)
    {
        static int s_skinLogs = 0;
        int ePos = -1, eIdx = -1, eW = -1;
        for (size_t i = 0; i < curDecl_->elems.size(); ++i)
        {
            const D3DVERTEXELEMENT9& e = curDecl_->elems[i];
            if (e.Usage == D3DDECLUSAGE_POSITION) ePos = (int)i;
            if (e.Usage == D3DDECLUSAGE_BLENDINDICES) eIdx = (int)i;
            if (e.Usage == D3DDECLUSAGE_BLENDWEIGHT) eW = (int)i;
        }
        if (s_skinLogs < 12 && ePos >= 0 && eIdx >= 0)
        {
            ++s_skinLogs;
            Stage4Log("R0SKIN draw vs=%08x posType=%u idxType=%u wType=%d stride=%u c1=%.4f,%.4f,%.4f,%.4f c13=%.5f,%.5f,%.5f c14=%.2f,%.2f,%.2f",
                      curVS_->hash, curDecl_->elems[ePos].Type, curDecl_->elems[eIdx].Type,
                      eW >= 0 ? (int)curDecl_->elems[eW].Type : -1, vbStride_,
                      regs_[1][0], regs_[1][1], regs_[1][2], regs_[1][3], regs_[13][0], regs_[13][1], regs_[13][2],
                      regs_[14][0], regs_[14][1], regs_[14][2]);
            const size_t vb0 = (size_t)vbOffset_ + (indexed ? (size_t)baseVertex * vbStride_ : 0);
            for (int v = 0; v < 3; ++v)
            {
                const unsigned char* q = curVB_->data_.data() + vb0 + (size_t)v * 37 * vbStride_;
                if (q + vbStride_ > curVB_->data_.data() + curVB_->data_.size()) break;
                const short* sp = (const short*)(q + curDecl_->elems[ePos].Offset);
                const unsigned char* ib = q + curDecl_->elems[eIdx].Offset;
                const float r0[4] = { sp[0] * regs_[13][0] + regs_[14][0], sp[1] * regs_[13][1] + regs_[14][1],
                                      sp[2] * regs_[13][2] + regs_[14][2], 1.0f };
                const int a0 = (int)floorf(ib[2] / 255.0f * regs_[1][3] + 0.5f);
                float r3[3];
                for (int k = 0; k < 3; ++k)
                {
                    const float* cr = regs_[(51 + a0 + k) % 96];
                    r3[k] = r0[0] * cr[0] + r0[1] * cr[1] + r0[2] * cr[2] + r0[3] * cr[3];
                }
                Stage4Log("R0SKIN  v%d short=%d,%d,%d,%d idxBytes=%u,%u,%u,%u a0=%d r0=%.2f,%.2f,%.2f -> r3=%.2f,%.2f,%.2f (c6 %.1f,%.1f,%.1f)",
                          v * 37, sp[0], sp[1], sp[2], sp[3], ib[0], ib[1], ib[2], ib[3], a0, r0[0], r0[1], r0[2],
                          r3[0], r3[1], r3[2], regs_[6][0], regs_[6][1], regs_[6][2]);
            }
        }
    }

    size_t vbase = (size_t)vbOffset_ + (indexed ? (size_t)baseVertex * vbStride_ : 0);
    const size_t vlen = (size_t)vertexEnd * vbStride_;
    if (vbase + vlen > curVB_->data_.size()) { ++g_skippedNoBuf; return true; }
    const size_t r0VbaseOrig = vbase;
    if (g_drawTraceFrom && g_frame >= g_drawTraceFrom && g_frame < g_drawTraceFrom + 8)
    {
        const size_t io = indexed && curIB_ ? (size_t)startIndex * 2 : 0, in = (size_t)(Type == D3DPT_TRIANGLESTRIP ? primCount + 2 : primCount * 3) * 2;
        Stage4Log("FRAMEVB vb=%p %u stride=%u off=%u base=%u len=%u h=%08x | ib=%p %u start=%u n=%u h=%08x | c13 %.6f %.6f %.6f c14 %.2f %.2f %.2f c12 %.4f %.4f %.4f %.4f",
                  (void*)curVB_, (unsigned)curVB_->data_.size(), (unsigned)vbStride_, (unsigned)vbOffset_, (unsigned)vbase, (unsigned)vlen,
                  R0Fnv(curVB_->data_.data() + vbase, vlen), (void*)curIB_, curIB_ ? (unsigned)curIB_->data_.size() : 0u, (unsigned)startIndex,
                  (unsigned)in / 2, curIB_ && io + in <= curIB_->data_.size() ? R0Fnv(curIB_->data_.data() + io, in) : 0u,
                  regs_[13][0], regs_[13][1], regs_[13][2], regs_[14][0], regs_[14][1], regs_[14][2], regs_[12][0], regs_[12][1], regs_[12][2], regs_[12][3]);
    }
    const bool r0Sliced = (vbase + vbStride_ > g_r0SliceAt);
    if (r0Sliced)
    {
        R0VertexBuffer::Slice* sl = 0;
        for (size_t i = 0; i < curVB_->slices_.size(); ++i)
            if (curVB_->slices_[i].start == vbase && curVB_->slices_[i].len >= vlen) { sl = &curVB_->slices_[i]; break; }
        if (!sl)
        {
            R0VertexBuffer::Slice ns = { vbase, vlen, 0, ~0u };
            glGenBuffers(1, &ns.buf);
            curVB_->slices_.push_back(ns);
            sl = &curVB_->slices_.back();
        }
        R0GlBindBufC(GL_ARRAY_BUFFER, sl->buf);
        if (g_r0BufCheck && (g_frame % 60u) == 0u && sl->ver == curVB_->dirty_)
            R0GpuCompare(sl->buf, curVB_->data_.data() + sl->start, sl->len, "slice", (void*)curVB_);
        if (sl->ver != curVB_->dirty_ || g_r0AlwaysUpload)
        {
            glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)sl->len, curVB_->data_.data() + vbase,
                         (g_r0ScratchOld && curVB_->uploads_ > 2) ? GL_DYNAMIC_DRAW : GL_STATIC_DRAW);
            g_xUploadBytes += sl->len;
            sl->ver = curVB_->dirty_;
            ++g_xSlices;
        }
        vbase = 0;
    }
    else UploadRaw(curVB_, GL_ARRAY_BUFFER);
    if (g_glCache && ec.na >= 0 && !g_r0PlayOld)
    {
        for (int q = 0; q < ec.na; ++q)
        {
            const R0ElemAttr& at = ec.at[q]; const long long off = (long long)(vbase + at.off);
            R0AttrShadow& s = g_attrS[at.n];
            if (!s.have || s.buf != g_glBoundV || s.off != off || s.size != at.cnt || s.type != at.type || s.norm != at.norm || s.stride != (int)vbStride_)
            {
                glVertexAttribPointer(at.n, at.cnt, at.type, at.norm, (GLsizei)vbStride_, (const void*)(uintptr_t)off);
                s.buf = g_glBoundV; s.off = off; s.size = at.cnt; s.type = at.type; s.norm = at.norm; s.stride = (int)vbStride_; s.have = 1;
            }
            if (!(g_attrOn >> at.n & 1)) { glEnableVertexAttribArray(at.n); g_attrOn |= 1u << at.n; }
        }
    }
    else
    for (int n = 0; n < 16; ++n)
    {
        if (!(inUse >> n & 1)) continue;
        const D3DVERTEXELEMENT9& e = curDecl_->elems[elem[n]];
        int cnt; GLenum ty; GLboolean nm;
        GlAttrType(e.Type, &cnt, &ty, &nm);
        if (cnt < 0) { ++g_xFallElem; R0GlColorMaskBits(0xF); return false; }
        if (g_glCache)
        {

            const long long off = (long long)(vbase + e.Offset);
            R0AttrShadow& s = g_attrS[n];
            if (!s.have || s.buf != g_glBoundV || s.off != off || s.size != cnt || s.type != ty ||
                s.norm != (int)nm || s.stride != (int)vbStride_)
            {
                glVertexAttribPointer(n, cnt, ty, nm, (GLsizei)vbStride_, (const void*)(uintptr_t)off);
                s.buf = g_glBoundV; s.off = off; s.size = cnt; s.type = ty; s.norm = (int)nm;
                s.stride = (int)vbStride_; s.have = 1;
            }
            if (!(g_attrOn >> n & 1)) { glEnableVertexAttribArray(n); g_attrOn |= 1u << n; }
        }
        else
        {
            glEnableVertexAttribArray(n);
            glVertexAttribPointer(n, cnt, ty, nm, (GLsizei)vbStride_, (const void*)(vbase + e.Offset));
        }
    }

    if (g_glCache && x.missMask)
    {
        const unsigned bad = g_attrOn & x.missMask;
        if (bad)
        {
            if (g_glSafe) { ++g_glSafeHazD; g_glSafeHazS += (unsigned)__builtin_popcount(bad); }
            if (!g_glSafeDry)
            {
                for (int n = 0; n < 16; ++n)
                    if (bad >> n & 1) { glDisableVertexAttribArray(n); g_attrOn &= ~(1u << n); }
                if (g_glSafe) ++g_glSafeOff;
            }
        }
    }
    const bool strip = (Type == D3DPT_TRIANGLESTRIP);
    const GLenum mode = strip ? GL_TRIANGLE_STRIP : GL_TRIANGLES;
    if (indexed)
    {
        const bool i32 = curIB_->fmt_ == D3DFMT_INDEX32;
        const size_t isz = i32 ? 4 : 2;
        const size_t icount = strip ? (size_t)primCount + 2 : (size_t)primCount * 3;
        if (((size_t)startIndex + icount) * isz > curIB_->data_.size()) { ++g_skippedNoBuf; R0GlColorMaskBits(0xF); return true; }
        UploadRaw(curIB_, GL_ELEMENT_ARRAY_BUFFER);

        if (g_idxCheck)
        {
            unsigned imax = 0;
            for (size_t q = 0; q < icount; ++q)
            {
                const size_t at = ((size_t)startIndex + q) * isz;
                const unsigned ix = i32 ? *(const unsigned*)(curIB_->data_.data() + at)
                                        : *(const unsigned short*)(curIB_->data_.data() + at);
                if (ix > imax) imax = ix;
            }
            const size_t avail = r0Sliced ? (size_t)vertexEnd
                                          : (curVB_->data_.size() - r0VbaseOrig) / (vbStride_ ? vbStride_ : 1);
            ++g_idxChecks;
            if ((size_t)imax >= avail)
            {
                ++g_idxBad;
                static unsigned s_idxLogs = 0;
                if (s_idxLogs < 300)
                {
                    ++s_idxLogs;
                    Stage4Log("R0IDXOOB frame=%u where=%s vs=%08x ps=%08x imax=%u avail=%u sliced=%d vertexEnd=%u base=%d start=%u prims=%u stride=%u vbsize=%u",
                              g_frame, g_where, g_curVsHash, g_curPsHash, imax, (unsigned)avail, (int)r0Sliced,
                              (unsigned)vertexEnd, baseVertex, startIndex, primCount, vbStride_, (unsigned)curVB_->data_.size());
                }
            }
            if ((g_frame % 600u) == 0u && g_idxLastLog != g_frame)
            {
                g_idxLastLog = g_frame;
                Stage4Log("R0IDXCHECK frame=%u checks=%u oob=%u", g_frame, g_idxChecks, g_idxBad);
            }
        }
        if (g_drawTraceFrom && g_frame == g_drawTraceFrom)
        {
            unsigned imin = ~0u, imax = 0;
            for (size_t q = 0; q < icount; ++q)
            {
                const size_t at = ((size_t)startIndex + q) * isz;
                const unsigned ix = i32 ? *(const unsigned*)(curIB_->data_.data() + at)
                                        : *(const unsigned short*)(curIB_->data_.data() + at);
                if (ix < imin) imin = ix;
                if (ix > imax) imax = ix;
            }
            if (curVS_ && curVS_->scan.relative)
            {
                int eIdx = -1;
                for (size_t i = 0; i < curDecl_->elems.size(); ++i)
                    if (curDecl_->elems[i].Usage == D3DDECLUSAGE_BLENDINDICES) eIdx = (int)i;
                unsigned bmax = 0, bmin = 255;
                if (eIdx >= 0)
                    for (unsigned v = imin; v <= imax; ++v)
                    {
                        const size_t at = vbase + (size_t)v * vbStride_ + curDecl_->elems[eIdx].Offset;
                        if (at + 4 > curVB_->data_.size()) break;
                        const unsigned b = curVB_->data_.data()[at + 2];
                        if (b > bmax) bmax = b;
                        if (b < bmin) bmin = b;
                    }
                unsigned stale = 0, firstStale = 0;
                const unsigned objStamp = regStamp_[16];
                for (unsigned r = 51 + bmin * 3; r <= 53 + bmax * 3 && r < 96; ++r)
                    if (regStamp_[r] < objStamp) { if (!stale) firstStale = r; ++stale; }
                Stage4Log("FRAMEDRAWB vs=%08x bones=%u..%u regs c%u..c%u stale=%u first=c%u c16stamp=%u c51stamp=%u draw=%u",
                          curVS_->hash, bmin, bmax, 51 + bmin * 3, 53 + bmax * 3, stale, firstStale, objStamp,
                          regStamp_[51], g_draws);
            }
            Stage4Log("FRAMEDRAWX ps=%08x vs=%08x vb=%p vbsize=%u vbOff=%u stride=%u base=%d vbase=%u vend=%u ib=%p ibsize=%u i32=%d start=%u icount=%u idx=%u..%u maxbyte=%u",
                      curPS_ ? curPS_->hash : 0u, curVS_ ? curVS_->hash : 0u, (void*)curVB_, (unsigned)curVB_->data_.size(),
                      (unsigned)vbOffset_, (unsigned)vbStride_, baseVertex, (unsigned)vbase, vertexEnd, (void*)curIB_,
                      (unsigned)curIB_->data_.size(), (int)i32, startIndex, (unsigned)icount, imin, imax,
                      (unsigned)(vbase + (size_t)(imax + 1) * vbStride_));
        }

        if (g_drawTraceFrom && g_frame == g_drawTraceFrom)
        {
            int ePos = -1, eIdx = -1;
            for (size_t i = 0; i < curDecl_->elems.size(); ++i)
            {
                if (curDecl_->elems[i].Usage == D3DDECLUSAGE_POSITION && curDecl_->elems[i].Type == D3DDECLTYPE_SHORT4) ePos = (int)i;
                if (curDecl_->elems[i].Usage == D3DDECLUSAGE_BLENDINDICES) eIdx = (int)i;
            }
            if (ePos >= 0)
            {
                float mn[3] = {1e30f, 1e30f, 1e30f}, mx[3] = {-1e30f, -1e30f, -1e30f};
                unsigned nv = 0, nfar = 0, wneg = 0; int farV = -1; float farW[3] = {0, 0, 0};
                float first[3] = {0, 0, 0};
                for (size_t q = 0; q < icount; ++q)
                {
                    const size_t at = ((size_t)startIndex + q) * isz;
                    const unsigned ix = i32 ? *(const unsigned*)(curIB_->data_.data() + at)
                                            : *(const unsigned short*)(curIB_->data_.data() + at);
                    const size_t va = vbase + (size_t)ix * vbStride_;
                    if (va + vbStride_ > curVB_->data_.size()) continue;
                    const short* sp = (const short*)(curVB_->data_.data() + va + curDecl_->elems[ePos].Offset);
                    float r0[4];
                    for (int k = 0; k < 4; ++k) r0[k] = regs_[13][k] * sp[k] + regs_[14][k];
                    float r3[4] = {r0[0], r0[1], r0[2], r0[3]};
                    if (curVS_->scan.relative && eIdx >= 0)
                    {
                        const unsigned char* ib = curVB_->data_.data() + va + curDecl_->elems[eIdx].Offset;
                        const int a0 = (int)floorf(ib[2] / 255.0f * regs_[1][3] + 0.5f);
                        for (int k = 0; k < 3; ++k)
                        {
                            const float* cr = regs_[(51 + a0 + k) % 96];
                            r3[k] = r0[0] * cr[0] + r0[1] * cr[1] + r0[2] * cr[2] + r0[3] * cr[3];
                        }
                        r3[3] = 1.0f;
                    }
                    float w[3];
                    for (int k = 0; k < 3; ++k)
                        w[k] = r3[0] * regs_[16 + k][0] + r3[1] * regs_[16 + k][1] + r3[2] * regs_[16 + k][2] + r3[3] * regs_[16 + k][3];
                    float cw = 0;
                    for (int k = 0; k < 3; ++k) cw += w[k] * regs_[5][k];
                    cw += regs_[5][3];
                    if (cw <= 0) ++wneg;
                    if (!nv) { first[0] = w[0]; first[1] = w[1]; first[2] = w[2]; }
                    for (int k = 0; k < 3; ++k) { if (w[k] < mn[k]) mn[k] = w[k]; if (w[k] > mx[k]) mx[k] = w[k]; }
                    const float dx = w[0] - first[0], dy = w[1] - first[1], dz = w[2] - first[2];
                    if (dx * dx + dy * dy + dz * dz > 300.0f * 300.0f) { if (farV < 0) { farV = (int)ix; farW[0] = w[0]; farW[1] = w[1]; farW[2] = w[2]; } ++nfar; }
                    ++nv;
                }
                Stage4Log("FRAMEDRAWW ps=%08x vs=%08x rel=%d verts=%u box=%.1f,%.1f,%.1f..%.1f,%.1f,%.1f far=%u firstFar=v%d@%.0f,%.0f,%.0f wneg=%u c13w=%.4f c14w=%.4f draw=%u",
                          curPS_->hash, curVS_->hash, (int)curVS_->scan.relative, nv, mn[0], mn[1], mn[2], mx[0], mx[1], mx[2],
                          nfar, farV, farW[0], farW[1], farW[2], wneg, regs_[13][3], regs_[14][3], g_draws);
            }
        }
        R0Mark("XlateDraw elements");
        if (g_r0IAlign && (((size_t)startIndex * isz) & 3u) != 0)
        {

            static unsigned s_alignBuf[8192];
            const size_t nbytes = icount * isz;
            if (nbytes <= sizeof(s_alignBuf))
            {
                memcpy(s_alignBuf, curIB_->data_.data() + (size_t)startIndex * isz, nbytes);
                R0GlBindBufC(GL_ELEMENT_ARRAY_BUFFER, 0);
                glDrawElements(mode, (GLsizei)icount, i32 ? GL_UNSIGNED_INT : GL_UNSIGNED_SHORT, s_alignBuf);
                R0GlBindBufC(GL_ELEMENT_ARRAY_BUFFER, curIB_->glbuf_);
                ++g_r0Aligned;
            }
            else
                glDrawElements(mode, (GLsizei)icount, i32 ? GL_UNSIGNED_INT : GL_UNSIGNED_SHORT,
                               (const void*)((size_t)startIndex * isz));
        }
        else
        {
            const bool clip = rstates_[250] && R0LightClipOn(rstates_[250]);
            if (!g_r0LightClipSkip)
                glDrawElements(mode, (GLsizei)icount, i32 ? GL_UNSIGNED_INT : GL_UNSIGNED_SHORT,
                               (const void*)((size_t)startIndex * isz));
            if (clip) R0LightClipOff();
        }
        g_idxAll += icount;
    }
    else
    {
        const unsigned count = strip ? primCount + 2 : primCount * 3;
        glDrawArrays(mode, (GLint)startVertex, (GLsizei)count);
        g_idxAll += count;
    }
    if (g_glCache)
    {

        const unsigned stale = g_attrOn & ~inUse;
        if (stale) for (int n = 0; n < 16; ++n)
            if (stale >> n & 1) { glDisableVertexAttribArray(n); g_attrOn &= ~(1u << n); }
    }
    else
    for (int n = 0; n < 16; ++n)
        if (inUse >> n & 1) glDisableVertexAttribArray(n);
    if (g_pfOldPath)
    {
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
        glColorMask(1, 1, 1, 1);
        glBlendEquation(GL_FUNC_ADD);
        g_gls.colMask = 0xF;
    }

    ++g_xDraws; ++g_holdDraws;
    g_tris += primCount;
    if (g_frame == 0 && (g_xDraws % 500) == 0)
        Stage4Log("R0XLATE preframe xdraws=%u uploadKB=%llu programs=%u", g_xDraws, g_xUploadBytes >> 10,
                  (unsigned)g_xprogs.size());
    R0Mark("XlateDraw done");
    {
        const unsigned long long tEnd = R0TUs();
        g_pw.stateUs += tEnd - tState0;
        g_pw.xlateUs += tEnd - tEnter;
    }
    ++g_pw.draws;
    return true;
}

static void SharkRestart()
{
    shark_end();
    g_shark = shark_init("app0:/sce_module/libshacccg.suprx");
    Stage4Log("R0SHARK restarted rc=%d", g_shark);
}

static void CgProbe()
{
    FILE* f = fopen("ux0:data/swbf2/decomp_cgprobe.txt", "rb");
    if (!f) return;
    std::string all;
    char buf[4096];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0) all.append(buf, n);
    fclose(f);
    size_t p = 0;
    int k = 0;
    while (p < all.size())
    {
        size_t e = all.find("\n----", p);
        if (e == std::string::npos) e = all.size();
        const std::string src = all.substr(p, e - p);
        p = (e == all.size()) ? e : all.find('\n', e + 1);
        if (p == std::string::npos) p = all.size(); else ++p;
        GLuint sh = glCreateShader(GL_CG_FRAGMENT_SHADER_EXT);
        const bool ok = CompileCg(sh, src.c_str(), "probe");
        Stage4Log("R0CGPROBE %d %s (%u bytes)", k++, ok ? "ok" : "FAIL", (unsigned)src.size());
        glDeleteShader(sh);
        if (!ok) break;
    }
}

static void IndexProbe()
{
    static const char* kVs =
        "uniform float4 c[96];\n"
        "void main(float4 v0, out float4 oPos : POSITION, out float4 oD0 : COLOR0) {\n"
        "  int a0 = (int)floor(v0.z * 3.0 + 0.5);\n"
        "  oPos = float4(v0.xy, 0.0, 1.0);\n"
        "  oD0 = (v0.w > 0.5) ? c[54] : c[a0 + 51];\n"
        "}\n";
    static const char* kPs = "float4 main(float4 iD0 : COLOR0) : COLOR { return iD0; }\n";
    GLuint vs = glCreateShader(GL_CG_VERTEX_SHADER_EXT), fs = glCreateShader(GL_CG_FRAGMENT_SHADER_EXT);
    if (!CompileCg(vs, kVs, "indexprobe vs") || !CompileCg(fs, kPs, "indexprobe ps")) return;
    GLuint pr = glCreateProgram();
    glAttachShader(pr, vs); glAttachShader(pr, fs);
    glBindAttribLocation(pr, 0, "v0");
    glLinkProgram(pr);
    glUseProgram(pr);
    static float regs[96][4];
    for (int i = 0; i < 96; ++i) { regs[i][0] = (i % 4) / 3.0f; regs[i][1] = ((i / 4) % 4) / 3.0f; regs[i][2] = ((i / 16) % 6) / 5.0f; regs[i][3] = 1.0f; }
    glUniform4fv(glGetUniformLocation(pr, "c"), 96, &regs[0][0]);

    static float q[5 * 6 * 4];
    for (int k = 0; k < 5; ++k)
    {
        const float x0 = -0.9f + k * 0.36f, x1 = x0 + 0.3f, y0 = -0.2f, y1 = 0.2f;
        const float vz = (k < 4) ? (float)k : 0.0f, vw = (k < 4) ? 0.0f : 1.0f;
        const float pts[6][2] = { {x0, y0}, {x1, y0}, {x1, y1}, {x0, y0}, {x1, y1}, {x0, y1} };
        for (int j = 0; j < 6; ++j) { float* o = &q[(k * 6 + j) * 4]; o[0] = pts[j][0]; o[1] = pts[j][1]; o[2] = vz; o[3] = vw; }
    }
    glDisable(GL_DEPTH_TEST); glDisable(GL_CULL_FACE); glDisable(GL_BLEND);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    static GLuint vbo = 0;
    UploadFloatVbo(vbo, q, sizeof(q));
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, 16, (const void*)0);
    glDrawArrays(GL_TRIANGLES, 0, 30);
    glDisableVertexAttribArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glFinish();
    for (int k = 0; k < 5; ++k)
    {
        const int px = (int)((((-0.9f + k * 0.36f) + 0.15f) * 0.5f + 0.5f) * R0_W);
        unsigned char rgba[4] = { 0, 0, 0, 0 };
        glReadPixels(px, R0_H / 2, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
        const int want = (k < 4) ? 51 + 3 * k : 54;
        Stage4Log("R0INDEXPROBE quad %d (%s c%d) got %u,%u,%u want %u,%u,%u", k, k < 4 ? "c[a0+51]" : "c[54]", want,
                  rgba[0], rgba[1], rgba[2], (unsigned)(regs[want][0] * 255 + 0.5f), (unsigned)(regs[want][1] * 255 + 0.5f),
                  (unsigned)(regs[want][2] * 255 + 0.5f));
    }
}

static void XlateTestAll()
{
    IndexProbe();
    CgProbe();
    static const char* kPassPS =
        "float4 main(float4 iD0 : COLOR0, float4 iD1 : COLOR1, float4 iT0 : TEXCOORD0, float4 iT1 : TEXCOORD1,\n"
        "  float4 iT2 : TEXCOORD2, float4 iT3 : TEXCOORD3, float4 iFog : TEXCOORD4) : COLOR\n"
        "{ return iD0 + iD1 * 0.01 + (iT0 + iT1 + iT2 + iT3 + iFog) * 0.001; }\n";
    static const char* kPassVS =
        "void main(float4 v0, out float4 oPos : POSITION, out float4 oD0 : COLOR0, out float4 oD1 : COLOR1,\n"
        "  out float4 oT0 : TEXCOORD0, out float4 oT1 : TEXCOORD1, out float4 oT2 : TEXCOORD2,\n"
        "  out float4 oT3 : TEXCOORD3, out float4 oFogOut : TEXCOORD4)\n"
        "{ oPos = v0; oD0 = v0; oD1 = v0; oT0 = v0; oT1 = v0; oT2 = v0; oT3 = v0; oFogOut = v0; }\n";
    const double t0 = Stage2NowMs();
    unsigned seen = 0, fails = 0;
    std::map<unsigned, int> done;
    for (size_t i = 0; i < g_allPS.size(); ++i)
    {
        R0PShader* p = g_allPS[i];
        if (p->code.empty() || done.count(p->hash)) continue;
        done[p->hash] = 1;
        R0XProg x;
        memset(&x, 0, sizeof(x));
        const std::string src = R0Sm1TranslatePS((const unsigned*)p->code.data(), &x.pi);
        ++seen;
        if (!LinkXProg(x, kPassVS, src, 0, p->hash, 1)) { ++fails; Stage4Log("R0XLATETEST fail #%u at compile %u (ps %08x)", fails, seen, p->hash); }
        if (x.prog) glDeleteProgram(x.prog);
    }
    for (size_t i = 0; i < g_allVS.size(); ++i)
    {
        R0VShader* v = g_allVS[i];
        if (v->code.empty() || done.count(v->hash)) continue;
        done[v->hash] = 1;
        int vt[16];
        for (int k = 0; k < 16; ++k) vt[k] = D3DDECLTYPE_FLOAT4;
        R0Sm1VsInfo vi;
        const std::string src = R0Sm1TranslateVS((const unsigned*)v->code.data(), vt, &vi);
        unsigned use = 0;
        for (int k = 0; k < 16; ++k) if (vi.inUsage[k] >= 0) use |= 1u << k;
        R0XProg x;
        memset(&x, 0, sizeof(x));
        ++seen;
        if (!LinkXProg(x, src, kPassPS, v->hash, 0, use)) { ++fails; Stage4Log("R0XLATETEST fail #%u at compile %u (vs %08x)", fails, seen, v->hash); }
        if (x.prog) glDeleteProgram(x.prog);
    }
    Stage4Log("R0XLATETEST done: %u distinct shaders (%u VS objects, %u PS objects), %u failed, %.0f ms",
              seen, (unsigned)g_allVS.size(), (unsigned)g_allPS.size(), fails, Stage2NowMs() - t0);
}

static const char* kR0VertCg = R"(
uniform float4x4 Uw;
uniform float4x4 Uvp;
uniform float4 Uc2;
uniform float4 Uc3;
uniform float4 Uc4;
uniform float4 Uc5;
uniform float4 Uc16;
uniform float4 Uc17;
uniform float4 Uc18;
uniform float4 Uc6;
uniform float4 Ufog;
uniform float UuseWorldFog;
uniform float4 UambTop;
uniform float4 UambBot;
uniform float4 Ud0;
uniform float4 Ud0d;
uniform float4 Ud1;
uniform float4 Ud1d;
uniform float4 Uc15;
uniform float UfogOn;
uniform float Uprelit;

float4 main(float3 aPos, float3 aNormal, float2 aUV, float4 aColor,
    out float4 vColor : COLOR, out float2 vUV : TEXCOORD0, out float vFog : TEXCOORD1) : POSITION
{
    float4 r3 = float4(aPos, 1.0f);
    float4 wv = float4(dot(r3, Uc16), dot(r3, Uc17), dot(r3, Uc18), 1.0f);
    float4 wp = float4(dot(wv, Uc2), dot(wv, Uc3), dot(wv, Uc4), dot(wv, Uc5));
    wp.z = wp.z * 2.0f - wp.w;
    float3 nn = float3(dot(aNormal, Uc16.xyz), dot(aNormal, Uc17.xyz), dot(aNormal, Uc18.xyz));
    float nl = length(nn);
    float3 n = (nl > 1e-4f) ? (nn / nl) : Uc15.xyz;
    float nd0 = max(0.0f, dot(n, -Ud0d.xyz));
    float nd1 = max(0.0f, dot(n, -Ud1d.xyz));
    float4 lit = UambBot + (UambTop - UambBot) * 0.5f + Ud0 * nd0 + Ud1 * nd1;
    vColor.rgb = aColor.rgb * lerp(lit.rgb, float3(1.0f, 1.0f, 1.0f), Uprelit);
    vColor.a = aColor.a;
    vUV = aUV;
    float d = length(wv.xyz - Uc6.xyz);
    float f = lerp(Ufog.x * d + Ufog.y, Ufog.z * d + Ufog.w, UuseWorldFog);
    vFog = UfogOn * saturate(1.0f - f);
    return wp;
}
)";

static const char* kR0FragCg = R"(
uniform sampler2D Utex;
uniform float4 UfogColor;
uniform float UalphaTest;
uniform float UalphaRef;

float4 main(float4 vColor : COLOR, float2 vUV : TEXCOORD0, float vFog : TEXCOORD1) : COLOR
{
    float4 c = vColor * tex2D(Utex, vUV);
    if (UalphaTest > 0.5f && c.a < UalphaRef) discard;
    c.rgb = lerp(c.rgb, UfogColor.rgb, vFog);
    return c;
}
)";

static bool CompileCg(GLuint sh, const char* src, const char* what)
{
    glShaderSource(sh, 1, &src, 0);
    R0SharkLock(1);
    glCompileShader(sh);
    R0SharkLock(0);
    GLint ok = 0;
    glGetShaderiv(sh, GL_COMPILE_STATUS, &ok);
    if (!ok)
    {
        char log[512];
        GLsizei n = 0;
        glGetShaderInfoLog(sh, sizeof(log) - 1, &n, log);
        log[n] = 0;
        Stage4Log("R0WORLD shader %s FAILED: %s", what, log);
        return false;
    }
    return true;
}

static const char* kMiniVertCg = R"(
float4 main(float3 aPos : POSITION) : POSITION
{
    return float4(aPos, 1.0f);
}
)";

static const char* kMiniFragCg = R"(
float4 main() : COLOR
{
    return float4(1.0f, 0.0f, 1.0f, 1.0f);
}
)";

static const char* kUniFragCg = R"(
uniform float4 Ucol;
float4 main() : COLOR
{
    return Ucol;
}
)";

static const char* kVaryVertCg = R"(
float4 main(float3 aPos : POSITION, out float4 vC : COLOR) : POSITION
{
    vC = float4(1.0f, 0.0f, 1.0f, 1.0f);
    return float4(aPos, 1.0f);
}
)";

static const char* kVaryFragCg = R"(
float4 main(float4 vC : COLOR) : COLOR
{
    return vC;
}
)";

static const char* kFourVertCg = R"(
float4 main(float3 aPos : POSITION, float3 aNormal : NORMAL, float2 aUV : TEXCOORD0,
    float4 aColor : COLOR, out float4 vC : COLOR) : POSITION
{
    vC = aColor;
    return float4(aPos, 1.0f);
}
)";

static const char* kMatVertCg = R"(
uniform float4x4 Uw;
uniform float4x4 Uvp;
float4 main(float3 aPos : POSITION) : POSITION
{
    return mul(mul(float4(aPos, 1.0f), Uw), Uvp);
}
)";

static GLuint g_progVary = 0, g_progFour = 0, g_progMat = 0;

static GLuint g_miniProg = 0;
static GLuint g_miniVbo = 0;
static GLuint g_progV1 = 0;
static GLuint g_progV2 = 0;
static GLuint g_progU = 0;
static GLint g_locUcol = -1;

static void GlInit()
{
    if (g_glInit) return;
    Stage4Log("BOOT t=%.0f stage=vitaGL init enter (shark)", Stage2NowMs());
    g_shark = shark_init("app0:/sce_module/libshacccg.suprx");
    shark_install_log_cb(R0SharkLog);
    shark_set_warnings_level(SHARK_WARN_SILENT);
    R0ShaMemInit();
    if (g_r0PsTest) R0PsTest();
    const SceGxmMultisampleMode msaa = g_msaa == 4 ? SCE_GXM_MULTISAMPLE_4X : g_msaa == 2 ? SCE_GXM_MULTISAMPLE_2X : SCE_GXM_MULTISAMPLE_NONE;
    if (g_rtScenes > 0) vglSetupRenderTargetScenesNum(1, (uint8_t)g_rtScenes);
    if (g_pbMB) { vglSetParamBufferSize(g_pbMB * 1024u * 1024u); Stage4Log("R0WORLD parameter buffer %u MB", g_pbMB); }
    Stage4Log("BOOT t=%.0f stage=shark loaded, vglInitExtended enter", Stage2NowMs());

    if (g_r0PoolCapKB > 0)
    {
        vglSetCircularPoolSize((uint32_t)g_r0PoolCapKB * 1024u);
        Stage4Log("R0POOLCAP forced %dKB total, %dKB per buffer", g_r0PoolCapKB, g_r0PoolCapKB / 3);
    }
    if (&vgl_r0_mspace_lock) vgl_r0_mspace_lock = !g_r0NoMspLock;
    if (g_r0MemGuard) vgl_r0_memguard = 1;
    vgl_r0_log = Stage4Log;
    if (g_r0PatcherMB > 0)
    {

        const uint32_t v = (uint32_t)g_r0PatcherMB << 20;
        vglSetupShaderPatcher(1u << 20, v, 1u << 20);
        Stage4Log("R0PATCHER vertex usse %d MB (buffer 1 MB, fragment usse 1 MB)", g_r0PatcherMB);
    }
    R0SysMemLog("pre-vitaGL");
    const int r = (int)vglInitExtended(0x800000, R0_W, R0_H, 0x1000000, msaa);
    R0SysMemLog("post-vitaGL");
    Stage4Log("BOOT t=%.0f stage=vitaGL ready rc=%d", Stage2NowMs(), r);

    if (g_rtScenes == 0)
    {
        SceGxmRenderTargetParams rp;
        memset(&rp, 0, sizeof(rp));
        rp.width = R0_W; rp.height = R0_H; rp.scenesPerFrame = 2; rp.multisampleMode = msaa; rp.driverMemBlock = -1;
        unsigned sz = 0; SceGxmRenderTarget* rt = 0;
        const int q = sceGxmGetRenderTargetMemSize(&rp, &sz), c = sceGxmCreateRenderTarget(&rp, &rt);
        if (c >= 0 && rt) { sceGxmDestroyRenderTarget(rt); vglSetupRenderTargetScenesNum(1, 2); g_rtScenes = 2; }
        Stage4Log("R0RTSCENES 2 per frame: size rc=0x%x %u KB create rc=0x%x", (unsigned)q, sz >> 10, (unsigned)c);
    }
    Stage4Log("R0WORLD msaa=%dx rt=%d scenes=%d", g_msaa, g_rtOn, g_rtScenes);
    g_glInit = true;

    vglSetSemanticBindingMode(VGL_MODE_POSTPONED);
    vglSetDisplayCallback(R0DisplayCb);
    Stage4Log("R0WORLD vglInitExtended rc=%d shark=%d viewport=%dx%d pool=8MB", r, g_shark, R0_W, R0_H);

    GLuint vs = glCreateShader(GL_CG_VERTEX_SHADER_EXT);
    GLuint fs = glCreateShader(GL_CG_FRAGMENT_SHADER_EXT);
    if (CompileCg(vs, kR0VertCg, "vertex") && CompileCg(fs, kR0FragCg, "fragment"))
    {
        g_prog = glCreateProgram();
        glAttachShader(g_prog, vs);
        glAttachShader(g_prog, fs);
        glBindAttribLocation(g_prog, 0, "aPos");
        glBindAttribLocation(g_prog, 1, "aNormal");
        glBindAttribLocation(g_prog, 2, "aUV");
        glBindAttribLocation(g_prog, 3, "aColor");
        glLinkProgram(g_prog);
        GLint linked = 0;
        glGetProgramiv(g_prog, GL_LINK_STATUS, &linked);
        g_progOk = linked != 0;
        Stage4Log("R0WORLD program linked=%d", (int)linked);
    }

    {
        GLuint pvs = glCreateShader(GL_CG_VERTEX_SHADER_EXT);
        GLuint pfs = glCreateShader(GL_CG_FRAGMENT_SHADER_EXT);
        {
            const GLuint v2 = glCreateShader(GL_CG_VERTEX_SHADER_EXT), f2 = glCreateShader(GL_CG_FRAGMENT_SHADER_EXT);
            if (CompileCg(v2, kPrevVertCg, "prev-frame vertex") && CompileCg(f2, kPrevFragCg, "prev-frame fragment"))
            {
                g_progPrev = glCreateProgram();
                glAttachShader(g_progPrev, v2);
                glAttachShader(g_progPrev, f2);
                glBindAttribLocation(g_progPrev, 0, "aPos");
                glBindAttribLocation(g_progPrev, 2, "aUV");
                glLinkProgram(g_progPrev);
                g_pvTex = glGetUniformLocation(g_progPrev, "Utex");
                g_pvMask = glGetUniformLocation(g_progPrev, "Umask");
                g_pvAmt = glGetUniformLocation(g_progPrev, "Uamt");
            }
        }
        if (CompileCg(pvs, kPosTVertCg, "posT vertex") && CompileCg(pfs, kPosTFragCg, "posT fragment"))
        {
            g_progPosT = glCreateProgram();
            glAttachShader(g_progPosT, pvs);
            glAttachShader(g_progPosT, pfs);
            glBindAttribLocation(g_progPosT, 0, "aPos");
            glBindAttribLocation(g_progPosT, 2, "aUV");
            glBindAttribLocation(g_progPosT, 3, "aColor");
            glLinkProgram(g_progPosT);
            GLint pok = 0;
            glGetProgramiv(g_progPosT, GL_LINK_STATUS, &pok);
            if (!pok) { Stage4Log("R0POSLT program FAILED to link"); g_progPosT = 0; }
            else
            {
                static const char* kArgN[4] = { "Uarg0", "Uarg1", "Uarg2", "Uarg3" };
                for (int a = 0; a < 4; ++a) g_ptArg[a] = glGetUniformLocation(g_progPosT, kArgN[a]);
                g_ptTexA = glGetUniformLocation(g_progPosT, "UtexA");
                g_ptDiff = glGetUniformLocation(g_progPosT, "Udiff");
                g_ptCmode = glGetUniformLocation(g_progPosT, "Ucmode");
                g_ptAmode = glGetUniformLocation(g_progPosT, "Uamode");
                g_ptTex = glGetUniformLocation(g_progPosT, "Utex");
                g_ptAT = glGetUniformLocation(g_progPosT, "UalphaTest");
                g_ptARef = glGetUniformLocation(g_progPosT, "UalphaRef");
                Stage4Log("R0POSLT program linked=1 (/r0loadscr: POSITIONT draws)");
            }
        }
        else Stage4Log("R0POSLT program compile FAILED");
    }
    if (g_progOk)
    {
        g_locs.uw = glGetUniformLocation(g_prog, "Uw");
        g_locs.uvp = glGetUniformLocation(g_prog, "Uvp");
        g_locs.uc6 = glGetUniformLocation(g_prog, "Uc6");
        g_locs.ufog = glGetUniformLocation(g_prog, "Ufog");
        g_locs.uuseWorldFog = glGetUniformLocation(g_prog, "UuseWorldFog");
        g_locs.ufogOn = glGetUniformLocation(g_prog, "UfogOn");
        g_locs.uambTop = glGetUniformLocation(g_prog, "UambTop");
        g_locs.uambBot = glGetUniformLocation(g_prog, "UambBot");
        g_locs.ud0 = glGetUniformLocation(g_prog, "Ud0");
        g_locs.ud0d = glGetUniformLocation(g_prog, "Ud0d");
        g_locs.ud1 = glGetUniformLocation(g_prog, "Ud1");
        g_locs.ud1d = glGetUniformLocation(g_prog, "Ud1d");
        g_locs.uc15 = glGetUniformLocation(g_prog, "Uc15");
        g_locs.uhasNormal = glGetUniformLocation(g_prog, "UhasNormal");
        g_locs.uyFlip = glGetUniformLocation(g_prog, "UyFlip");
        g_locs.uflat = glGetUniformLocation(g_prog, "Uflat");
        g_locs.uprelit = glGetUniformLocation(g_prog, "Uprelit");
        g_locs.tex = glGetUniformLocation(g_prog, "Utex");
        g_locs.useTex = glGetUniformLocation(g_prog, "UuseTex");
        g_locs.mulVertex = glGetUniformLocation(g_prog, "UmulVertex");
        g_locs.fogColor = glGetUniformLocation(g_prog, "UfogColor");
        g_locs.alphaTest = glGetUniformLocation(g_prog, "UalphaTest");
        g_locs.alphaRef = glGetUniformLocation(g_prog, "UalphaRef");
        Stage4Log("R0WORLD attribs aPos=%d aNormal=%d aUV=%d aColor=%d | locs uw=%d uvp=%d",
                  (int)glGetAttribLocation(g_prog, "aPos"), (int)glGetAttribLocation(g_prog, "aNormal"),
                  (int)glGetAttribLocation(g_prog, "aUV"), (int)glGetAttribLocation(g_prog, "aColor"),
                  (int)g_locs.uw, (int)g_locs.uvp);
    }
    glDisable(GL_BLEND);
    glDisable(GL_STENCIL_TEST);
    glDisable(GL_SCISSOR_TEST);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glActiveTexture(GL_TEXTURE0);
    {
        static const unsigned char white[4] = { 255, 255, 255, 255 };
        glGenTextures(1, &g_whiteTex);
        glBindTexture(GL_TEXTURE_2D, g_whiteTex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, white);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glBindTexture(GL_TEXTURE_2D, 0);
    }

    {
        GLuint vs = glCreateShader(GL_CG_VERTEX_SHADER_EXT);
        GLuint fs = glCreateShader(GL_CG_FRAGMENT_SHADER_EXT);
        if (CompileCg(vs, kMiniVertCg, "mini-vertex") && CompileCg(fs, kMiniFragCg, "mini-fragment"))
        {
            g_miniProg = glCreateProgram();
            glAttachShader(g_miniProg, vs);
            glAttachShader(g_miniProg, fs);
            glBindAttribLocation(g_miniProg, 0, "aPos");
            glLinkProgram(g_miniProg);
            GLint ok = 0;
            glGetProgramiv(g_miniProg, GL_LINK_STATUS, &ok);
            Stage4Log("R0WORLD mini program=%d linked=%d", (int)g_miniProg, (int)ok);
        }

        {
            GLuint v1 = glCreateShader(GL_CG_VERTEX_SHADER_EXT), f1 = glCreateShader(GL_CG_FRAGMENT_SHADER_EXT);
            if (CompileCg(v1, kR0VertCg, "v1-vertex") && CompileCg(f1, kMiniFragCg, "v1-fragment"))
            {
                g_progV1 = glCreateProgram();
                glAttachShader(g_progV1, v1); glAttachShader(g_progV1, f1);
                glBindAttribLocation(g_progV1, 0, "aPos"); glBindAttribLocation(g_progV1, 1, "aNormal");
                glBindAttribLocation(g_progV1, 2, "aUV"); glBindAttribLocation(g_progV1, 3, "aColor");
                glLinkProgram(g_progV1);
            }
            GLuint v2 = glCreateShader(GL_CG_VERTEX_SHADER_EXT), f2 = glCreateShader(GL_CG_FRAGMENT_SHADER_EXT);
            if (CompileCg(v2, kMiniVertCg, "v2-vertex") && CompileCg(f2, kR0FragCg, "v2-fragment"))
            {
                g_progV2 = glCreateProgram();
                glAttachShader(g_progV2, v2); glAttachShader(g_progV2, f2);
                glBindAttribLocation(g_progV2, 0, "aPos");
                glLinkProgram(g_progV2);
            }
            GLint l1 = 0, l2 = 0;
            if (g_progV1) glGetProgramiv(g_progV1, GL_LINK_STATUS, &l1);
            if (g_progV2) glGetProgramiv(g_progV2, GL_LINK_STATUS, &l2);
            Stage4Log("R0WORLD hybrids v1=%d linked=%d v2=%d linked=%d", (int)g_progV1, (int)l1, (int)g_progV2, (int)l2);

            GLuint v3 = glCreateShader(GL_CG_VERTEX_SHADER_EXT), f3 = glCreateShader(GL_CG_FRAGMENT_SHADER_EXT);
            if (CompileCg(v3, kMiniVertCg, "u-vertex") && CompileCg(f3, kUniFragCg, "u-fragment"))
            {
                g_progU = glCreateProgram();
                glAttachShader(g_progU, v3); glAttachShader(g_progU, f3);
                glBindAttribLocation(g_progU, 0, "aPos");
                glLinkProgram(g_progU);
                g_locUcol = glGetUniformLocation(g_progU, "Ucol");
                Stage4Log("R0WORLD uniform prog=%d loc(Ucol)=%d", (int)g_progU, (int)g_locUcol);
            }

            {
                GLuint a = glCreateShader(GL_CG_VERTEX_SHADER_EXT), b = glCreateShader(GL_CG_FRAGMENT_SHADER_EXT);
                if (CompileCg(a, kVaryVertCg, "vary-v") && CompileCg(b, kVaryFragCg, "vary-f"))
                {
                    g_progVary = glCreateProgram();
                    glAttachShader(g_progVary, a); glAttachShader(g_progVary, b);
                    glBindAttribLocation(g_progVary, 0, "aPos");
                    glLinkProgram(g_progVary);
                }
                GLuint c = glCreateShader(GL_CG_VERTEX_SHADER_EXT), d = glCreateShader(GL_CG_FRAGMENT_SHADER_EXT);
                if (CompileCg(c, kFourVertCg, "four-v") && CompileCg(d, kVaryFragCg, "four-f"))
                {
                    g_progFour = glCreateProgram();
                    glAttachShader(g_progFour, c); glAttachShader(g_progFour, d);
                    glBindAttribLocation(g_progFour, 0, "aPos"); glBindAttribLocation(g_progFour, 1, "aNormal");
                    glBindAttribLocation(g_progFour, 2, "aUV"); glBindAttribLocation(g_progFour, 3, "aColor");
                    glLinkProgram(g_progFour);
                }
                GLuint e = glCreateShader(GL_CG_VERTEX_SHADER_EXT), f = glCreateShader(GL_CG_FRAGMENT_SHADER_EXT);
                if (CompileCg(e, kMatVertCg, "mat-v") && CompileCg(f, kUniFragCg, "mat-f"))
                {
                    g_progMat = glCreateProgram();
                    glAttachShader(g_progMat, e); glAttachShader(g_progMat, f);
                    glBindAttribLocation(g_progMat, 0, "aPos");
                    glLinkProgram(g_progMat);
                    GLint lu = glGetUniformLocation(g_progMat, "Uw");
                    GLint lp = glGetUniformLocation(g_progMat, "Uvp");
                    Stage4Log("R0WORLD matrix prog=%d loc(Uw)=%d loc(Uvp)=%d", (int)g_progMat, (int)lu, (int)lp);
                }
                Stage4Log("R0WORLD bisect vary=%d four=%d mat=%d", (int)g_progVary, (int)g_progFour, (int)g_progMat);
            }
        }
    }

    glViewport(0, 0, R0_W, R0_H);
    R0InitRT();

    {
        volatile unsigned long long acc = 0;
        const unsigned long long c0 = R0NowUs();
        for (int i = 0; i < 20000; ++i) acc += R0NowUs();
        const unsigned long long c1 = R0NowUs();
        Stage4Log("R0PERF clock 20000 reads in %llu us = %.3f us/read (acc=%llu)",
                  c1 - c0, (double)(c1 - c0) / 20000.0, acc);
    }
    if (g_capProbe && g_progOk)
    {

        glClearColor(0.0f, 1.0f, 0.0f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        CaptureTgaTo("ux0:data/swbf2/decomp_render_init0.tga", "init green clear");
        DrawTestQuad();
        CaptureTgaTo("ux0:data/swbf2/decomp_render_init.tga", "init green+quad");
    }
}

static void DrawTestQuad();

static void DrawTestQuad()
{
    static const float pos[3 * 3] = { -1.0f, -1.0f, 0.0f, 3.0f, -1.0f, 0.0f, -1.0f, 3.0f, 0.0f };
    if (!g_miniProg) return;
    R0GlForeign();
    glViewport(0, 0, R0_W, R0_H);
    glUseProgram(g_miniProg);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_BLEND);
    glEnableVertexAttribArray(0);
    UploadFloatVbo(g_miniVbo, pos, sizeof(pos));
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 0, (const void*)0);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    {
        GLint cur = -1, vp[4] = { 0, 0, 0, 0 };
        glGetIntegerv(GL_CURRENT_PROGRAM, &cur);
        glGetIntegerv(GL_VIEWPORT, vp);
        unsigned char px[4] = { 0, 0, 0, 0 };
        glFinish();
        glReadPixels(R0_W / 2, R0_H / 2, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, px);
        glReadPixels(R0_W / 2, R0_H / 2, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, px);
        Stage4Log("R0WORLD mini quad drawn err=0x%04x prog=%d(cur=%d) centre=%u,%u,%u,%u vp=%d,%d,%d,%d",
                  (unsigned)glGetError(), (int)g_miniProg, (int)cur, px[0], px[1], px[2], px[3],
                  (int)vp[0], (int)vp[1], (int)vp[2], (int)vp[3]);
    }
    return;
}

static void DrawTestQuadOld(GLuint prog, const char* tag)
{

    static GLuint vp = 0, vn = 0, vu = 0, vc = 0;
    static const float pos[3 * 3] = { -1.0f, -1.0f, 0.0f, 3.0f, -1.0f, 0.0f, -1.0f, 3.0f, 0.0f };
    static const float nrm[3 * 3] = { 0, 0, 1, 0, 0, 1, 0, 0, 1 };
    static const float uv[3 * 2] = { 0.0f, 0.0f, 2.0f, 0.0f, 0.0f, 2.0f };
    static const float col[3 * 4] = { 1, 0, 1, 1, 1, 0, 1, 1, 1, 0, 1, 1 };
    if (!prog) return;
    R0GlForeign();
    glViewport(0, 0, R0_W, R0_H);
    static const float id[16] = { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1 };
    glUseProgram(prog);
    if (prog == g_prog)
    {
        glUniformMatrix4fv(g_locs.uw, 1, GL_FALSE, id);
        glUniformMatrix4fv(g_locs.uvp, 1, GL_FALSE, id);

        glUniform1f(g_locs.uflat, 1.0f);
        glUniform1f(g_locs.uprelit, 1.0f);
        glUniform1f(g_locs.useTex, 0.0f);
        glUniform1f(g_locs.alphaTest, 0.0f);
        glUniform1f(g_locs.ufogOn, 0.0f);
    }
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_BLEND);
    glEnableVertexAttribArray(0);
    glEnableVertexAttribArray(1);
    glEnableVertexAttribArray(2);
    glEnableVertexAttribArray(3);
    UploadFloatVbo(vp, pos, sizeof(pos));
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 0, (const void*)0);
    UploadFloatVbo(vn, nrm, sizeof(nrm));
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 0, (const void*)0);
    UploadFloatVbo(vu, uv, sizeof(uv));
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 0, (const void*)0);
    UploadFloatVbo(vc, col, sizeof(col));
    glVertexAttribPointer(3, 4, GL_FLOAT, GL_FALSE, 0, (const void*)0);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    {
        GLint cur = -1, vp4[4] = { 0, 0, 0, 0 };
        glGetIntegerv(GL_CURRENT_PROGRAM, &cur);
        glGetIntegerv(GL_VIEWPORT, vp4);
        unsigned char px[4] = { 0, 0, 0, 0 };
        glFinish();
        glReadPixels(R0_W / 2, R0_H / 2, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, px);
        glReadPixels(R0_W / 2, R0_H / 2, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, px);
        Stage4Log("R0WORLD quad %s prog=%d(cur=%d) centre=%u,%u,%u,%u vp=%d,%d,%d,%d err=0x%04x",
                  tag, (int)prog, (int)cur, px[0], px[1], px[2], px[3],
                  (int)vp4[0], (int)vp4[1], (int)vp4[2], (int)vp4[3], (unsigned)glGetError());
    }
}

static GLuint g_copyProg = 0, g_copyVbo = 0;
static GLint g_copyLocRect = -1, g_copyLocTex = -1;
static const char* kCopyVertCg =
    "uniform float4 Urect;\n"
    "void main(float2 aPos : POSITION, out float4 oPos : POSITION, out float2 oUV : TEXCOORD0)\n"
    "{ oPos = float4(aPos * 2.0 - 1.0, 0.0, 1.0); oUV = Urect.xy + aPos * Urect.zw; }\n";
static const char* kCopyFragCg =
    "uniform sampler2D Utex;\n"
    "float4 main(float2 uv : TEXCOORD0) : COLOR { return tex2D(Utex, uv); }\n";

static R0Texture* R0SurfTexFind(IDirect3DSurface9* s)
{
    if (s && g_liveRTSurf.count(s)) return ((R0RTSurface*)s)->tex;
    return 0;
}
static IDirect3DSurface9* R0FrontTarget(void)
{
    if (g_frontRt && !g_rtVpOld) return new R0RTSurface(g_frontRt);
    return new R0BackbufferSurface;
}
static R0Texture* R0SurfTex(IDirect3DSurface9* s)
{
    R0Texture* t = R0SurfTexFind(s);
    if (t) t->EnsureRT();
    return t;
}

static void R0BindTarget(IDirect3DSurface9* pSurf) { R0BindTargetTex(R0SurfTexFind(pSurf)); }
static int g_depthLoss = 0;
extern "C" void R0SetDepthLoss(int v) { g_depthLoss = v; }

static int g_leftWorld = 0, g_storeHold = 0, g_storeCur = 0;
static unsigned g_drawsAtReturn = ~0u, g_storeFrames = 0, g_storeToggles = 0;
static void R0WorldLeave(void) { if (g_curFbo == g_worldFbo && g_worldFbo) g_leftWorld = 1; }
static void R0WorldReturn(void) { if (g_leftWorld && g_curFbo == g_worldFbo) g_drawsAtReturn = g_draws; }
static void R0StoreDepthFrame(void)
{
    if (!g_worldFbo) return;
    if (g_leftWorld && g_drawsAtReturn != ~0u && g_draws > g_drawsAtReturn) g_storeHold = 90;
    else if (g_storeHold > 0) --g_storeHold;
    g_leftWorld = 0; g_drawsAtReturn = ~0u;
    const int want = g_rtStoreDepth;
    if (want) ++g_storeFrames;
    if (want != g_storeCur)
    {
        vglFramebufferStoreDepth(g_worldFbo, want);
        g_storeCur = want;
        if (++g_storeToggles <= 20 || (g_storeToggles % 100) == 0)
            Stage4Log("R0RTSTORE world depth store %s (toggle %u, stored frames %u)", want ? "on" : "off", g_storeToggles, g_storeFrames);
    }
}
static void R0DepthLoss(void)
{
    if (!g_depthLoss || g_curFbo != g_worldFbo) return;
    GLboolean m; glGetBooleanv(GL_DEPTH_WRITEMASK, &m);
    const GLboolean s = glIsEnabled(GL_SCISSOR_TEST);
    glDisable(GL_SCISSOR_TEST); glDepthMask(GL_TRUE); glClear(GL_DEPTH_BUFFER_BIT); glDepthMask(m);
    if (s) glEnable(GL_SCISSOR_TEST);
}
static void R0BindTargetTex(R0Texture* t)
{
    if (t) t->EnsureRT();
    if (g_rtTime == 2 && g_rtT0 != 0.0)
    {
        glFinish(); const double n = Stage2NowMs();
        if (g_rtSegK < 24) g_rtSeg[g_rtSegK] += n - g_rtSegT;
        g_rtSegT = n; ++g_rtSegK;
        if (g_rtSegK < 24) g_rtSegKind[g_rtSegK] = t ? (t->w == R0_W ? 'F' : 'S') : 'W';
    }
    if (g_rtTime)
    {
        if (t && g_rtT0 == 0.0) { glFinish(); g_rtT0 = Stage2NowMs(); g_rtSegT = g_rtT0; g_rtSegK = 0; g_rtSegKind[0] = 'F'; }
        else if (!t && g_rtT0 != 0.0) { glFinish(); g_rtT1 = Stage2NowMs(); }
    }
    if (t) R0WorldLeave();
    g_curFbo = t ? t->fbo_ : (g_hudOnScreen ? 0 : g_worldFbo);
    g_sunFbo = t && t->sunTex_ ? t->fbo_ : 0;
    if (!t) R0WorldReturn();
    g_rtW = t ? (int)t->w : (g_hudOnScreen ? R0_W : g_wW);
    g_rtH = t ? (int)t->h : (g_hudOnScreen ? R0_H : g_wH);
    g_vpScale = t ? 1.0f : (g_hudOnScreen ? 1.0f : (float)g_wW / (float)R0_W);
    glBindFramebuffer(GL_FRAMEBUFFER, g_curFbo);
    glViewport(0, 0, g_rtW, g_rtH);
    if (!t) R0DepthLoss();
    if (g_rtClip > 0 && t)
    {
        const int cw = g_rtW / g_rtClip + 16, ch = g_rtH / g_rtClip + 16;
        glEnable(GL_SCISSOR_TEST);
        glScissor(0, g_rtH - ch, cw, ch);
    }
    else if (g_rtClip > 0) glDisable(GL_SCISSOR_TEST);
    ++g_rtBinds;
}

static void R0CopyQuadF(GLuint srcTex, int sw, int sh, const float* sf, GLuint dstFbo, int dw, int dh, const RECT* dr);
static void R0CopyQuad(GLuint srcTex, int sw, int sh, const RECT* sr, GLuint dstFbo, int dw, int dh, const RECT* dr)
{
    const float f[4] = { sr ? (float)sr->left : 0.0f, sr ? (float)sr->top : 0.0f, sr ? (float)sr->right : (float)sw, sr ? (float)sr->bottom : (float)sh };
    R0CopyQuadF(srcTex, sw, sh, f, dstFbo, dw, dh, dr);
}

static void R0CopyQuadF(GLuint srcTex, int sw, int sh, const float* sf, GLuint dstFbo, int dw, int dh, const RECT* dr)
{
    if (srcTex == g_worldTex) R0PendFlushForRead();
    if (!g_copyProg) return;
    R0GlForeign();
    const float l = sf[0], r = sf[2], tp = sf[1], bt = sf[3];
    GLint vp[4]; glGetIntegerv(GL_VIEWPORT, vp);
    const GLboolean dt = glIsEnabled(GL_DEPTH_TEST), bl = glIsEnabled(GL_BLEND), cf = glIsEnabled(GL_CULL_FACE),
                    st = glIsEnabled(GL_STENCIL_TEST), sc = glIsEnabled(GL_SCISSOR_TEST);
    GLboolean dm; glGetBooleanv(GL_DEPTH_WRITEMASK, &dm);
    glBindFramebuffer(GL_FRAMEBUFFER, dstFbo);
    if (dstFbo == g_worldFbo && g_wres < 100)
    {

        const float kx = (float)g_wW / (float)R0_W, ky = (float)g_wH / (float)R0_H;
        if (dr) glViewport((int)(dr->left * kx + 0.5f), g_wH - (int)(dr->bottom * ky + 0.5f),
                           (int)((dr->right - dr->left) * kx + 0.5f), (int)((dr->bottom - dr->top) * ky + 0.5f));
        else glViewport(0, 0, g_wW, g_wH);
    }
    else if (dr) glViewport(dr->left, dh - dr->bottom, dr->right - dr->left, dr->bottom - dr->top);
    else glViewport(0, 0, dw, dh);
    glDisable(GL_DEPTH_TEST); glDisable(GL_BLEND); glDisable(GL_CULL_FACE); glDisable(GL_STENCIL_TEST);
    if (sc) glDisable(GL_SCISSOR_TEST);
    glDepthMask(GL_FALSE); glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glUseProgram(g_copyProg);

    glUniform4f(g_copyLocRect, l / sw, 1.0f - bt / sh, (r - l) / sw, (bt - tp) / sh);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, srcTex);
    glUniform1i(g_copyLocTex, 0);
    static const float q[12] = { 0, 0, 1, 0, 1, 1, 0, 0, 1, 1, 0, 1 };
    UploadFloatVbo(g_copyVbo, q, sizeof(q));
    for (int a = 1; a < 16; ++a) glDisableVertexAttribArray(a);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 8, (const void*)0);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    glBindFramebuffer(GL_FRAMEBUFFER, g_curFbo);
    if (g_curFbo == g_worldFbo && dstFbo != g_worldFbo) { R0DepthLoss(); g_leftWorld = 1; g_drawsAtReturn = g_draws; }
    glViewport(vp[0], vp[1], vp[2], vp[3]);
    if (dt) glEnable(GL_DEPTH_TEST);
    if (bl) glEnable(GL_BLEND);
    if (cf) glEnable(GL_CULL_FACE);
    if (st) glEnable(GL_STENCIL_TEST);
    if (sc) glEnable(GL_SCISSOR_TEST);
    glDepthMask(dm);
}

static GLuint g_skyTex = 0;
static GLuint g_skyFbo = 0; static int g_skySized = 0;
static int g_rgnW = 0, g_rgnH = 0, g_rgnHint = 0;
static unsigned g_rgnN[2], g_rgnFail = 0;

int g_r0SkySizeOld = 0;
static void R0InitCopyProg();

static GLuint g_farFbo = 0, g_farTex = 0, g_farRb = 0;
static int g_farReady = 0, g_farW = 0, g_farH = 0;
static unsigned g_farComposites = 0;
extern "C" int R0FarHalfOn(void) { return g_farHalf && g_rtOn; }
static void R0FarHalfHook(unsigned v)
{
    if (v == 4)
    {
        if (!g_farFbo)
        {
            R0InitCopyProg();
            glGenTextures(1, &g_farTex);
            glBindTexture(GL_TEXTURE_2D, g_farTex);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, R0_W / 2, R0_H / 2, 0, GL_RGBA, GL_UNSIGNED_BYTE, 0);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glGenRenderbuffers(1, &g_farRb);
            glBindRenderbuffer(GL_RENDERBUFFER, g_farRb);
            glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, R0_W / 2, R0_H / 2);
            glGenFramebuffers(1, &g_farFbo);
            glBindFramebuffer(GL_FRAMEBUFFER, g_farFbo);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, g_farTex, 0);
            glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, g_farRb);
            Stage4Log("R0FARHALF target %dx%d fbo=%u tex=%u status=0x%x", R0_W / 2, R0_H / 2, (unsigned)g_farFbo, (unsigned)g_farTex,
                      (unsigned)glCheckFramebufferStatus(GL_FRAMEBUFFER));
        }
        R0GlForeign();
        g_farW = g_wW / 2; g_farH = g_wH / 2;
        g_curFbo = g_farFbo; g_rtW = g_farW; g_rtH = g_farH; g_vpScale = (float)g_farW / (float)R0_W;
        glBindFramebuffer(GL_FRAMEBUFFER, g_farFbo);
        glViewport(0, 0, g_farW, g_farH);
        const GLboolean sc = glIsEnabled(GL_SCISSOR_TEST);
        if (sc) glDisable(GL_SCISSOR_TEST);
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE); glDepthMask(GL_TRUE); glStencilMask(0xFF);
        glClearColor(g_pendCol[0], g_pendCol[1], g_pendCol[2], g_pendCol[3]); glClearDepthf(1.0f); glClearStencil(0);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
        if (sc) glEnable(GL_SCISSOR_TEST);
        R0GlForeign();
        return;
    }
    if (v == 5)
    {
        R0GlForeign();
        g_farReady = 1;
        g_curFbo = g_worldFbo; g_rtW = g_wW; g_rtH = g_wH; g_vpScale = (float)g_wW / (float)R0_W;
        glBindFramebuffer(GL_FRAMEBUFFER, g_worldFbo);
        glViewport(0, 0, g_wW, g_wH);
        return;
    }
    if (!g_farReady || !g_copyProg) return;
    g_farReady = 0; ++g_farComposites;
    R0GlForeign();
    GLint vp[4]; glGetIntegerv(GL_VIEWPORT, vp);
    const GLboolean st = glIsEnabled(GL_STENCIL_TEST), sc = glIsEnabled(GL_SCISSOR_TEST);
    if (st) glDisable(GL_STENCIL_TEST);
    if (sc) glDisable(GL_SCISSOR_TEST);
    glViewport(0, 0, g_wW, g_wH);
    glDisable(GL_CULL_FACE); glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LEQUAL); glDepthMask(GL_FALSE); glDepthRangef(1.0f, 1.0f);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glUseProgram(g_copyProg);

    glUniform4f(g_copyLocRect, 0.25f / (float)(R0_W / 2), 0.25f / (float)(R0_H / 2),
                ((float)g_farW - 0.5f) / (float)(R0_W / 2), ((float)g_farH - 0.5f) / (float)(R0_H / 2));
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, g_farTex);
    glUniform1i(g_copyLocTex, 0);
    static const float q[12] = { 0, 0, 1, 0, 1, 1, 0, 0, 1, 1, 0, 1 };
    UploadFloatVbo(g_copyVbo, q, sizeof(q));
    for (int a = 1; a < 16; ++a) glDisableVertexAttribArray(a);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 8, (const void*)0);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    if (g_vpZn >= 0.0f) glDepthRangef(g_vpZn, g_vpZf); else glDepthRangef(0.0f, 1.0f);
    glViewport(vp[0], vp[1], vp[2], vp[3]);
    if (st) glEnable(GL_STENCIL_TEST);
    if (sc) glEnable(GL_SCISSOR_TEST);
    R0GlForeign();
    if ((g_farComposites % 600) == 1) Stage4Log("R0FARHALF composite n=%u region %dx%d", g_farComposites, g_farW, g_farH);
}
static int g_skyRb = 0;
static int g_skyDbg = 0; extern "C" void R0SetSkyDbg(int v) { g_skyDbg = v; } extern "C" int R0SkyDbg(void) { return g_skyDbg; }
extern "C" void R0SetSkyRb(int v) { g_skyRb = v; }
static void R0InitCopyProg();
static void R0SkyFadeHook(unsigned v)
{
    if (!g_glInit) return;
    if (v == 4 || v == 5 || v == 6) { R0FarHalfHook(v); return; }
    if (v == 2)
    {
        if (!g_skyFbo)
        {
            R0InitCopyProg();
            glGenTextures(1, &g_skyTex);
            glBindTexture(GL_TEXTURE_2D, g_skyTex);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, R0_W, R0_H, 0, GL_RGBA, GL_UNSIGNED_BYTE, 0);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glGenFramebuffers(1, &g_skyFbo);
            glBindFramebuffer(GL_FRAMEBUFFER, g_skyFbo);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, g_skyTex, 0);
            Stage4Log("R0SKYFADE target fbo=%u tex=%u status=0x%x prog=%u", (unsigned)g_skyFbo, (unsigned)g_skyTex,
                      (unsigned)glCheckFramebufferStatus(GL_FRAMEBUFFER), (unsigned)g_copyProg);
        }
        R0GlForeign();
        g_skyPass = 1;
        g_curFbo = g_skyRb ? g_worldFbo : g_skyFbo; g_skySized = !g_skyRb && !g_r0SkySizeOld;
        g_rtW = g_skySized ? g_wW : R0_W; g_rtH = g_skySized ? g_wH : R0_H; g_vpScale = (float)g_rtW / (float)R0_W;
        glBindFramebuffer(GL_FRAMEBUFFER, g_curFbo);
        glViewport(0, 0, g_rtW, g_rtH);
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        glClearColor((g_skyDbg & 128) ? 1.0f : 0.0f, 0.0f, (g_skyDbg & 128) ? 1.0f : 0.0f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        return;
    }
    R0GlForeign();
    if (v == 3)
    {
        g_skyPass = 0; g_skyReady = 1;
        if (g_skyRb && !(g_skyDbg & 1))
        {
            static unsigned char* s_b = (unsigned char*)malloc(R0_W * R0_H * 4);
            glFinish();
            glReadPixels(0, 0, R0_W, R0_H, GL_RGBA, GL_UNSIGNED_BYTE, s_b);
            glReadPixels(0, 0, R0_W, R0_H, GL_RGBA, GL_UNSIGNED_BYTE, s_b);
            glBindTexture(GL_TEXTURE_2D, g_skyTex);
            glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, R0_W, R0_H, GL_RGBA, GL_UNSIGNED_BYTE, s_b);
        }
        if (g_skyDbg & 32)
        {
            static unsigned char* s_w = (unsigned char*)memset(malloc(R0_W * R0_H * 4), 0xFF, R0_W * R0_H * 4);
            static GLuint s_wt = 0;
            if (!s_wt)
            {
                glGenTextures(1, &s_wt); glBindTexture(GL_TEXTURE_2D, s_wt);
                glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, R0_W, R0_H, 0, GL_RGBA, GL_UNSIGNED_BYTE, s_w);
                g_skyTex = s_wt;
            }
        }
        g_curFbo = g_worldFbo; g_rtW = g_wW; g_rtH = g_wH; g_vpScale = (float)g_wW / (float)R0_W;
        glBindFramebuffer(GL_FRAMEBUFFER, g_worldFbo);
        glViewport(0, 0, g_wW, g_wH);
        return;
    }
    if (!g_skyReady || !g_copyProg) return;
    g_skyReady = 0;
    if (g_skyDbg & 2) return;
    float z; memcpy(&z, &v, 4);
    const GLboolean st = glIsEnabled(GL_STENCIL_TEST), sc = glIsEnabled(GL_SCISSOR_TEST);
    if (st) glDisable(GL_STENCIL_TEST);
    if (sc) glDisable(GL_SCISSOR_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LEQUAL); glDepthMask(GL_FALSE); if (!(g_skyDbg & 16)) glDepthRangef(z, z);
    glEnable(GL_BLEND); glBlendEquation(GL_FUNC_ADD); if (g_skyDbg & 32) glBlendFunc(GL_DST_ALPHA, GL_ZERO); else glBlendFunc(GL_ONE_MINUS_DST_ALPHA, GL_DST_ALPHA);
    if (g_skyDbg & 512) glDisable(GL_BLEND); if (g_skyDbg & 1024) glDepthFunc(GL_ALWAYS);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, (g_skyDbg & 8) ? GL_TRUE : GL_FALSE);
    glUseProgram(g_copyProg);
    glUniform4f(g_copyLocRect, 0.0f, 0.0f, g_skySized ? (float)g_wW / (float)R0_W : 1.0f, g_skySized ? (float)g_wH / (float)R0_H : 1.0f);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, g_skyTex);
    glUniform1i(g_copyLocTex, 0);
    static const float q[12] = { 0, 0, 1, 0, 1, 1, 0, 0, 1, 1, 0, 1 };
    UploadFloatVbo(g_copyVbo, q, sizeof(q));
    for (int a = 1; a < 16; ++a) glDisableVertexAttribArray(a);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 8, (const void*)0);
    if (!(g_skyDbg & 4)) glDrawArrays(GL_TRIANGLES, 0, 6);
    glDepthRangef(0.0f, 1.0f);
    if (st) glEnable(GL_STENCIL_TEST);
    if (sc) glEnable(GL_SCISSOR_TEST);
    R0GlForeign();
}

static void R0Stretch(IDirect3DSurface9* pSrc, const RECT* sr, IDirect3DSurface9* pDst, const RECT* dr)
{
    R0StretchTex(R0SurfTexFind(pSrc), sr, R0SurfTexFind(pDst), dr);
}
static void R0StretchTex(R0Texture* s, const RECT* sr, R0Texture* d, const RECT* dr)
{
    if (s) s->EnsureRT();
    if (d) d->EnsureRT();
    const GLuint st = s ? s->glid_ : g_worldTex, df = d ? d->fbo_ : g_worldFbo;
    if (st == (d ? d->glid_ : g_worldTex)) return;
    RECT fl;
    if (g_flareLog && !s && sr && dr && d && (d->w == 64 || d->w == 128) && (g_frame % g_r0FlareLogEvery) == 0)
        Stage4Log("FLAREOCC rect f=%u src=%ld,%ld-%ld,%ld dst=%ld,%ld", g_frame, (long)sr->left, (long)sr->top, (long)sr->right, (long)sr->bottom, (long)dr->left, (long)dr->top);
    if (g_stretchFlip && !s && sr)
    { fl = *sr; fl.top = R0_H - sr->bottom; fl.bottom = R0_H - sr->top; sr = &fl; }
    if (!s && (g_wW < R0_W || g_wH < R0_H) && sr && !g_r0HaloOld && !(sr->left <= 0 && sr->top <= 0 && sr->right >= R0_W && sr->bottom >= R0_H))
    {

        const float k = (float)g_wW / (float)R0_W;
        const float kx = (float)(int)(R0_W * k + 0.5f) / (float)R0_W, ky = (float)(int)(R0_H * k + 0.5f) / (float)R0_H;
        const float f[4] = { sr->left * kx, (float)(R0_H - g_wH) + sr->top * ky, sr->right * kx, (float)(R0_H - g_wH) + sr->bottom * ky };
        R0CopyQuadF(st, R0_W, R0_H, f, df, d ? (int)d->w : R0_W, d ? (int)d->h : R0_H, dr);
    }
    else if (!s && (g_wW < R0_W || g_wH < R0_H))
    {

        const float kx = (float)g_wW / (float)R0_W, ky = (float)g_wH / (float)R0_H;
        RECT m;
        if (sr) { m.left = (LONG)(sr->left * kx); m.right = (LONG)(sr->right * kx);
                  m.top = (LONG)(R0_H - g_wH + sr->top * ky); m.bottom = (LONG)(R0_H - g_wH + sr->bottom * ky); }
        else { m.left = 0; m.right = g_wW; m.top = R0_H - g_wH; m.bottom = R0_H; }
        R0CopyQuad(st, R0_W, R0_H, &m, df, d ? (int)d->w : R0_W, d ? (int)d->h : R0_H, dr);
    }
    else
    R0CopyQuad(st, s ? (int)s->w : R0_W, s ? (int)s->h : R0_H, sr, df, d ? (int)d->w : R0_W, d ? (int)d->h : R0_H, dr);
    ++g_rtStretches;
    if (g_stretchLog && (g_frame % 300) == 0)
    {
        unsigned char c0[4] = { 9, 9, 9, 9 }, w0[4] = { 9, 9, 9, 9 };
        int dx = d ? (int)d->w / 2 : R0_W / 2, dy = d ? (int)d->h / 2 : R0_H / 2;
        if (dr) { dx = (int)(dr->left + dr->right) / 2; dy = (int)(dr->top + dr->bottom) / 2; }
        glFinish();
        glBindFramebuffer(GL_FRAMEBUFFER, df);
        glReadPixels(dx, dy, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, c0); glReadPixels(dx, dy, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, c0);
        glBindFramebuffer(GL_FRAMEBUFFER, g_worldFbo);
        glReadPixels(g_wW / 2, g_wH / 2, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, w0); glReadPixels(g_wW / 2, g_wH / 2, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, w0);
        glBindFramebuffer(GL_FRAMEBUFFER, g_curFbo);
        Stage4Log("R0STRETCH f=%u src=%p(%dx%d) sr=%ld,%ld-%ld,%ld dst=%p(%dx%d) dr=%ld,%ld-%ld,%ld dpix(%d,%d)=%u,%u,%u,%u worldmid=%u,%u,%u,%u",
                  g_frame, (void*)s, s ? (int)s->w : -1, s ? (int)s->h : -1, sr ? (long)sr->left : -1L, sr ? (long)sr->top : -1L, sr ? (long)sr->right : -1L, sr ? (long)sr->bottom : -1L,
                  (void*)d, d ? (int)d->w : -1, d ? (int)d->h : -1, dr ? (long)dr->left : -1L, dr ? (long)dr->top : -1L, dr ? (long)dr->right : -1L, dr ? (long)dr->bottom : -1L,
                  dx, dy, c0[0], c0[1], c0[2], c0[3], w0[0], w0[1], w0[2], w0[3]);
    }
    if (g_flareLog && !s && sr && dr && d && (d->w == 64 || d->w == 128) && (g_frame % g_r0FlareLogEvery) == 0)
    {
        unsigned char w0[4] = { 9, 9, 9, 9 }, w1[4] = { 9, 9, 9, 9 }, c0[4] = { 9, 9, 9, 9 };
        const int cx = (int)(sr->left + sr->right) / 2, cy = (int)(sr->top + sr->bottom) / 2;
        glBindFramebuffer(GL_FRAMEBUFFER, g_worldFbo); glFinish();
        glReadPixels(cx, R0_H - 1 - cy, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, w0); glReadPixels(cx, R0_H - 1 - cy, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, w0);
        glReadPixels(cx, cy, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, w1); glReadPixels(cx, cy, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, w1);
        glBindFramebuffer(GL_FRAMEBUFFER, d->fbo_);
        const int dx = (int)(dr->left + dr->right) / 2, dy = (int)(dr->top + dr->bottom) / 2;
        glReadPixels(dx, (int)d->h - 1 - dy, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, c0); glReadPixels(dx, (int)d->h - 1 - dy, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, c0);
        glBindFramebuffer(GL_FRAMEBUFFER, g_curFbo);
        Stage4Log("FLAREOCC copyprobe f=%u c=%d,%d world(flip)=%u,%u,%u,%u world(direct)=%u,%u,%u,%u copied=%u,%u,%u,%u wtex=%u st=%u df=%u dfbo=%u", g_frame, cx, cy,
                  w0[0], w0[1], w0[2], w0[3], w1[0], w1[1], w1[2], w1[3], c0[0], c0[1], c0[2], c0[3], (unsigned)g_worldTex, (unsigned)st, (unsigned)df, (unsigned)d->fbo_);
    }
}

int g_r0SceneOld = 0;
static int g_fcPend = 0; static unsigned g_fcFlags = 0, g_fcCol = 0; static float g_fcZ = 1.0f;
static unsigned g_sfN[3];
static void R0FlareClrNow(void);
extern "C" void R0SunTexNote(void* t) { if (t) ((R0Texture*)t)->sunTex_ = true; }
extern "C" void R0SetFlareLog(int on) { g_flareLog = on; g_flareLogPosT = on; }
static int g_flareOcc = 1;
extern "C" void R0SetFlareOcc(int on) { g_flareOcc = on; }

static int g_flareBatch = 1;
extern "C" void R0SetFlareBatch(int on) { g_flareBatch = on; }
static unsigned g_flareBatched = 0;

int g_r0FlareOne = 0;
static GLuint g_flareOneProg = 0; static GLint g_flareOneRect = -1, g_flareOneTex = -1, g_flareOneStep = -1;
static GLuint g_flareOneMid = 0, g_flareOneFbo = 0;
static bool R0FlareOneInit()
{
    static int s_state = 0;
    if (s_state) return s_state > 0;
    s_state = -1;
    static char src[8192]; int o = snprintf(src, sizeof(src), "uniform sampler2D Utex; uniform float2 Ustep;\nfloat4 main(float2 uv : TEXCOORD0) : COLOR\n{ float4 s = 0;\n");
    for (int y = -3; y <= 3; y += 2)
        for (int x = -3; x <= 3; x += 2)
            o += snprintf(src + o, sizeof(src) - o, "s += tex2D(Utex, uv + Ustep * float2(%d.0, %d.0));\n", x, y);
    snprintf(src + o, sizeof(src) - o, "return s * 0.0625; }\n");
    GLuint v = glCreateShader(GL_CG_VERTEX_SHADER_EXT), f = glCreateShader(GL_CG_FRAGMENT_SHADER_EXT);
    if (CompileCg(v, kCopyVertCg, "flare1-v") && CompileCg(f, src, "flare1-f"))
    {
        g_flareOneProg = glCreateProgram();
        glAttachShader(g_flareOneProg, v); glAttachShader(g_flareOneProg, f);
        glBindAttribLocation(g_flareOneProg, 0, "aPos");
        glLinkProgram(g_flareOneProg);
        g_flareOneRect = glGetUniformLocation(g_flareOneProg, "Urect");
        g_flareOneTex = glGetUniformLocation(g_flareOneProg, "Utex");
        g_flareOneStep = glGetUniformLocation(g_flareOneProg, "Ustep");
        if (g_flareOneRect >= 0 && g_flareOneTex >= 0 && g_flareOneStep >= 0) s_state = 1;
    }
    Stage4Log("R0FLAREONE program %s", s_state > 0 ? "ok" : "FAILED, the chain is used");
    return s_state > 0;
}
static inline void R0FlareIntNote(GLuint fbo)
{
    if (!fbo || fbo == g_flareIntFbo[0] || fbo == g_flareIntFbo[1]) return;
    g_flareIntFbo[1] = g_flareIntFbo[0]; g_flareIntFbo[0] = fbo;
}

struct R0HaloRec { unsigned frame; int slot, group, rays, col; float x, y, z, vz, size, hit; int l, t, r, b; const void* dst; };
static R0HaloRec g_haloRing[2048]; static volatile unsigned g_haloHead = 0; static unsigned g_haloTail = 0;
int g_r0HaloProbe = 0;
extern "C" void R0HaloPush(const void* dst, int slot, int group, int rays, int col, const float* wp, float vz, float size, float hit, const long* rc)
{
    R0HaloRec& q = g_haloRing[g_haloHead & 2047];
    q.frame = g_frame; q.slot = slot; q.group = group; q.rays = rays; q.col = col; q.x = wp[0]; q.y = wp[1]; q.z = wp[2]; q.vz = vz; q.size = size; q.hit = hit;
    q.l = (int)rc[0]; q.t = (int)rc[1]; q.r = (int)rc[2]; q.b = (int)rc[3]; q.dst = dst;
    __sync_synchronize(); ++g_haloHead;
}
static void R0HaloMeasured(R0Texture* d, int outX, int outY, int path, bool first = true)
{
    if (!g_r0HaloProbe || g_haloTail == g_haloHead) return;
    const R0HaloRec& q = g_haloRing[g_haloTail & 2047];
    if (q.dst != (const void*)d) return;
    ++g_haloTail;
    if (q.rays < 0) return;

    unsigned char px[4] = { 9, 9, 9, 9 }, un[4] = { 9, 9, 9, 9 };
    glBindFramebuffer(GL_FRAMEBUFFER, d->fbo_); if (first) glFinish();
    glReadPixels(outX, outY, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, px); glReadPixels(outX, outY, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, px);
    glReadPixels(outX, (int)d->h - outY - 1, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, un);
    glBindFramebuffer(GL_FRAMEBUFFER, g_curFbo);
    const bool bad = q.rays == 0 && px[3] >= 6;
    Stage4Log("R0HALO%s f=%u/%u slot=%d,%d/%d,%d a=%u rays=%d col=%08x pos=%.2f,%.2f,%.2f vz=%.2f size=%.3f src=%d,%d-%d,%d w=%dx%d path=%d unmeasured=%d wide=%u hit=%.2f", bad ? "BAD" : "", q.frame, g_frame, q.slot, q.group, outX, outY,
              px[3], q.rays, (unsigned)q.col, q.x, q.y, q.z, q.vz, q.size, q.l, q.t, q.r, q.b, g_wW, g_wH, path, un[3], g_haloWide, q.hit);
}
static bool R0FlareSampleBatch(const unsigned* const* cmd, int n)
{
    if (!g_flareBatch || !g_flareOcc || !g_glInit || !g_rtOn || n < (g_r0FlareOne ? 1 : 2)) return false;
    R0Texture* s = (R0Texture*)cmd[0][0];
    if (!s || !g_liveTex.count((const void*)s)) return false;
    const int sw = (int)s->w, sh = (int)s->h;
    if (sw < 16 || sh < 16 || (sw & 15) || (sh & 15) || sw > 256 || sh > 256) return false;
    for (int k = 0; k < n; ++k)
    {
        const int inX = (int)(cmd[k][4] & 0xFFFFu), inY = (int)(cmd[k][4] >> 16);
        R0Texture* d = (R0Texture*)cmd[k][1];
        if ((R0Texture*)cmd[k][0] != s || (inX & 15) || (inY & 15) || inX + 16 > sw || inY + 16 > sh) return false;
        if (!d || !g_liveTex.count((const void*)d)) return false;
    }
    const bool one = g_r0FlareOne && R0FlareOneInit();
    static GLuint tex[4] = { 0, 0, 0, 0 }, fbo[4] = { 0, 0, 0, 0 };
    static int tw = 0, th = 0;
    static int ow = 0, oh = 0;
    if (one && (ow != sw || oh != sh))
    {
        if (!g_flareOneMid) { glGenTextures(1, &g_flareOneMid); glGenFramebuffers(1, &g_flareOneFbo); }
        glBindTexture(GL_TEXTURE_2D, g_flareOneMid);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, sw >> 3, sh >> 3, 0, GL_RGBA, GL_UNSIGNED_BYTE, 0);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glBindFramebuffer(GL_FRAMEBUFFER, g_flareOneFbo);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, g_flareOneMid, 0);
        ow = sw; oh = sh;
        glBindFramebuffer(GL_FRAMEBUFFER, g_curFbo);
        R0GlForeign();
    }
    if (!one && (tw != sw || th != sh))
    {
        R0InitCopyProg();
        for (int i = 0; i < 4; ++i)
        {
            if (!tex[i]) { glGenTextures(1, &tex[i]); glGenFramebuffers(1, &fbo[i]); }
            glBindTexture(GL_TEXTURE_2D, tex[i]);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, sw >> (i + 1), sh >> (i + 1), 0, GL_RGBA, GL_UNSIGNED_BYTE, 0);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glBindFramebuffer(GL_FRAMEBUFFER, fbo[i]);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex[i], 0);
        }
        tw = sw; th = sh;
        glBindFramebuffer(GL_FRAMEBUFFER, g_curFbo);
        R0GlForeign();
    }
    s->EnsureRT();
    glBindTexture(GL_TEXTURE_2D, s->glid_);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    R0GlForeign();
    if (!one) R0CopyQuad(s->glid_, sw, sh, 0, fbo[0], sw >> 1, sh >> 1, 0);
    const int steps = g_r0SceneOld ? 4 : 3; if (!one && steps == 3) ++g_sfN[2];
    for (int i = 1; i < steps && !one; ++i) R0CopyQuad(tex[i - 1], sw >> i, sh >> i, 0, fbo[i], sw >> (i + 1), sh >> (i + 1), 0);
    R0FlareClrNow();
    R0GlForeign();
    GLint vp[4]; glGetIntegerv(GL_VIEWPORT, vp);
    const GLboolean sc = glIsEnabled(GL_SCISSOR_TEST);
    glDisable(GL_DEPTH_TEST); glDisable(GL_BLEND); glDisable(GL_CULL_FACE); glDisable(GL_STENCIL_TEST);
    if (sc) glDisable(GL_SCISSOR_TEST);
    glDepthMask(GL_FALSE); glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glUseProgram(g_copyProg);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, one ? g_flareOneMid : tex[steps - 1]);
    glUniform1i(g_copyLocTex, 0);
    for (int a = 1; a < 16; ++a) glDisableVertexAttribArray(a);
    glEnableVertexAttribArray(0);
    static GLuint vbo = 0;
    R0Texture* bound = 0;
    if (one)
    {
        glUseProgram(g_flareOneProg);
        glUniform4f(g_flareOneRect, 0.0f, 0.0f, 1.0f, 1.0f);
        glUniform2f(g_flareOneStep, 1.0f / (float)sw, 1.0f / (float)sh);
        glUniform1i(g_flareOneTex, 0);
        glBindTexture(GL_TEXTURE_2D, s->glid_);
        glBindFramebuffer(GL_FRAMEBUFFER, g_flareOneFbo);
        glViewport(0, 0, sw >> 3, sh >> 3);
        static const float q1[12] = { 0, 0, 1, 0, 1, 1, 0, 0, 1, 1, 0, 1 };
        UploadFloatVbo(vbo, q1, sizeof(q1));
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 8, (const void*)0);
        glDrawArrays(GL_TRIANGLES, 0, 6);
        glUseProgram(g_copyProg);
        glBindTexture(GL_TEXTURE_2D, g_flareOneMid);
    }
    for (int k = 0; k < n; ++k)
    {
        R0Texture* d = (R0Texture*)cmd[k][1];
        const int outX = (int)cmd[k][2], outY = (int)cmd[k][3];
        const int inX = (int)(cmd[k][4] & 0xFFFFu), inY = (int)(cmd[k][4] >> 16);
        if (d != bound)
        {
            d->EnsureRT(); R0FlareIntNote(d->fbo_);
            glBindFramebuffer(GL_FRAMEBUFFER, d->fbo_);
            glViewport(0, 0, (int)d->w, (int)d->h);
            bound = d;
        }

        glUniform4f(g_copyLocRect, (inX + 8) / (float)sw, 1.0f - (inY + 8) / (float)sh, 0.0f, 0.0f);
        const float dw = (float)d->w, dh = (float)d->h;
        const float x0 = outX / dw, x1 = (outX + 1) / dw;
        const float y0 = ((float)d->h - 1 - outY) / dh, y1 = ((float)d->h - outY) / dh;
        const float q[12] = { x0, y0, x1, y0, x1, y1, x0, y0, x1, y1, x0, y1 };
        UploadFloatVbo(vbo, q, sizeof(q));
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 8, (const void*)0);
        glDrawArrays(GL_TRIANGLES, 0, 6);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, g_curFbo);
    glViewport(vp[0], vp[1], vp[2], vp[3]);
    if (sc) glEnable(GL_SCISSOR_TEST);
    glDepthMask(GL_TRUE);
    R0GlForeign();
    g_flareBatched += n;
    if (g_r0HaloProbe) for (int k = 0; k < n; ++k) R0HaloMeasured((R0Texture*)cmd[k][1], (int)cmd[k][2], (int)cmd[k][3], one ? 3 : 2, k == 0);
    return true;
}
extern "C" void R0FlareSample(void* src, void* dst, int outX, int outY, int inX, int inY)
{
    if (R0MtRec()) { unsigned* a = R0MtPut(MT_FLARE, 5); a[0] = (unsigned)src; a[1] = (unsigned)dst; a[2] = (unsigned)outX; a[3] = (unsigned)outY; a[4] = ((unsigned)inX & 0xFFFFu) | ((unsigned)inY << 16); return; }
    if (!g_flareOcc || !g_glInit || !g_rtOn) return;
    static unsigned s_n = 0, s_bad = 0;
    R0Texture* s = (R0Texture*)src;
    R0Texture* d = (R0Texture*)dst;
    if (!s || !d || !g_liveTex.count((const void*)s) || !g_liveTex.count((const void*)d))
    {
        if ((s_bad++ % 300) == 0) Stage4Log("FLAREOCC unknown texture src=%p(%d) dst=%p(%d)", src, src ? (int)g_liveTex.count(src) : -1, dst, dst ? (int)g_liveTex.count(dst) : -1);
        return;
    }

    static GLuint tex[3] = { 0, 0, 0 }, fbo[3] = { 0, 0, 0 };
    if (!tex[0])
    {
        R0InitCopyProg();
        for (int i = 0; i < 3; ++i)
        {
            const int n = 8 >> i;
            glGenTextures(1, &tex[i]);
            glBindTexture(GL_TEXTURE_2D, tex[i]);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, n, n, 0, GL_RGBA, GL_UNSIGNED_BYTE, 0);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glGenFramebuffers(1, &fbo[i]);
            glBindFramebuffer(GL_FRAMEBUFFER, fbo[i]);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex[i], 0);
        }
        glBindFramebuffer(GL_FRAMEBUFFER, g_curFbo);
        R0GlForeign();
    }
    s->EnsureRT();
    d->EnsureRT(); R0FlareIntNote(d->fbo_);
    glBindTexture(GL_TEXTURE_2D, s->glid_);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    R0GlForeign();

    const RECT blk = { inX, inY, inX + 16, inY + 16 };
    R0CopyQuad(s->glid_, (int)s->w, (int)s->h, &blk, fbo[0], 8, 8, 0);
    R0CopyQuad(tex[0], 8, 8, 0, fbo[1], 4, 4, 0);
    R0CopyQuad(tex[1], 4, 4, 0, fbo[2], 2, 2, 0);
    R0FlareClrNow();

    {
        R0GlForeign();
        GLint vp[4]; glGetIntegerv(GL_VIEWPORT, vp);
        const GLboolean sc = glIsEnabled(GL_SCISSOR_TEST);
        glBindFramebuffer(GL_FRAMEBUFFER, d->fbo_);
        glViewport(0, 0, (int)d->w, (int)d->h);
        glDisable(GL_DEPTH_TEST); glDisable(GL_BLEND); glDisable(GL_CULL_FACE); glDisable(GL_STENCIL_TEST);
        if (sc) glDisable(GL_SCISSOR_TEST);
        glDepthMask(GL_FALSE); glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        glUseProgram(g_copyProg);
        glUniform4f(g_copyLocRect, 0.5f, 0.5f, 0.0f, 0.0f);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, tex[2]);
        glUniform1i(g_copyLocTex, 0);
        const float dw = (float)d->w, dh = (float)d->h;
        const float x0 = outX / dw, x1 = (outX + 1) / dw;
        const float y0 = ((float)d->h - 1 - outY) / dh, y1 = ((float)d->h - outY) / dh;
        const float q[12] = { x0, y0, x1, y0, x1, y1, x0, y0, x1, y1, x0, y1 };
        static GLuint vbo = 0;
        UploadFloatVbo(vbo, q, sizeof(q));
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        for (int a = 1; a < 16; ++a) glDisableVertexAttribArray(a);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 8, (const void*)0);
        glDrawArrays(GL_TRIANGLES, 0, 6);
        glBindFramebuffer(GL_FRAMEBUFFER, g_curFbo);
        glViewport(vp[0], vp[1], vp[2], vp[3]);
        if (sc) glEnable(GL_SCISSOR_TEST);
        glDepthMask(GL_TRUE);
        R0GlForeign();
    }
    R0HaloMeasured(d, outX, outY, 1);
    if (g_flareLog && (g_frame % g_r0FlareLogEvery) == 0)
    {
        unsigned char px[4] = { 0, 0, 0, 0 };
        glBindFramebuffer(GL_FRAMEBUFFER, g_worldFbo);
        glFinish();
        glBindFramebuffer(GL_FRAMEBUFFER, d->fbo_);
        glReadPixels(outX, (int)d->h - outY - 1, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, px);
        glReadPixels(outX, (int)d->h - outY - 1, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, px);
        unsigned char pf[4] = { 9, 9, 9, 9 };
        glReadPixels(outX, outY, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pf);
        glReadPixels(outX, outY, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pf);
        Stage4Log("FLAREOCC flipped-row a=%u rgb=%u,%u,%u", pf[3], pf[0], pf[1], pf[2]);
        glBindFramebuffer(GL_FRAMEBUFFER, g_curFbo);
        unsigned char t8[4] = { 9, 9, 9, 9 }, t2[4] = { 9, 9, 9, 9 };
        glBindFramebuffer(GL_FRAMEBUFFER, fbo[0]); glReadPixels(3, 3, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, t8); glReadPixels(3, 3, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, t8);
        glBindFramebuffer(GL_FRAMEBUFFER, fbo[2]); glReadPixels(0, 0, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, t2); glReadPixels(0, 0, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, t2);
        Stage4Log("FLAREOCC chain t8=%u,%u,%u,%u t2=%u,%u,%u,%u", t8[0], t8[1], t8[2], t8[3], t2[0], t2[1], t2[2], t2[3]);
        unsigned char sp[4][4];
        glBindFramebuffer(GL_FRAMEBUFFER, s->fbo_);
        for (int k = 0; k < 4; ++k)
        {
            const int x = inX + ((k & 1) ? 12 : 3), y = (int)s->h - 1 - (inY + ((k & 2) ? 12 : 3));
            glReadPixels(x, y, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, sp[k]);
            glReadPixels(x, y, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, sp[k]);
        }
        glBindFramebuffer(GL_FRAMEBUFFER, g_curFbo);
        Stage4Log("FLAREOCC value f=%u out=%d,%d in=%d,%d dst=%ux%u a=%u | src a=%u,%u,%u,%u rgb0=%u,%u,%u stretches=%u", g_frame, outX, outY, inX, inY, d->w, d->h, (unsigned)px[3],
                  sp[0][3], sp[1][3], sp[2][3], sp[3][3], sp[0][0], sp[0][1], sp[0][2], g_rtStretches);
    }
    if ((s_n++ % 300) == 0) Stage4Log("FLAREOCC sample n=%u out=%d,%d in=%d,%d src=%ux%u dst=%ux%u err=0x%04x", s_n, outX, outY, inX, inY, s->w, s->h, d->w, d->h, (unsigned)glGetError());
}

static void R0InitCopyProg()
{
    if (g_copyProg) return;
    GLuint v = glCreateShader(GL_CG_VERTEX_SHADER_EXT), f = glCreateShader(GL_CG_FRAGMENT_SHADER_EXT);
    if (CompileCg(v, kCopyVertCg, "copy-v") && CompileCg(f, kCopyFragCg, "copy-f"))
    {
        g_copyProg = glCreateProgram();
        glAttachShader(g_copyProg, v); glAttachShader(g_copyProg, f);
        glBindAttribLocation(g_copyProg, 0, "aPos");
        glLinkProgram(g_copyProg);
        g_copyLocRect = glGetUniformLocation(g_copyProg, "Urect");
        g_copyLocTex = glGetUniformLocation(g_copyProg, "Utex");
    }
}

static void R0SceneHookInit(void);
static void R0InitRT()
{
    if (!g_rtOn) return;
    R0SceneHookInit();
    R0InitCopyProg();
    if (g_r0FlareOne) R0FlareOneInit();
    glGenTextures(1, &g_worldTex);
    glBindTexture(GL_TEXTURE_2D, g_worldTex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, R0_W, R0_H, 0, GL_RGBA, GL_UNSIGNED_BYTE, 0);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glGenRenderbuffers(1, &g_worldRb);
    glBindRenderbuffer(GL_RENDERBUFFER, g_worldRb);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, R0_W, R0_H);
    glGenFramebuffers(1, &g_worldFbo);
    glBindFramebuffer(GL_FRAMEBUFFER, g_worldFbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, g_worldTex, 0);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, g_worldRb);

    g_curFbo = g_worldFbo; g_rtW = g_wW; g_rtH = g_wH; g_vpScale = (float)g_wW / (float)R0_W;
    glViewport(0, 0, g_wW, g_wH);
    Stage4Log("R0RT world target %dx%d (%d%%)", g_wW, g_wH, g_wres);
    const GLenum fst = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    Stage4Log("R0RT world fbo=%u tex=%u copyProg=%u status=0x%04x locRect=%d locTex=%d err=0x%04x", (unsigned)g_worldFbo,
              (unsigned)g_worldTex, (unsigned)g_copyProg, (unsigned)fst, (int)g_copyLocRect, (int)g_copyLocTex,
              (unsigned)glGetError());
    if (g_capProbe)
    {

        glClearColor(0.0f, 1.0f, 0.0f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        unsigned char px[4] = { 9, 9, 9, 9 };
        glReadPixels(100, 100, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, px);
        glReadPixels(100, 100, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, px);
        Stage4Log("R0RT probe world-fbo readback after green clear = %u,%u,%u,%u", px[0], px[1], px[2], px[3]);
        R0PresentWorld();
        CaptureTgaTo("ux0:data/swbf2/decomp_render_rtprobe.tga", "rt probe green");

        R0CopyQuad(g_whiteTex, 4, 4, 0, 0, R0_W, R0_H, 0);
        CaptureTgaTo("ux0:data/swbf2/decomp_render_rtprobe2.tga", "rt probe white copy");
        R0AfterSwapRT();
    }
}

int g_r0RgnChk = 0; extern int g_r0RgnOld;
static void R0RgnCheck()
{
    if (!g_r0RgnChk || (g_frame != 900 && g_frame != 1300 && g_frame != 1700 && g_frame != 2100)) return;
    unsigned char* b = (unsigned char*)malloc(R0_W * 32 * 4);
    if (!b) return;
    GLint was = 0; glGetIntegerv(GL_FRAMEBUFFER_BINDING, &was);
    glBindFramebuffer(GL_FRAMEBUFFER, g_worldFbo); glFinish();
    unsigned sum[8] = { 0 }, lit[8] = { 0 };
    glReadPixels(0, 0, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, b);
    for (int y = 0; y < g_wH; y += 32)
    {
        const int h = g_wH - y < 32 ? g_wH - y : 32, k = y * 8 / g_wH;
        glReadPixels(0, y, g_wW, h, GL_RGBA, GL_UNSIGNED_BYTE, b);
        for (int i = 0; i < g_wW * h * 4; ++i) { if ((i & 3) == 3) continue; sum[k] = (sum[k] ^ b[i]) * 16777619u; lit[k] += b[i] > 8; }
    }
    free(b);
    glBindFramebuffer(GL_FRAMEBUFFER, (GLuint)was);
    Stage4Log("R0RGNCHK frame=%u %dx%d old=%d sums %08x %08x %08x %08x %08x %08x %08x %08x lit %u %u %u %u %u %u %u %u", g_frame, g_wW, g_wH, g_r0RgnOld,
              sum[0], sum[1], sum[2], sum[3], sum[4], sum[5], sum[6], sum[7], lit[0], lit[1], lit[2], lit[3], lit[4], lit[5], lit[6], lit[7]);
}
static void R0PresentWorld()
{
    if (!g_rtOn || !g_worldFbo) return;
    R0RgnCheck();
    double p0 = 0.0;
    if (g_rtTime)
    {
        glFinish(); p0 = Stage2NowMs();
        if (g_rtT0 != 0.0 && g_rtT1 > g_rtT0) g_rtFxSum += g_rtT1 - g_rtT0;
        if (g_rtFrameT != 0.0) g_rtWorldSum += p0 - g_rtFrameT;
    }
    const GLuint keep = g_curFbo;
    g_curFbo = 0;
    if (g_wW < R0_W || g_wH < R0_H)
    {
        const RECT reg = { 0, R0_H - g_wH, g_wW, R0_H };
        R0CopyQuad(g_worldTex, R0_W, R0_H, &reg, 0, R0_W, R0_H, 0);
    }
    else R0CopyQuad(g_worldTex, R0_W, R0_H, 0, 0, R0_W, R0_H, 0);
    ++g_fsCopy;
    g_curFbo = keep;
    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    if (g_hudProbe && g_frame == g_hudProbeFrame)
    {
        static const int kx[3] = { 60, 200, 300 }, ky[3] = { 40, 100, 160 };
        unsigned char w3[3][3][4], s3[3][3][4];
        glBindFramebuffer(GL_FRAMEBUFFER, g_worldFbo);
        for (int j = 0; j < 3; ++j) for (int i = 0; i < 3; ++i)
        {
            glReadPixels(kx[i], ky[j], 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, w3[j][i]);
            glReadPixels(kx[i], ky[j], 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, w3[j][i]);
            s3[j][i][0] = w3[j][i][0]; s3[j][i][1] = w3[j][i][1]; s3[j][i][2] = w3[j][i][2]; s3[j][i][3] = w3[j][i][3];
        }
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        for (int j = 0; j < 3; ++j) for (int i = 0; i < 3; ++i)
        {
            glReadPixels(kx[i], ky[j], 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, s3[j][i]);
            glReadPixels(kx[i], ky[j], 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, s3[j][i]);
        }
        Stage4Log("R0HUDPROBE frame=%u world %u,%u,%u | %u,%u,%u | %u,%u,%u ... screen %u,%u,%u | %u,%u,%u | %u,%u,%u",
                  g_frame, w3[1][0][0], w3[1][0][1], w3[1][0][2], w3[1][1][0], w3[1][1][1], w3[1][1][2],
                  w3[1][2][0], w3[1][2][1], w3[1][2][2], s3[1][0][0], s3[1][0][1], s3[1][0][2],
                  s3[1][1][0], s3[1][1][1], s3[1][1][2], s3[1][2][0], s3[1][2][1], s3[1][2][2]);
    }
    if (g_rtTime)
    {
        glFinish(); const double p1 = Stage2NowMs();
        g_rtPresSum += p1 - p0; g_rtFrameT = p1; g_rtT0 = g_rtT1 = 0.0;
        if (++g_rtTimeN == 150)
        {
            Stage4Log("R0RTTIME frame=%u fx=%.2fms present=%.2fms frame=%.2fms (gpu-fenced avg of 150)", g_frame,
                      g_rtFxSum / 150.0, g_rtPresSum / 150.0, g_rtWorldSum / 150.0);
            if (g_rtTime == 2)
            {
                char b[400]; int o = 0;
                for (int k = 0; k < 24 && o < 380; ++k)
                    if (g_rtSeg[k] > 0.0) o += snprintf(b + o, sizeof(b) - o, " %d%c=%.2f", k, g_rtSegKind[k], g_rtSeg[k] / 150.0);
                b[o] = 0; Stage4Log("R0RTSEG%s", b);
                memset(g_rtSeg, 0, sizeof(g_rtSeg));
            }
            g_rtTimeN = 0; g_rtFxSum = g_rtPresSum = g_rtWorldSum = 0.0;
        }
    }
}
static void R0AfterSwapRT()
{
    if (!g_rtOn || !g_worldFbo) return;
    R0StoreDepthFrame();
    {

        extern volatile uint32_t vgl_r0_gpu_us_last, vgl_r0_gpu_us_sum, vgl_r0_gpu_n, vgl_r0_gpu_us_max;
        extern volatile uint32_t vgl_r0_gpub_us_sum, vgl_r0_gpub_us_max;
        static double s_fsum = 0.0, s_flast = 0.0; static unsigned s_fn = 0, s_wsum = 0;
        const double now = Stage2NowMs();
        if (s_flast != 0.0) { s_fsum += now - s_flast; ++s_fn; s_wsum += (unsigned)g_wres; }
        s_flast = now;
        if (s_fn >= 300)
        {
            const unsigned n = vgl_r0_gpu_n ? vgl_r0_gpu_n : 1;

            Stage4Log("R0GPUT frame=%u frame=%.1fms gpu=%.1fms gpuMax=%.1fms gpuB=%.1fms gpuBMax=%.1fms (n=%u) wres=%u%% world=%d", g_frame, s_fsum / s_fn,
                      vgl_r0_gpu_us_sum / 1000.0 / n, vgl_r0_gpu_us_max / 1000.0, vgl_r0_gpub_us_sum / 1000.0 / n, vgl_r0_gpub_us_max / 1000.0,
                      vgl_r0_gpu_n, s_wsum / s_fn, g_frameWorld);
            Stage4Log("R0RGN frame=%u scenes with a region: world %u other %u refused %u", g_frame, g_rgnN[0], g_rgnN[1], g_rgnFail); g_rgnN[0] = g_rgnN[1] = 0;
            Stage4Log("R0SCENEFEW frame=%u clears dropped %u, joined %u, chain steps saved %u", g_frame, g_sfN[0], g_sfN[1], g_sfN[2]); g_sfN[0] = g_sfN[1] = g_sfN[2] = 0;
            vgl_r0_gpu_us_sum = 0; vgl_r0_gpu_n = 0; vgl_r0_gpu_us_max = 0; vgl_r0_gpub_us_sum = 0; vgl_r0_gpub_us_max = 0;
            s_fsum = 0.0; s_fn = 0; s_wsum = 0;
        }
    }
    if (g_flipWres && g_flipWres != g_wres) R0SetWres(g_flipWres);
    if (g_dynFloor > 0)
    {

        extern volatile uint32_t vgl_r0_gpub_us_last;
        static double s_last = 0.0, s_ema = 33.3, s_gema = 20.0; static unsigned s_n = 0;
        const double now = Stage2NowMs();
        int p = g_wres;
        if (!g_frameWorld)
        {
            s_last = 0.0; s_ema = 33.3; s_gema = 20.0; s_n = 0; p = 100;
        }
        else
        {
            if (s_last != 0.0) { double dt = now - s_last; if (dt > 100.0) dt = 100.0; s_ema = s_ema * 0.9 + dt * 0.1; }
            s_last = now;
            double g = vgl_r0_gpub_us_last / 1000.0; if (g > 100.0) g = 100.0;
            s_gema = s_gema * 0.9 + g * 0.1;
            if (++s_n >= 15)
            {
                s_n = 0;
                if (s_ema > 35.0 && s_gema > 33.0 && p > g_dynFloor) p -= 5;
                else if (s_gema < 27.0 && p < 100) p += 5;
            }
        }
        if (p < g_dynFloor) p = g_dynFloor;
        if (p != g_wres)
        {
            g_wres = p; g_wW = (R0_W * p / 100 + 1) & ~1; g_wH = (R0_H * p / 100 + 1) & ~1;
            static unsigned s_logs = 0;
            if (++s_logs <= 200 || (s_logs % 50) == 0) Stage4Log("R0DYNRES frame=%u ema=%.1fms gpu=%.1fms world=%d -> %d%% (%dx%d)", g_frame, s_ema, s_gema, g_frameWorld, p, g_wW, g_wH);
        }
    }
    g_frameWorld = 0;
    g_curFbo = g_worldFbo; g_rtW = g_wW; g_rtH = g_wH; g_vpScale = (float)g_wW / (float)R0_W;
    g_hudOnScreen = 0; g_hudPasses = 0; g_hudDraws = 0;
    glBindFramebuffer(GL_FRAMEBUFFER, g_worldFbo);
    if (g_haveVp && g_wres < 100)
    {
        const float k = g_vpScale;
        const int x0 = (int)(g_lastVp.X * k + 0.5f), x1 = (int)((g_lastVp.X + g_lastVp.Width) * k + 0.5f);
        const int y0 = (int)(g_lastVp.Y * k + 0.5f), y1 = (int)((g_lastVp.Y + g_lastVp.Height) * k + 0.5f);
        glViewport(x0, g_wH - y1, x1 - x0, y1 - y0);
    }
    else glViewport(0, 0, g_wW, g_wH);
}

static void R0HudResolve()
{
    if (g_hudOnScreen) return;
    R0PresentWorld();
    g_hudOnScreen = 1;
    g_curFbo = 0;
    g_rtW = R0_W; g_rtH = R0_H;
    g_vpScale = 1.0f;
    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    if (g_haveVp)
        glViewport((GLint)g_lastVp.X, (GLint)(R0_H - (int)g_lastVp.Y - (int)g_lastVp.Height),
                   (GLsizei)g_lastVp.Width, (GLsizei)g_lastVp.Height);
    else glViewport(0, 0, R0_W, R0_H);
    if (g_frame <= 2 || (g_frame % 300) == 0)
        Stage4Log("R0HUD resolve frame=%u world=%dx%d -> screen %dx%d (iface pass begins)", g_frame, g_wW, g_wH, R0_W, R0_H);
}

static void R0MtMainIface(double ms);
extern "C" void R0SetIfacePass(int v)
{
    if (R0MtRec())
    {
        R0MtRecHook(MT_IFACEPASS, (unsigned)v);
        static unsigned long long s_t = 0;
        const unsigned long long now = R0NowUs();
        if (v) s_t = now; else if (s_t) { R0MtMainIface((now - s_t) / 1000.0); s_t = 0; }
        return;
    }
    if (v && !g_ifacePass)
    {
        g_hudPassDraw0 = g_draws;
        if (g_hudNative && (g_wres < 100 || !g_r0HudWorld) && g_rtOn && g_glInit) R0HudResolve();
        if (g_hudNative && (g_wres < 100 || !g_r0HudWorld)) ++g_hudPasses;
    }
    else if (!v && g_ifacePass)
    {
        g_hudDraws += g_draws - g_hudPassDraw0;
        if ((g_hudNative || g_wres < 100) && (g_frame == 1 || (g_frame % 60) == 0))
            Stage4Log("R0HUD frame=%u pass=%u target=%s vp=%u,%u,%u,%u scale=%.2f draws=%u",
                      g_frame, g_hudPasses, g_hudOnScreen ? "screen" : "world", (unsigned)g_lastVp.X,
                      (unsigned)g_lastVp.Y, (unsigned)g_lastVp.Width, (unsigned)g_lastVp.Height,
                      (double)g_vpScale, g_draws - g_hudPassDraw0);
    }
    g_ifacePass = v;
}

static double g_phMs[12], g_phOurs[12], g_phDr[12], g_phBuf[12], g_phIdx[12]; static unsigned long long g_phI = 0; static unsigned long long g_phT = 0, g_phO = 0, g_phD = 0, g_phB = 0;
static void R0MtMainPhase(int id);

static int g_lastPh = 0;
extern "C" void (*vgl_r0_scene_hook)(int display, void* fb, int w, int h, int reason);
static unsigned g_lsViol = 0, g_lzViol = 0;

int g_r0RgnOld = 0;
static void R0RgnForScene(int display, void* fb, int w, int h)
{
    g_rgnW = g_rgnH = 0;
    const int hint = g_rgnHint; g_rgnHint = 0;
    if (g_r0RgnOld || display || !fb) return;
    int rw = w, rh = h, k = 1;
    if (fb == (void*)g_worldFbo || (g_skySized && fb == (void*)g_skyFbo)) { rw = g_wW + 2; k = 0; }
    else if (hint > 0) rw = hint + 2;
    rw = (rw + 31) & ~31; rh = (rh + 31) & ~31;
    if (rw >= w && rh >= h) return;
    g_rgnW = rw < w ? rw : w; g_rgnH = rh < h ? rh : h; ++g_rgnN[k];
}
extern "C" int __real_sceGxmBeginScene(SceGxmContext*, unsigned, const SceGxmRenderTarget*, const SceGxmValidRegion*, SceGxmSyncObject*,
                                       SceGxmSyncObject*, const SceGxmColorSurface*, const SceGxmDepthStencilSurface*);
extern "C" int __wrap_sceGxmBeginScene(SceGxmContext* c, unsigned f, const SceGxmRenderTarget* rt, const SceGxmValidRegion* vr, SceGxmSyncObject* vs,
                                       SceGxmSyncObject* fs, const SceGxmColorSurface* cs, const SceGxmDepthStencilSurface* ds)
{
    if (!vr && g_rgnW > 0)
    {
        SceGxmValidRegion r; r.xMax = (uint32_t)g_rgnW - 1; r.yMax = (uint32_t)g_rgnH - 1;
        g_rgnW = g_rgnH = 0;
        const int rc = __real_sceGxmBeginScene(c, f, rt, &r, vs, fs, cs, ds);
        if (rc >= 0) return rc;
        g_r0RgnOld = 1; ++g_rgnFail;
        Stage4Log("R0RGN refused rc=0x%08x xMax=%u yMax=%u: switched off", (unsigned)rc, (unsigned)r.xMax, (unsigned)r.yMax);
    }
    return __real_sceGxmBeginScene(c, f, rt, vr, vs, fs, cs, ds);
}
static void R0MtRecHook(unsigned op, unsigned v);

void R0TargetCols(int px) { if (R0MtRec()) { R0MtRecHook(MT_TGTRGN, (unsigned)px); return; } g_rgnHint = px; }
static void R0SceneHook(int display, void* fb, int w, int h, int reason)
{
    R0RgnForScene(display, fb, w, h);

    if (fb == (void*)g_worldFbo && g_worldFbo)
    {
        if (g_ddLive)
        {

            const bool noLoad = (reason & 64) != 0, bad = (g_noStoreSeen && !noLoad) || (noLoad && !g_inPendFlush && g_draws > g_ddDraws + 1);
            if (noLoad) ++g_ddLoads;
            if (reason & 32) { g_noStoreSeen = 1; ++g_ddStores; }
            if (bad && ++g_ddViol) { g_r0DepthOld = 1; Stage4Log("R0DEPTHDEAD VIOLATION f=%u ph=%d draws=%u/%u reason=%x: switched off", g_frame, g_lastPh, g_draws, g_ddDraws, reason); }
        }
        else {
        if (g_noStoreSeen && (++g_lsViol <= 20)) Stage4Log("R0LASTSTORE VIOLATION f=%u ph=%d draws=%u: world scene after the no-store scene", g_frame, g_lastPh, g_draws);
        if (reason & 32) g_noStoreSeen = 1;
        if ((reason & 64) && !g_inPendFlush && (++g_lzViol <= 20)) Stage4Log("R0LAZYCLEAR VIOLATION f=%u ph=%d draws=%u: no-load world scene not opened by the held clear", g_frame, g_lastPh, g_draws);
        }
    }
    if (!g_sceneLogAt) return;
    if (R0SceneLogOn(g_frame))
        Stage4Log("R0SCENE f=%u ph=%d draws=%u disp=%d fb=%p %dx%d why=%x", g_frame, g_lastPh, g_draws, display, fb, w, h, reason);
}
extern "C" void R0SetSceneLog(unsigned f) { g_sceneLogAt = f; }
extern "C" void R0SetSceneEvery(unsigned n) { g_sceneLogEvery = n; }
extern "C" unsigned R0FlareFrame(void) { return g_frame; }
extern "C" int R0SceneLogNow(void) { return R0SceneLogOn(g_frame) ? 1 : 0; }
static void R0SceneHookInit(void) { vgl_r0_scene_hook = R0SceneHook; }
extern "C" void R0Phase(int id)
{
    g_lastPh = id;
    if (R0MtRec()) { R0MtMainPhase(id); R0MtRecHook(MT_PHASE, (unsigned)id); return; }
    const unsigned long long now = R0NowUs();
    const unsigned long long ours = g_pw.xlateUs + g_pw.fixedUs + g_pw.bufUs;
    const unsigned long long dr = g_pw.draws, bu = g_pw.bufUs;

    if (id > 0 && id < 12 && g_phT && ours >= g_phO && dr >= g_phD && bu >= g_phB)
    {
        g_phMs[id] += (now - g_phT) / 1000.0; g_phOurs[id] += (ours - g_phO) / 1000.0;
        g_phDr[id] += (double)(dr - g_phD); g_phBuf[id] += (bu - g_phB) / 1000.0;
        g_phIdx[id] += (double)(g_idxAll - g_phI);
    }
    else if (id > 0 && id < 12 && g_phT) g_phMs[id] += (now - g_phT) / 1000.0;
    g_phT = now; g_phO = ours; g_phD = dr; g_phB = bu; g_phI = g_idxAll;
}

static int g_noSleep = 0;
extern "C" void R0SetNoSleep(int v) { g_noSleep = v; }

static int g_gpuFin = 0; static double g_gpuFinSum = 0.0, g_gpuFinMax = 0.0; static unsigned g_gpuFinN = 0;
extern "C" void R0SetGpuFin(int v) { g_gpuFin = v; }
extern "C" int R0NetKeepTick(void);
static void R0NoSleepTick(void)
{
    static unsigned long long s_last = 0;
    const unsigned long long now = R0NowUs();
    if (now - s_last < 1000000ull) return;
    s_last = now;
    if (!R0NetKeepTick() && !g_noSleep) return;
    sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DISABLE_AUTO_SUSPEND);
}

static void R0ConsumeTestFiles(void)
{
    static int s_done = 0;
    if (!g_noSleep || s_done || g_frame < 1800u) return;
    s_done = 1;
    const unsigned long long t0 = R0NowUs();
    const int rc = sceIoRemove("ux0:data/swbf2/decomp_cmd.txt");
    const int rp = sceIoRemove("ux0:data/swbf2/decomp_pad.txt");
    Stage4Log("R0TESTFILES consumed at frame %u: cmd rc=0x%08x pad rc=0x%08x in %.1f ms", g_frame, (unsigned)rc, (unsigned)rp, (R0NowUs() - t0) / 1000.0);
}
void R0Device::PresentFrame()
{
    if (!g_glInit) return;
    R0Mark("PresentFrame enter");
    R0Phase(9);
    R0NoSleepTick();
    R0ConsumeTestFiles();

    ++g_pwFrames;
    g_pw.walkMs += g_walkMs;
    g_pw.swapMs += g_swapMs;
    g_pw.bufBytes += g_xUploadBytes;
    R0GlForeign();

    g_fogCol[0] = R0SkyR() / 255.0f;
    g_fogCol[1] = R0SkyG() / 255.0f;
    g_fogCol[2] = R0SkyB() / 255.0f;
    ++g_frame;
    if (g_atcRangesN) AtcDump(g_frame);

    if ((g_r0Orphan || g_r0NoFree || g_r0TexNew || !g_r0XDelOld) && (g_frame == 1 || (g_frame % 300) == 0))
        Stage4Log("R0SYNC frame=%u orphan=%d nofree=%d texnew=%d shadersKeep=%d | orphans=%u texNewNames=%u retiredTextures=%d",
                  g_frame, g_r0Orphan, g_r0NoFree, g_r0TexNew, !g_r0XDelOld, g_r0Orphans, g_texNewNames, g_retiredTexN);
    {

        static size_t s_nShaders = 0;
        static unsigned s_stable = 0;
        static bool s_pending = false;
        const size_t n = g_allVS.size() + g_allPS.size();
        R0RtRetireTick();
        if (g_warmReq && !g_warmOld)
        {

            const bool loadEnd = g_warmReq == 2;
            g_warmReq = 0; __sync_synchronize();
            if (memcmp(g_warmMap, g_warmMapReq, 4) != 0)
            {
                memcpy(g_warmMap, g_warmMapReq, 4);
                R0LoadCombos3(); R0LoadTexList();
                ++g_warmStamp;
            }
            s_stable = 0; s_pending = true;
            if (loadEnd) { s_nShaders = n; Stage4Log("R0WARMEND frame=%u", g_frame); R0WarmXProgs3(); R0WarmTexList(true, true); }
        }
        if (n != s_nShaders) { s_nShaders = n; s_stable = 0; s_pending = true; }
        else if (s_pending && ++s_stable >= 3) { s_pending = false; if (g_warmOld) R0WarmXProgs(); else R0WarmXProgs3(); R0WarmTexList(true); R0WarmTextures(true); }
        else R0WarmTexList(false);
        R0WarmTextures(false);
    }
    if (g_frame == 300) R0XCacheGuardDisarm();
    if (g_frame <= 3 || g_frame == 30 || g_frame == 300 || g_frame == 900 || (g_frame % 900) == 0)
        Stage4Log("R0WORLD frame=%u draws=%u tris=%u alphaTest=%u skip skin=%u 2d=%u posT=%u nodecl=%u nobuf=%u prim(%u %u %u %u %u %u %u) cache=%u cacheAdds=%u",
                  g_frame, g_draws, g_tris, g_alphaDraws, g_skippedSkin, g_skipped2d, g_posTDraws, g_skippedNoDecl,
                  g_skippedNoBuf, g_skipPrim[0], g_skipPrim[1], g_skipPrim[2], g_skipPrim[3],
                  g_skipPrim[4], g_skipPrim[5], g_skipPrim[6], (unsigned)g_cache.size(), g_cacheAdds);
    if (g_frame == 1)
    {
        float vp[16];
        BuildViewProj(this, vp);
        Stage4Log("R0DIAG frame1 vp row0 %.3f %.3f %.3f %.3f | row3 %.3f %.3f %.3f %.3f",
                  vp[0], vp[1], vp[2], vp[3], vp[12], vp[13], vp[14], vp[15]);
        Stage4Log("R0DIAG frame1 c6 %.2f %.2f %.2f | c7 %.3f %.3f %.3f %.3f | fogEnable=%u",
                  regs_[6][0], regs_[6][1], regs_[6][2],
                  regs_[7][0], regs_[7][1], regs_[7][2], regs_[7][3],
                  (unsigned)rstates_[D3DRS_FOGENABLE]);
        Stage4Log("R0DIAG frame1 cull=%u frontFace=%d zwrite=%u",
                  (unsigned)rstates_[D3DRS_CULLMODE], (int)g_yFlip,
                  (unsigned)rstates_[D3DRS_ZWRITEENABLE]);
    }
    if (g_xlate && (g_frame <= 3 || g_frame == 30 || g_frame == 300 || (g_frame % 300) == 0))
        Stage4Log("R0XLATE frame=%u xdraws=%u fall noShader=%u posT=%u cube=%u fail=%u elem=%u programs=%u compiles=%u compileFails=%u cacheHits=%u shipHits=%u cacheWrites=%u uploadKB=%llu sliceUploads=%u rt=%u/%u/%u swap=%.1fms",
                  g_frame, g_xDraws, g_xFallNoShader, g_xFallPosT, g_xFallCube, g_xFallFail, g_xFallElem,
                  (unsigned)g_xprogs.size(), g_xCompiles, g_xCompileFails, g_xCacheHits, g_r0ShipCacheHits, g_xCacheWrites, g_xUploadBytes >> 10, g_xSlices, g_rtCreated, g_rtBinds, g_rtStretches, g_swapMs);

    if (g_glCount)
    {
        char b[900]; int o = 0; unsigned long long tot = 0;
        for (int i = 0; i < GLC_COUNT; ++i)
        {
            const unsigned long long d = g_glc[i] - g_glcPrev[i];
            g_glcPrev[i] = g_glc[i];
            tot += d;
            o += snprintf(b + o, sizeof(b) - o, " %s=%llu", kGlcName[i], d);
        }
        Stage4Log("R0GLCOUNT frame=%u total=%llu xdraws=%u%s", g_frame, tot, g_xDraws, b);
    }

    if (g_glSafe)
    {
        Stage4Log("R0GLSAFE frame=%u draws=%u hazDraws=%u hazSlots=%u disabled=%u foreign=%llu droppedArrays=%llu missProgs=%u/%u",
                  g_frame, g_xDraws, g_glSafeHazD, g_glSafeHazS, g_glSafeOff,
                  g_glSafeForeign, g_glSafeForeignArr, g_glSafeProgs, g_glSafeProgTot);
        g_glSafeHazD = g_glSafeHazS = g_glSafeOff = 0;
        g_glSafeForeign = g_glSafeForeignArr = 0;
    }

    if (g_xlate && (g_frame == 30 || (g_frame % 300) == 0))
    {
        const double n = g_pwFrames ? (double)g_pwFrames : 1.0;

        Stage4Log("R0VMEM frame=%u freeKB vram=%u ram=%u phycont=%u budget=%u | texGlErr=%u last=%04x",
                  g_frame, (unsigned)(vglMemFree(VGL_MEM_VRAM) >> 10), (unsigned)(vglMemFree(VGL_MEM_RAM) >> 10),
                  (unsigned)(vglMemFree(VGL_MEM_PHYCONT) >> 10), (unsigned)(vglMemFree(VGL_MEM_BUDGET) >> 10),
                  g_texGlErr, g_texGlErrLast);
        if (g_texWatchOn) { R0TexWatchCheck("periodic", 0, 0, 0, 0, 0, 0); Stage4Log("R0TEXWATCH frame=%u watched=%u hits=%u", g_frame, (unsigned)g_texWatch.size(), g_texWatchHits); }
        R0SysMemLog("periodic");
        Stage4Log("R0VMEM totalKB vram=%u ram=%u phycont=%u budget=%u",
                  (unsigned)(vglMemTotal(VGL_MEM_VRAM) >> 10), (unsigned)(vglMemTotal(VGL_MEM_RAM) >> 10),
                  (unsigned)(vglMemTotal(VGL_MEM_PHYCONT) >> 10), (unsigned)(vglMemTotal(VGL_MEM_BUDGET) >> 10));
        Stage4Log("R0PERF frame=%u win=%u walk=%.2fms swap=%.2fms xlate=%.2fms/f const=%.2fms/f %lluB/f tex=%.2fms/f state+draw=%.2fms/f [fixed=%.2f glDraw=%.2f] buf=%.2fms/f %lluKB/f | glcalls=%.1f/f draws=%.1f/f progsw=%.1f/f texbinds=%.1f/f texskip=%.1f/f constskip=%.1f/f regup=%.1f/f regs=%.1f noloc=%.1f noreg=%.1f bufup=%.1f/f",
                  g_frame, g_pwFrames, g_pw.walkMs / n, g_pw.swapMs / n, g_pw.xlateUs / n / 1000.0,
                  g_pw.constUs / n / 1000.0, g_pw.constBytes / (unsigned long long)n,
                  g_pw.texUs / n / 1000.0, g_pw.stateUs / n / 1000.0, g_pw.fixedUs / n / 1000.0, g_pw.drawUs / n / 1000.0,
                  g_pw.bufUs / n / 1000.0, (g_pw.bufBytes / 1024ull) / (unsigned long long)n,
                  (double)g_glCalls / n, (double)g_pw.draws / n, (double)g_pw.progSw / n,
                  (double)g_pw.texBinds / n, (double)g_pw.texSkip / n, (double)g_pw.constSkip / n,
                  (double)g_pw.cUp / n, (double)(g_pw.cUp ? (double)g_pw.constRegs / g_pw.cUp : 0.0),
                  (double)g_pw.cNoLoc / n, (double)g_pw.cNoReg / n, (double)g_pw.uploads / n);
        {

            static const char* kPh[12] = {"", "sceneUpd", "lights", "sky", "terrain", "scene", "fx", "flush", "swap", "ifacePre", "presentPre", ""};
            char b[900]; int o = 0;
            for (int i = 1; i < 11; ++i)
                o += snprintf(b + o, sizeof(b) - o, " %s=%.2f(%.2f,%.0fd,buf%.2f,%.0fki)", kPh[i], g_phMs[i] / n, g_phOurs[i] / n, g_phDr[i] / n, g_phBuf[i] / n, g_phIdx[i] / n / 1000.0);
            Stage4Log("R0PHASE frame=%u ms/f total(ours,draws,buf):%s", g_frame, b);
            Stage4Log("R0LOCKS frame=%u vb=%.1f/f (disc %.1f noov %.1f whole %.1f bufs %.1f) %.1fKB/f max=%u | ib=%.1f/f (whole %.1f) %.1fKB/f | texLock=%u texCreate=%u bufCreate=%u release=%u (window)",
                      g_frame, g_lk.vbLocks / n, g_lk.vbDisc / n, g_lk.vbNoOv / n, g_lk.vbWhole / n, g_lk.vbFirst / n,
                      g_lk.vbBytes / n / 1024.0, g_lk.maxLock, g_lk.ibLocks / n, g_lk.ibWhole / n, g_lk.ibBytes / n / 1024.0,
                      g_lk.texLocks, g_lk.texCreates, g_lk.bufCreates, g_lk.releases);
            memset(&g_lk, 0, sizeof(g_lk));
            Stage4Log("R0PERF2 frame=%u maskPartial=%.1f/f (opaque %.1f, alphatested %.1f, alpha-only %.1f) dstAlphaBlend=%.1f/f noAlphaTest=%.1f/f alphaTest=%.1f/f (noDiscardVar=%d maskFull=%d) atPre=%.1f/f atPre2=%.1f/f",
                      g_frame, g_cntMaskPartial / n, g_cntMaskOpaque / n, g_cntMaskOpaqueAT / n, g_cntMaskAlphaOnly / n, g_cntDstAlpha / n, g_cntNoAT / n, g_cntAT / n, g_noDiscardVar, g_maskFull, g_cntPre / n, g_cntPre2 / n);
            if (g_r0ConstChk)
                Stage4Log("R0CONSTSTAT frame=%u miss=%llu fix=%llu brk=%llu | constup=%.1f/f constskip=%.1f/f regs=%.1f",
                          g_frame, g_cMiss, g_cFix, g_cBrk, (double)g_pw.cUp / n, (double)g_pw.constSkip / n,
                          (double)(g_pw.cUp ? (double)g_pw.constRegs / g_pw.cUp : 0.0));
            g_cntMaskOpaque = g_cntMaskOpaqueAT = g_cntMaskAlphaOnly = 0;
            g_cntMaskPartial = g_cntDstAlpha = g_cntNoAT = g_cntAT = 0; g_cntPre = 0; g_cntPre2 = 0;
            memset(g_phMs, 0, sizeof(g_phMs)); memset(g_phOurs, 0, sizeof(g_phOurs));
            memset(g_phDr, 0, sizeof(g_phDr)); memset(g_phBuf, 0, sizeof(g_phBuf)); memset(g_phIdx, 0, sizeof(g_phIdx));
        }

        Stage4Log("R0PERFC frame=%u win=%u draws=%.1f tris=%.1f idx=%.1f alphaTest=%.1f fsCopy=%.2f scenes=%.2f | glcalls=%.1f progSw=%.1f texBinds=%.1f texSkip=%.1f constUp=%.1f constB=%.0f | walk=%.2f swap=%.2f xlate=%.2f stateDraw=%.2f ms/f",
                  g_frame, g_pwFrames, g_winDraws / n, g_winTris / n,
                  (double)(g_idxAll - g_winIdxPrev) / n, g_winAlpha / n, g_winFsCopy / n,
                  (double)((unsigned)vgl_r0_scenes - g_winScenesPrev) / n,
                  (double)g_glCalls / n, (double)g_pw.progSw / n, (double)g_pw.texBinds / n,
                  (double)g_pw.texSkip / n, (double)g_pw.cUp / n, (double)g_pw.constBytes / n,
                  g_pw.walkMs / n, g_pw.swapMs / n, g_pw.xlateUs / n / 1000.0, g_pw.stateUs / n / 1000.0);
        { extern uint32_t vgl_r0_skiploads; extern uint32_t vgl_r0_nostores; if (&vgl_r0_mspace_waits) Stage4Log("R0MSPLOCK frame=%u lock=%d waits=%u (cumulative)", g_frame, vgl_r0_mspace_lock, vgl_r0_mspace_waits); Stage4Log("R0LAZY frame=%u defer=%u flush=%u noload=%u gxmSkip=%u | laststore arm=%u gxmNoStore=%u | depthdead noload=%u nostore=%u viol=%u | noop draws=%u (cumulative) | lightclip draws=%u skipped=%u screens=%.2f per draw | lightseg parts=%u lights cut=%u | lightfew passes=%u short=%u | nofog draws=%u of %u | flash passes=%u", g_frame, g_lazyDefer, g_lazyFlush, g_lazyNoload, (unsigned)vgl_r0_skiploads, g_lastStoreArm, (unsigned)vgl_r0_nostores, g_ddLoads, g_ddStores, g_ddViol, g_noopDraws, g_lcDraws, g_lcSkipped, g_lcDraws > g_lcSkipped ? g_lcArea / (g_lcDraws - g_lcSkipped) : 0.0, g_r0LightSegParts, g_r0LightSegCut, g_r0LightFewSeen, g_r0LightFewN, g_nofogOff, g_nofogAll, g_r0FlashPasses); }
        g_winDraws = g_winTris = g_winAlpha = g_winFsCopy = 0;
        g_winIdxPrev = g_idxAll;
        g_winScenesPrev = vgl_r0_scenes;
        memset(&g_pw, 0, sizeof(g_pw));
        g_pwFrames = 0;
        g_glCalls = 0;
    }
    if (g_xlateTest && g_frame == 2) XlateTestAll();
    if (g_mtMode != 2 || !g_mtActive) R0PadTick(g_frame);
    g_isoOrd = 0;
    g_xDraws = g_xFallNoShader = g_xFallPosT = g_xFallCube = g_xFallFail = g_xFallElem = 0;
    g_xUploadBytes = 0;
    g_winDraws += g_draws; g_winTris += g_tris; g_winAlpha += g_alphaDraws; g_winFsCopy += g_fsCopy;
    g_draws = g_tris = g_skippedSkin = g_skipped2d = g_skippedNoDecl = g_skippedNoBuf = 0;
    g_posTDraws = 0;
    g_alphaDraws = 0;
    g_fsCopy = 0;
    memset(g_skipPrim, 0, sizeof(g_skipPrim));

    if (!g_hudOnScreen) R0PresentWorld();
    else if (g_hudNative && (g_frame == 1 || (g_frame % 60) == 0))
        Stage4Log("R0HUD frame=%u passes=%u ifacedraws=%u (world resolved before the interface)", g_frame, g_hudPasses, g_hudDraws);
    for (int i = 0; i < g_capListN; ++i)
        if (g_frame == g_capList[i])
        {
            char path[96];
            snprintf(path, sizeof(path), "ux0:data/swbf2/decomp_render_%u.tga", g_frame);
            if (g_capDisp) R0DispCapRequest(path); else CaptureTgaTo(path, "listed");
        }

    if (g_atPreCheck && g_frame == 600)
    {
        CaptureTgaTo("ux0:data/swbf2/decomp_atpre_probe.tga", "atpre-probe");
        g_atPreCheck = 0;
        g_atPreProbe = 0;
        g_r0Sm1ProbeMagenta = 0;
        if (g_apGap == 0)
            Stage4Log("R0ATPRE check PASS frame=%u magenta=0 - pass-2 coverage = pass-1 coverage, pre-pass stays ON", g_frame);
        else
        {
            Stage4Log("R0ATPRE check FAIL frame=%u magenta=%u - pass 2 lost coverage, pre-pass switched OFF", g_frame, g_apGap);
            g_atPre = 0;
        }
    }

    {
        static bool s_shotHeld = false; static unsigned s_shotLast = 0;
        const unsigned kCombo = SCE_CTRL_LTRIGGER | SCE_CTRL_RTRIGGER | SCE_CTRL_SELECT;
        const bool held = (R0PadRawButtons() & kCombo) == kCombo;
        if (held && !s_shotHeld && (s_shotLast == 0 || g_frame - s_shotLast > 90))
        {
            char path[96];
            snprintf(path, sizeof(path), "ux0:data/swbf2/decomp_shot_%u.tga", g_frame);
            Stage4Log("R0SHOT frame=%u %s", g_frame, path);
            R0DispCapRequest(path);
            s_shotLast = g_frame;
        }
        s_shotHeld = held;
    }

    if (!g_noCap && ((g_capFrame > 0) ? (g_frame == (unsigned)g_capFrame)
                                     : g_autoCap && (g_frame <= 3 || g_frame == 30 || g_frame == 300 ||
                                        g_frame == 900 || (g_frame % 900) == 0)))
        CaptureTgaTo(R0_TGA, "pre-swap");
    if (g_capProbe && g_frame == 30)
    {

        CaptureTgaTo("ux0:data/swbf2/decomp_render_pre.tga", "pre-swap");
        DrawTestQuad();
        CaptureTgaTo("ux0:data/swbf2/decomp_render_quad.tga", "pre-swap+quad");

        glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        DrawTestQuadOld(g_prog, "world");
        glClear(GL_COLOR_BUFFER_BIT);
        DrawTestQuadOld(g_progV1, "worldvert+fragconst");
        glClear(GL_COLOR_BUFFER_BIT);
        DrawTestQuadOld(g_progV2, "constvert+worldfrag");
        glClear(GL_COLOR_BUFFER_BIT);
        if (g_progU)
        {
            glUseProgram(g_progU);
            glUniform4f(g_locUcol, 0.0f, 1.0f, 0.0f, 1.0f);
            glUniform1f(g_locUcol, 1.0f);
        }
        DrawTestQuadOld(g_progU, "uniform-colour");
        glClear(GL_COLOR_BUFFER_BIT);
        DrawTestQuadOld(g_progVary, "one-varying");
        glClear(GL_COLOR_BUFFER_BIT);
        DrawTestQuadOld(g_progFour, "four-attribs");
        glClear(GL_COLOR_BUFFER_BIT);
        if (g_progMat)
        {
            static const float id[16] = { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1 };
            glUseProgram(g_progMat);
            glUniformMatrix4fv(glGetUniformLocation(g_progMat, "Uw"), 1, GL_FALSE, id);
            glUniformMatrix4fv(glGetUniformLocation(g_progMat, "Uvp"), 1, GL_FALSE, id);
            GLint lu = glGetUniformLocation(g_progMat, "Ucol");
            if (lu >= 0) glUniform4f(lu, 1, 0, 1, 1);
        }
        DrawTestQuadOld(g_progMat, "matrices");
    }
    R0Mark("PresentFrame swap");
    if (g_r0PoolStat) R0PoolSample();
    {
        R0Phase(10);
        if (g_cap30)
        {

            static unsigned long long s_dl = 0;
            const unsigned long long now = sceKernelGetProcessTimeWide();
            if (s_dl == 0 || now > s_dl + 33333ull) s_dl = now;
            else if (now < s_dl) sceKernelDelayThread((SceUInt)(s_dl - now));
            s_dl += 33333ull;
        }
        const double sw0 = Stage2NowMs();
        {

            extern int frame_elem_purge_idx;
            static int s_gcMax = 0; static unsigned s_gcOver = 0, s_gcN = 0;
            const int m = frame_elem_purge_idx;
            if (m > s_gcMax) s_gcMax = m;
            if (m >= 16384) ++s_gcOver;
            if (++s_gcN >= 150)
            {
                Stage4Log("R0GCMARK frame=%u max=%d last=%d overflowFrames=%u/150", g_frame, s_gcMax, m, s_gcOver);

                extern uint32_t vgl_r0_unif_bytes, vgl_r0_unif_wraps; extern int vgl_r0_unif_old;
                Stage4Log("R0UNIF frame=%u bytes/frame=%u ringWraps=%u old=%d", g_frame, vgl_r0_unif_bytes / 150u,
                          vgl_r0_unif_wraps, vgl_r0_unif_old);
                vgl_r0_unif_bytes = 0; vgl_r0_unif_wraps = 0;
                if (g_r0PoolStat) R0PoolReport();

                if (vgl_r0_prof)
                {
                    const double nd = (double)(g_r0VglDraws ? g_r0VglDraws : 1);
                    Stage4Log("R0VGLT frame=%u draws/f=%.1f us/draw: frag=%.2f tex=%.2f attr=%.2f vprog=%.2f unif=%.2f streams=%.2f gxmDraw=%.2f total=%.2f",
                              g_frame, nd / 150.0, vgl_r0_t[0] / nd, vgl_r0_t[1] / nd, vgl_r0_t[2] / nd, vgl_r0_t[3] / nd,
                              vgl_r0_t[4] / nd, vgl_r0_t[5] / nd, vgl_r0_t[6] / nd, vgl_r0_t[7] / nd);
                    memset(vgl_r0_t, 0, sizeof(vgl_r0_t)); g_r0VglDraws = 0;
                }
                s_gcMax = 0; s_gcOver = 0; s_gcN = 0;
            }
        }

        if (g_holdPresent)
        {
            const unsigned age = (unsigned)(Stage2NowMs() - g_holdStart);
            const bool empty = g_holdDraws < 3 && age < 4000;
            if (g_holdFrames < 40 || !empty) Stage4Log("LAUNCHHOLD frame=%u draws=%u posT=%u age=%ums %s", g_frame, g_holdDraws, g_posTDraws, age, empty ? "held" : "released");
            ++g_holdFrames;
            if (!empty) g_holdPresent = 0;
        }
        g_holdDraws = 0;
        if (!g_holdPresent) vglSwapBuffers(GL_FALSE);
        if (g_gpuFin)
        {
            const double f0 = Stage2NowMs();
            glFinish();
            const double fd = Stage2NowMs() - f0;
            g_gpuFinSum += fd; if (fd > g_gpuFinMax) g_gpuFinMax = fd; ++g_gpuFinN;
            if (g_gpuFinN >= 300)
            {
                Stage4Log("R0GPU frame=%u gpuFinish avg=%.2fms max=%.2fms (n=%u, after swap)", g_frame, g_gpuFinSum / g_gpuFinN, g_gpuFinMax, g_gpuFinN);
                g_gpuFinSum = g_gpuFinMax = 0.0; g_gpuFinN = 0;
            }
        }
        R0AfterSwapRT();
        R0DispCapPoll();
        const double sw1 = Stage2NowMs();
        g_swapMs = (g_swapMs * 3.0 + (sw1 - sw0)) * 0.25;
    }
    R0Mark("PresentFrame swapped");
    if (g_capProbe && g_frame == 30)
    {
        CaptureTgaTo("ux0:data/swbf2/decomp_render_post.tga", "post-swap");

        glClearColor(0.0f, 0.0f, 1.0f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        CaptureTgaTo("ux0:data/swbf2/decomp_render_blue.tga", "post-swap blue clear");
        DrawTestQuad();
        CaptureTgaTo("ux0:data/swbf2/decomp_render_front.tga", "post-swap blue+quad");
        glReadBuffer(GL_FRONT);
        Stage4Log("R0WORLD readbuffer front err=0x%04x", (unsigned)glGetError());
        CaptureTgaTo("ux0:data/swbf2/decomp_render_post.tga", "post-swap front");
        glReadBuffer(GL_BACK);
    }
}

extern "C" void R0CaptureIfDue()
{

    (void)g_r0World; (void)g_glInit; (void)g_noCap;
}

extern "C" void R0SetWalkMs(double ms)
{
    if (R0MtRec()) { unsigned u[2]; memcpy(u, &ms, 8); R0MtRecHook(MT_WALKMS, u[0]); R0MtRecHook(MT_WALKMS | 0x80, u[1]); return; }
    g_walkMs = ms;
}

extern "C" int R0WatchLine(char* out, int n)
{
    if (!out || n <= 0 || !g_r0World) return 0;
    return snprintf(out, n, "calls=%d last=%s where=%s frames=%u walk_ms=%.1f swap_ms=%.1f",
                    (int)g_callN, g_lastCall, g_where, g_frame, g_walkMs, g_swapMs);
}

extern "C" unsigned R0DrawCount(void) { return g_draws; }
extern "C" unsigned R0FrameNo(void) { return g_frame; }

static struct __attribute__((aligned(32))) { unsigned* w; unsigned n, cap, cmds, peak; int slow; unsigned pad[2]; } g_mtC = { 0, 0, 0, 0, 0, 1, { 0, 0 } };
#define g_mtW g_mtC.w
#define g_mtN g_mtC.n
#define g_mtCap g_mtC.cap
#define g_mtCmds g_mtC.cmds
#define g_mtPeakWords g_mtC.peak
static unsigned* g_mtBufs[2] = { 0, 0 };
static unsigned g_mtSubN[2] = { 0, 0 };
static int g_mtCurBuf = 0;
static volatile unsigned g_mtSubmitted = 0, g_mtCompleted = 0;
static SceUID g_mtWorkSema = -1, g_mtDoneSema = -1, g_mtTid = -1;
static unsigned long long g_mtWaitAll = 0, g_mtWaitUs = 0, g_mtIdleUs = 0;
static unsigned g_mtFrontFrame = 0;
static R0Device* g_mtBack = 0;

static unsigned long long g_mtWords = 0, g_mtPlayUs = 0, g_mtDrains = 0, g_mtBufBytes = 0;
static unsigned long long g_mtLastPresentUs = 0, g_mtMainUs = 0;
static unsigned g_mtFrames = 0;
extern "C" int Stage4ProfCpuText(char* out, int n, double frames);
extern "C" const char* R0LvlName(void);
extern "C" __attribute__((weak)) void R0GcovDump(void) {}
static unsigned g_gcovAt = 0;
extern "C" void R0SetGcovDump(unsigned f) { g_gcovAt = f; }
static double g_mtPhMain[12]; static unsigned long long g_mtPhT = 0;

static void R0MtPlay();
static void R0MtSubmit();
static unsigned* R0MtPut(unsigned op, unsigned words)
{
    if (g_mtN + 1 + words > g_mtCap) { if (g_mtMode == 2) R0MtSubmit(); else R0MtDrain(); }
    unsigned* p = g_mtW + g_mtN;
    p[0] = op | (words << 8);
    g_mtN += 1 + words;
    if (g_mtN > g_mtPeakWords) g_mtPeakWords = g_mtN;
    ++g_mtCmds;
    if (g_r0ItemCount && op < 64) ++g_mtOpN[op];
    return p + 1;
}

static inline void R0MtSlowSet() { g_mtC.slow = g_r0RecOld || g_r0ItemCount || !g_unifDedup || g_r0CmpOld; }
static inline __attribute__((always_inline)) unsigned* R0MtPutF(unsigned op, unsigned words)
{
    const unsigned n = g_mtC.n, e = n + 1 + words;
    if (__builtin_expect(g_mtC.slow || e > g_mtC.cap, 0)) return R0MtPut(op, words);
    unsigned* p = g_mtC.w + n;
    g_mtC.n = e; ++g_mtC.cmds;
    p[0] = op | (words << 8);
    R0Pld(p + 64);
    if (words >= 8) for (unsigned k = 8; k <= words && k < 32; k += 8) R0Pld(p + 64 + k);
    return p + 1;
}
static void R0MtRecHook(unsigned op, unsigned v) { unsigned* a = R0MtPut(op, 1); a[0] = v; }
static void R0MtRecBuf(int isVB, void* b, unsigned off, unsigned size, const unsigned char* src)
{
    const unsigned words = 3 + (size + 3) / 4;
    if (words + 1 > g_mtCap / 2)
    {

        R0MtDrain();
        if (isVB) { R0VertexBuffer* v = (R0VertexBuffer*)b; memcpy(v->data_.data() + off, src, size); ++v->dirty_; }
        else { R0IndexBuffer* v = (R0IndexBuffer*)b; memcpy(v->data_.data() + off, src, size); ++v->dirty_; }
        return;
    }
    unsigned* a = R0MtPut(MT_BUF, words);
    a[0] = (unsigned)isVB | (size << 1);
    a[1] = (unsigned)b;
    a[2] = off;
    if (g_mtC.slow) memcpy(a + 3, src, size); else R0CopyAhead(a + 3, src, size);
    g_mtBufBytes += size;
    if (g_r0ItemCount) g_mtOpBufBytes += size;
}
static void R0MtPlayBuf(const unsigned* w, unsigned n);
static void R0MtPlay() { R0MtPlayBuf(g_mtW, g_mtN); g_mtN = 0; }

static void R0MtWaitDone(unsigned target)
{
    if ((int)(g_mtCompleted - target) >= 0) return;
    const unsigned long long t0 = R0NowUs();
    while ((int)(g_mtCompleted - target) < 0) sceKernelWaitSema(g_mtDoneSema, 1, NULL);
    __sync_synchronize();
    const unsigned long long dw = R0NowUs() - t0; g_mtWaitUs += dw; g_mtWaitAll += dw;
}
static void R0MtSubmit()
{
    if (g_mtN > g_mtPeakWords) g_mtPeakWords = g_mtN;
    g_mtSubN[g_mtCurBuf] = g_mtN;
    __sync_synchronize();
    ++g_mtSubmitted;
    sceKernelSignalSema(g_mtWorkSema, 1);
    g_mtCurBuf ^= 1;
    g_mtW = g_mtBufs[g_mtCurBuf];
    g_mtN = 0;
    R0MtWaitDone(g_mtSubmitted - 1);
}
static void R0MtDrain()
{
    if (!g_mtActive || g_mtInPlay || R0OnWorker()) return;
    if (g_mtMode == 2)
    {
        if (g_mtN) { ++g_mtDrains; R0MtSubmit(); }
        R0MtWaitDone(g_mtSubmitted);
        return;
    }
    if (g_mtN == 0) return;
    ++g_mtDrains;
    R0MtPlay();
}
static void R0MtPlayFrame(const unsigned* w, unsigned n);
extern int g_r0Sm1Half, g_r0FogPsOld;

int g_r0CpuDiag = 0;
extern "C" int g_r0Pld; int g_r0PldAb = 0;
extern "C" int scePowerGetArmClockFrequency(void);
static unsigned long long R0RunClk(SceUID t) { SceKernelThreadInfo i; memset(&i, 0, sizeof(i)); i.size = sizeof(i); return t >= 0 && sceKernelGetThreadInfo(t, &i) >= 0 ? (unsigned long long)i.runClocks : 0; }
static double R0Chase(unsigned* m, unsigned bytes, unsigned steps)
{
    const unsigned n = bytes / 64; for (unsigned i = 0; i < n; ++i) m[i * 16] = ((i * 1021u + 517u) % n) * 16;
    unsigned at = 0; for (unsigned i = 0; i < n && i < 8192; ++i) at = m[at];
    const unsigned long long t0 = sceKernelGetProcessTimeWide(); for (unsigned i = 0; i < steps; ++i) at = m[at];
    const unsigned long long t1 = sceKernelGetProcessTimeWide(); static volatile unsigned s_sink; s_sink = at; return (t1 - t0) * 1000.0 / steps;
}
void R0ThrDiagFrame(); void R0ThrDiagLine(double nf);

static void R0PageBench()
{
    struct { const char* name; unsigned type, align; } k[] = { { "user", SCE_KERNEL_MEMBLOCK_TYPE_USER_RW, 0 }, { "user64K", SCE_KERNEL_MEMBLOCK_TYPE_USER_RW, 0x10000 }, { "user1M", SCE_KERNEL_MEMBLOCK_TYPE_USER_RW, 0x100000 },
        { "phycont", SCE_KERNEL_MEMBLOCK_TYPE_USER_MAIN_PHYCONT_RW, 0x100000 } };
    for (int j = 0; j < 4; ++j)
    {
        SceKernelAllocMemBlockOpt o; memset(&o, 0, sizeof(o)); o.size = sizeof(o); o.attr = SCE_KERNEL_ALLOC_MEMBLOCK_ATTR_HAS_ALIGNMENT; o.alignment = k[j].align;
        const SceUID b = sceKernelAllocMemBlock("r0page", k[j].type, 4u << 20, k[j].align ? &o : NULL); void* p = 0;
        if (b < 0 || sceKernelGetMemBlockBase(b, &p) < 0) { Stage4Log("R0PAGE %s: none 0x%08x", k[j].name, b); if (b >= 0) sceKernelFreeMemBlock(b); continue; }
        unsigned* m = (unsigned*)p; double farNs = 1e9, nearNs = 1e9, seq = 1e9;
        for (int r = 0; r < 5; ++r)
        {
            const double f = R0Chase(m, 4u << 20, 8192); if (f < farNs) farNs = f;
            for (unsigned pg = 0; pg < 1024; ++pg) for (unsigned i = 0; i < 64; ++i) { const unsigned nx = (i * 29u + 17u) & 63u; m[pg * 1024 + i * 16] = i == 0 ? (((pg * 5u + 3u) & 1023u) * 1024 + 17 * 16) : pg * 1024 + nx * 16; }
            unsigned at = 17 * 16; for (int i = 0; i < 20000; ++i) at = m[at];
            const unsigned long long t0 = sceKernelGetProcessTimeWide(); for (int i = 0; i < 20000; ++i) at = m[at];
            const unsigned long long t1 = sceKernelGetProcessTimeWide(); static volatile unsigned s; s = at; const double n = (t1 - t0) * 1000.0 / 20000; if (n < nearNs) nearNs = n;
            const unsigned long long t2 = sceKernelGetProcessTimeWide(); unsigned q = 0; for (unsigned i = 0; i < (4u << 20) / 4; i += 16) q += m[i]; s = q;
            const double e = (sceKernelGetProcessTimeWide() - t2) * 1000.0 / 65536; if (e < seq) seq = e;
        }
        Stage4Log("R0PAGE %s at %p: far=%.1f near=%.1f inorder=%.1f ns a line", k[j].name, p, farNs, nearNs, seq);
        sceKernelFreeMemBlock(b);
    }
}
static void R0CpuDiagLine(double nf, double ownMs)
{
    R0ThrDiagLine(nf);
    static bool s_pages = false; if (g_r0CpuDiag && !s_pages) { s_pages = true; R0PageBench(); }
    static unsigned long long s_m = 0, s_w = 0; const unsigned long long m = R0RunClk(sceKernelGetThreadId()), w = R0RunClk(g_mtTid);
    char b[160]; b[0] = 0;
    if (g_r0CpuDiag)
    {
        static unsigned* s_buf = (unsigned*)memalign(64, 4u << 20);
        const unsigned long long t0 = sceKernelGetProcessTimeWide(); unsigned x = 1; for (int i = 0; i < 200000; ++i) { x = x * 1664525u + 1013904223u; __asm__ volatile("" : "+r"(x)); }
        const unsigned long long t1 = sceKernelGetProcessTimeWide();
        if (s_buf) snprintf(b, sizeof(b), " | alu=%.2fms l1=%.1fns l2=%.1fns ram=%.1fns", (t1 - t0) / 1000.0, R0Chase(s_buf, 16384, 20000), R0Chase(s_buf, 262144, 10000), R0Chase(s_buf, 4u << 20, 5000));
    }
    static bool s_seen = false;
    if (s_seen) Stage4Log("R0CPUCLK frame=%u own=%.2f mainRun=%.2f workerRun=%.2f ms/f arm=%d MHz pld=%d%s", g_frame, ownMs, (m - s_m) / nf / 1000.0, (w - s_w) / nf / 1000.0, scePowerGetArmClockFrequency(), g_r0Pld, b);
    if (g_r0PldAb) g_r0Pld = !g_r0Pld;
    s_seen = true; s_m = m; s_w = w;
}
static int R0MtWorker(SceSize, void*)
{
    SceKernelThreadInfo ti; memset(&ti, 0, sizeof(ti)); ti.size = sizeof(ti);
    sceKernelGetThreadInfo(sceKernelGetThreadId(), &ti);
    g_r0WkLo = (unsigned)ti.stack; g_r0WkHi = (unsigned)ti.stack + (unsigned)ti.stackSize;
    __sync_synchronize();
    Stage4Log("R0MT worker up: stack %08x..%08x", g_r0WkLo, g_r0WkHi);
    for (;;)
    {
        const unsigned long long t0 = R0NowUs();
        sceKernelWaitSema(g_mtWorkSema, 1, NULL);
        g_mtIdleUs += R0NowUs() - t0;
        __sync_synchronize();
        const int k = (int)(g_mtCompleted & 1u);
        R0MtPlayFrame(g_mtBufs[k], g_mtSubN[k]);
        __sync_synchronize();
        ++g_mtCompleted;
        sceKernelSignalSema(g_mtDoneSema, 1);
    }
    return 0;
}
static void R0MtMainIface(double ms) { g_mtPhMain[9] += ms; }
static void R0MtMainPhase(int id)
{
    const unsigned long long now = R0NowUs();
    if (id > 0 && id < 12 && g_mtPhT) g_mtPhMain[id] += (now - g_mtPhT) / 1000.0;
    g_mtPhT = now;
}

extern "C" void R0SetLastStore(int on) { g_lastStore = on; }
extern "C" void vglFramebufferNoStoreOnce(GLuint fb, int on);
static unsigned R0MtLastWorldStart(const unsigned* w, unsigned n)
{
    if (!g_lastStore || !g_rtOn || !g_rtStoreDepth || !g_worldFbo) return ~0u;
    int cur = (g_curFbo == g_worldFbo), hud = g_hudOnScreen, left = 1;
    unsigned last = ~0u;
    for (unsigned i = 0; i < n;)
    {
        const unsigned h = w[i], op = h & 0xFF, nw = h >> 8;
        const unsigned* a = w + i + 1;
        switch (op)
        {
        case MT_PRESENT: return last;
        case MT_SETRT: if (a[0] == 0) cur = (a[1] == 0) && !hud; left = 1; break;
        case MT_STRETCH: left = 1; if (a[0] == 0 || a[2] == 0) last = i; break;
        case MT_SKYPASS:
        {
            const int v = (int)a[0];
            if (v == 2) { cur = g_skyRb ? 1 : 0; left = 1; }
            else if (v == 3 || v == 5) { cur = 1; left = 1; }
            else if (v == 4) { cur = 0; left = 1; }
            else if (v > 3 && cur && left) { last = i; left = 0; }
            break;
        }
        case MT_IFACEPASS: if (a[0] && g_hudNative && (g_wres < 100 || !g_r0HudWorld)) { hud = 1; cur = 0; left = 1; } break;
        case MT_FLARE: left = 1; break;
        case MT_MOVIE: left = 1; last = i; break;
        case MT_CLEAR: case MT_DIP: case MT_DP: if (cur && left) { last = i; left = 0; } break;
        default: break;
        }
        i += 1 + nw;
    }
    return ~0u;
}
static void R0MtPlayBuf(const unsigned* w, unsigned n);

int g_r0DepthTrash = 0;
struct R0DSeg { unsigned at; unsigned char uses, clr, load, store; };
static R0DSeg g_ds[33];
static int g_dsN = 0;
static void R0MtScanDepth(const unsigned* w, unsigned n, const R0Device* d)
{
    g_dsN = 0;
    if (g_r0DepthOld || !g_lastStore || !g_rtOn || !g_rtStoreDepth || !g_worldFbo) return;
    int cur = (g_curFbo == g_worldFbo), hud = g_hudOnScreen, left = 1, m = 0;
    bool z = d->rstates_[D3DRS_ZENABLE] != 0, st = d->rstates_[D3DRS_STENCILENABLE] != 0, end = false;
    for (unsigned i = 0; i < n && !end;)
    {
        const unsigned h = w[i], op = h & 0xFF, nw = h >> 8;
        const unsigned* a = w + i + 1;
        if (!g_r0PlayOld)
        {
            R0Pld(w + i + 64);
            const unsigned kSee = 1u << MT_PRESENT | 1u << MT_RS | 1u << MT_SETRT | 1u << MT_STRETCH | 1u << MT_SKYPASS | 1u << MT_IFACEPASS | 1u << MT_FLARE | 1u << MT_MOVIE | 1u << MT_CLEAR | 1u << MT_DIP | 1u << MT_DP;
            if (!(kSee >> (op & 31) & 1)) { i += 1 + nw; continue; }
        }
        bool open = false, unsure = false;
        switch (op)
        {
        case MT_PRESENT: end = true; break;
        case MT_RS: if (a[0] == D3DRS_ZENABLE) z = a[1] != 0; else if (a[0] == D3DRS_STENCILENABLE) st = a[1] != 0; break;
        case MT_SETRT: if (a[0] == 0) cur = (a[1] == 0) && !hud; left = 1; break;
        case MT_STRETCH: left = 1; if (a[0] == 0 || a[2] == 0) { open = true; unsure = a[2] == 0; } break;
        case MT_SKYPASS:
        {
            const int v = (int)a[0];
            if (v == 2) { cur = g_skyRb ? 1 : 0; left = 1; }
            else if (v == 3 || v == 5) { cur = 1; left = 1; }
            else if (v == 4) { cur = 0; left = 1; }
            else if (v > 3 && cur && left) { open = true; left = 0; }
            unsure = m > 0;
            break;
        }
        case MT_IFACEPASS: if (a[0] && g_hudNative && (g_wres < 100 || !g_r0HudWorld)) { hud = 1; cur = 0; left = 1; } break;
        case MT_FLARE: left = 1; break;
        case MT_MOVIE: left = 1; open = unsure = true; break;
        case MT_CLEAR: case MT_DIP: case MT_DP: if (cur && left) { open = true; left = 0; } break;
        default: break;
        }
        if (open)
        {
            if (m == 32) return;
            memset(&g_ds[m], 0, sizeof(g_ds[m])); g_ds[m++].at = i;
        }
        if (m)
        {
            R0DSeg& q = g_ds[m - 1];
            if (unsure) { if (!q.clr) q.uses = 1; }
            else if (cur && (op == MT_DIP || op == MT_DP)) { if (!q.clr && (z || st)) q.uses = 1; }
            else if (cur && op == MT_CLEAR && (a[0] & 6)) { if ((a[0] & 6) == 6) q.clr = 1; else if (!q.clr) q.uses = 1; }
        }
        i += 1 + nw;
    }
    if (!end) return;
    int need = 0;
    for (int k = m - 1; k >= 0; --k)
    {
        g_ds[k].store = (unsigned char)need;
        const int in = g_ds[k].uses ? 1 : g_ds[k].clr ? 0 : (k + 1 < m ? g_ds[k + 1].load : 0);
        g_ds[k].load = (unsigned char)in;
        need |= in;
    }
    g_ds[m].at = ~0u;
    g_dsN = m;
}
static void R0MtDepthSeg(const R0DSeg& q, unsigned op)
{
    g_ddLive = 1; g_ddDraws = g_draws;
    if (vglFramebufferSceneActive(g_worldFbo)) return;
    vglFramebufferNoStoreOnce(g_worldFbo, !q.store);
    if (g_worldPend) return;
    vglFramebufferSkipDepthLoadOnce(g_worldFbo, !q.load);
    if (!q.load && g_r0DepthTrash && op != MT_CLEAR && g_curFbo == g_worldFbo)
    {
        GLboolean m; glGetBooleanv(GL_DEPTH_WRITEMASK, &m); float cz; glGetFloatv(GL_DEPTH_CLEAR_VALUE, &cz);
        const GLboolean s = glIsEnabled(GL_SCISSOR_TEST);
        glDisable(GL_SCISSOR_TEST); glDepthMask(GL_TRUE); glClearDepthf(0.0f); glClear(GL_DEPTH_BUFFER_BIT); glClearDepthf(cz); glDepthMask(m);
        if (s) glEnable(GL_SCISSOR_TEST);
        R0GlForeign();
        static unsigned s_n = 0; if (++s_n <= 5 || s_n % 1000 == 0) Stage4Log("R0DEPTHTRASH #%u frame=%u draws=%u", s_n, g_frame, g_draws);
    }
}

static unsigned g_abFrame = 0, g_abLeft = 0; static char g_abArm[24];
static int R0AbArm(int on)
{
    static decltype(g_xprogs) s_progs; static decltype(g_xshaders) s_shaders;
    static int s_old = 0;
    int* knob = 0;
    if (!strcmp(g_abArm, "none")) return 1;
    static int s_fresh = 0;
    if (!strcmp(g_abArm, "fresh")) knob = &s_fresh;
    else if (!strcmp(g_abArm, "trim")) knob = &g_r0Sm1Trim;
    else if (!strcmp(g_abArm, "half")) knob = &g_r0PsHalf;
    else if (!strcmp(g_abArm, "psopt")) { g_r0FlatTex = g_r0FogOnBake = g_atSpecial = on; knob = &s_fresh; }
    else if (!strcmp(g_abArm, "flattex")) knob = &g_r0FlatTex;
    else if (!strcmp(g_abArm, "fogon")) knob = &g_r0FogOnBake;
    else if (!strcmp(g_abArm, "atbake")) knob = &g_atSpecial;
    else if (!strcmp(g_abArm, "maskfull")) knob = &g_maskFull;
    else if (!strcmp(g_abArm, "hud")) knob = &g_r0HudWorld;
    else if (!strcmp(g_abArm, "depthold")) knob = &g_r0DepthOld;
    else if (!strcmp(g_abArm, "cost")) knob = &g_r0Cost;
    else if (!strcmp(g_abArm, "noop")) knob = &g_r0NoopOld;
    else if (!strcmp(g_abArm, "nofog")) knob = &g_r0NoFogOld;
    else if (!strcmp(g_abArm, "flareone")) knob = &g_r0FlareOne;
    else if (!strcmp(g_abArm, "haloold")) knob = &g_r0HaloOld;
    else if (!strcmp(g_abArm, "sunclear")) knob = &g_r0SunClear;
    else if (!strcmp(g_abArm, "fogps")) knob = &g_r0FogPsOld;
    else if (!strcmp(g_abArm, "flashpass")) knob = &g_r0NoFlashPass;
    else if (!strcmp(g_abArm, "lseg")) knob = &g_r0SegFull;
    else if (!strcmp(g_abArm, "lfew")) knob = &g_r0FewFull;
    else if (!strcmp(g_abArm, "partfull")) knob = &g_r0PartFull;
    else if (!strcmp(g_abArm, "lclip")) knob = &g_r0LightClipOld;
    else if (!strcmp(g_abArm, "costa")) { g_r0Cost = on ? 3 : 0; knob = &s_fresh; }
    else if (!strcmp(g_abArm, "costk")) { g_r0Cost = on ? 4 : 0; knob = &s_fresh; }
    else if (!strcmp(g_abArm, "costz")) { g_r0Cost = on ? 5 : 0; knob = &s_fresh; }
    else if (!strcmp(g_abArm, "costo")) { g_r0Cost = on ? 2 : 0; knob = &s_fresh; }
    else if (!strcmp(g_abArm, "cpuold")) knob = &g_r0CpuOld;
    if (!knob) return 0;
    if (on) { s_old = *knob; *knob = !*knob; } else *knob = s_old;
    static decltype(g_byText) s_byText; g_byText.swap(s_byText);
    memset(g_progC, 0, sizeof(g_progC)); g_xprogs.swap(s_progs); g_xshaders.swap(s_shaders);
    return 1;
}
extern "C" void R0SetAb(unsigned frame, const char* arm, unsigned count)
{
    g_abFrame = frame; g_abLeft = count ? count : 1; strncpy(g_abArm, arm, sizeof(g_abArm) - 1);
    for (unsigned i = 0; i < g_abLeft; ++i) { R0AddCapFrame(frame + 50 * i); R0AddCapFrame(frame + 50 * i + 1); }
}
static void R0MtPlayFrame(const unsigned* w, unsigned n)
{
    if (!g_abFrame && !g_r0PlayOld) { R0MtPlayBuf(w, n); return; }
    static bool s_whole = false;
    unsigned last = ~0u;
    for (unsigned i = 0; i < n; i += 1 + (w[i] >> 8)) last = w[i] & 0xFF;
    const bool whole = s_whole && last == MT_PRESENT;
    s_whole = last == MT_PRESENT;
    if (!g_abFrame || g_frame + 1 < g_abFrame) { R0MtPlayBuf(w, n); return; }
    if (!whole) Stage4Log("R0AB frame %u is not one buffer", g_frame + 1);
    if (--g_abLeft) g_abFrame += 50; else g_abFrame = 0;
    if (!whole) { R0MtPlayBuf(w, n); return; }
    unsigned char* snap = (unsigned char*)malloc(sizeof(R0Device));
    memcpy(snap, (void*)g_mtBack, sizeof(R0Device));
    const unsigned p0 = (unsigned)g_xprogs.size();
    R0MtPlayBuf(w, n);
    memcpy((void*)g_mtBack, snap, sizeof(R0Device));
    free(snap);
    R0XProgsForgetVersions(); R0GlForeign();
    const int ok = R0AbArm(1);
    R0XProgsForgetVersions(); R0GlForeign();
    R0MtPlayBuf(w, n);
    const unsigned p1 = (unsigned)g_xprogs.size();
    R0AbArm(0);
    R0XProgsForgetVersions(); R0GlForeign();
    Stage4Log("R0AB arm=%s known=%d frames %u (as built) and %u (arm) words=%u programs=%u arm programs=%u", g_abArm, ok, g_frame - 1, g_frame, n, p0, p1);
}
static void R0FlareClrNow(void)
{
    if (!g_fcPend) return;
    g_fcPend = 0;
    R0GlForeign();
    g_mtBack->Clear(0, 0, g_fcFlags, (D3DCOLOR)g_fcCol, g_fcZ, 0);
    R0GlForeign();
}

static int R0MtClearUse(const unsigned* w, unsigned n, unsigned i, unsigned flags)
{
    if (g_r0SceneOld || !g_curFbo || g_curFbo == g_worldFbo || g_curFbo == g_skyFbo) return 0;
    for (; i < n; i += 1 + (w[i] >> 8))
    {
        switch (w[i] & 0xFF)
        {
        case MT_XFORM: case MT_VSC: case MT_LIGHT: case MT_LIGHTEN: case MT_RS: case MT_TSS: case MT_SS: case MT_TEX: case MT_STREAM:
        case MT_IDX: case MT_DECL: case MT_VS: case MT_PS: case MT_PSC: case MT_VP: case MT_BUF: break;
        case MT_SETRT: return w[i + 1] == 0 && !(flags & D3DCLEAR_TARGET) ? 1 : 0;
        case MT_FLARE:
        {
            R0Texture* t = (R0Texture*)w[i + 2];
            if (!g_flareOcc || !t || !g_liveTex.count((const void*)t) || t->fbo_ != g_curFbo) return 0;
            return g_curFbo == g_flareIntFbo[0] || g_curFbo == g_flareIntFbo[1] ? 2 : 0;
        }
        default: return 0;
        }
    }
    return 0;
}

int g_r0SlowCmd = 0;
extern "C" { extern unsigned vgl_r0_lc_miss; }
static struct { double op[32]; unsigned cnt[32]; struct { float ms; unsigned op, at, vs, ps, prim; } top[8]; unsigned long long t; unsigned miss; } g_slow;
static void R0SlowMark(const R0Device* d, unsigned op, unsigned at, unsigned prim)
{
    const unsigned long long now = R0NowUs(); const float ms = (float)(now - g_slow.t) / 1000.0f; g_slow.t = now;
    g_slow.op[op & 31] += ms; ++g_slow.cnt[op & 31];
    if (ms <= g_slow.top[7].ms) return;
    int k = 7; for (; k > 0 && g_slow.top[k - 1].ms < ms; --k) g_slow.top[k] = g_slow.top[k - 1];
    g_slow.top[k].ms = ms; g_slow.top[k].op = op; g_slow.top[k].at = at; g_slow.top[k].prim = prim;
    g_slow.top[k].vs = d->curVS_ ? d->curVS_->hash : 0; g_slow.top[k].ps = d->curPS_ ? d->curPS_->hash : 0;
}
static void R0SlowEnd(unsigned n)
{
    double sum = 0.0; for (int k = 0; k < 32; ++k) sum += g_slow.op[k];
    extern void R0ThrDelta(char*, int); static char s_thr[400]; R0ThrDelta(s_thr, sizeof(s_thr));
    if (sum < g_r0SlowCmd) return;
    char b[900]; int o = 0;
    for (int k = 0; k < 32 && o < (int)sizeof(b) - 40; ++k) if (g_slow.op[k] >= 0.5) o += snprintf(b + o, sizeof(b) - o, " op%d=%.1f/%u", k, g_slow.op[k], g_slow.cnt[k]);
    o += snprintf(b + o, sizeof(b) - o, " | longest");
    for (int k = 0; k < 8 && o < (int)sizeof(b) - 80; ++k)
        if (g_slow.top[k].ms > 0.3f) o += snprintf(b + o, sizeof(b) - o, " [%.1f op%u at %u%% vs=%08x ps=%08x n=%u]", g_slow.top[k].ms, g_slow.top[k].op, g_slow.top[k].at * 100 / (n ? n : 1), g_slow.top[k].vs, g_slow.top[k].ps, g_slow.top[k].prim);
    Stage4Log("R0SLOWCMD frame=%u ms=%.1f words=%u newLayouts=%u |%s", g_frame, sum, n, vgl_r0_lc_miss - g_slow.miss, b);
    Stage4Log("R0SLOWTHR frame=%u ms of processor time since the last buffer:%s", g_frame, s_thr);
}
static void R0MtPlayBuf(const unsigned* w, unsigned n)
{
    const unsigned long long t0 = R0NowUs();
    const bool slow = g_r0SlowCmd != 0;
    if (slow) { memset(&g_slow, 0, sizeof(g_slow)); g_slow.t = t0; g_slow.miss = vgl_r0_lc_miss; }
    unsigned slowOp = 0, slowAt = 0, slowN = 0;
    R0MtScanDepth(w, n, g_mtBack);
    const unsigned r0Last = g_dsN ? ~0u : R0MtLastWorldStart(w, n);
    const R0DSeg* ds = g_dsN ? g_ds : 0;
    if (g_mtMode != 2) g_mtInPlay = 1;
    R0Device* d = g_mtBack;
    unsigned walkLo = 0;
    const bool ahead = !g_r0PlayOld;
    unsigned pi = 0;
    for (unsigned i = 0; i < n;)
    {
        const unsigned h = w[i], op = h & 0xFF, nw = h >> 8;
        const unsigned* a = w + i + 1;
        if (slow) { R0SlowMark(d, slowOp, slowAt, slowN); slowOp = op; slowAt = i; slowN = op == MT_DIP && nw > 5 ? a[5] : nw; }
        if (ahead) while (pi < n && pi < i + 160)
        {
            const unsigned* q = w + pi; const unsigned qn = q[0] >> 8;
            R0Pld(q + 64); if (qn >= 8) for (unsigned k = 8; k <= qn && k < 32; k += 8) R0Pld(q + 64 + k);
            switch (q[0] & 0xFF)
            {
            case MT_TEX: { const R0Texture* t = (const R0Texture*)q[2]; R0Pld(&t->nlevels_); R0Pld(&t->sampKey_[0]); R0Pld(&t->fmt); R0Pld(&g_kindC[((q[2] >> 4) ^ (q[2] >> 12)) & 255u]); break; }
            case MT_STREAM: { const R0VertexBuffer* b = (const R0VertexBuffer*)q[2]; R0Pld(&b->data_); R0Pld(&b->glbuf_); R0Pld(&b->slices_); break; }
            case MT_IDX: { const R0IndexBuffer* b = (const R0IndexBuffer*)q[1]; R0Pld(&b->data_); R0Pld(&b->glbuf_); break; }
            case MT_DECL: R0Pld(&((const R0Decl*)q[1])->id_); R0Pld(&((const R0Decl*)q[1])->elems); break;
            case MT_VS: R0Pld(&((const R0VShader*)q[1])->hash); R0Pld(&((const R0VShader*)q[1])->scan); break;
            case MT_PS: R0Pld(&((const R0PShader*)q[1])->hash); break;
            default: break;
            }
            pi += 1 + qn;
        }
        if (i == r0Last) { vglFramebufferNoStoreOnce(g_worldFbo, 1); ++g_lastStoreArm; }
        if (ds && i == ds->at) { R0MtDepthSeg(*ds, op); ++ds; }
        if (g_sceneLogAt && g_frame == g_sceneLogAt &&
            (op == MT_CLEAR || op == MT_SETRT || op == MT_STRETCH || op == MT_FLARE || op == MT_DP || op == MT_PHASE || op == MT_SKYPASS || op == MT_IFACEPASS))
            Stage4Log("R0OP %u op=%u a=%x %x %x %x n=%u draws=%u", i, op, nw > 0 ? a[0] : 0, nw > 1 ? a[1] : 0, nw > 2 ? a[2] : 0, nw > 3 ? a[3] : 0, nw, g_draws);
        switch (op)
        {
        case MT_CLEAR: { float z; memcpy(&z, &a[2], 4);
            const int use = R0MtClearUse(w, n, i + 1 + nw, a[0]);
            if (use == 1) { ++g_sfN[0]; break; }
            if (use == 2) { ++g_sfN[1]; g_fcPend = 1; g_fcFlags = a[0]; g_fcCol = a[1]; g_fcZ = z; break; }
            d->Clear(0, 0, a[0], (D3DCOLOR)a[1], z, 0); break; }
        case MT_SETRT: d->SetRTTex(a[0], (R0Texture*)a[1]); break;
        case MT_STRETCH:
            d->StretchTex((R0Texture*)a[0], a[1] ? (const RECT*)(a + 3) : 0, (R0Texture*)a[2], a[7] ? (const RECT*)(a + 8) : 0);
            break;
        case MT_PRESENT: if (r0Last != ~0u || g_ddLive) vglFramebufferNoStoreOnce(g_worldFbo, 0);
            if (g_ddLive) { if (!g_worldPend) vglFramebufferSkipDepthLoadOnce(g_worldFbo, 0); g_ddLive = 0; }
            d->Present(0, 0, 0, 0); g_noStoreSeen = 0; if (g_atlCensus && g_frame == 1500) R0AtlPrint(); break;
        case MT_XFORM: d->SetTransform((D3DTRANSFORMSTATETYPE)a[0], (const D3DMATRIX*)(a + 1)); break;
        case MT_VSC: d->SetVertexShaderConstantF(a[0], (const float*)(a + 2), a[1]); break;
        case MT_LIGHT: d->SetLight(a[0], (const D3DLIGHT9*)(a + 1)); break;
        case MT_LIGHTEN: d->LightEnable(a[0], (BOOL)a[1]); break;
        case MT_RS: d->SetRenderState((D3DRENDERSTATETYPE)a[0], a[1]); break;
        case MT_TSS: d->SetTextureStageState(a[0], (D3DTEXTURESTAGESTATETYPE)a[1], a[2]); break;
        case MT_SS: d->SetSamplerState(a[0], (D3DSAMPLERSTATETYPE)a[1], a[2]); break;
        case MT_TEX: d->SetTexture(a[0], (IDirect3DBaseTexture9*)a[1]); break;
        case MT_STREAM: d->SetStreamSource(a[0], (IDirect3DVertexBuffer9*)a[1], a[2], a[3]); break;
        case MT_IDX: d->SetIndices((IDirect3DIndexBuffer9*)a[0]); break;
        case MT_DECL: d->SetVertexDeclaration((IDirect3DVertexDeclaration9*)a[0]); break;
        case MT_VS: d->SetVertexShader((IDirect3DVertexShader9*)a[0]); break;
        case MT_PS: d->SetPixelShader((IDirect3DPixelShader9*)a[0]); break;
        case MT_PSC: d->SetPixelShaderConstantF(a[0], (const float*)(a + 2), a[1]); break;
        case MT_VP: d->SetViewport((const D3DVIEWPORT9*)a); break;
        case MT_DIP: d->DrawIndexedPrimitive((D3DPRIMITIVETYPE)a[0], (INT)a[1], a[2], a[3], a[4], a[5]); break;
        case MT_DP: d->DrawPrimitive((D3DPRIMITIVETYPE)a[0], a[1], a[2]); break;
        case MT_BUF:
        {
            const unsigned size = a[0] >> 1;
            if (a[0] & 1) { R0VertexBuffer* v = (R0VertexBuffer*)a[1]; if (ahead) R0CopyAhead(v->data_.data() + a[2], a + 3, size); else memcpy(v->data_.data() + a[2], a + 3, size); ++v->dirty_; }
            else { R0IndexBuffer* v = (R0IndexBuffer*)a[1]; if (ahead) R0CopyAhead(v->data_.data() + a[2], a + 3, size); else memcpy(v->data_.data() + a[2], a + 3, size); ++v->dirty_; }
            break;
        }
        case MT_PHASE: R0Phase((int)a[0]); break;
        case MT_SKYPASS: R0SetSkyPass((int)a[0]); break;
        case MT_TGTRGN: R0TargetCols((int)a[0]); break;
        case MT_IFACEPASS: R0SetIfacePass((int)a[0]); break;
        case MT_MOVIE: R0MovieDraw(); break;
        case MT_FLARE:
        {

            const unsigned* run[64]; int rn = 0; unsigned j = i;
            while (j < n && rn < 64 && (w[j] & 0xFF) == MT_FLARE && w[j + 1] == a[0] && j != r0Last) { run[rn++] = w + j + 1; j += 1 + (w[j] >> 8); }
            if (rn >= (g_r0FlareOne ? 1 : 2) && R0FlareSampleBatch(run, rn)) { i = j; continue; }
            R0FlareSample((void*)a[0], (void*)a[1], (int)a[2], (int)a[3], (int)(a[4] & 0xFFFFu), (int)(a[4] >> 16));
            R0FlareClrNow();
            break;
        }
        case MT_WALKMS: walkLo = a[0]; break;
        case MT_WALKMS | 0x80: { unsigned u[2] = { walkLo, a[0] }; double v; memcpy(&v, u, 8); R0SetWalkMs(v); break; }
        default:
            Stage4Log("R0MT bad op %u at %u/%u - replay stopped", op, i, n);
            i = n;
            continue;
        }
        i += 1 + nw;
    }
    if (slow) { R0SlowMark(d, slowOp, slowAt, slowN); R0SlowEnd(n); }
    g_mtWords += n;
    g_mtInPlay = 0;
    g_mtPlayUs += R0NowUs() - t0;
}

static void R0ItemPrint(unsigned frame)
{
    if (!g_r0ItemCount) return;
    unsigned ops = 0, other = 0, i;
    for (i = 0; i < 64; ++i) ops += g_mtOpN[i];
    for (i = MT_PHASE; i <= MT_WALKMS; ++i) other += g_mtOpN[i];
    Stage4Log("R0ITEM frame=%u ops=%u rs=%u tss=%u ss=%u tex=%u stream=%u idx=%u decl=%u vs=%u ps=%u "
              "vsc=%u vscRegs=%llu vscBytes=%llu psc=%u pscRegs=%llu pscBytes=%llu xform=%u light=%u "
              "lighten=%u dip=%u dp=%u buf=%u bufBytes=%llu clear=%u setrt=%u vp=%u misc=%u | draws=%u "
              "hash=%016llx hashS=%016llx hashC=%016llx vsup=%u vsregs=%u vsskip=%u vsmis=%u texhit=%u texmiss=%u",
              frame, ops, g_mtOpN[MT_RS], g_mtOpN[MT_TSS], g_mtOpN[MT_SS], g_mtOpN[MT_TEX],
              g_mtOpN[MT_STREAM], g_mtOpN[MT_IDX], g_mtOpN[MT_DECL], g_mtOpN[MT_VS], g_mtOpN[MT_PS],
              g_mtOpN[MT_VSC], g_mtOpVscRegs, g_mtOpVscRegs * 16ULL, g_mtOpN[MT_PSC], g_mtOpPscRegs,
              g_mtOpPscRegs * 16ULL, g_mtOpN[MT_XFORM], g_mtOpN[MT_LIGHT], g_mtOpN[MT_LIGHTEN],
              g_mtOpN[MT_DIP], g_mtOpN[MT_DP], g_mtOpN[MT_BUF], g_mtOpBufBytes, g_mtOpN[MT_CLEAR],
              g_mtOpN[MT_SETRT], g_mtOpN[MT_VP], other, g_mtHashDraws, g_mtHash, g_mtHashS, g_mtHashC,
              g_r0VsUploads, g_r0VsRegs, g_r0VsSkips, g_r0VsMismatch, g_r0TexHit, g_r0TexMiss);
    memset(g_mtOpN, 0, sizeof(g_mtOpN));
    g_mtOpVscRegs = g_mtOpPscRegs = g_mtOpBufBytes = 0;
    g_mtHash = g_mtHashS = g_mtHashC = 1469598103934665603ULL;
    g_mtHashDraws = 0;
    g_r0VsUploads = g_r0VsRegs = g_r0VsSkips = g_r0VsMismatch = 0;
    g_r0TexHit = g_r0TexMiss = 0;
}

extern "C" float g_r0PropK; extern "C" int g_r0NearFadeOff, g_r0FadeLightOld; extern int g_r0FlareOne, g_r0LightSegOld;
static unsigned g_flipN = 0, g_flipFirst = 1000; static char g_flipArms[24][64]; static int g_flipArmN = 0, g_flipCur = -1;
extern "C" { uint32_t vgl_r0_lodbias __attribute__((weak)) = 0; }
static void R0FlipKnob(const char* a, int on)
{
    #define K(n, v, x, y) if (!strcmp(a, n)) { v = on ? (x) : (y); return; }
    K("half", g_r0PsHalf, 1, 0) K("flattex", g_r0FlatTex, 1, 0) K("fogonold", g_r0FogOnBake, 0, 1) K("atbakeold", g_atSpecial, 0, 1)
    K("fogold", g_r0NoFogOld, 1, 0) K("crop", g_r0PartCropOld, 0, 1) K("lfewold", g_r0LightFewOld, 1, 0) K("flare1", g_r0FlareOne, 1, 0)
    K("haloold", g_r0HaloOld, 1, 0) K("nonear", g_r0NearFadeOff, 1, 0) K("fadelold", g_r0FadeLightOld, 1, 0) K("constold", g_r0ConstOld, 1, 0)
    K("skipat", g_skipAT, 1, 0) K("atopaque", g_atOpaque, 1, 0) K("noterr", g_terrainOn, 0, 1) K("nosky", g_skyOn, 0, 1) K("noprop", g_r0PropK, 0.0f, 1.0f)
    { extern int g_r0Aff12; K("aff12", g_r0Aff12, 1, 0) }
    { extern int g_r0Core2; K("core2", g_r0Core2, 1, 0) }
    { extern int g_r0FogPowOld; K("fogpowold", g_r0FogPowOld, 1, 0) }
    { extern int g_r0StarJoinOld, g_r0StarOld; K("starjoinold", g_r0StarJoinOld, 1, 0) K("starold", g_r0StarOld, 1, 0) }
    K("smallmip", vgl_r0_lodbias, 63u, 0u)
    { extern int g_r0SceneOld; K("sceneold", g_r0SceneOld, 1, 0) }
    K("nowater", g_noWaterRefl, 1, 0) K("depthold", g_r0DepthOld, 1, 0) K("wres60", g_flipWres, 60, 80) K("wres100", g_flipWres, 100, 80)
    #undef K
    static int s_l = 0; if (on && s_l++ < 5) Stage4Log("R0FLIP unknown arm %s", a);
}
static void R0FlipSet(int k, int on)
{
    char b[64]; strcpy(b, g_flipArms[k]);
    for (char* p = strtok(b, "+"); p; p = strtok(0, "+")) R0FlipKnob(p, on);
}
extern "C" void R0SetFlip(const char* spec)
{
    char b[600]; size_t n = strcspn(spec, " "); if (n >= sizeof(b)) return; memcpy(b, spec, n); b[n] = 0;
    char* save = 0; char* p = strtok_r(b, ",", &save); g_flipN = p ? atoi(p) : 0;
    while ((p = strtok_r(0, ",", &save)) && g_flipArmN < 24) { strncpy(g_flipArms[g_flipArmN++], p, 63); if (strstr(p, "crop")) { extern int g_r0PartMaskAlways; g_r0PartMaskAlways = 1; } }
    if (!g_flipArmN || g_flipN < 60) g_flipN = 0;
    g_r0FlipOn = g_flipN != 0;
}
static void R0FlipTick(unsigned frame, unsigned long long now)
{
    static unsigned long long s_last = 0, s_wait = 0; static double s_f = 0, s_o = 0, s_g = 0, s_c = 0, s_f2 = 0; static unsigned s_n = 0;
    extern volatile uint32_t vgl_r0_gpub_us_last;
    static unsigned long long s_play = 0; static double s_r = 0;
    if (!g_flipN || frame < g_flipFirst) { s_last = now; s_wait = g_mtWaitAll; s_play = g_mtPlayUs; return; }
    const unsigned q = (frame - g_flipFirst) % g_flipN, ph = ((frame - g_flipFirst) / g_flipN) % (2 * g_flipArmN);
    static unsigned s_sk = 0; if (q == 39) s_sk = g_asyncSkips;
    if (q >= 40)
    {
        const double f = (now - s_last) / 1000.0, w = (g_mtWaitAll - s_wait) / 1000.0; const unsigned long long pl = g_mtPlayUs;
        s_r += (pl >= s_play ? pl - s_play : pl) / 1000.0;
        s_f += f; s_f2 += f * f; s_o += f - w; s_g += vgl_r0_gpub_us_last / 1000.0; ++s_n;
    }
    s_last = now; s_wait = g_mtWaitAll; s_play = g_mtPlayUs;
    if (q == g_flipN - 1)
    {
        if (s_n) Stage4Log("R0FLIP frame=%u phase=%u arm=%s n=%u frame=%.2f own=%.2f gpuB=%.2f skip=%u pend=%d replay=%.2f", frame, (frame - g_flipFirst) / g_flipN, g_flipCur < 0 ? "base" : g_flipArms[g_flipCur], s_n, s_f / s_n, s_o / s_n, s_g / s_n, g_asyncSkips - s_sk, (int)(g_asyncQueued - g_asyncDone), s_r / s_n);
        s_r = s_f = s_o = s_g = s_f2 = 0; s_n = 0;
        const unsigned nx = (ph + 1) % (2 * g_flipArmN);
        if (g_flipCur >= 0) { R0FlipSet(g_flipCur, 0); g_flipCur = -1; }
        if (nx & 1) { g_flipCur = nx / 2; R0FlipSet(g_flipCur, 1); }
    }
}

class R0Front : public FakeD3DDevice
{
public:
    explicit R0Front(R0Device* b) : b_(b)
    {
        memcpy(rs_, b->rstates_, sizeof(rs_));
        memcpy(tss_, b->tstates_, sizeof(tss_));
        memcpy(ss_, b->sstates_, sizeof(ss_));
        memset(tex_, 0, sizeof(tex_));
        memset(texId_, 0, sizeof(texId_));
        memset(pidAddr_, 0, sizeof(pidAddr_));
        pidN_ = 0;
        memset(hstream_, 0, sizeof(hstream_));
        memset(hstreamOff_, 0, sizeof(hstreamOff_));
        memset(hstreamStride_, 0, sizeof(hstreamStride_));
        memset(hvsc_, 0, sizeof(hvsc_));
        memset(hpsc_, 0, sizeof(hpsc_));
        memset(&hvp_, 0, sizeof(hvp_));
        hidx_ = hdecl_ = hvs_ = hps_ = 0;
        b->GetTransform(D3DTS_WORLD, &w_);
        b->GetTransform(D3DTS_VIEW, &v_);
        b->GetTransform(D3DTS_PROJECTION, &p_);
    }

    unsigned PtrId(unsigned addr)
    {
        if (!addr || (!g_r0ItemCount && !g_r0CpuOld)) return 0;
        unsigned slot = (addr * 2654435761u) & 1023u;
        for (unsigned i = 0; i < 1024u; ++i, slot = (slot + 1) & 1023u)
        {
            if (!pidAddr_[slot]) { pidAddr_[slot] = addr; return pidId_[slot] = ++pidN_; }
            if (pidAddr_[slot] == addr) return pidId_[slot];
        }
        ++g_ptrFull;
        return 0;
    }

    unsigned long long StateHashState() const
    {
        unsigned long long h = 1469598103934665603ULL;
        h = R0HashBlock(h, rs_, sizeof(rs_));
        h = R0HashBlock(h, tss_, sizeof(tss_));
        h = R0HashBlock(h, ss_, sizeof(ss_));
        h = R0HashBlock(h, texId_, sizeof(texId_));
        h = R0HashBlock(h, hstream_, sizeof(hstream_));
        h = R0HashBlock(h, hstreamOff_, sizeof(hstreamOff_));
        h = R0HashBlock(h, hstreamStride_, sizeof(hstreamStride_));
        h = R0HashMix(h, hidx_);
        h = R0HashMix(h, hdecl_);
        h = R0HashMix(h, hvs_);
        h = R0HashMix(h, hps_);
        h = R0HashBlock(h, &hvp_, sizeof(hvp_));
        return h;
    }
    unsigned long long StateHashConst() const
    {
        unsigned long long h = 1469598103934665603ULL;
        h = R0HashBlock(h, &w_, sizeof(w_));
        h = R0HashBlock(h, &v_, sizeof(v_));
        h = R0HashBlock(h, &p_, sizeof(p_));
        h = R0HashBlock(h, hvsc_, sizeof(hvsc_));
        float ps[32][4]; memcpy(ps, hpsc_, sizeof(ps)); ps[0][0] = ps[0][1] = 0.0f;
        h = R0HashBlock(h, ps, sizeof(ps));
        return h;
    }
    void HashDraw()
    {
        if (!g_r0ItemCount) return;
        ++g_mtHashDraws;
        g_mtHashS ^= StateHashState();
        g_mtHashS *= 1099511628211ULL;
        g_mtHashC ^= StateHashConst();
        g_mtHashC *= 1099511628211ULL;
        g_mtHash = g_mtHashS ^ (g_mtHashC * 1099511628211ULL);
    }

    STDMETHOD(CreateTexture)(UINT Width, UINT Height, UINT Levels, DWORD Usage, D3DFORMAT Format,
                             D3DPOOL Pool, IDirect3DTexture9** ppTexture, HANDLE* h)
    { R0MtDrain(); return b_->CreateTexture(Width, Height, Levels, Usage, Format, Pool, ppTexture, h); }
    STDMETHOD(CreateCubeTexture)(UINT EdgeLength, UINT Levels, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool,
                                 IDirect3DCubeTexture9** pp, HANDLE* h)
    { R0MtDrain(); return b_->CreateCubeTexture(EdgeLength, Levels, Usage, Format, Pool, pp, h); }
    STDMETHOD(CreateVolumeTexture)(UINT Width, UINT Height, UINT Depth, UINT Levels, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool,
                                   IDirect3DVolumeTexture9** pp, HANDLE* h)
    { R0MtDrain(); return b_->CreateVolumeTexture(Width, Height, Depth, Levels, Usage, Format, Pool, pp, h); }
    STDMETHOD(CreateVertexBuffer)(UINT Length, DWORD Usage, DWORD Fvf, D3DPOOL Pool, IDirect3DVertexBuffer9** ppVB, HANDLE* h)
    { return b_->CreateVertexBuffer(Length, Usage, Fvf, Pool, ppVB, h); }
    STDMETHOD(CreateIndexBuffer)(UINT Length, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, IDirect3DIndexBuffer9** ppIB, HANDLE* h)
    { return b_->CreateIndexBuffer(Length, Usage, Format, Pool, ppIB, h); }
    STDMETHOD(CreateVertexDeclaration)(CONST D3DVERTEXELEMENT9* pElements, IDirect3DVertexDeclaration9** ppDecl)
    { return b_->CreateVertexDeclaration(pElements, ppDecl); }
    STDMETHOD(CreateVertexShader)(CONST DWORD* f, IDirect3DVertexShader9** pp) { R0MtDrain(); return b_->CreateVertexShader(f, pp); }
    STDMETHOD(CreateQuery)(D3DQUERYTYPE t, IDirect3DQuery9** pp) { return b_->CreateQuery(t, pp); }
    STDMETHOD(CreatePixelShader)(CONST DWORD* f, IDirect3DPixelShader9** pp) { R0MtDrain(); return b_->CreatePixelShader(f, pp); }

    STDMETHOD(BeginScene)() { return 0; }
    STDMETHOD(EndScene)() { return 0; }
    STDMETHOD(Clear)(DWORD, CONST D3DRECT*, DWORD Flags, D3DCOLOR Color, float Z, DWORD)
    { unsigned* a = R0MtPut(MT_CLEAR, 3); a[0] = Flags; a[1] = (unsigned)Color; memcpy(&a[2], &Z, 4); return 0; }
    STDMETHOD(GetRenderTarget)(DWORD i, IDirect3DSurface9** pp) { return b_->GetRenderTarget(i, pp); }
    STDMETHOD(GetBackBuffer)(UINT a, UINT b, D3DBACKBUFFER_TYPE t, IDirect3DSurface9** pp) { return b_->GetBackBuffer(a, b, t, pp); }
    STDMETHOD(SetRenderTarget)(DWORD idx, IDirect3DSurface9* pSurf)
    { unsigned* a = R0MtPut(MT_SETRT, 2); a[0] = idx; a[1] = (unsigned)R0SurfTexFind(pSurf); if (idx == 0) g_frontRt = (R0Texture*)a[1]; return 0; }
    STDMETHOD(SetDepthStencilSurface)(IDirect3DSurface9*) { return 0; }
    STDMETHOD(StretchRect)(IDirect3DSurface9* pSrc, CONST RECT* sr, IDirect3DSurface9* pDst, CONST RECT* dr, D3DTEXTUREFILTERTYPE)
    {
        if (g_flareDrainTest) R0MtDrain();
        unsigned* a = R0MtPut(MT_STRETCH, 12);
        a[0] = (unsigned)R0SurfTexFind(pSrc); a[1] = sr ? 1u : 0u; a[2] = (unsigned)R0SurfTexFind(pDst);
        if (sr) memcpy(a + 3, sr, 16); else memset(a + 3, 0, 16);
        a[7] = dr ? 1u : 0u;
        if (dr) memcpy(a + 8, dr, 16); else memset(a + 8, 0, 16);
        return 0;
    }
    STDMETHOD(Present)(CONST RECT*, CONST RECT*, HWND, CONST RGNDATA*)
    {
        R0FixClkFrame(); R0ThrDiagFrame();
        R0ItemPrint(g_mtFrontFrame + 1);
        R0MtPut(MT_PRESENT, 0); R0MtSlowSet();
        if (g_mtMode == 2)
        {
            R0NewWrapFlush();

            R0PadTick(++g_mtFrontFrame);
            if (g_gcovAt && g_mtFrontFrame == g_gcovAt) R0GcovDump();
            if (g_r0SlowCmd) { extern void R0ThrAddMain(); static bool s_a = false; if (!s_a) { s_a = true; R0ThrAddMain(); } }
            R0MtSubmit();
            R0FlipTick(g_mtFrontFrame, R0NowUs());
        }
        else R0MtPlay();

        const unsigned long long now = R0NowUs();
        if (g_mtLastPresentUs) g_mtMainUs += now - g_mtLastPresentUs;
        g_mtLastPresentUs = now;
        if (++g_mtFrames >= 300)
        {
            const double nf = (double)g_mtFrames;
            Stage4Log("R0MT frame=%u mode=%d main=%.2fms/f replay=%.2fms/f mainWait=%.2fms/f workerIdle=%.2fms/f stream=%.1fKB/f cmds=%.0f/f buf=%.1fKB/f drains=%llu unifSkip=%.0f/f | mainPh sky=%.2f scene=%.2f flush=%.2f iface=%.2f",
                      g_frame, g_mtMode, g_mtMainUs / nf / 1000.0, g_mtPlayUs / nf / 1000.0, g_mtWaitUs / nf / 1000.0,
                      g_mtIdleUs / nf / 1000.0, g_mtWords * 4.0 / nf / 1024.0,
                      g_mtCmds / nf, g_mtBufBytes / nf / 1024.0, g_mtDrains, g_unifSkipRegs / nf,
                      g_mtPhMain[3] / nf, g_mtPhMain[5] / nf, g_mtPhMain[7] / nf, g_mtPhMain[9] / nf);
            {

                static const char* const kPhM[11] = {"", "sceneUpd", "lights", "sky", "terrain", "scene", "fx", "flush", "frameEnd", "iface", "present"};
                g_mtPhMain[8] -= g_mtPhMain[9] + g_mtWaitUs / 1000.0;
                char b[900]; int o = 0; b[0] = 0;
                for (int i = 1; i < 11; ++i) o += snprintf(b + o, sizeof(b) - o, " %s=%.2f", kPhM[i], g_mtPhMain[i] / nf);
                o += snprintf(b + o, sizeof(b) - o, " |");
                Stage4ProfCpuText(b + o, (int)sizeof(b) - o, nf);
                Stage4Log("R0CPU frame=%u lvl=%s own=%.2f |%s | heap ops=%.0f walk=%.0f max=%u", g_frame, R0LvlName(), (g_mtMainUs - g_mtWaitUs) / nf / 1000.0, b,
                          g_r0HpOps / nf, g_r0HpWalk / nf, g_r0HpMax);
                R0CpuDiagLine(nf, (g_mtMainUs - g_mtWaitUs) / nf / 1000.0);
                R0ThreadProfLine(nf);
                g_r0HpOps = g_r0HpWalk = g_r0HpMax = 0;
                if (g_r0CpuVerify) Stage4Log("R0CPUVERIFY frame=%u grid=%u different=%u | boxes cut=%u different=%u", g_frame, g_r0VfGrid, g_r0VfGridBad, g_r0VfBox, g_r0VfBoxBad);
                if (g_r0CpuVerify) Stage4Log("R0CPUVERIFY frame=%u matrices=%u different=%u denormal=%u | pairs=%u different=%u | constants=%u different=%u", g_frame, g_r0VfN, g_r0VfBad, g_r0VfTiny, g_r0VfPair, g_r0VfPairBad, g_r0VfConst, g_r0VfConstBad);
                if (g_r0CpuOld) Stage4Log("R0PTRID frame=%u ids=%u fullScans=%.0f/f", g_frame, pidN_, g_ptrFull / nf);
                g_ptrFull = 0;
            }

            Stage4Log("R0MTPOOL frame=%u capKB=%.0f peakKB=%.1f peakPct=%.1f", g_frame,
                      g_mtCap * 4.0 / 1024.0, g_mtPeakWords * 4.0 / 1024.0,
                      g_mtCap ? 100.0 * g_mtPeakWords / (double)g_mtCap : 0.0);
            if (g_r0RecVerify) Stage4Log("R0RECVERIFY frame=%u calls=%u different=%u", g_frame, g_rvN, g_rvBad);
            g_mtPeakWords = 0;
            g_mtFrames = 0; g_mtMainUs = g_mtPlayUs = g_mtWords = g_mtCmds = g_mtBufBytes = g_mtDrains = 0;
            g_mtWaitUs = g_mtIdleUs = 0; g_unifSkipRegs = 0;
            memset(g_mtPhMain, 0, sizeof(g_mtPhMain));
        }
        return 0;
    }

    STDMETHOD(SetTransform)(D3DTRANSFORMSTATETYPE State, CONST D3DMATRIX* pMatrix)
    {
        if (!pMatrix) return 0;
        if (State == D3DTS_WORLD) w_ = *pMatrix;
        else if (State == D3DTS_VIEW) v_ = *pMatrix;
        else if (State == D3DTS_PROJECTION) p_ = *pMatrix;
        unsigned* a = R0MtPutF(MT_XFORM, 17); a[0] = (unsigned)State; memcpy(a + 1, pMatrix, 64);
        return 0;
    }
    STDMETHOD(GetTransform)(D3DTRANSFORMSTATETYPE State, D3DMATRIX* pMatrix)
    {
        if (!pMatrix) return 0;
        memset(pMatrix, 0, sizeof(*pMatrix));
        if (State == D3DTS_WORLD) *pMatrix = w_;
        else if (State == D3DTS_VIEW) *pMatrix = v_;
        else if (State == D3DTS_PROJECTION) *pMatrix = p_;
        return 0;
    }

    HRESULT VscFast(UINT Start, const float* pData, UINT Count)
    {
        unsigned m[4]; m[3] = 0;
        R0DiffMask(hvsc_ + Start, pData, Count, m);
        const UINT end = Start + Count;

        if (Start <= 16 && end > 18) m[0] |= 7u << (16 - Start);
        if (Start <= 24 && end > 19)
        {
            const UINT lo = (Start > 19 ? Start : 19) - Start, hi = (end < 25 ? end : 25) - Start;
            if (!(m[0] & (((1u << (hi - lo)) - 1u) << lo))) m[0] |= 1u << lo;
        }
        static float s_was[128][4]; const unsigned n0 = g_mtC.n, c0 = g_mtSubmitted;
        if (__builtin_expect(g_r0RecVerify, 0)) memcpy(s_was, hvsc_, sizeof(s_was));
        UINT kept = 0;
        if (m[0] | m[1] | m[2])
        {
            const unsigned a0 = m[0], a1 = m[1], a2 = m[2];
            m[0] = a0 | ((a0 << 1) & ((a0 >> 1) | (a1 << 31)));
            m[1] = a1 | (((a1 << 1) | (a0 >> 31)) & ((a1 >> 1) | (a2 << 31)));
            m[2] = a2 | (((a2 << 1) | (a1 >> 31)) & (a2 >> 1));
            for (unsigned w = 0; w < 3;)
            {
                if (!m[w]) { ++w; continue; }
                const unsigned b = (unsigned)__builtin_ctz(m[w]), i = w * 32 + b;
                unsigned inv = ~(m[w] >> b), l = inv ? (unsigned)__builtin_ctz(inv) : 32u;
                if (b + l >= 32)
                {
                    l = 32 - b; m[w] = 0; ++w;
                    while (m[w] == ~0u) { l += 32; m[w] = 0; ++w; }
                    if (m[w] & 1) { const unsigned t = (unsigned)__builtin_ctz(~m[w]); l += t; m[w] &= ~((1u << t) - 1u); }
                }
                else m[w] &= ~(((1u << l) - 1u) << b);
                unsigned* a = R0MtPutF(MT_VSC, 2 + l * 4); a[0] = Start + i; a[1] = l; a += 2;
                const float* s = pData + i * 4; float* o = hvsc_[Start + i];
                for (unsigned k = 0; k < l; ++k, a += 4, s += 4, o += 4) { const uint8x16_t q = vld1q_u8((const uint8_t*)s); vst1q_u8((uint8_t*)a, q); vst1q_u8((uint8_t*)o, q); }
                kept += l;
            }
        }
        g_unifSkipRegs += Count - kept;
        if (__builtin_expect(g_r0RecVerify, 0) && c0 == g_mtSubmitted) VscVerify(s_was, Start, pData, Count, g_mtC.w + n0, g_mtC.n - n0);
        return 0;
    }

    __attribute__((noinline)) void VscVerify(float (*was)[4], UINT Start, const float* pData, UINT n, const unsigned* got, unsigned gotN)
    {
        static unsigned out[96 * 8]; unsigned o = 0; unsigned char need[96];
        for (UINT i = 0; i < n; ++i) need[i] = memcmp(was[Start + i], pData + i * 4, 16) != 0;
        if (Start <= 16 && Start + n > 18) need[16 - Start] = need[17 - Start] = need[18 - Start] = 1;
        if (Start <= 24 && Start + n > 19)
        {
            const UINT lo = (Start > 19 ? Start : 19) - Start, hi = ((Start + n < 25) ? Start + n : 25) - Start;
            bool any = false; for (UINT i = lo; i < hi; ++i) any |= need[i] != 0;
            if (!any && lo < hi) need[lo] = 1;
        }
        memcpy(was[Start], pData, n * 16);
        for (UINT i = 0; i < n;)
        {
            if (!need[i]) { ++i; continue; }
            UINT e = i + 1;
            for (;;) { while (e < n && need[e]) ++e; if (e + 1 < n && need[e + 1]) { e += 2; continue; } break; }
            out[o] = MT_VSC | ((2 + (e - i) * 4) << 8); out[o + 1] = Start + i; out[o + 2] = e - i; memcpy(out + o + 3, pData + i * 4, (e - i) * 16);
            o += 3 + (e - i) * 4; i = e;
        }
        ++g_rvN;
        if (o != gotN || memcmp(out, got, o * 4) || memcmp(was, hvsc_, sizeof(hvsc_)))
            if (++g_rvBad <= 20) Stage4Log("R0RECVERIFY start=%u n=%u old=%u new=%u words wrong=1", Start, n, o, gotN);
    }
    STDMETHOD(SetVertexShaderConstantF)(UINT Start, CONST float* pData, UINT Count)
    {
        if (!pData || !Count) return 0;

        if (!g_mtC.slow && Start < 96 && Count <= 96 - Start) return VscFast(Start, pData, Count);
        if (g_unifDedup && Start < 96)
        {
            const UINT n = (Start + Count > 96) ? 96 - Start : Count;
            unsigned char need[96];
            if (g_r0CmpOld) for (UINT i = 0; i < n; ++i) need[i] = memcmp(hvsc_[Start + i], pData + i * 4, 16) != 0;
            else if (g_r0ConstOld) for (UINT i = 0; i < n; ++i) need[i] = !R0Same16(hvsc_[Start + i], pData + i * 4);
            else
            {

                UINT i = 0;
                for (; i + 8 <= n; i += 8)
                {
                    const uint32_t* a = (const uint32_t*)hvsc_[Start + i]; const uint32_t* b = (const uint32_t*)(pData + i * 4);
                    uint32x4_t d = veorq_u32(vld1q_u32(a), vld1q_u32(b));
                    for (int q = 1; q < 8; ++q) d = vorrq_u32(d, veorq_u32(vld1q_u32(a + q * 4), vld1q_u32(b + q * 4)));
                    const uint32x2_t e = vorr_u32(vget_low_u32(d), vget_high_u32(d));
                    if (vget_lane_u64(vreinterpret_u64_u32(e), 0) == 0) { memset(need + i, 0, 8); continue; }
                    for (UINT q = i; q < i + 8; ++q) need[q] = !R0Same16(hvsc_[Start + q], pData + q * 4);
                }
                for (; i < n; ++i) need[i] = !R0Same16(hvsc_[Start + i], pData + i * 4);
                if (__builtin_expect(g_r0CpuVerify, 0))
                    for (UINT q = 0; q < n; ++q) { ++g_r0VfConst; if ((need[q] != 0) != (memcmp(hvsc_[Start + q], pData + q * 4, 16) != 0)) ++g_r0VfConstBad; }
            }
            if (Start <= 16 && Start + Count > 18) need[16 - Start] = need[17 - Start] = need[18 - Start] = 1;
            if (Start <= 24 && Start + Count > 19)
            {
                const UINT lo = (Start > 19 ? Start : 19) - Start, hi = ((Start + n < 25) ? Start + n : 25) - Start;
                bool any = false;
                for (UINT i = lo; i < hi; ++i) any |= need[i] != 0;
                if (!any && lo < hi) need[lo] = 1;
            }
            const UINT nm = (Start + Count > 128) ? 128 - Start : Count;
            memcpy(hvsc_[Start], pData, nm * 16);
            UINT kept = 0;
            for (UINT i = 0; i < n;)
            {
                if (!need[i]) { ++i; continue; }
                UINT e = i + 1;
                for (;;)
                {
                    while (e < n && need[e]) ++e;
                    if (e + 1 < n && need[e + 1]) { e += 2; continue; }
                    break;
                }
                unsigned* a = R0MtPut(MT_VSC, 2 + (e - i) * 4); a[0] = Start + i; a[1] = e - i; memcpy(a + 2, pData + i * 4, (e - i) * 16);
                kept += e - i;
                i = e;
            }
            g_unifSkipRegs += Count - kept;
            if (g_r0ItemCount) g_mtOpVscRegs += kept;
            return 0;
        }
        unsigned* a = R0MtPut(MT_VSC, 2 + Count * 4); a[0] = Start; a[1] = Count; memcpy(a + 2, pData, Count * 16);
        if (Start < 128 && Count)
        {
            const UINT n = (Start + Count > 128) ? 128 - Start : Count;
            memcpy(hvsc_[Start], pData, n * 16);
        }
        if (g_r0ItemCount) g_mtOpVscRegs += Count;
        return 0;
    }
    STDMETHOD(SetPixelShaderConstantF)(UINT Start, CONST float* pData, UINT Count)
    {
        if (!pData || !Count) return 0;

        if (g_unifDedup)
        {
            if (!g_mtC.slow && Count == 1 && Start < 8)
            {
                if (R0Same16(hpsc_[Start], pData)) { ++g_unifSkipRegs; return 0; }
                unsigned* a = R0MtPutF(MT_PSC, 6); a[0] = Start; a[1] = 1;
                R0Copy16(a + 2, pData); R0Copy16(hpsc_[Start], pData);
                return 0;
            }
            UINT s = 0, e = (Start >= 8) ? 0 : (Start + Count > 8) ? 8 - Start : Count;
            while (s < e && !memcmp(hpsc_[Start + s], pData + s * 4, 16)) ++s;
            while (e > s && !memcmp(hpsc_[Start + e - 1], pData + (e - 1) * 4, 16)) --e;
            if (Start < 32) { const UINT nm = (Start + Count > 32) ? 32 - Start : Count; memcpy(hpsc_[Start], pData, nm * 16); }
            g_unifSkipRegs += Count - (e - s);
            if (s == e) return 0;
            Start += s; pData += s * 4; Count = e - s;
        }
        unsigned* a = R0MtPut(MT_PSC, 2 + Count * 4); a[0] = Start; a[1] = Count; memcpy(a + 2, pData, Count * 16);
        if (Start < 32 && Count)
        {
            const UINT n = (Start + Count > 32) ? 32 - Start : Count;
            memcpy(hpsc_[Start], pData, n * 16);
        }
        if (g_r0ItemCount) g_mtOpPscRegs += Count;
        return 0;
    }
    STDMETHOD(SetLight)(DWORD Index, CONST D3DLIGHT9* pLight)
    {
        if (!pLight) return 0;
        const unsigned nw = (sizeof(D3DLIGHT9) + 3) / 4;
        unsigned* a = R0MtPutF(MT_LIGHT, 1 + nw); a[0] = Index; memcpy(a + 1, pLight, sizeof(D3DLIGHT9));
        return 0;
    }
    STDMETHOD(LightEnable)(DWORD Index, BOOL Enable) { unsigned* a = R0MtPutF(MT_LIGHTEN, 2); a[0] = Index; a[1] = Enable ? 1u : 0u; return 0; }

    STDMETHOD(SetRenderState)(D3DRENDERSTATETYPE State, DWORD Value)
    {
        if ((unsigned)State < 256) { if (rs_[State] == Value && !g_mtC.slow) return 0; rs_[State] = Value; }
        unsigned* a = R0MtPutF(MT_RS, 2); a[0] = (unsigned)State; a[1] = Value;
        return 0;
    }
    STDMETHOD(GetRenderState)(D3DRENDERSTATETYPE State, DWORD* pValue)
    { if (pValue) *pValue = ((unsigned)State < 256) ? rs_[State] : 0; return 0; }

    STDMETHOD(Reset)(D3DPRESENT_PARAMETERS* pp)
    {
        if (R0MtRec()) R0MtDrain();
        b_->Reset(pp);
        memcpy(rs_, b_->rstates_, sizeof(rs_));
        memcpy(tss_, b_->tstates_, sizeof(tss_));
        memcpy(ss_, b_->sstates_, sizeof(ss_));
        return 0;
    }
    STDMETHOD(SetTextureStageState)(DWORD Stage, D3DTEXTURESTAGESTATETYPE Type, DWORD Value)
    {
        if (Stage < 8 && (unsigned)Type < 32) { if (tss_[Stage][Type] == Value && !g_mtC.slow) return 0; tss_[Stage][Type] = Value; }
        unsigned* a = R0MtPutF(MT_TSS, 3); a[0] = Stage; a[1] = (unsigned)Type; a[2] = Value;
        return 0;
    }
    STDMETHOD(GetTextureStageState)(DWORD Stage, D3DTEXTURESTAGESTATETYPE Type, DWORD* pValue)
    { if (pValue) *pValue = (Stage < 8 && (unsigned)Type < 32) ? tss_[Stage][Type] : 0; return 0; }
    STDMETHOD(SetSamplerState)(DWORD Sampler, D3DSAMPLERSTATETYPE Type, DWORD Value)
    {
        if (Sampler < 8 && (unsigned)Type < 16) { if (ss_[Sampler][Type] == Value && !g_mtC.slow) return 0; ss_[Sampler][Type] = Value; }
        unsigned* a = R0MtPutF(MT_SS, 3); a[0] = Sampler; a[1] = (unsigned)Type; a[2] = Value;
        return 0;
    }
    STDMETHOD(GetSamplerState)(DWORD Sampler, D3DSAMPLERSTATETYPE Type, DWORD* pValue)
    { if (pValue) *pValue = (Sampler < 8 && (unsigned)Type < 16) ? ss_[Sampler][Type] : 0; return 0; }
    STDMETHOD(SetTexture)(DWORD Stage, IDirect3DBaseTexture9* pTexture)
    {
        if (Stage < 4) { tex_[Stage] = pTexture; texId_[Stage] = PtrId((unsigned)pTexture); }
        unsigned* a = R0MtPutF(MT_TEX, 2); a[0] = Stage; a[1] = (unsigned)pTexture;
        return 0;
    }
    STDMETHOD(GetTexture)(DWORD Stage, IDirect3DBaseTexture9** ppTexture)
    {
        if (!ppTexture) return 0;
        IDirect3DBaseTexture9* t = (Stage < 4) ? tex_[Stage] : 0;
        if (t && !R0TexAlive(t)) t = 0;
        if (t) t->AddRef();
        *ppTexture = t;
        return 0;
    }
    STDMETHOD(SetStreamSource)(UINT Stream, IDirect3DVertexBuffer9* pStreamData, UINT OffsetInBytes, UINT Stride)
    {
        if (pStreamData && Stream == 0) ((R0VertexBuffer*)pStreamData)->mtRef_ = 1;
        unsigned* a = R0MtPutF(MT_STREAM, 4); a[0] = Stream; a[1] = (unsigned)pStreamData; a[2] = OffsetInBytes; a[3] = Stride;
        if (Stream < 4) { hstream_[Stream] = PtrId((unsigned)pStreamData); hstreamOff_[Stream] = OffsetInBytes; hstreamStride_[Stream] = Stride; }
        return 0;
    }
    STDMETHOD(SetIndices)(IDirect3DIndexBuffer9* pIndexData)
    {
        if (pIndexData) ((R0IndexBuffer*)pIndexData)->mtRef_ = 1;
        unsigned* a = R0MtPutF(MT_IDX, 1); a[0] = (unsigned)pIndexData;
        hidx_ = PtrId((unsigned)pIndexData);
        return 0;
    }
    STDMETHOD(SetVertexDeclaration)(IDirect3DVertexDeclaration9* pDecl) { unsigned* a = R0MtPutF(MT_DECL, 1); a[0] = (unsigned)pDecl; hdecl_ = PtrId((unsigned)pDecl); return 0; }
    STDMETHOD(SetVertexShader)(IDirect3DVertexShader9* p) { unsigned* a = R0MtPutF(MT_VS, 1); a[0] = (unsigned)p; hvs_ = PtrId((unsigned)p); return 0; }
    STDMETHOD(SetPixelShader)(IDirect3DPixelShader9* p) { unsigned* a = R0MtPutF(MT_PS, 1); a[0] = (unsigned)p; hps_ = PtrId((unsigned)p); return 0; }
    STDMETHOD(SetViewport)(CONST D3DVIEWPORT9* pViewport)
    {
        if (!pViewport) return 0;
        unsigned* a = R0MtPut(MT_VP, 6); memcpy(a, pViewport, 24);
        hvp_ = *pViewport;
        return 0;
    }
    STDMETHOD(DrawIndexedPrimitive)(D3DPRIMITIVETYPE Type, INT Base, UINT MinV, UINT NumV, UINT Start, UINT Prims)
    {
        HashDraw();
        unsigned* a = R0MtPutF(MT_DIP, 6);
        a[0] = (unsigned)Type; a[1] = (unsigned)Base; a[2] = MinV; a[3] = NumV; a[4] = Start; a[5] = Prims;
        R0BonePrevClear();
        return 0;
    }
    STDMETHOD(DrawPrimitive)(D3DPRIMITIVETYPE Type, UINT StartVertex, UINT Prims)
    { HashDraw(); unsigned* a = R0MtPutF(MT_DP, 3); a[0] = (unsigned)Type; a[1] = StartVertex; a[2] = Prims; return 0; }

    STDMETHOD_(ULONG, Release)()
    {
        if (refCount <= 1)
        {
            R0MtDrain();

            R0ResLog("dev-end");
            g_mtActive = 0;
            g_mtBack = 0;
            R0Device* b = b_; b_ = 0;
            FakeD3DDevice::Release();
            if (b) b->Release();
            return 0;
        }
        return FakeD3DDevice::Release();
    }

private:
    R0Device* b_;
    DWORD rs_[256];
    DWORD tss_[8][32];
    DWORD ss_[8][16];
    IDirect3DBaseTexture9* tex_[4];
    D3DMATRIX w_, v_, p_;

    unsigned texId_[4];
    unsigned pidAddr_[1024], pidId_[1024], pidN_;
    unsigned hstream_[4], hstreamOff_[4], hstreamStride_[4];
    unsigned hidx_, hdecl_, hvs_, hps_;
    float hvsc_[128][4];
    float hpsc_[32][4];
    D3DVIEWPORT9 hvp_;
};

extern "C" {

void R0ResLog(const char* tag)
{
    struct mallinfo mi = mallinfo();
    unsigned dsPlaying = 0;
    const unsigned dsBufs = R0DSLive(&dsPlaying);
    Stage4Log("R0RES tag=%s frame=%u tex=%d cube=%d vb=%d ib=%d prog=%u shaders=%u/%u texGL=%u texFreedGL=%u cubeGL=%u cubeFreedGL=%u dsbuf=%u dsplaying=%u newlib=%dKB vgl vram=%u ram=%u phycont=%u budget=%u",
              tag, g_frame, (int)g_liveTex.size(), (int)g_liveCube.size(), g_liveVB, g_liveIB,
              (unsigned)g_xprogs.size(), (unsigned)g_allVS.size(), (unsigned)g_allPS.size(),
              g_texGlNames, g_texGlFreed, g_cubeGlNames, g_cubeGlFreed, dsBufs, dsPlaying,
              (int)(mi.uordblks / 1024),
              (unsigned)(vglMemFree(VGL_MEM_VRAM) >> 10), (unsigned)(vglMemFree(VGL_MEM_RAM) >> 10),
              (unsigned)(vglMemFree(VGL_MEM_PHYCONT) >> 10), (unsigned)(vglMemFree(VGL_MEM_BUDGET) >> 10));
}

IDirect3DDevice9* R0CreateDevice()
{
    if (!g_glInit) GlInit();

    R0Device* d = new R0Device;
    d->AddRef();
    if (!g_mtMode) return d;

    if (!g_mtBufs[0])
    {
        g_mtCap = (4u << 20) / 4;
        g_mtBufs[0] = (unsigned*)malloc(g_mtCap * 4);
        g_mtBufs[1] = (g_mtMode == 2) ? (unsigned*)malloc(g_mtCap * 4) : 0;
        if (!g_mtBufs[0] || (g_mtMode == 2 && !g_mtBufs[1]))
        { Stage4Log("R0MT stream alloc failed - direct device"); g_mtCap = 0; return d; }
    }
    g_mtCurBuf = 0; g_mtW = g_mtBufs[0]; g_mtN = 0;
    g_mtBack = d;
    if (g_mtMode == 2 && g_mtTid < 0)
    {
        g_mtWorkSema = sceKernelCreateSema("r0mt_work", 0, 0, 2, NULL);
        g_mtDoneSema = sceKernelCreateSema("r0mt_done", 0, 0, 2, NULL);

        const int am = sceKernelChangeThreadCpuAffinityMask(0, SCE_KERNEL_CPU_MASK_USER_0);
        g_mtTid = sceKernelCreateThread("r0mt", R0MtWorker, 0x10000100, 1 << 20, 0, SCE_KERNEL_CPU_MASK_USER_1, NULL);
        const int st = g_mtTid >= 0 ? sceKernelStartThread(g_mtTid, 0, NULL) : -1;
        Stage4Log("R0MT worker tid=0x%08x start=0x%08x mainAffinity=0x%08x", (unsigned)g_mtTid, (unsigned)st, (unsigned)am);
        if (g_mtTid < 0 || st < 0) { g_mtMode = 1; Stage4Log("R0MT worker failed - same-thread replay"); }
        else while (!g_r0WkHi) sceKernelDelayThread(1000);
    }
    g_mtActive = 1;
    if (g_r0Orphan || g_r0NoFree || g_r0TexNew || !g_r0XDelOld)
        Stage4Log("R0SYNC boot flags: orphan=%d nofree=%d texnew=%d shadersKeep=%d (syncall=%d)",
                  g_r0Orphan, g_r0NoFree, g_r0TexNew, !g_r0XDelOld, g_r0SyncAll);
    Stage4Log("R0MT front device on (mode %d, stream %u KB)", g_mtMode, g_mtCap * 4 / 1024);
    R0Front* f = new R0Front(d);
    f->AddRef();

    R0ResLog("dev-new");
    return f;
}

void R0WorldEnable(int on)
{
    g_r0World = on ? 1 : 0;
    if (on && !g_glInit) GlInit();
    Stage4Log("R0WORLD requested=%d glReady=%d", g_r0World, (int)g_glInit);
}

void R0WorldFogColor(int r, int g, int b)
{
    g_fogCol[0] = r / 255.0f; g_fogCol[1] = g / 255.0f; g_fogCol[2] = b / 255.0f;
}

}
