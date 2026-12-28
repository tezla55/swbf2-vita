
#include "r0_sm1.h"
#include <stdio.h>
#include <string.h>
#include <stdarg.h>

int g_r0Sm1IndexSelect = 0;
int g_r0Sm1IdxDbg = 0;
int g_r0Sm1AlphaFuncK = 0;
extern int g_r0Cost;

int g_r0FogPsOld = 1;

int g_r0Sm1NoFog = 0;

unsigned g_r0Sm1FlatMask = 0, g_r0Sm1FlatCol = 0;

int g_r0Sm1FogOn = 0;
int g_r0Sm1Half = 0;
int g_r0Sm1StaticFlip = 1;
unsigned g_r0Sm1FlipMask = 0;

unsigned g_r0Sm1CubeMask = 0;

unsigned g_r0Sm1SignedMask = 0;

unsigned g_r0Sm1VolMask = 0; unsigned g_r0Sm1VolDH[4];
unsigned g_r0Sm1ProjMask = 0;

unsigned g_r0Sm1OutMask = 0;
int g_r0Sm1Trim = 1;
int g_r0Sm1ProbeMagenta = 0;
int g_r0Sm1AlphaOnly = 0;
int g_r0Sm1Early = 1;
int g_r0Sm1NoAlpha = 0;
int g_r0Sm1Clamp = 1;

