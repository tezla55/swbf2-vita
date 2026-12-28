#include "ParticleEmitterObject.h"
#include "PebbleFL/Common/PblVector.h"
#include "ParticleEmitter.h"
#include "NetGame.h"
#include "PebbleFL/Common/PblRandom.h"
#include "Particle.h"
#include "ParticleSystem.h"
#include "Battlefront2Lod.h"
#include "PebbleFL/Common/PblMath.h"

#include <math.h>

static const float EPSILON = 0.0001f;

extern PblVector3 gVectorZero;

PblVector3 Min(const PblVector3& a, const PblVector3& b);
PblVector3 Max(const PblVector3& a, const PblVector3& b);

bool ParticleEmitterObject::sForceRegisterStep;

extern Particle sParticleCache[128];
extern ParticleEmitterObject sPEO;

namespace ParticleSystem
{
bool IsLodActive(int iLod);
}

MemoryPool ParticleEmitterObject::sMemoryPool("ParticleEmitterObject", sizeof(ParticleEmitterObject));

ParticleEmitterObject* ParticleEmitterObject::Create(const ParticleEmitterClass* pClass)
{
    if (sMemoryPool.mUsed >= sMemoryPool.mCount)
    {
        return 0;
    }
    if (NetGame::IsEnabled() && !NetGame::IsClient() &&
        !(NetGame::IsOneWorld() && !(NetGame::IsHost() && NetGame::IsDedicated())))
    {
        return 0;
    }
    return new ParticleEmitterObject(pClass);
}

ParticleEmitterObject::ParticleEmitterObject(const ParticleEmitterClass* pClass)
    : RedSceneObject(pClass->mLodData)
{
    mLifeTime = 0.0f;
    mEmitter = ParticleEmitter::Create(pClass);
    mEmitterInfoData = 0;
    ActivateThread(0, PER_FRAME);
    mRegisterTime = 0.0f;
    mStopFlag = false;
    mIsChildPEO = false;
    if (mEmitter)
    {
        mEmitterBoundingRadius = pClass->mBoundingRadius;
        _pLodData = mEmitter->mClass->mLodData;
    }
    m_uiAttachFlags |= UPDATE_REQUIRED;
    bIsEmitterEmitter = false;
    mbAddedToScene = true;
}

ParticleEmitterObject::~ParticleEmitterObject()
{
    delete mEmitter;
    mEmitter = 0;
}

void ParticleEmitterObject::StopAndFinish()
{
    mStopFlag = true;
    if (mEmitter)
    {
        mEmitter->StopAndFinish(mLifeTime);
    }
}

void ParticleEmitterObject::StopNow()
{
    while (mEmitter)
    {
        mEmitter = mEmitter->DeleteAndReturnNext();
    }
}

void ParticleEmitterObject::PermaRemoveParticleEffect()
{
    RedSceneObject::RemoveFromScene();
    mbAddedToScene = false;
}

bool ParticleEmitterObject::IsEffectActive() const
{
    return mEmitter != 0;
}

void ParticleEmitterObject::ActivateEffect()
{
    if (mEmitter)
    {
        FLEffectObject::ActivateEffect();
    }
}

void ParticleEmitterObject::DeactivateEffect()
{
    if (mEmitter)
    {
        StopAndFinish();
        return;
    }
    m_uiAttachFlags &= ~UPDATE_REQUIRED;
    FLEffectObject::DeactivateEffect();
}

void ParticleEmitterObject::Render(unsigned char ucViewport, float fDist, unsigned int uiFlags)
{
    Render_(ucViewport, fDist, uiFlags);
}

