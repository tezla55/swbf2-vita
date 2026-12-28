#include <d3dx9math.h>
#include "pcRedParticle.h"

#include <float.h>

#include "PebbleFL/Common/PblMath.h"
#include "PebbleFL/Common/PblHashTable.h"
#include "PebbleFL/Common/PblMatrix.h"
#include "RedEngineFL/Application/pc/pcRenderHelpers.h"
#include "RedEngineFL/Application/pc/pcRenderStateHelpers.h"
#include "RedEngineFL/Graphics/RedCamera.h"
#include "RedEngineFL/Graphics/PC/pcRedPrimitive.h"
#include "RedEngineFL/Graphics/PC/pcRedRenderer.h"
#include "RedEngineFL/Graphics/PC/pcRedShader.h"
#include "RedEngineFL/Graphics/PC/pcRedTexture.h"
#include "RedEngineFL/Graphics/PC/Shaders/pcParticleShader.h"

struct BlurParticleVertexT
{
    PosXYZ pos;
    NormalXYZ normal;
    RedColor color;
    TexCoord uv;
};

struct ParticleVertexT
{
    float x;
    float y;
    float z;
    RedColor color;
    float tu;
    float tv;
};

RedParticleRenderer* RedParticleRenderer::currentCache;

int RedParticleRenderer::s_cacheIndex;

RedParticleRenderer RedParticleRenderer::s_caches[15];

unsigned int kuiParticleShader = PblHash("particle");

RedParticleRenderer::Renderable RedParticleRenderer::_Instance;

RedParticleRenderer::Renderable RedParticleRenderer::_FarInstance;

RedParticleRenderer::Renderable::Renderable()
{
}

RedParticleRenderer::Renderable::~Renderable()
{
}