namespace {

enum { RT_TEMP = 0, RT_INPUT = 1, RT_CONST = 2, RT_ADDR_TEX = 3, RT_RASTOUT = 4, RT_ATTROUT = 5, RT_TEXCRDOUT = 6 };

int OpArgs(unsigned op)
{
    switch (op)
    {
    case 0: return 0;
    case 1: case 6: case 7: case 14: case 15: case 16: case 19: return 2;
    case 2: case 3: case 5: case 8: case 9: case 10: case 11: case 12: case 13: case 17: return 3;
    case 20: case 21: case 22: case 23: case 24: return 3;
    case 4: case 18: case 80: case 88: return 4;
    case 31: return 2;
    case 64: case 65: case 66: return 1;
    case 67: case 68: case 69: case 70: case 71: case 72: case 73: case 74: case 77: case 78: case 79: case 82: return 2;
    case 76: return 3;
    case 81: return 5;
    default: return -1;
    }
}

int RegType(unsigned t) { return (int)(((t >> 28) & 7) | (((t >> 11) & 3) << 3)); }
int RegNum(unsigned t) { return (int)(t & 0x7FF); }

std::string Fmt(const char* f, ...) __attribute__((format(printf, 1, 2)));
std::string Fmt(const char* f, ...)
{
    char b[512];
    va_list ap;
    va_start(ap, f);
    vsnprintf(b, sizeof(b), f, ap);
    va_end(ap);
    return b;
}

std::string Swz(unsigned t)
{
    const unsigned sw = (t >> 16) & 0xFF;
    if (sw == 0xE4) return "";
    std::string s = ".";
    for (int i = 0; i < 4; ++i) s += "xyzw"[(sw >> (2 * i)) & 3];
    return s;
}

std::string Mask(unsigned t)
{
    const unsigned m = (t >> 16) & 15;
    std::string s;
    for (int i = 0; i < 4; ++i)
        if (m >> i & 1) s += "xyzw"[i];
    return s;
}

std::string ApplySrcMod(unsigned t, const std::string& x, int* bad)
{
    switch ((t >> 24) & 15)
    {
    case 0: return x;
    case 1: return "(-" + x + ")";
    case 2: return "(" + x + " - 0.5)";
    case 3: return "(0.5 - " + x + ")";
    case 4: return "(2.0 * " + x + " - 1.0)";
    case 5: return "(1.0 - 2.0 * " + x + ")";
    case 6: return "(1.0 - " + x + ")";
    case 7: return "(2.0 * " + x + ")";
    case 8: return "(-2.0 * " + x + ")";
    default: ++*bad; return x;
    }
}

struct Ctx
{
    bool vs;
    const int* vtype;
    int maxConst;
    bool relative;
    bool fog;
    int bad;
    unsigned samplers, cube;
    bool bem;
    bool defd[8];
    std::string body;
    unsigned colUse;
    int relLo, relHi;
    bool relOnce;
};

std::string SrcBase(Ctx& c, unsigned t)
{
    const int rt = RegType(t), n = RegNum(t);
    if (c.vs)
    {
        switch (rt)
        {
        case RT_TEMP: return Fmt("r%d", n);
        case RT_INPUT: return Fmt("V%d", n);
        case RT_CONST:
            if ((t >> 13) & 1) { c.relative = true; if (c.relOnce) return Fmt("c[a0 + %d]", n); return g_r0Sm1IndexSelect ? Fmt("cidx(a0 + %d)", n) : g_r0Sm1IdxDbg ? Fmt("c[R0I(a0 + %d, xbad)]", n) : g_r0Sm1Clamp ? Fmt("c[(int)clamp((float)(a0 + %d), 0.0, 95.0)]", n) : Fmt("c[a0 + %d]", n); }
            if (n > c.maxConst) c.maxConst = n;
            return Fmt("c[%d]", n);
        case RT_ADDR_TEX: return "float4(a0, a0, a0, a0)";
        }
    }
    else
    {
        switch (rt)
        {
        case RT_TEMP: return Fmt("r%d", n);
        case RT_INPUT: c.colUse |= 1u << (n & 1); return Fmt("v%d", n);
        case RT_CONST:
            if (n > c.maxConst && !c.defd[n & 7]) c.maxConst = n;
            return Fmt("c%d", n & 7);
        case RT_ADDR_TEX: return Fmt("t%d", n & 3);
        }
    }
    ++c.bad;
    return "float4(0.0, 0.0, 0.0, 0.0)";
}

std::string Src(Ctx& c, unsigned t)
{
    std::string b = SrcBase(c, t);
    const std::string s = Swz(t);
    if (!s.empty()) b = (b[0] == 'f' ? "(" + b + ")" : b) + s;
    return ApplySrcMod(t, b, &c.bad);
}

std::string DstName(Ctx& c, unsigned t)
{
    const int rt = RegType(t), n = RegNum(t);
    if (c.vs)
    {
        switch (rt)
        {
        case RT_TEMP: return Fmt("r%d", n);
        case RT_ADDR_TEX: return "";
        case RT_RASTOUT:
            if (n == 0) return "oPos";
            if (n == 1) { c.fog = true; return "oFogV"; }
            return "oPts";
        case RT_ATTROUT: return Fmt("oD%d", n & 1);
        case RT_TEXCRDOUT:
            if (n > 3) return Fmt("oTx%d", n);
            return Fmt("oT%d", n);
        }
    }
    else
    {
        if (rt == RT_TEMP) return Fmt("r%d", n & 1);
        if (rt == RT_ADDR_TEX) return Fmt("t%d", n & 3);
    }
    ++c.bad;
    return "junk";
}

struct Emitted { std::string compute, write; };

std::string Rep(const std::string& s) { return "rep(" + s + ")"; }

Emitted EmitArith(Ctx& c, unsigned op, const unsigned* a, int idx)
{
    Emitted e;
    const std::string T = Fmt("q%d", idx);
    std::string x;
    std::string s0 = OpArgs(op) > 1 ? Src(c, a[1]) : "";
    std::string s1 = OpArgs(op) > 2 ? Src(c, a[2]) : "";
    std::string s2 = OpArgs(op) > 3 ? Src(c, a[3]) : "";
    switch (op)
    {
    case 1: x = s0; break;
    case 2: x = s0 + " + " + s1; break;
    case 3: x = s0 + " - " + s1; break;
    case 4: x = s0 + " * " + s1 + " + " + s2; break;
    case 5: x = s0 + " * " + s1; break;
    case 6: x = Rep("1.0 / (" + s0 + ").w"); break;
    case 7: x = Rep("rsqrt(abs((" + s0 + ").w))"); break;
    case 8: x = Rep("dot((" + s0 + ").xyz, (" + s1 + ").xyz)"); break;
    case 9: x = Rep("dot(" + s0 + ", " + s1 + ")"); break;
    case 10: x = "min(" + s0 + ", " + s1 + ")"; break;
    case 11: x = "max(" + s0 + ", " + s1 + ")"; break;
    case 12: x = "(1.0 - step(" + s1 + ", " + s0 + "))"; break;
    case 13: x = "step(" + s1 + ", " + s0 + ")"; break;
    case 16: x = "lit4(" + s0 + ")"; break;
    case 18: x = "lerp(" + s2 + ", " + s1 + ", " + s0 + ")"; break;
    case 80: x = "cnd4(" + s0 + ", " + s1 + ", " + s2 + ")"; break;
    default: ++c.bad; x = "float4(0.0, 0.0, 0.0, 0.0)"; break;
    }
    const unsigned d = a[0];
    const int shift = (int)((d >> 24) & 15);
    const bool sat = ((d >> 20) & 1) != 0;
    if (shift)
    {
        static const char* kScale[16] = { "1.0", "2.0", "4.0", "8.0", "16.0", "32.0", "64.0", "128.0",
                                          "0.00390625", "0.0078125", "0.015625", "0.03125", "0.0625", "0.125", "0.25", "0.5" };
        x = "(" + x + ") * " + kScale[shift];
    }
    if (sat) x = "saturate(" + x + ")";
    e.compute = Fmt("float4 %s = ", T.c_str()) + x + ";";
    const std::string dn = DstName(c, d);
    const std::string m = Mask(d);
    if (dn.empty())
        e.write = c.relOnce ? Fmt("a0 = (int)clamp(floor(%s.x + 0.5), %d.0, %d.0);", T.c_str(), c.relLo, c.relHi) : Fmt("a0 = (int)floor(%s.x + 0.5);", T.c_str());
    else if (m.size() == 4)
        e.write = dn + " = " + T + ";";
    else
        e.write = dn + "." + m + " = " + T + "." + m + ";";
    return e;
}

void Dcl(const unsigned* a, int* usage, int* index)
{
    const unsigned u = a[0];
    const int n = RegNum(a[1]);
    if (RegType(a[1]) == RT_INPUT && n < 16)
    {
        usage[n] = (int)(u & 31);
        index[n] = (int)((u >> 16) & 15);
    }
}

void VsInput(int n, int type, std::string& params, std::string& pre)
{
    switch (type)
    {
    case 0: params += Fmt(", float v%d", n); pre += Fmt("float4 V%d = float4(v%d, 0.0, 0.0, 1.0);\n", n, n); break;
    case 1: case 6: case 9: case 11: case 15:
        params += Fmt(", float2 v%d", n); pre += Fmt("float4 V%d = float4(v%d, 0.0, 1.0);\n", n, n); break;
    case 2: params += Fmt(", float3 v%d", n); pre += Fmt("float4 V%d = float4(v%d, 1.0);\n", n, n); break;
    case 4: params += Fmt(", float4 v%d", n); pre += Fmt("float4 V%d = v%d.zyxw;\n", n, n); break;
    case 3: case 5: case 7: case 8: case 10: case 12: case 16:
        params += Fmt(", float4 v%d", n); pre += Fmt("float4 V%d = v%d;\n", n, n); break;
    default: pre += Fmt("float4 V%d = float4(0.0, 0.0, 0.0, 1.0);\n", n); break;
    }
}

const char* kHelpers =
    "#define Z float4(0.0, 0.0, 0.0, 0.0)\n"
    "float4 rep(float s) { return float4(s, s, s, s); }\n"
    "float4 lit4(float4 s) {\n"
    "  float p = clamp(s.w, -127.9961, 127.9961);\n"
    "  float sp = (s.x > 0.0 && s.y > 0.0) ? pow(s.y, p) : 0.0;\n"
    "  return float4(1.0, max(s.x, 0.0), sp, 1.0);\n"
    "}\n"
    "float4 cnd4(float4 a, float4 b, float4 c) {\n"
    "  return float4(a.x > 0.5 ? b.x : c.x, a.y > 0.5 ? b.y : c.y, a.z > 0.5 ? b.z : c.z, a.w > 0.5 ? b.w : c.w);\n"
    "}\n";

}