void ParticleEmitterObject::RegisterStep(float fDeltaTime)
{
    if (!mEmitterInfoData)
    {
        mEmitterInfoData = ParticleEmitterInfoData::Create();
        if (!mEmitterInfoData)
        {
            return;
        }
        mEmitterInfoData->mPrev = 0;
        mEmitterInfoData->mNext = 0;
        mEmitterInfoData->mStartTime = 0.0f;
        mEmitterInfoData->mLifeTime = 0.0f;
        mEmitterInfoData->mVelocity = gVectorZero;
        mEmitterInfoData->mInitialVelocity = gVectorZero;
        mEmitterInfoData->mMatrix = m_mWorldMatrix;
        mEmitter->Register(mEmitterInfoData);
        SetRenderPos(m_mWorldMatrix.GetTranslation());
        SetRenderRadius(mEmitterBoundingRadius);
        if (!bIsEmitterEmitter && mbAddedToScene)
        {
            AddToScene();
        }
        mEmitterInfoData->Release();
        return;
    }

    PblMatrix mWorld = m_mWorldMatrix;
    ParticleEmitterInfoData* pPrev = mEmitterInfoData->mPrev;
    const PblVector3& vPos = mWorld.GetTranslation();
    const PblVector3& vLast = mEmitterInfoData->mMatrix.GetTranslation();
    float fTime = mLifeTime - mEmitterInfoData->mStartTime;
    PblVector3 vDir = vPos - vLast;
    PblVector3 vVelocity;
    if (fTime > 0.0f)
    {
        vVelocity = vDir * (1.0f / fTime);
    }
    else
    {
        vVelocity = PblVector3(0.0f, 0.0f, 0.0f);
    }

    ParticleEmitterInfoData* pNew = 0;
    bool bRegister = false;
    mRegisterTime -= fDeltaTime;
    if (!pPrev || mRegisterTime < 0.0f)
    {
        mRegisterTime = 0.1f;
        pNew = ParticleEmitterInfoData::Create();
        if (pNew)
        {
            pNew->mStartTime = mLifeTime;
            pNew->mVelocity = gVectorZero;
            bRegister = sForceRegisterStep || !pPrev;
            if (!bRegister)
            {
                bRegister = SquaredLength(vVelocity - pPrev->mInitialVelocity) > 0.5f ||
                            (fTime == 0.0f && (vDir.x != 0.0f || vDir.y != 0.0f || vDir.z != 0.0f));
            }
        }
    }

    if (bRegister)
    {
        pNew->mMatrix = mWorld;
        pNew->mLifeTime = 0.0f;
        mEmitterInfoData->LinkNext(pNew);
        mEmitterInfoData->mInitialVelocity = vVelocity;
        mEmitterInfoData->mVelocity = mEmitterInfoData->mInitialVelocity;
        mEmitterInfoData->mLifeTime = fTime;
        mEmitterInfoData = pNew;
        mEmitter->Register(pNew);
    }
    else if (pPrev)
    {
        pPrev->mLifeTime += fTime;
        mEmitterInfoData->mMatrix = mWorld;
        mEmitterInfoData->mStartTime = mLifeTime;
        const PblVector3& vNow = mEmitterInfoData->mMatrix.GetTranslation();
        const PblVector3& vThen = pPrev->mMatrix.GetTranslation();
        pPrev->mVelocity = (vNow - vThen) / (pPrev->mLifeTime + EPSILON);
    }
    if (pNew)
    {
        pNew->Release();
    }
}

bool ParticleEmitterObject::Update(float fDeltaTime)
{
    if (!mEmitter)
    {
        m_uiAttachFlags &= ~UPDATE_REQUIRED;
        FLEffectObject::DeactivateEffect();
        return false;
    }

    mLifeTime += fDeltaTime;
    if (FLEffectObject::Update(fDeltaTime))
    {
        if (!mStopFlag)
        {
            RegisterStep(fDeltaTime);
        }
        if (!mEmitter->Update(mLifeTime))
        {
            mEmitter = mEmitter->DeleteAndReturnNext();
            if (!mEmitter)
            {
                return false;
            }
        }
        if (mEmitterInfoData)
        {
            PblVector3 vMin = mEmitterInfoData->mMatrix.GetTranslation();
            PblVector3 vMax = vMin;
            for (ParticleEmitterInfoData* p = mEmitterInfoData->mPrev; p; p = p->mPrev)
            {
                vMin = Min(vMin, p->mMatrix.GetTranslation());
                vMax = Max(vMax, p->mMatrix.GetTranslation());
            }
            mMidPos = (vMax + vMin) * 0.5f;
            mMidSize.x = (float)fabs((double)(mMidPos.x - vMin.x));
            mMidSize.y = (float)fabs((double)(mMidPos.y - vMin.y));
            mMidSize.z = (float)fabs((double)(mMidPos.z - vMin.z));
            SetRenderPos(mMidPos);
            float fRadius = Max(Max(mMidSize.x, mMidSize.y), mMidSize.z);
            SetRenderRadius(mEmitterBoundingRadius + fRadius);
        }
    }
    return true;
}

