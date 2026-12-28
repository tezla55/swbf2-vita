#pragma once

#include "RedEngineFL/Graphics/RedCamera.h"
#include "RedEngineFL/Graphics/PC/pcRedRenderer.h"
#include <math.h>
extern float g_r0LightReach;
struct R0LightClip
{
    float x0, y0, x1, y1; bool full;
    R0LightClip() { Reset(); }
    void Reset() { x0 = y0 = 1.0f; x1 = y1 = -1.0f; full = false; }
    void Full() { full = true; }
    void Sphere(const PblVector3& p, float r)
    {
        const RedCamera* c = RedRenderer::GetCamera();
        if (!c || !(r > 0.0f) || !(g_r0LightReach > 0.0f)) { full = true; return; }
        const PblMatrix& m = c->GetMatrix();
        const PblVector3 d(p.x - m.m[3][0], p.y - m.m[3][1], p.z - m.m[3][2]);
        const float z = -(d.x * m.m[2][0] + d.y * m.m[2][1] + d.z * m.m[2][2]);
        float n, f, w, h; c->GetFrustum(n, f, w, h);
        r *= g_r0LightReach;
        if (z - r < n + 0.05f || !(w > 0.0f) || !(h > 0.0f)) { full = true; return; }
        const float x = d.x * m.m[0][0] + d.y * m.m[0][1] + d.z * m.m[0][2], y = d.x * m.m[1][0] + d.y * m.m[1][1] + d.z * m.m[1][2];
        const float a = 1.0f / (z - r), b = 1.0f / (z + r), kx = 2.0f * n / w, ky = 2.0f * n / h;
        const float l = (x - r) * kx, e = (x + r) * kx, u = (y - r) * ky, v = (y + r) * ky;
        Add(l < 0.0f ? l * a : l * b, u < 0.0f ? u * a : u * b, e > 0.0f ? e * a : e * b, v > 0.0f ? v * a : v * b);
    }
    void Add(float l, float b, float r, float t) { if (l < x0) x0 = l; if (b < y0) y0 = b; if (r > x1) x1 = r; if (t > y1) y1 = t; }
    static unsigned Q(float v, float dir) { v = floorf((v * 0.5f + 0.5f) * 255.0f + dir); return v < 0.0f ? 0u : v > 255.0f ? 255u : (unsigned)v; }
    void Begin() const
    {
        if (full) return;

        unsigned v = Q(x0, -1.0f) | Q(y0, -1.0f) << 8 | Q(x1, 2.0f) << 16 | Q(y1, 2.0f) << 24;
        if (!v) v = 1u << 16;
        RedRenderer::pcGetDevice()->SetRenderState((D3DRENDERSTATETYPE)250, v);
    }
    void End() { if (!full) RedRenderer::pcGetDevice()->SetRenderState((D3DRENDERSTATETYPE)250, 0); Reset(); }
};

#include "RedEngineFL/Graphics/PC/pcRedShader.h"
extern int g_r0LightFewOld, g_r0PartAb; extern unsigned g_r0LightFewSeen, g_r0LightFewN;
struct R0FewLights
{
    const pcRedVertexShader* vs; const pcRedPixelShader* ps; bool on;
    R0FewLights(const pcRedShaderDef* def, unsigned state, int drop) : vs(RedRenderer::m_curVertexShader), ps(RedRenderer::m_curPixelShader), on(false)
    {
        if (drop > 0) ++g_r0LightFewSeen;
        if (g_r0LightFewOld || drop <= 0 || !vs || !ps || state + drop >= (unsigned)def->m_uiNumStates) return;
        const pcRedShaderDef::PassT& a = def->m_states[state].pass[0]; const pcRedShaderDef::PassT& b = def->m_states[state + drop].pass[0];
        if (!a.apVertexShaders || !b.apVertexShaders || !b.pPixelShader || a.pPixelShader != ps) return;
        for (int i = 0; i < 255; ++i)
        {
            if (a.apVertexShaders[i] != vs) continue;
            if (!b.apVertexShaders[i]) return;
            if (g_r0PartAb) nv = b.apVertexShaders[i], np = b.pPixelShader;
            else { RedRenderer::pcLoadVertexShader(b.apVertexShaders[i]); RedRenderer::pcLoadPixelShader(b.pPixelShader); }
            on = true; ++g_r0LightFewN; return;
        }
    }
    const pcRedVertexShader* nv; const pcRedPixelShader* np;
    template <class P> void Draw(P* prim)
    {
        if (on && g_r0PartAb)
        {
            RedRenderer::pcGetDevice()->SetRenderState((D3DRENDERSTATETYPE)248, 2); prim->Draw();
            RedRenderer::pcLoadVertexShader(nv); RedRenderer::pcLoadPixelShader(np);
            RedRenderer::pcGetDevice()->SetRenderState((D3DRENDERSTATETYPE)248, 1); prim->Draw();
            RedRenderer::pcGetDevice()->SetRenderState((D3DRENDERSTATETYPE)248, 0);
        }
        else prim->Draw();
        if (on) { RedRenderer::pcLoadVertexShader(vs); RedRenderer::pcLoadPixelShader(ps); }
    }
};

#include "RedEngineFL/Graphics/RedOmniLight.h"
extern const void* g_r0FlashVt; extern int g_r0NoFlashPass; extern unsigned g_r0FlashPasses;
static inline bool R0IsFlash(const RedOmniLight* l) { return g_r0FlashVt && *(const void* const*)l == g_r0FlashVt; }
static inline bool R0FlashSkip()
{
    ++g_r0FlashPasses;
    if (g_r0PartAb) RedRenderer::pcGetDevice()->SetRenderState((D3DRENDERSTATETYPE)246, 1);
    return g_r0NoFlashPass && !g_r0PartAb;
}
static inline void R0FlashEnd() { if (g_r0PartAb) RedRenderer::pcGetDevice()->SetRenderState((D3DRENDERSTATETYPE)246, 0); }