void R0Sm1ScanVS(const unsigned* code, R0Sm1VsInfo* info)
{
    for (int i = 0; i < 16; ++i) info->inUsage[i] = info->inIndex[i] = -1;
    info->maxConst = -1; info->relative = false; info->writesFog = false; info->unsupported = 0;
    for (unsigned i = 1; i < 65536;)
    {
        const unsigned t = code[i], op = t & 0xFFFF;
        if (op == 0xFFFF) break;
        if (op == 0xFFFE) { i += 1 + ((t >> 16) & 0x7FFF); continue; }
        const int n = OpArgs(op);
        if (n < 0) { ++info->unsupported; break; }
        if (op == 31) Dcl(code + i + 1, info->inUsage, info->inIndex);
        else if (op != 81)
            for (int k = 1; k < n; ++k)
            {
                const unsigned r = code[i + 1 + k];
                if (RegType(r) != RT_CONST) continue;
                if ((r >> 13) & 1) info->relative = true;
                else
                {

                    const int cn = RegNum(r);
                    if (cn > info->maxConst) info->maxConst = cn;
                }
            }
        i += 1 + n;
    }
}

std::string R0Sm1TranslateVS(const unsigned* code, const int vtype[16], R0Sm1VsInfo* info)
{
    R0Sm1ScanVS(code, info);
    Ctx c;
    c.vs = true; c.vtype = vtype; c.maxConst = -1; c.relative = false; c.fog = false; c.bad = 0;
    c.samplers = c.cube = 0; c.bem = false;
    memset(c.defd, 0, sizeof(c.defd));
    c.colUse = 0; c.relOnce = false; c.relLo = c.relHi = 0;
    const unsigned om = g_r0Sm1OutMask;
    const bool trim = (om >> 15) & 1;
    if (trim && g_r0Sm1Clamp && !g_r0Sm1IndexSelect && !g_r0Sm1IdxDbg)
    {

        int lo = 1000, hi = -1;
        for (unsigned i = 1; i < 65536;)
        {
            const unsigned t = code[i], op = t & 0xFFFF;
            if (op == 0xFFFF) break;
            if (op == 0xFFFE) { i += 1 + ((t >> 16) & 0x7FFF); continue; }
            const int n = OpArgs(op);
            if (n < 0) break;
            if (op != 31 && op != 81)
                for (int k = 1; k < n; ++k)
                {
                    const unsigned r = code[i + 1 + k];
                    if (RegType(r) == RT_CONST && ((r >> 13) & 1)) { const int q = RegNum(r); if (q < lo) lo = q; if (q > hi) hi = q; }
                }
            i += 1 + n;
        }
        if (hi >= 0 && hi <= 95) { c.relOnce = true; c.relLo = -lo; c.relHi = 95 - hi; }
    }
    std::string body;
    int idx = 0;
    for (unsigned i = 1; i < 65536;)
    {
        const unsigned t = code[i], op = t & 0xFFFF;
        if (op == 0xFFFF) break;
        if (op == 0xFFFE) { i += 1 + ((t >> 16) & 0x7FFF); continue; }
        const int n = OpArgs(op);
        if (n < 0) { ++c.bad; break; }
        const unsigned* a = code + i + 1;
        if (op == 31 || op == 0) { i += 1 + n; continue; }
        if (op == 81) { ++c.bad; i += 1 + n; continue; }
        Emitted e = EmitArith(c, op, a, idx++);
        body += "  " + e.compute + "\n  " + e.write + "\n";
        i += 1 + n;
    }
    std::string params, pre;
    for (int r = 0; r < 16; ++r)
        if (info->inUsage[r] >= 0) VsInput(r, vtype ? vtype[r] : -1, params, pre);
    std::string s = kHelpers;
    s += "uniform float4 c[96];\n";
    if (!g_r0FogPsOld) s += "uniform float UfogOn;\n";
    if (g_r0Sm1IdxDbg)
        s += "int R0I(int i, inout float b) { if (i < 0 || i > 95) b = 1.0; return (int)clamp((float)i, 0.0, 95.0); }\n";
    if (c.relative && g_r0Sm1IndexSelect)
        s += "float4 cidx(int i) { float4 r = float4(0.0, 0.0, 0.0, 0.0); for (int k = 0; k < 96; ++k) { r = (k == i) ? c[k] : r; } return r; }\n";
    std::string trimOut;
    if (trim)
    {
        s += "void main(out float4 oPos : POSITION";
        if (om >> 13 & 1) { s += ", out float4 xD0 : COLOR0"; trimOut += "  xD0 = oD0;\n"; }
        if (om >> 14 & 1) { s += ", out float4 xD1 : COLOR1"; trimOut += "  xD1 = oD1;\n"; }
        for (int k = 0; k < 4; ++k)
        {
            static const char* const kSw[5] = { "", ".x", ".xy", ".xyz", "" };
            const int n = (int)(om >> (3 * k) & 7);
            if (!n) continue;
            s += Fmt(n == 1 ? ",\n  out float xT%d : TEXCOORD%d" : ",\n  out float%d xT%d : TEXCOORD%d", n == 1 ? k : n, k, k);
            trimOut += Fmt("  xT%d = oT%d%s;\n", k, k, kSw[n]);
        }
        if (om >> 12 & 1) { s += ",\n  out float xFog : TEXCOORD4"; trimOut += g_r0FogPsOld ? "  xFog = oFogV.x;\n" : "  xFog = UfogOn > 0.5 ? oFogV.x : 1.0;\n"; }
        s += params + ")\n{\n  float4 oD0, oD1, oT0, oT1, oT2, oT3;\n";
    }
    else
    s += "void main(out float4 oPos : POSITION, out float4 oD0 : COLOR0, out float4 oD1 : COLOR1,\n"
         "  out float4 oT0 : TEXCOORD0, out float4 oT1 : TEXCOORD1, out float4 oT2 : TEXCOORD2,\n"
         "  out float4 oT3 : TEXCOORD3, out float4 oFogOut : TEXCOORD4" + params + ")\n{\n";
    s += pre;
    s += "  float4 r0 = Z, r1 = Z, r2 = Z, r3 = Z, r4 = Z, r5 = Z, r6 = Z, r7 = Z, r8 = Z, r9 = Z, r10 = Z, r11 = Z;\n"
         "  int a0 = 0; float xbad = 0.0;\n"
         "  float4 oPts = Z, oTx4 = Z, oTx5 = Z, oTx6 = Z, oTx7 = Z;\n"
         "  float4 oFogV = float4(1.0, 1.0, 1.0, 1.0);\n"
         "  oPos = float4(0.0, 0.0, 0.0, 1.0); oD0 = float4(1.0, 1.0, 1.0, 1.0); oD1 = float4(0.0, 0.0, 0.0, 0.0);\n"

         "  oT0 = float4(0.0, 0.0, 0.0, 1.0); oT1 = oT0; oT2 = oT0; oT3 = oT0;\n";
    s += body;
    if (!g_r0FogPsOld && !trim) s += "  if (UfogOn < 0.5) oFogV = float4(1.0, 1.0, 1.0, 1.0);\n";

    if (trim) s += "  oPos.z = oPos.z * 2.0 - oPos.w;\n" + trimOut + "}\n";
    else
    s += g_r0Sm1IdxDbg ? "  oPos.z = oPos.z * 2.0 - oPos.w;\n  oFogOut = float4(oFogV.x, xbad, 0.0, 0.0);\n}\n"
                       : "  oPos.z = oPos.z * 2.0 - oPos.w;\n  oFogOut = float4(oFogV.x, 0.0, 0.0, 0.0);\n}\n";
    info->maxConst = c.maxConst;
    info->relative = c.relative;
    info->writesFog = c.fog;
    info->unsupported += c.bad;
    return s;
}