void ParticleEmitterObject::SetEmitterColor(const RedColorValue& color)
{
    if (mEmitter)
    {
        mEmitter->SetColor(color);
    }
}

void ParticleEmitterObject::ScaleSet(float fScale)
{
    if (mEmitter)
    {
        mEmitter->ScaleSet(fScale);
    }
}

void ParticleEmitterObject::Reset(const ParticleEmitterClass* pClass, unsigned int uSeed)
{
    mLifeTime = 0.0f;
    if (mEmitter)
    {
        mEmitter->Reset(pClass);
    }
    else
    {
        mEmitter = ParticleEmitter::Create(pClass);
    }
    mEmitterInfoData = 0;
    mRegisterTime = 0.0f;
    mStopFlag = false;
    mIsChildPEO = false;
    if (mEmitter)
    {
        mEmitter->SetSpawnerSeed(uSeed);
        mEmitterBoundingRadius = pClass->mBoundingRadius;
        _pLodData = mEmitter->mClass->mLodData;
    }
    m_uiAttachFlags |= UPDATE_REQUIRED;
    bIsEmitterEmitter = true;
}

void ParticleEmitterObject::SetChildFlag()
{
    mIsChildPEO = true;
}

void ParticleEmitterObject::Render_(unsigned char ucViewport, float fDist, unsigned int uiFlags)
{
    if (!mEmitter || RedParticleRenderer::IsFull())
    {
        return;
    }

    const PblVector3 vOld = m_mWorldMatrix.GetTranslation();
    InterpolateWorldMatrix();
    const PblVector3 vNew = m_mWorldMatrix.GetTranslation();
    for (ParticleEmitterInfoData* p = mEmitter->mFirstInfo; p; p = p->mNext)
    {
        p->mMatrix.SetTranslation(PblVector3(p->mMatrix.m[3][0] + (vNew.x - vOld.x),
                                             p->mMatrix.m[3][1] + (vNew.y - vOld.y),
                                             p->mMatrix.m[3][2] + (vNew.z - vOld.z)));
    }

    if (!mIsChildPEO)
    {
        PblVector3 vMin = mMidPos - mMidSize;
        vMin.x -= 450.0f;
        vMin.y -= 450.0f;
        vMin.z -= 450.0f;
        PblVector3 vMax = mMidPos + mMidSize;
        vMax.x += 450.0f;
        vMax.y += 450.0f;
        vMax.z += 450.0f;
        if (!ParticleSystem::PrepareForRender(mEmitter, GetRenderPos(), ucViewport, fDist, uiFlags, _Sphere.w, vMin,
                                              vMax, GetLodData()->mMaxDist))
        {
            return;
        }
    }

    for (ParticleEmitter* pEmitter = mEmitter; pEmitter; pEmitter = pEmitter->GetNext())
    {
        pEmitter->Render(mLifeTime);
    }

    if (!mIsChildPEO)
    {
        ParticleSystem::FlushParticleCache();
        RedParticleRenderer::RenderAll();
    }
}

void ParticleEmitterObject::ScaleMultiply(float fScale)
{
    if (mEmitter)
    {
        mEmitter->ScaleMultiply(fScale);
    }
}

void ParticleEmitterObject::SetInheritVelocity(float fVelocity)
{
    if (mEmitter)
    {
        mEmitter->SetInheritVelocityFactor(fVelocity);
    }
}

void ParticleEmitterObject::DeleteEmitter()
{
    delete mEmitter;
    mEmitter = 0;
}
