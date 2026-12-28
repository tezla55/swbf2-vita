#include "ParticleSystem.h"
#include "Battlefront2Lod.h"

#include <float.h>

#include "PebbleFL/Common/PblHeap.h"
#include "PebbleFL/Common/PblMatrix.h"
#include "RedEngineFL/Application/pc/pcFLRender.h"
#include "RedEngineFL/Graphics/RedCamera.h"
#include "RedEngineFL/Graphics/RedMaterial.h"
#include "RedEngineFL/Graphics/PC/pcRedRenderer.h"
#include "PebbleFL/Common/PblMath.h"

struct CacheParticle
{
    PblVector3 mPos;
    RedColorValue mColor;
    float mSize;
    float mRotation;
};

extern CacheParticle sCachedParticles[300];

static bool sLodMask[4][4] = {
    { true, true, true, true },
    { true, true, true, false },
    { true, false, true, false },
    { true, false, false, false },
};

static bool sLodFadeMask[4][4] = {
    { false, false, false, true },
    { false, true, false, false },
    { false, false, true, false },
    { false, false, false, false },
};

namespace ParticleSystem
{

float mFadeBias;

void SetMaxDistanceBias(float fBias)
{
    smallEffectLodData.SetMaxDist(fBias + 50.0f);
    mediumEffectLodData.SetMaxDist(fBias + 150.0f);
    largeEffectLodData.SetMaxDist(fBias + 500.0f);
}

void SetFadeBias(float fBias)
{
    ParticleSystem::mFadeBias = fBias;
}

void Init()
{
    SetMaxDistanceBias(0.0f);
    SetFadeBias(0.0f);
}

float mMinParticleSize;

float mCacheBlurValue;

unsigned int uiRenderFlags;

int mCacheBlurParam;

float mFadeVal;

unsigned int mNumCachedParticles;

float mSizeMultiplier;

int mLod;

float mLodFadeVal;

int mCurrentLod;

RedBlendMode mCacheBlendMode;

unsigned int mCacheTexture;

PblBox mBoundingBox;

bool PrepareForRender(ParticleEmitter* pEmitter, const PblVector3& vPos, int iUnused, float fAlpha,
                      unsigned int uiFlags, float fRadius, const PblVector3& vMin, const PblVector3& vMax,
                      float fMaxDist)
{
    const PblMatrix& mCamera = RedRenderer::GetCamera()->GetMatrix();
    const PblVector3 vOffset = mCamera.GetTranslation() - vPos;
    float fDist = DotProduct(mCamera.GetZAxis(), vOffset);
    const float fZoom = RedRenderer::GetCamera()->GetZoom();
    fMaxDist = fZoom * fMaxDist;

    if (fDist > fMaxDist * 0.8f)
    {
        fAlpha = (1.0f - (fDist - fMaxDist * 0.8f) / (fMaxDist * 0.2f)) * fAlpha;
    }

    if (!(uiFlags & 0x20000))
    {
        const float fFadeStart = FLRenderer::GetNearSceneFadeStart() * fZoom - fRadius;
        const float fFadeEnd = FLRenderer::GetNearSceneFadeEnd() * fZoom + fRadius;
        if (fDist > fFadeStart)
        {
            float fT = (fDist - fFadeStart) / (fFadeEnd - fFadeStart);
            fT = Min(fT, 1.0f);
            fAlpha = (1.0f - fT) * fAlpha;
        }
    }

    if (fAlpha <= 0.0f)
    {
        return false;
    }

    fDist -= fRadius;
    const float fLodMaxDist = Min(fMaxDist, 90.0f);
    mFadeVal = fAlpha;

    float fLod = (4.0f / (fLodMaxDist + ParticleSystem::mFadeBias - 20.0f)) * (fDist - 20.0f);
    int iLod;
    if (fLod > 0.0f && !(3.0f > fLod))
    {
        iLod = 3;
        mLodFadeVal = 1.0f;
        fLod = 3.0f;
    }
    else
    {
        if (!(fLod > 0.0f))
        {
            fLod = 0.0f;
        }
        iLod = (int)fLod;
        mLodFadeVal = 1.0f - (fLod - (float)iLod);
        fLod = Max(1.0f, fLod);
    }
    ParticleSystem::mCurrentLod = iLod;
    mSizeMultiplier = fLod * 0.1f + 1.2f;
    mMinParticleSize = fDist * 0.002f + 0.01f;

    RedParticleRenderer::SubmitBounds(vMin, vMax);
    mBoundingBox.SetMax(vMax);
    mBoundingBox.SetMin(vMin);
    mLod = iLod;
    uiRenderFlags = uiFlags;
    return true;
}

void FlushParticleCache()
{
    if (!mNumCachedParticles)
    {
        return;
    }

    RedParticleRenderer::SubmitTexture(mCacheTexture, mCacheBlendMode, 0);
    RedParticleRenderer::SetBlurParams(mCacheBlurValue, mCacheBlurParam);

    char pool[301 * sizeof(PblHeap<unsigned int, float>::RECORD)];
    const PblMatrix& mCamera = RedRenderer::GetCamera()->GetMatrix();
    PblHeap<unsigned int, float> heap(300, FLT_MAX, pool);

    while (mNumCachedParticles)
    {
        --mNumCachedParticles;
        CacheParticle& particle = sCachedParticles[mNumCachedParticles];
        const float fDist = DotProduct(mCamera.GetZAxis(), mCamera.GetTranslation() - particle.mPos) - 1.0f;
        if (fDist > 0.0f)
        {
            if (particle.mSize > fDist)
            {
                particle.mColor.a = (fDist / particle.mSize) * particle.mColor.a;
            }
            heap.Push(mNumCachedParticles, fDist);
        }
    }

    while (!heap.IsEmpty())
    {
        const unsigned int i = heap.Get(0);
        heap.Pop();

        RedColor color;
        color.a = (unsigned char)(int)(sCachedParticles[i].mColor.a * 255.0f);
        color.b = (unsigned char)(int)(sCachedParticles[i].mColor.b * 255.0f);
        color.g = (unsigned char)(int)(sCachedParticles[i].mColor.g * 255.0f);
        color.r = (unsigned char)(int)(sCachedParticles[i].mColor.r * 255.0f);

        RedParticleRenderer::TexCoords texCoords;
        texCoords.u0 = 0;
        texCoords.v0 = 0;
        texCoords.u1 = 255;
        texCoords.v1 = 255;
        RedParticleRenderer::SubmitParticle(PIT_PARTICLE, sCachedParticles[i].mPos, color, sCachedParticles[i].mSize,
                                            sCachedParticles[i].mRotation, texCoords, gVectorUnitX, gVectorUnitY);
    }
}

}