std::string R0Sm1TranslatePS(const unsigned* code, R0Sm1PsInfo* info)
{
    Ctx c;
    c.vs = false; c.vtype = 0; c.maxConst = -1; c.relative = false; c.fog = false; c.bad = 0;
    c.samplers = c.cube = 0; c.bem = false;
    memset(c.defd, 0, sizeof(c.defd));
    c.colUse = 0; c.relOnce = false; c.relLo = c.relHi = 0;
    std::string defs, body;
    std::string pendingWrite;
    int idx = 0;
    float defv[8][4];
    std::string padU[2];
    int padN = 0;
    for (unsigned i = 1; i < 65536;)
    {
        const unsigned t = code[i], op = t & 0xFFFF;
        if (op == 0xFFFF) break;
        if (op == 0xFFFE) { i += 1 + ((t >> 16) & 0x7FFF); continue; }
        const int n = OpArgs(op);
        if (n < 0) { ++c.bad; break; }
        const unsigned* a = code + i + 1;
        const bool coissue = ((t >> 30) & 1) != 0;
        if (!coissue && !pendingWrite.empty()) { body += pendingWrite; pendingWrite.clear(); }
        if (op == 81)
        {
            const int r = RegNum(a[0]) & 7;
            memcpy(defv[r], a + 1, 16);
            c.defd[r] = true;
            defs += Fmt("  float4 c%d = float4(%.9g, %.9g, %.9g, %.9g);\n", r, defv[r][0], defv[r][1], defv[r][2], defv[r][3]);
        }
        else if (op == 66 || op == 64)
        {
            const int r = RegNum(a[0]) & 3;

            const unsigned pj = ((code[0] & 0xFFFF) <= 0x0103) ? (g_r0Sm1ProjMask >> (3 * r) & 7) : 0u;
            if (op == 66 && (g_r0Sm1FlatMask >> r & 1))
                body += Fmt("  t%d = float4(%.9g, %.9g, %.9g, %.9g);\n", r, (g_r0Sm1FlatCol >> 16 & 255) / 255.0, (g_r0Sm1FlatCol >> 8 & 255) / 255.0,
                            (g_r0Sm1FlatCol & 255) / 255.0, (g_r0Sm1FlatCol >> 24) / 255.0);
            else if (op == 66 && (g_r0Sm1VolMask >> r & 1))
            {

                const unsigned D = g_r0Sm1VolDH[r] & 0xFFFF ? g_r0Sm1VolDH[r] & 0xFFFF : 1, H = g_r0Sm1VolDH[r] >> 16 ? g_r0Sm1VolDH[r] >> 16 : 1;
                c.samplers |= 1u << r;
                body += Fmt("  { float3 vq = saturate(iT%d.xyz); float vz = vq.z * %d.0 - 0.5; float z0 = clamp(floor(vz), 0.0, %d.0); float z1 = min(z0 + 1.0, %d.0);"
                            " float vv = clamp(vq.y, %.6f, %.6f);"
                            " t%d = lerp(tex2D(s%d, float2(vq.x, (vv + z0) / %d.0)), tex2D(s%d, float2(vq.x, (vv + z1) / %d.0)), rep(saturate(vz - z0))); }\n",
                            r, (int)D, (int)D - 1, (int)D - 1, 0.5 / H, 1.0 - 0.5 / H, r, r, (int)D, r, (int)D);
            }
            else if (op == 66 && (g_r0Sm1CubeMask >> r & 1))
            {
                c.samplers |= 1u << r; c.cube |= 1u << r;
                body += Fmt("  t%d = texCUBE(s%d, iT%d.xyz);\n", r, r, r);
            }
            else if (op == 66 && (pj & 1))
            {

                c.samplers |= 1u << r;
                const char comp = "xyzw"[pj >> 1];
                const std::string uv = Fmt("(iT%d.xy / (abs(iT%d.%c) > 1e-6 ? iT%d.%c : 1.0))", r, r, comp, r, comp);
                if (!g_r0Sm1StaticFlip) body += Fmt("  t%d = tex2D(s%d, R0F(", r, r) + uv + Fmt(", Uflip%d));\n", r);
                else if (g_r0Sm1FlipMask >> r & 1) body += Fmt("  { float2 pu = ") + uv + Fmt("; t%d = tex2D(s%d, float2(pu.x, 1.0 - pu.y)); }\n", r, r);
                else body += Fmt("  t%d = tex2D(s%d, ", r, r) + uv + ");\n";
            }
            else if (op == 66 && g_r0Sm1StaticFlip)
            {
                c.samplers |= 1u << r;
                body += (g_r0Sm1FlipMask >> r & 1) ? Fmt("  t%d = tex2D(s%d, float2(iT%d.x, 1.0 - iT%d.y));\n", r, r, r, r)
                                                   : Fmt("  t%d = tex2D(s%d, iT%d.xy);\n", r, r, r);
            }
            else if (op == 66) { c.samplers |= 1u << r; body += Fmt("  t%d = tex2D(s%d, R0F(iT%d.xy, Uflip%d));\n", r, r, r, r); }
            else body += Fmt("  t%d = float4(saturate(iT%d.xyz), 1.0);\n", r, r);
            if (op == 66 && (g_r0Sm1SignedMask >> r & 1))
                body += Fmt("  t%d = float4((t%d.xy * 255.0 - 128.0) / 127.0, 1.0, 1.0);\n", r, r);
        }
        else if (op == 67)
        {
            const int r = RegNum(a[0]) & 3;
            const std::string m = Src(c, a[1]);
            c.samplers |= 1u << r; c.bem = true;

            const unsigned pj = ((code[0] & 0xFFFF) <= 0x0103) ? (g_r0Sm1ProjMask >> (3 * r) & 7) : 0u;
            const char pc = "xyzw"[pj >> 1];
            const std::string uv = (pj & 1) ? Fmt("(iT%d.xy / (abs(iT%d.%c) > 1e-6 ? iT%d.%c : 1.0))", r, r, pc, r, pc) : Fmt("iT%d.xy", r);

            body += "  { float4 bm = " + m + Fmt(";\n    float2 duv = bm.x * Ubem%d.xy + bm.y * Ubem%d.zw;\n", r, r) +
                    Fmt("    t%d = tex2D(s%d, R0F(", r, r) + uv + Fmt(" + duv, Uflip%d)); }\n", r);
        }
        else if (op == 71 || op == 73)
        {
            const int r = RegNum(a[0]) & 3;
            if (padN < 2) padU[padN++] = Fmt("dot(iT%d.xyz, (", r) + Src(c, a[1]) + ").xyz)";
            else ++c.bad;
        }
        else if (op == 72)
        {
            const int r = RegNum(a[0]) & 3;
            c.samplers |= 1u << r;
            if (padN != 1) ++c.bad;
            body += Fmt("  t%d = tex2D(s%d, R0F(float2(", r, r) + padU[0] + Fmt(", dot(iT%d.xyz, (", r) + Src(c, a[1]) + Fmt(").xyz)), Uflip%d));\n", r);
            padN = 0;
        }
        else if (op == 74 || op == 77)
        {
            const int r = RegNum(a[0]) & 3;
            c.samplers |= 1u << r; c.cube |= 1u << r;
            if (padN != 2 || r < 2) { ++c.bad; padN = 0; i += 1 + n; continue; }
            const std::string nrm = "float3(" + padU[0] + ", " + padU[1] + Fmt(", dot(iT%d.xyz, (", r) + Src(c, a[1]) + ").xyz))";
            if (op == 74)
                body += Fmt("  t%d = texCUBE(s%d, ", r, r) + nrm + ");\n";
            else
                body += std::string("  { float3 N = ") + nrm + Fmt("; float3 E = float3(iT%d.w, iT%d.w, iT%d.w);\n", r - 2, r - 1, r) +
                        Fmt("    t%d = texCUBE(s%d, 2.0 * N * dot(N, E) / dot(N, N) - E); }\n", r, r);
            padN = 0;
        }
        else if (op == 0) {}
        else
        {
            Emitted e = EmitArith(c, op, a, idx++);
            body += "  " + e.compute + "\n";
            pendingWrite += "  " + e.write + "\n";
        }
        i += 1 + n;
    }
    body += pendingWrite;
    std::string s = kHelpers;

    s += "float2 R0F(float2 uv, float f) { return float2(uv.x, uv.y + f * (1.0 - 2.0 * uv.y)); }\n";
    for (int k = 0; k < 8; ++k)
        if (!c.defd[k] && k <= c.maxConst) s += Fmt("uniform float4 pc%d;\n", k);
    for (int k = 0; k < 4; ++k)
        if (c.samplers >> k & 1)
        {
            s += Fmt((c.cube >> k & 1) ? "uniform samplerCUBE s%d;\n" : "uniform sampler2D s%d;\nuniform float Uflip%d;\n", k, k);
            if (c.bem) s += Fmt("uniform float4 Ubem%d;\n", k);
        }
    s += std::string("uniform float4 UfogColor;\n") + (g_r0FogPsOld && !g_r0Sm1FogOn ? "uniform float UfogOn;\n" : "") + "uniform float UalphaFunc;\nuniform float UalphaRef;\n";

    unsigned use = 0;
    if (g_r0Sm1Trim && !g_r0Sm1IdxDbg)
    {
        for (size_t q = 0; (q = body.find("iT", q)) != std::string::npos; q += 2)
        {
            const int k = q + 3 < body.size() ? body[q + 2] - '0' : -1;
            if (k < 0 || k > 3) continue;
            int n = 4;
            if (body[q + 3] == '.')
            {
                n = 1;
                for (size_t z = q + 4; z < body.size(); ++z)
                {
                    const char ch = body[z];
                    const int m = ch == 'x' ? 1 : ch == 'y' ? 2 : ch == 'z' ? 3 : ch == 'w' ? 4 : 0;
                    if (!m) break;
                    if (m > n) n = m;
                }
            }
            if (n > (int)(use >> (3 * k) & 7)) use = (use & ~(7u << (3 * k))) | (unsigned)n << (3 * k);
        }
        use |= (c.colUse & 3) << 13;
        if (!g_r0Sm1AlphaOnly && !g_r0Sm1NoFog) use |= 1u << 12;
        use |= 1u << 15;
    }
    info->useMask = use;
    if (use)
    {
        std::string in;
        for (int k = 0; k < 2; ++k)
            if (use >> (13 + k) & 1) in += Fmt("%sfloat4 iD%d : COLOR%d", in.empty() ? "" : ", ", k, k);
        for (int k = 0; k < 4; ++k)
        {
            const int n = (int)(use >> (3 * k) & 7);
            if (n) in += (in.empty() ? "" : ", ") + (n == 1 ? std::string("float") : Fmt("float%d", n)) + Fmt(" iT%d : TEXCOORD%d", k, k);
        }
        if (use >> 12 & 1) in += std::string(in.empty() ? "" : ", ") + "float iFog : TEXCOORD4";
        s += "float4 main(" + in + ") : COLOR\n{\n";
    }
    else
    s += "float4 main(float4 iD0 : COLOR0, float4 iD1 : COLOR1, float4 iT0 : TEXCOORD0, float4 iT1 : TEXCOORD1,\n"
         "  float4 iT2 : TEXCOORD2, float4 iT3 : TEXCOORD3, float4 iFog : TEXCOORD4) : COLOR\n{\n";
    const size_t r0HalfFrom = s.size();
    s += Fmt("  float4 v0 = %s, v1 = %s;\n", !use || (use >> 13 & 1) ? "iD0" : "Z", !use || (use >> 14 & 1) ? "iD1" : "Z") + "  float4 t0 = Z, t1 = Z, t2 = Z, t3 = Z, r0 = Z, r1 = Z;\n";
    for (int k = 0; k < 8; ++k)
        if (!c.defd[k] && k <= c.maxConst) s += Fmt("  float4 c%d = pc%d;\n", k, k);
        else if (!c.defd[k]) s += Fmt("  float4 c%d = Z;\n", k);
    s += defs;
    std::string killText;
    {
        static const char* const kK[6] = { "", "  if (o.a <= UalphaRef) discard;\n", "  if (o.a < UalphaRef) discard;\n",
            "  if (o.a >= UalphaRef) discard;\n", "  if (o.a > UalphaRef) discard;\n", "  discard;\n" };
        const int afk = g_r0Sm1AlphaFuncK & 7;
        if (!g_r0Sm1NoAlpha && afk > 0 && afk <= 5) killText = kK[afk];
        else if (!g_r0Sm1NoAlpha)
            killText = "  if (UalphaFunc > 0.5) {\n"
                       "    if (UalphaFunc < 1.5) { if (o.a <= UalphaRef) discard; }\n"
                       "    else if (UalphaFunc < 2.5) { if (o.a < UalphaRef) discard; }\n"
                       "    else if (UalphaFunc < 3.5) { if (o.a >= UalphaRef) discard; }\n"
                       "    else if (UalphaFunc < 4.5) { if (o.a > UalphaRef) discard; }\n"
                       "    else discard;\n"
                       "  }\n";
    }
    const bool early = (g_r0Sm1AlphaFuncK & 8) && !g_r0Sm1AlphaOnly && !killText.empty();
    if (early)
    {

        const std::string decl = s.substr(r0HalfFrom);
        s += "  {\n" + decl + body + "  float4 o = saturate(r0);\n" + killText + "  }\n";
    }
    s += body;

    s += g_r0Sm1NoFog && g_r0Sm1NoAlpha && !g_r0Sm1AlphaOnly ? "  float4 o = r0;\n" : "  float4 o = saturate(r0);\n";

    if (g_r0Sm1Half && !c.cube && !c.bem && body.find("dot(iT") == std::string::npos)
    {
        std::string tail = s.substr(r0HalfFrom);
        for (size_t q = 0; (q = tail.find("float4 ", q)) != std::string::npos; q += 6) tail.replace(q, 7, "half4 ");
        s = s.substr(0, r0HalfFrom) + tail;
    }
    static const char* const kKill[6] = { "", "  if (o.a <= UalphaRef) discard;\n", "  if (o.a < UalphaRef) discard;\n",
        "  if (o.a >= UalphaRef) discard;\n", "  if (o.a > UalphaRef) discard;\n", "  discard;\n" };
    if (early) {}
    else if (!g_r0Sm1NoAlpha && (g_r0Sm1AlphaFuncK & 7) > 0 && (g_r0Sm1AlphaFuncK & 7) <= 5) s += kKill[g_r0Sm1AlphaFuncK & 7];
    else if (!g_r0Sm1NoAlpha)
    s += "  if (UalphaFunc > 0.5) {\n"
         "    if (UalphaFunc < 1.5) { if (o.a <= UalphaRef) discard; }\n"
         "    else if (UalphaFunc < 2.5) { if (o.a < UalphaRef) discard; }\n"
         "    else if (UalphaFunc < 3.5) { if (o.a >= UalphaRef) discard; }\n"
         "    else if (UalphaFunc < 4.5) { if (o.a > UalphaRef) discard; }\n"
         "    else discard;\n"
         "  }\n";

    if (g_r0Sm1AlphaOnly) s += g_r0Sm1ProbeMagenta ? "  return float4(1.0, 0.0, 1.0, 1.0);\n" : "  return float4(0.0, 0.0, 0.0, o.a);\n";
    if (g_r0Cost) s += "  return UfogColor;\n";
    if (!g_r0Sm1NoFog)
    s += std::string(g_r0FogPsOld && !g_r0Sm1FogOn ? "  o.rgb = lerp(UfogColor.rgb, o.rgb, 1.0 - UfogOn * (1.0 - saturate(iFog.x)));\n"
                                  : "  o.rgb = lerp(UfogColor.rgb, o.rgb, saturate(iFog.x));\n");
    s += std::string(g_r0Sm1IdxDbg ? "  if (iFog.y > 0.5) o = float4(1.0, 0.0, 1.0, 1.0);\n" : "") +
         "  return o;\n}\n";
    info->samplers = c.samplers;
    info->cubeSamplers = c.cube;
    info->maxConst = c.maxConst;
    info->bem = c.bem;
    info->unsupported = c.bad;
    return s;
}