static inline float Dot(const PblVector3& a, const PblVector3& b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

static inline PblVector3* Cross(PblVector3* pOut, const PblVector3& a, const PblVector3& b)
{
    PblVector3 v(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
    *pOut = v;
    return pOut;
}

static inline bool IsZero(const PblVector3& v)
{
    return v.x == 0.0f && v.y == 0.0f && v.z == 0.0f;
}

static inline void SetXYZ(PosXYZ& out, const PblVector3& v)
{
    out.x = v.x;
    out.y = v.y;
    out.z = v.z;
}

static inline void SetXYZ(NormalXYZ& out, const PblVector3& v)
{
    out.x = v.x;
    out.y = v.y;
    out.z = v.z;
}

static inline void SetXYZ(ParticleVertexT& out, const PblVector3& v)
{
    out.x = v.x;
    out.y = v.y;
    out.z = v.z;
}

static inline void SetXYZ(BlurParticleVertexT& out, const PblVector3& vPos, const PblVector3& vBlur)
{
    SetXYZ(out.pos, vPos);
    SetXYZ(out.normal, vBlur);
}

static inline void SetUV(ParticleVertexT& out, RedColor color, float u, float v)
{
    out.color = color;
    out.tu = u;
    out.tv = v;
}

static inline void SetUV(BlurParticleVertexT& out, RedColor color, float u, float v)
{
    out.color = color;
    out.uv.u = u;
    out.uv.v = v;
}

static float GetCos(float fAngle);
static float GetSin(float fAngle);
static int numIndicesAdded(ParticleInfoType eType);
static int numVertsAdded(ParticleInfoType eType);

static const int MAX_PARTICLES = 200;
int g_r0PartStat = 1;
extern unsigned g_r0PartN, g_r0PartZero; extern float g_r0PartCover, g_r0PartDrawn; extern int g_r0PartZeroOld;

#include "RedEngineFL/Graphics/PC/r0_partmask.h"
extern "C" void Stage2Log(const char* fmt, ...); extern int g_r0PartAb;
extern "C" const R0PartMask* R0TexPartMask(const void* tex);
static unsigned s_r0Batch = 1;
struct R0Outline { unsigned key[6]; unsigned batch; float area; float s[8], t[8]; float gridArea; unsigned nCells; unsigned char cells[8]; };
static const R0Outline* R0GetOutline(const R0PartMask* m, int mode, int lod, unsigned cls, const float* u, const float* v)
{
    static R0Outline s_cache[256];
    unsigned key[6]; key[0] = m->gen; key[1] = 1u + (unsigned)(mode * 4 + lod) + (cls << 4);
    memcpy(&key[2], &u[0], 4); memcpy(&key[3], &u[1], 4); memcpy(&key[4], &v[0], 4); memcpy(&key[5], &v[1], 4);
    unsigned hs = key[0] * 31u + key[1]; for (int k = 2; k < 6; ++k) hs = hs * 31u + (key[k] >> 15);
    R0Outline& o = s_cache[(hs ^ (hs >> 8)) & 255u];
    if (!memcmp(o.key, key, sizeof(key))) { o.batch = s_r0Batch; return &o; }
    if (o.batch == s_r0Batch) return 0;
    o.batch = s_r0Batch;
    memcpy(o.key, key, sizeof(key));
    o.area = o.gridArea = 1.0f; o.nCells = 64; memset(o.cells, 0, sizeof(o.cells));
    const float ul = Min(u[0], u[1]) * 32.0f, uh = Max(u[0], u[1]) * 32.0f, vl = Min(v[0], v[1]) * 32.0f, vh = Max(v[0], v[1]) * 32.0f;
    if (ul < 0.0f || vl < 0.0f || uh > 32.0f || vh > 32.0f || uh - ul < 1.0f || vh - vl < 1.0f) return &o;
    const float iu = 1.0f / (u[1] - u[0]), iv = 1.0f / (v[1] - v[0]);
    float s0 = 9, s1 = -9, t0 = 9, t1 = -9, a0 = 9, a1 = -9, b0 = 9, b1 = -9;
    for (int j = (int)vl; j < 32 && (float)j < vh; ++j) for (int i = (int)ul; i < 32 && (float)i < uh; ++i)
    {
        const int q = j * 32 + i;
        if (((unsigned)m->cls[mode][lod][q >> 1] >> (q & 1 ? 4 : 0) & 15u) <= cls) continue;
        float cs0 = 9, cs1 = -9, ct0 = 9, ct1 = -9;
        for (int k = 0; k < 4; ++k)
        {
            const float x = Min(Max((float)(i + (k & 1)), ul), uh) * (1.0f / 32.0f), y = Min(Max((float)(j + (k >> 1)), vl), vh) * (1.0f / 32.0f);
            const float s = (x - u[0]) * iu, t = (y - v[0]) * iv;
            cs0 = Min(cs0, s); cs1 = Max(cs1, s); ct0 = Min(ct0, t); ct1 = Max(ct1, t);
            a0 = Min(a0, s + t); a1 = Max(a1, s + t); b0 = Min(b0, s - t); b1 = Max(b1, s - t);
        }
        s0 = Min(s0, cs0); s1 = Max(s1, cs1); t0 = Min(t0, ct0); t1 = Max(t1, ct1);
        const int gx0 = Max(0, (int)(cs0 * 8.0f + 0.001f)), gx1 = Min(7, (int)(cs1 * 8.0f - 0.001f)), gy0 = Max(0, (int)(ct0 * 8.0f + 0.001f)), gy1 = Min(7, (int)(ct1 * 8.0f - 0.001f));
        for (int gy = gy0; gy <= gy1; ++gy) for (int gx = gx0; gx <= gx1; ++gx) o.cells[gy] |= (unsigned char)(1u << gx);
    }
    if (s1 < s0) { o.area = o.gridArea = 0.0f; o.nCells = 0; return &o; }
    const float S[8] = { a0 - t0, b1 + t0, s1, s1, a1 - t1, b0 + t1, s0, s0 };
    const float T[8] = { t0, t0, s1 - b1, a1 - s1, t1, t1, s0 - b0, a0 - s0 };
    float ar = 0.0f;
    for (int k = 0; k < 8; ++k) { o.s[k] = Min(Max(S[k], s0), s1); o.t[k] = Min(Max(T[k], t0), t1); }
    for (int k = 0; k < 8; ++k) { const int n = (k + 1) & 7; ar += o.s[k] * o.t[n] - o.s[n] * o.t[k]; }
    o.area = ar * 0.5f;
    o.nCells = 0; for (int gy = 0; gy < 8; ++gy) for (int gx = 0; gx < 8; ++gx) o.nCells += o.cells[gy] >> gx & 1;
    o.gridArea = (float)o.nCells / 64.0f;
    return &o;
}

static const R0Outline* s_r0Outl[200]; static unsigned char s_r0Grid[200];
static int s_r0OutlN = 0;
static unsigned int s_r0Base = 0, s_r0Wrote = 0;
extern int g_r0PartCropThr;

int g_r0PartAb = 0; static struct { const pcRedPrimitive* p; unsigned i, n, full; } s_r0Ab[64]; static unsigned s_r0AbN = 0;
unsigned R0PartAbHas(const pcRedPrimitive* q) { for (unsigned k = 0; k < 64; ++k) if (s_r0Ab[k].p == q && s_r0Ab[k].i == q->m_startIndex && s_r0Ab[k].n == q->m_numIndices) return s_r0Ab[k].full; return 0; }

bool RedParticleRenderer::AddParticle(ParticleInfoType eType, const PblVector3& vPos, const RedColor& color,
                                      float fSize, float fRotation, TexCoords texCoords,
                                      const PblVector3& vRight, const PblVector3& vUp)
{
    if (m_particleIndex >= MAX_PARTICLES)
    {
        return false;
    }

    RedParticleInfoType& info = m_particleCache[m_particleIndex++];
    info.mPit = eType;
    info.mPos = vPos;
    info.mColor = color;
    info.mSize = fSize;
    info.mRotation = fRotation;
    info.u[0] = texCoords.u0 * (1.0f / 256.0f);
    info.v[0] = texCoords.v0 * (1.0f / 256.0f);
    info.u[1] = texCoords.u1 * (1.0f / 256.0f);
    info.v[1] = texCoords.v1 * (1.0f / 256.0f);
    info.mRight = vRight;
    info.mUp = vUp;
    return true;
}

static void R0EmitOutline(const R0Outline* o, bool bGrid, const RedParticleInfoType& info, const PblVector3& vRight, const PblVector3& vUp,
                          const float* u, const float* v, unsigned short b, ParticleVertexT* pVerts, unsigned short* pIndices, int& nVerts, int& nIndices)
{
    nVerts = nIndices = 0;
    if (o->nCells == 0) return;
    nVerts = bGrid ? 81 : 8;
    for (int k = 0; k < nVerts; ++k)
    {
        const float fS = bGrid ? (float)(k % 9) * 0.125f : o->s[k], fT = bGrid ? (float)(k / 9) * 0.125f : o->t[k];
        SetXYZ(pVerts[k], info.mPos + vRight * (2.0f * fS - 1.0f) + vUp * (1.0f - 2.0f * fT));
        SetUV(pVerts[k], info.mColor, u[0] + (u[1] - u[0]) * fS, v[0] + (v[1] - v[0]) * fT);
    }
    if (!bGrid)
    {
        for (int k = 0; k < 6; ++k) { pIndices[k * 3] = b; pIndices[k * 3 + 1] = b + k + 1; pIndices[k * 3 + 2] = b + k + 2; }
        nIndices = 18;
        return;
    }
    for (int gy = 0; gy < 8; ++gy) for (int gx = 0; gx < 8; ++gx)
    {
        if (!(o->cells[gy] >> gx & 1)) continue;
        const unsigned short g = (unsigned short)(b + gy * 9 + gx); unsigned short* p = pIndices + nIndices;
        p[0] = g; p[1] = g + 1; p[2] = g + 10; p[3] = g; p[4] = g + 10; p[5] = g + 9;
        nIndices += 6;
    }
}

void RedParticleRenderer::AddParticleToBuffers(void* pVertices, unsigned short* pIndices)
{
    ParticleVertexT* pVerts = (ParticleVertexT*)pVertices;
    BlurParticleVertexT* pBlurVerts = (BlurParticleVertexT*)pVertices;
    const PblMatrix& mCamera = RedRenderer::GetCamera()->GetMatrix();

    m_blurBounds._vMin = PblVector3(FLT_MAX, FLT_MAX, FLT_MAX);
    m_blurBounds._vMax = PblVector3(-FLT_MAX, -FLT_MAX, -FLT_MAX);

    bool bStreakStart = false;
    unsigned int iBaseVertex = s_r0Base;

    float fR0N, fR0F, fR0W, fR0H; RedRenderer::GetCamera()->GetFrustum(fR0N, fR0F, fR0W, fR0H);
    const float fR0X = 2.0f * fR0N / fR0W, fR0Y = 2.0f * fR0N / fR0H;

    for (int i = 0; i < m_particleIndex; ++i)
    {
        const RedParticleInfoType& info = m_particleCache[i];
        const unsigned short b = (unsigned short)iBaseVertex;
        int nVerts = 0;
        int nIndices = 0;
        const R0Outline* pR0Out = i < s_r0OutlN ? s_r0Outl[i] : 0; const bool bR0Grid = pR0Out && s_r0Grid[i];
        if (info.mPit == PIT_PARTICLE || info.mPit == PIT_ANIMATED || info.mPit == PIT_FLAT)
        {
            ++g_r0PartN;

            if (info.mColor.a == 0 && m_blendMode != BLEND_BLUR)
            {
                ++g_r0PartZero;
                if (!g_r0PartZeroOld)
                {
                    for (int k = 0; k < 4; ++k) { SetXYZ(pVerts[k], info.mPos); SetUV(pVerts[k], info.mColor, 0.0f, 0.0f); }
                    for (int k = 0; k < 6; ++k) pIndices[k] = b;
                    pIndices += 6; pVerts += 4; iBaseVertex += 4;
                    continue;
                }
            }
            const PblVector3 vC = g_r0PartStat ? info.mPos - mCamera.GetTranslation() : PblVector3(0.0f, 0.0f, 0.0f);
            const float fZ = g_r0PartStat ? -Dot(mCamera.GetZAxis(), vC) : 0.0f;
            if (fZ > 0.3f)
            {
                const float fHalf = info.mPit == PIT_FLAT ? info.mSize : info.mSize * 0.5f, fI = 1.0f / fZ;
                const float x = Dot(mCamera.GetXAxis(), vC) * fR0X * fI, y = Dot(mCamera.GetYAxis(), vC) * fR0Y * fI;
                const float rx = fHalf * fR0X * fI, ry = fHalf * fR0Y * fI;
                const float w = Min(x + rx, 1.0f) - Max(x - rx, -1.0f), h = Min(y + ry, 1.0f) - Max(y - ry, -1.0f);
                float fArea = w > 0.0f && h > 0.0f ? w * h * 0.25f : 0.0f;
                g_r0PartCover += fArea;
                if (pR0Out) fArea *= bR0Grid ? pR0Out->gridArea : pR0Out->area;
                g_r0PartDrawn += fArea;
            }
        }

        switch (info.mPit)
        {
        case PIT_PARTICLE:
        case PIT_ANIMATED:
            if (m_blendMode == BLEND_BLUR)
            {
                SetUV(pBlurVerts[0], info.mColor, info.u[1], info.v[0]);
                SetUV(pBlurVerts[1], info.mColor, info.u[0], info.v[0]);
                SetUV(pBlurVerts[2], info.mColor, info.u[1], info.v[1]);
                SetUV(pBlurVerts[3], info.mColor, info.u[0], info.v[1]);

                float fRotation = info.mRotation;
                const float fHalfSize = info.mSize * 0.5f;
                PblVector3 vRight;
                PblVector3 vUp;
                if (fRotation == 0.0f)
                {
                    vRight = mCamera.GetXAxis();
                }
                else
                {
                    vRight = mCamera.GetXAxis() * GetCos(fRotation) + mCamera.GetYAxis() * GetSin(fRotation);
                }
                if (fRotation == 0.0f)
                {
                    vUp = mCamera.GetYAxis();
                }
                else
                {
                    vUp = mCamera.GetYAxis() * GetCos(fRotation) - mCamera.GetXAxis() * GetSin(fRotation);
                }

                pBlurVerts[0].normal.SetNormal(info.mPos + (vRight + vUp) * (m_blurValue + fHalfSize));
                pBlurVerts[1].normal.SetNormal(info.mPos + (vUp - vRight) * (m_blurValue + fHalfSize));
                pBlurVerts[2].normal.SetNormal(info.mPos + (-(vUp - vRight)) * (m_blurValue + fHalfSize));
                pBlurVerts[3].normal.SetNormal(info.mPos + (-(vRight + vUp)) * (m_blurValue + fHalfSize));

                pBlurVerts[0].pos.SetPos(info.mPos + (vRight + vUp) * fHalfSize);
                pBlurVerts[1].pos.SetPos(info.mPos + (vUp - vRight) * fHalfSize);
                pBlurVerts[2].pos.SetPos(info.mPos + (-(vUp - vRight)) * fHalfSize);
                pBlurVerts[3].pos.SetPos(info.mPos + (-(vRight + vUp)) * fHalfSize);
            }
            else
            {
                float fRotation = info.mRotation;
                const float fHalfSize = info.mSize * 0.5f;
                float fCos = 1.0f, fSin = 0.0f;
                PblVector3 vRight;
                PblVector3 vUp;
                if (fRotation == 0.0f)
                {
                    vRight = mCamera.GetXAxis() * fHalfSize;
                }
                else
                {
                    fCos = GetCos(fRotation);
                    fSin = GetSin(fRotation);
                    vRight = mCamera.GetXAxis() * (fCos * fHalfSize)
                           + mCamera.GetYAxis() * (fSin * fHalfSize);
                }
                if (fRotation == 0.0f)
                {
                    vUp = mCamera.GetYAxis() * fHalfSize;
                }
                else
                {
                    vUp = mCamera.GetYAxis() * (fCos * fHalfSize)
                        - mCamera.GetXAxis() * (fSin * fHalfSize);
                }

                if (pR0Out) { R0EmitOutline(pR0Out, bR0Grid, info, vRight, vUp, info.u, info.v, b, pVerts, pIndices, nVerts, nIndices); break; }

                SetUV(pVerts[0], info.mColor, info.u[1], info.v[0]);
                SetUV(pVerts[1], info.mColor, info.u[0], info.v[0]);
                SetUV(pVerts[2], info.mColor, info.u[1], info.v[1]);
                SetUV(pVerts[3], info.mColor, info.u[0], info.v[1]);
                SetXYZ(pVerts[0], info.mPos + vRight + vUp);
                SetXYZ(pVerts[1], info.mPos - vRight + vUp);
                SetXYZ(pVerts[2], info.mPos + vRight - vUp);
                SetXYZ(pVerts[3], info.mPos - vRight - vUp);
            }
            pIndices[0] = b + 1;
            pIndices[1] = b;
            pIndices[2] = b + 2;
            pIndices[3] = b + 1;
            pIndices[4] = b + 2;
            pIndices[5] = b + 3;
            nIndices = 6;
            nVerts = 4;
            break;

        case PIT_STREAK_HEAD:
            bStreakStart = true;
            break;

        case PIT_STREAK:
        {
            const RedParticleInfoType& prev = m_particleCache[i - 1];
            const PblVector3 vSplit = CalcStreakSplitVector(prev.mPos, prev.mPos, info.mPos, prev.mSize, mCamera);
            SetXYZ(pVerts[0], prev.mPos + vSplit);
            SetUV(pVerts[0], prev.mColor, prev.mRotation, 0.0f);
            SetXYZ(pVerts[1], prev.mPos - vSplit);
            SetUV(pVerts[1], prev.mColor, prev.mRotation, 1.0f);
            if (!bStreakStart)
            {
                pIndices[0] = b - 2;
                pIndices[1] = b;
                pIndices[2] = b - 1;
                pIndices[3] = b;
                pIndices[4] = b + 1;
                pIndices[5] = b - 1;
                nIndices = 6;
            }
            bStreakStart = false;
            nVerts = 2;
            break;
        }

        case PIT_STREAK_TAIL:
        {
            const RedParticleInfoType& prev = m_particleCache[i - 1];
            const RedParticleInfoType& prev2 = m_particleCache[i - 2];
            PblVector3 vSplit = CalcStreakSplitVector(prev2.mPos, prev.mPos, info.mPos, prev.mSize, mCamera);
            SetXYZ(pVerts[0], prev.mPos + vSplit);
            SetUV(pVerts[0], prev.mColor, prev.mRotation, 0.0f);
            SetXYZ(pVerts[1], prev.mPos - vSplit);
            SetUV(pVerts[1], prev.mColor, prev.mRotation, 1.0f);
            pIndices[0] = b - 2;
            pIndices[1] = b;
            pIndices[2] = b - 1;
            pIndices[3] = b;
            pIndices[4] = b + 1;
            pIndices[5] = b - 1;

            vSplit = CalcStreakSplitVector(prev.mPos, info.mPos, info.mPos, info.mSize, mCamera);
            SetXYZ(pVerts[2], info.mPos + vSplit);
            SetUV(pVerts[2], info.mColor, info.mRotation, 0.0f);
            SetXYZ(pVerts[3], info.mPos - vSplit);
            SetUV(pVerts[3], info.mColor, info.mRotation, 1.0f);
            pIndices[6] = b;
            pIndices[7] = b + 2;
            pIndices[8] = b + 1;
            pIndices[9] = b + 2;
            pIndices[10] = b + 3;
            pIndices[11] = b + 1;
            nIndices = 12;
            nVerts = 4;
            break;
        }

        case PIT_LASER_START:
            break;

        case PIT_LASER_END:
        {
            const RedParticleInfoType& prev = m_particleCache[i - 1];
            PblVector3 vStart = prev.mPos;
            const PblVector3 vEnd = info.mPos;
            const float fStartWidth = prev.mSize;
            const float fEndWidth = info.mSize;

            const RedCamera* pCamera = RedRenderer::GetCamera();
            const PblVector3 vCamPos = pCamera->GetMatrix().GetTranslation();
            const PblVector3 vToStart = vStart - vCamPos;
            const PblVector3 vToEnd = vEnd - vCamPos;

            PblVector3 vNormal = CrossProduct(vToEnd, vToStart);
            if (IsZero(vNormal))
            {
                vNormal = -pCamera->GetMatrix().GetXAxis();
            }
            else
            {
                vNormal = Normalize(vNormal);
            }

            PblVector3 vWidth = vNormal * fStartWidth;
            PblVector3 vSide = CrossProduct(vToStart, vWidth);
            PblVector3 vSideNorm = Normalize(vSide);
            PblVector3 vDepth = vSideNorm * fStartWidth;

            if (m_blendMode == BLEND_BLUR)
            {
                const PblVector3 vBack = vStart - vDepth;

                SetUV(pBlurVerts[0], info.mColor, 0.0f, 0.0f);
                PblVector3 vPos = vBack + vWidth;
                SetXYZ(pBlurVerts[0], vPos, vPos + (vNormal - vSideNorm) * m_blurValue);
                vPos = vBack - vWidth;
                SetUV(pBlurVerts[1], info.mColor, 0.0f, 1.0f);
                SetXYZ(pBlurVerts[1], vPos, vPos + (-vNormal - vSideNorm) * m_blurValue);
                vPos = vStart + vWidth;
                SetUV(pBlurVerts[2], info.mColor, 0.25f, 0.0f);
                SetXYZ(pBlurVerts[2], vPos, vPos + vNormal * m_blurValue);
                vPos = vStart - vWidth;
                SetUV(pBlurVerts[3], info.mColor, 0.25f, 1.0f);
                SetXYZ(pBlurVerts[3], vPos, vPos + -vNormal * m_blurValue);

                const PblVector3 vToEndCam = vEnd - mCamera.GetTranslation();
                const PblVector3 vEndWidth = vNormal * info.mSize;
                PblVector3 vEndSide = CrossProduct(vToEndCam, vEndWidth);
                PblVector3 vEndSideNorm = Normalize(vEndSide);

                const PblVector3 vZero(0.0f, 0.0f, 0.0f);
                SetUV(pBlurVerts[4], info.mColor, 0.25f, 0.5f);
                SetXYZ(pBlurVerts[4], vStart, vZero);
                SetUV(pBlurVerts[5], info.mColor, 1.0f, 0.5f);
                SetXYZ(pBlurVerts[5], vEnd, vZero);
                vPos = vEnd + vEndWidth;
                SetUV(pBlurVerts[6], info.mColor, 1.0f, 0.0f);
                SetXYZ(pBlurVerts[6], vPos, vPos + vNormal * m_blurValue);
                vPos = vEnd - vEndWidth;
                SetUV(pBlurVerts[7], info.mColor, 1.0f, 1.0f);
                SetXYZ(pBlurVerts[7], vPos, vPos + -vNormal * m_blurValue);

                static const unsigned short s_blurIndices[18] = {
                    0, 2, 1, 2, 3, 1, 2, 6, 5, 2, 5, 4, 4, 5, 3, 3, 5, 7
                };
                for (int k = 0; k < 18; ++k)
                {
                    pIndices[k] = b + s_blurIndices[k];
                }
                nVerts = 8;
                nIndices = 18;
                break;
            }

            unsigned char startAlpha = info.mColor.a;
            unsigned char midAlpha = 0;
            const PblVector3 vDir = vEnd - vStart;
            if (SquaredLength(vDir) > 0.0f)
            {
                PblVector3 vDirNorm = Normalize(vDir);
                const PblVector3 vStartToCam = vCamPos - vStart;
                const PblVector3 vOffLine = vStartToCam - vDirNorm * DotProduct(vStartToCam, vDirNorm);
                if (fStartWidth * fStartWidth > SquaredLength(vOffLine))
                {
                    startAlpha = 0;
                    vStart = (vEnd + vStart) * 0.5f;
                    vDepth = mCamera.GetXAxis() * fStartWidth;
                    vWidth = mCamera.GetYAxis() * fStartWidth;
                    midAlpha = info.mColor.a;
                }
            }

            const PblVector3 vBack = vStart - vDepth;
            SetXYZ(pVerts[0], vBack + vWidth);
            SetUV(pVerts[0], info.mColor, 0.0f, 0.0f);
            SetXYZ(pVerts[1], vBack - vWidth);
            SetUV(pVerts[1], info.mColor, 0.0f, 1.0f);
            SetXYZ(pVerts[2], vStart + vWidth);
            SetUV(pVerts[2], info.mColor, 0.25f, 0.0f);
            SetXYZ(pVerts[3], vStart - vWidth);
            SetUV(pVerts[3], info.mColor, 0.25f, 1.0f);
            pIndices[0] = b;
            pIndices[1] = b + 2;
            pIndices[2] = b + 1;
            pIndices[3] = b + 2;
            pIndices[4] = b + 3;
            pIndices[5] = b + 1;
            nVerts = 4;
            nIndices = 6;

            if (startAlpha)
            {
                RedColor color(info.mColor, startAlpha);
                const PblVector3 vEndWidth = vNormal * fEndWidth;
                SetXYZ(pVerts[4], vStart);
                SetUV(pVerts[4], prev.mColor, 0.25f, 0.5f);
                SetXYZ(pVerts[5], vEnd + vEndWidth);
                SetUV(pVerts[5], color, 1.0f, 0.0f);
                SetXYZ(pVerts[6], vEnd - vEndWidth);
                SetUV(pVerts[6], color, 1.0f, 1.0f);
                pIndices[6] = b + 2;
                pIndices[7] = b + 5;
                pIndices[8] = b + 4;
                pIndices[9] = b + 4;
                pIndices[10] = b + 5;
                pIndices[11] = b + 6;
                pIndices[12] = b + 6;
                pIndices[13] = b + 3;
                pIndices[14] = b + 4;
                nVerts = 7;
                nIndices = 15;
            }

            if (midAlpha)
            {
                RedColor color(prev.mColor, midAlpha);
                const PblVector3 vMid = vStart + vDepth;
                SetXYZ(pVerts[nVerts], vMid + vWidth);
                SetUV(pVerts[nVerts], color, 0.0f, 0.0f);
                SetXYZ(pVerts[nVerts + 1], vMid - vWidth);
                SetUV(pVerts[nVerts + 1], color, 0.0f, 1.0f);
                unsigned short* pOut = pIndices + nIndices;
                pOut[0] = b + 2;
                pOut[1] = b + nVerts;
                pOut[2] = b + nVerts + 1;
                pOut[3] = b + 2;
                pOut[4] = b + nVerts + 1;
                for (int k = 5; k < 15; ++k)
                {
                    pOut[k] = b + 3;
                }
                nVerts += 5;
                nIndices += 15;
            }
            else
            {
                for (int k = 0; k < 6; ++k)
                {
                    pIndices[nIndices + k] = b + 6;
                }
                nVerts += 2;
                nIndices += 6;
            }
            break;
        }

        case PIT_FLAT:
        {
            const PblVector3 vRight = info.mRight * info.mSize;
            const PblVector3 vUp = info.mUp * info.mSize;
            if (pR0Out)
            {
                static const float s_uv[2] = { 0.0f, 1.0f };
                R0EmitOutline(pR0Out, bR0Grid, info, vRight, vUp, s_uv, s_uv, b, pVerts, pIndices, nVerts, nIndices);
                break;
            }
            SetUV(pVerts[0], info.mColor, 1.0f, 0.0f);
            SetUV(pVerts[1], info.mColor, 0.0f, 0.0f);
            SetUV(pVerts[2], info.mColor, 1.0f, 1.0f);
            SetUV(pVerts[3], info.mColor, 0.0f, 1.0f);
            SetXYZ(pVerts[0], info.mPos + vRight + vUp);
            SetXYZ(pVerts[1], info.mPos - vRight + vUp);
            SetXYZ(pVerts[2], info.mPos + vRight - vUp);
            SetXYZ(pVerts[3], info.mPos - vRight - vUp);
            pIndices[0] = b + 1;
            pIndices[1] = b;
            pIndices[2] = b + 2;
            pIndices[3] = b + 1;
            pIndices[4] = b + 2;
            pIndices[5] = b + 3;
            nIndices = 6;
            nVerts = 4;
            break;
        }

        default:
            break;
        }

        pIndices += nIndices;
        if (m_blendMode == BLEND_BLUR)
        {
            pBlurVerts += nVerts;
        }
        else
        {
            pVerts += nVerts;
        }
        iBaseVertex += nVerts;
    }
    s_r0Wrote = iBaseVertex - s_r0Base;
}

const PblVector3 CalcStreakSplitVector(const PblVector3& vPrev, const PblVector3& vCur,
                                       const PblVector3& vNext, float fWidth,
                                       const PblMatrix& mCamera)
{
    const PblVector3 vDir = (vCur - vPrev) + (vNext - vCur);
    const PblVector3 vToCam = vCur - mCamera.GetTranslation();
    PblVector3 vSplit;
    Cross(&vSplit, vDir, vToCam);
    if (IsZero(vSplit))
    {
        return mCamera.GetYAxis() * fWidth;
    }

    PblVector3 vNorm;
    D3DXVec3Normalize(reinterpret_cast<D3DXVECTOR3*>(&vNorm), reinterpret_cast<const D3DXVECTOR3*>(&vSplit));
    return vNorm * fWidth;
}

void RedParticleRenderer::Cleanup()
{
    FLRenderer::RemoveRenderable(&RedParticleRenderer::_Instance);
    FLRenderer::RemoveRenderable(&RedParticleRenderer::_FarInstance);
    currentCache = 0;
}

static const float kRadiansPerAngleStep = 6.2831855f / 512.0f;

static float GetCos(float fAngle)
{
    return PblMath::Cos(fAngle * kRadiansPerAngleStep);
}

static float GetSin(float fAngle)
{
    return PblMath::Sin(fAngle * kRadiansPerAngleStep);
}

void RedParticleRenderer::Init()
{
    FLRenderer::AddRenderable(&RedParticleRenderer::_Instance, 3, 0x12c);
    FLRenderer::AddRenderable(&RedParticleRenderer::_FarInstance, 1, 0x12c);

    currentCache = 0;
    s_cacheIndex = 0;
}

bool RedParticleRenderer::IsFull()
{
    RedParticleRenderer* pCache = RedParticleRenderer::currentCache;
    if (pCache)
    {
        return pCache->m_particleIndex >= 200;
    }
    return false;
}

void RedParticleRenderer::Renderable::Render(int value)
{
    RenderAll();
}

extern "C" void Stage2Log(const char* fmt, ...);
unsigned g_r0PartN = 0, g_r0PartZero = 0; float g_r0PartCover = 0.0f, g_r0PartDrawn = 0.0f; int g_r0PartZeroOld = 1;
int g_r0HazeOld = 0, g_r0HazeFresh = 0; unsigned g_r0HazeStale = 0;
int g_r0BlurSeen;

void RedParticleRenderer::R0ChooseOutlines(unsigned int& ruiVerts, unsigned int& ruiIndices)
{
    s_r0OutlN = 0; ++s_r0Batch;
    if (m_blendMode == BLEND_BLUR) return;
    const RedTexture* pTex = RedTexture::Find(m_texHash);
    const R0PartMask* pMask = pTex ? R0TexPartMask(pTex->pcGetD3DTexture()) : 0;
    if (!pMask) return;
    const PblMatrix& mCamera = RedRenderer::GetCamera()->GetMatrix();
    float fN, fF, fW, fH; RedRenderer::GetCamera()->GetFrustum(fN, fF, fW, fH);
    const float fPx = 400.0f * fN / fH;
    const int iMode = m_blendMode == BLEND_NORMAL ? 0 : 1;
    s_r0OutlN = m_particleIndex;
    for (int i = 0; i < m_particleIndex; ++i)
    {
        const RedParticleInfoType& info = m_particleCache[i];
        s_r0Outl[i] = 0; s_r0Grid[i] = 0;
        const bool bFlat = info.mPit == PIT_FLAT;
        if ((info.mPit != PIT_PARTICLE && info.mPit != PIT_ANIMATED && !bFlat) || (info.mColor.a == 0 && !g_r0PartZeroOld)) continue;
        const PblVector3 vC = info.mPos - mCamera.GetTranslation();
        const float fZ = -Dot(mCamera.GetZAxis(), vC);
        if (!(fZ > 0.05f)) continue;
        float fSize = info.mSize * fPx / fZ;
        float u[2] = { info.u[0], info.u[1] }, v[2] = { info.v[0], info.v[1] };
        if (bFlat)
        {

            u[0] = v[0] = 0.0f; u[1] = v[1] = 1.0f;
            const PblVector3 vN = CrossProduct(info.mRight, info.mUp); const float fN = sqrtf(SquaredLength(vN)), fL = Min(SquaredLength(info.mRight), SquaredLength(info.mUp));
            if (!(fN > 0.01f) || !(fL > 0.25f)) continue;
            float fFar = 0.0f, fCos = 1.0f, fNearZ = 1e9f;
            for (int k = 0; k < 4; ++k)
            {
                const PblVector3 p = vC + info.mRight * (k & 1 ? info.mSize : -info.mSize) + info.mUp * (k & 2 ? info.mSize : -info.mSize);
                const float z = -Dot(mCamera.GetZAxis(), p);
                fFar = Max(fFar, z); fNearZ = Min(fNearZ, z);
            }
            if (!(fNearZ > 0.05f)) continue;

            const float fR = sqrtf(SquaredLength(vC)) + 1.5f * info.mSize;
            fCos = fabsf(Dot(vN, vC)) / (fN * fR);
            fSize = 2.0f * info.mSize * sqrtf(fL) * fPx / fFar * fCos;
        }
        if (!(fSize > 24.0f)) continue;

        const float fT = Max((float)pMask->w * fabsf(u[1] - u[0]), (float)pMask->h * fabsf(v[1] - v[0])) / fSize;
        const int iLod = fT <= 0.7f ? 0 : fT <= 1.4f ? 1 : fT <= 2.8f ? 2 : -1;
        if (iLod < 0) continue;

        unsigned uiStrength = info.mColor.a;
        if (iMode) uiStrength = (uiStrength * Max(info.mColor.r, Max(info.mColor.g, info.mColor.b)) + 254u) / 255u;
        unsigned uiCls = 0; while (uiCls < 15 && kR0PartCls[uiCls + 1] * uiStrength < (unsigned)g_r0PartCropThr) ++uiCls;
        const R0Outline* p = R0GetOutline(pMask, iMode, iLod, uiCls, u, v);
        if (!p) continue;
        const float fGrid = p->gridArea + 6.0f / fSize;
        if (p->nCells && fSize > 80.0f && fGrid < p->area * 0.85f && fGrid < 0.9f) { s_r0Outl[i] = p; s_r0Grid[i] = 1; ruiVerts += 81 - 4; ruiIndices += p->nCells * 6; ruiIndices -= 6; }
        else if (p->nCells == 0) { s_r0Outl[i] = p; ruiVerts -= 4; ruiIndices -= 6; }
        else if (p->area < 0.95f) { s_r0Outl[i] = p; ruiVerts += 4; ruiIndices += 12; }
    }
}

void RedParticleRenderer::RenderAll()
{
    for (int i = 0; i < s_cacheIndex; ++i)
    {
        RedParticleRenderer& cache = s_caches[i];
        if (cache.m_blendMode == BLEND_BLUR && !RedParticleRenderer::s_blurEnable)
        {
            continue;
        }
        if (!cache.m_numVerts)
        {
            continue;
        }

        unsigned int uiR0Verts = cache.m_numVerts, uiR0Indices = cache.m_numIndices;
        cache.R0ChooseOutlines(uiR0Verts, uiR0Indices);
        const bool bR0None = uiR0Indices == 0;
        if (bR0None && !g_r0PartAb) continue;
        if (bR0None) { uiR0Verts = uiR0Indices = 3; }

        const bool bR0Ab = g_r0PartAb && s_r0OutlN;
        pcRedPrimitive* pPrimitive;
        if (cache.m_blendMode == BLEND_BLUR)
        {
            pPrimitive = pcRedPrimitive::Create(D3DPT_TRIANGLELIST, 0x2a2, sizeof(BlurParticleVertexT),
                                                cache.m_numVerts, cache.m_numIndices, false);
        }
        else
        {
            pPrimitive = pcRedPrimitive::Create(D3DPT_TRIANGLELIST, 0x282, sizeof(ParticleVertexT),
                                                bR0Ab ? uiR0Verts + cache.m_numVerts : uiR0Verts, bR0Ab ? uiR0Indices + cache.m_numIndices : uiR0Indices, false);
        }
        void* pVertices = pPrimitive->BeginVertexData();
        if (!pVertices)
        {
            return;
        }
        unsigned short* pIndices = pPrimitive->BeginIndexData();
        cache.AddParticleToBuffers(pVertices, pIndices);
        if (!bR0None && s_r0Wrote > uiR0Verts) { static int s_n = 0; if (s_n++ < 8) Stage2Log("R0PARTCOUNT BAD wrote=%u of %u", s_r0Wrote, uiR0Verts); }
        if (bR0None) pIndices[0] = pIndices[1] = pIndices[2] = 0;
        if (bR0Ab)
        {
            s_r0OutlN = 0; s_r0Base = uiR0Verts;
            cache.AddParticleToBuffers((ParticleVertexT*)pVertices + uiR0Verts, pIndices + uiR0Indices);
            s_r0Base = 0; pPrimitive->m_primCount = uiR0Indices / 3;
            s_r0Ab[s_r0AbN & 63].full = cache.m_numIndices / 3; s_r0Ab[s_r0AbN & 63].p = pPrimitive; s_r0Ab[s_r0AbN & 63].i = pPrimitive->m_startIndex; s_r0Ab[s_r0AbN++ & 63].n = pPrimitive->m_numIndices;
        }
        pPrimitive->EndVertexData();
        pPrimitive->EndIndexData();

        pcParticleShader* pShader;
        if (cache.m_blendMode == BLEND_BLUR)
        {
            {
                static unsigned s_n = 0, s_v = 0;
                ++s_n; s_v += cache.m_numVerts; g_r0BlurSeen = 1;
                if (s_n == 1 || s_n % 300 == 0) Stage2Log("R0BLUR batches=%u verts=%u buf=%p", s_n, s_v,
                                                         (void*)RedRenderer::pcGetBuffer(PC_BUFFER_REFRACTION));
            }
            pShader = (pcParticleShader*)pcRedShader::Create(kuiParticleShader, 0x2a2, &cache.m_texHash, 1, 4,
                                                             RedColor::WHITE, RedColor::BLACK, 32.0f);
            pShader->m_blurEnable = true;
            pShader->m_blurBuffer = RedRenderer::pcGetBuffer(PC_BUFFER_REFRACTION);
        }
        else
        {
            pShader = (pcParticleShader*)pcRedShader::Create(kuiParticleShader, 0x282, &cache.m_texHash, 1,
                                                             cache.m_blendMode == BLEND_NORMAL ? 4 : 0x44,
                                                             RedColor::WHITE, RedColor::BLACK, 32.0f);
        }

        RedRenderer::pcRenderPrimitive(pPrimitive, pShader,
                                       gMatrixIdentity, RedColor::WHITE,
                                       cache.m_uiRenderFlags | 0x10, 0, 0, 0);
        pShader->Release();
        pPrimitive->Release();
    }
    s_cacheIndex = 0;
    currentCache = 0;
}

void RedParticleRenderer::SetBlurParams(float fBlurValue, int iBlurParam)
{
    if (currentCache)
    {
        currentCache->m_blurValue = fBlurValue;
        currentCache->m_blurParam = (float)iBlurParam;
    }
}

void RedParticleRenderer::SetCurrentCache(unsigned int uTexture, RedBlendMode eBlend, unsigned int uiRenderFlags)
{
    for (int i = 0; i < s_cacheIndex; ++i)
    {
        if (s_caches[i].m_texHash == uTexture && s_caches[i].m_blendMode == eBlend &&
            s_caches[i].m_uiRenderFlags == uiRenderFlags)
        {
            currentCache = &s_caches[i];
            return;
        }
    }
    if (s_cacheIndex >= 15)
    {
        currentCache = 0;
        return;
    }
    if (!currentCache || currentCache->m_numVerts > 0)
    {
        currentCache = &s_caches[s_cacheIndex++];
    }
    currentCache->m_texHash = uTexture;
    currentCache->m_blendMode = eBlend;
    currentCache->m_uiRenderFlags = uiRenderFlags;
    currentCache->m_numVerts = 0;
    currentCache->m_numIndices = 0;
    currentCache->m_particleIndex = 0;
}

void RedParticleRenderer::SubmitBounds(PblVector3 const& vMin, PblVector3 const& vMax)
{
}

void RedParticleRenderer::SubmitParticle(ParticleInfoType eType, PblVector3 const& vPos, RedColor const& color,
                                         float fSize, float fRotation, TexCoords texCoords,
                                         PblVector3 const& vRight, PblVector3 const& vUp)
{
    if (!currentCache)
    {
        return;
    }
    if (!currentCache->AddParticle(eType, vPos, color, fSize, fRotation, texCoords, vRight, vUp))
    {
        return;
    }

    currentCache->m_numVerts += numVertsAdded(eType);
    currentCache->m_numIndices += numIndicesAdded(eType);
    if (eType == PIT_STREAK)
    {
        const int i = currentCache->m_particleIndex;
        if (i >= 2 && currentCache->m_particleCache[i - 2].mPit == PIT_STREAK_HEAD)
        {
            currentCache->m_numIndices -= 6;
        }
    }
}

void RedParticleRenderer::SubmitTexture(unsigned int uTexture, RedBlendMode eBlend, unsigned int uiRenderFlags)
{
    SetCurrentCache(uTexture, eBlend, uiRenderFlags);
}

static int numIndicesAdded(ParticleInfoType eType)
{
    switch (eType)
    {
    case PIT_PARTICLE:
    case PIT_STREAK:
    case PIT_FLAT:
    case PIT_ANIMATED:
        return 6;
    case PIT_STREAK_TAIL:
        return 12;
    case PIT_LASER_END:
        return 21;
    default:
        return 0;
    }
}

static int numVertsAdded(ParticleInfoType eType)
{
    switch (eType)
    {
    case PIT_STREAK:
        return 2;
    case PIT_LASER_END:
        return 9;
    case PIT_PARTICLE:
    case PIT_STREAK_TAIL:
    case PIT_FLAT:
    case PIT_ANIMATED:
        return 4;
    default:
        return 0;
    }
}