namespace ParticleSystem
{

PblBox& GetBoundingBox()
{
    return ParticleSystem::mBoundingBox;
}

}

namespace ParticleSystem
{

float GetSizeMultiplier()
{
    return ParticleSystem::mSizeMultiplier;
}

}

namespace ParticleSystem
{

float GetMinParticleSize()
{
    return ParticleSystem::mMinParticleSize;
}

}

namespace ParticleSystem
{

bool IsLodActive(int iLod)
{
    return sLodMask[ParticleSystem::mCurrentLod][iLod];
}

}

namespace ParticleSystem
{

float GetLodAlpha(int iLod)
{
    if (sLodFadeMask[ParticleSystem::mCurrentLod][iLod])
    {
        return ParticleSystem::mLodFadeVal * ParticleSystem::mFadeVal;
    }
    return ParticleSystem::mFadeVal;
}

}

namespace ParticleSystem
{

void SetupParticleCache(unsigned int uTexture, RedBlendMode eBlend, float fBlurValue, int iBlurParam)
{
    if (uTexture != ParticleSystem::mCacheTexture || eBlend != ParticleSystem::mCacheBlendMode)
    {
        ParticleSystem::FlushParticleCache();
    }
    ParticleSystem::mCacheTexture = uTexture;
    ParticleSystem::mCacheBlendMode = eBlend;
    ParticleSystem::mCacheBlurValue = fBlurValue;
    ParticleSystem::mCacheBlurParam = iBlurParam;
}

}

namespace ParticleSystem
{

void CacheParticle(const PblVector3& vPos, const RedColorValue& color, float fSize, float fRotation)
{
    if (ParticleSystem::mNumCachedParticles < 300)
    {
        sCachedParticles[ParticleSystem::mNumCachedParticles].mPos = vPos;
        sCachedParticles[ParticleSystem::mNumCachedParticles].mColor = color;
        sCachedParticles[ParticleSystem::mNumCachedParticles].mSize = fSize;
        sCachedParticles[ParticleSystem::mNumCachedParticles].mRotation = fRotation;
        ++ParticleSystem::mNumCachedParticles;
    }
}

}

template void PblHeap<unsigned int, float>::Pop();

CacheParticle sCachedParticles[300];
