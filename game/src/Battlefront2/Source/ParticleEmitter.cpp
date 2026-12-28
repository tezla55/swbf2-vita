#include "ParticleEmitter.h"
#include "Particle.h"
#include "ParticleEmitterObject.h"
#include "Battlefront2Lod.h"
#include "PebbleFL/Common/PblRandom.h"

extern NoLodData noloddata;

extern SmallEffectLodData smallEffectLodData;

extern Particle sParticleCache[128];
extern ParticleEmitterObject sPEO;

namespace ParticleSystem
{
bool IsLodActive(int iLod);
}

MemoryPool ParticleEmitter::sMemoryPool("ParticleEmitter", sizeof(ParticleEmitter));

ParticleEmitterClass::ParticleEmitterClass()
{
    mType = 1;
    mNext = 0;
    mLodData = &smallEffectLodData;
    mNoRegisterStep = false;
    mWorldAlignedFlag = false;
    mRed.Setup(1.0f);
    mGreen.Setup(1.0f);
    mBlue.Setup(1.0f);
    mAlpha.Setup(1.0f);
    mSize.Setup(1.0f);
    mNextSeed = 0;
    mMinDistLOD = 10.0f;
    mMaxDistLOD = 50.0f;
    mBoundingRadius = 5.0f;
}

ParticleEmitterClass::~ParticleEmitterClass()
{
    delete mNext;
}

FLEffectObject* ParticleEmitterClass::BuildEffect()
{
    ParticleEmitterObject* pObject = ParticleEmitterObject::Create(this);
    if (pObject)
    {
        pObject->ActivateEffect();
    }
    return pObject;
}

ParticleEmitter::ParticleEmitter(const ParticleEmitterClass* pClass)
{
    mFirstInfo = 0;
    mNext = 0;
    mSoundStarted = 0;
    Reset(pClass);
}

void ParticleEmitter::Reset(const ParticleEmitterClass* pClass)
{
    while (mFirstInfo)
    {
        ParticleEmitterInfoData* pNext = mFirstInfo->mNext;
        mFirstInfo->Release();
        mFirstInfo = pNext;
    }
    delete mNext;

    mClass = pClass;
    unsigned int uSeed = pClass->mNextSeed;
    if (uSeed == 0)
    {
        uSeed = PblRandom::GetGlobalInt();
    }

    PblRandom rand(uSeed ^ 0xC71C2830u);
    mSeed = uSeed;
    mMaxParticles = (short)mClass->mMaxParticles.GetValue(rand);
    if (mMaxParticles > 128)
    {
        mMaxParticles = 128;
    }
    mSpawnDelay = mClass->mStartDelay.GetValue(rand);
    mFirstInfo = 0;
    mParticleCount = 0;
    mStopTime = 10000.0f;
    mColor.r = mClass->mRed.GetValue(rand);
    mColor.g = mClass->mGreen.GetValue(rand);
    mColor.b = mClass->mBlue.GetValue(rand);
    mColor.a = mClass->mAlpha.GetValue(rand);
    mSize = mClass->mSize.GetValue(rand);
    mInheritVelocityFactor = 0.0f;
    mSoundStarted = 0;

    if (pClass->mNext)
    {
        mNext = ParticleEmitter::Create(pClass->mNext);
    }
    else
    {
        mNext = 0;
    }

    mSpawnerSeed = PblRandom::GetGlobalInt();
}

ParticleEmitter::~ParticleEmitter()
{
    while (mFirstInfo)
    {
        ParticleEmitterInfoData* pNext = mFirstInfo->mNext;
        mFirstInfo->Release();
        mFirstInfo = pNext;
    }

    delete mNext;
}

void ParticleEmitter::StopAndFinish(float fStopTime)
{
    if (mStopTime > fStopTime)
    {
        mStopTime = fStopTime;
    }
    if (mNext)
    {
        mNext->StopAndFinish(fStopTime);
    }
    mAmbientSound.Stop(true);
}

void ParticleEmitter::SetColor(const RedColorValue& color)
{
    mColor = color;
    if (mNext)
    {
        mNext->SetColor(color);
    }
}

ParticleEmitter* ParticleEmitter::DeleteAndReturnNext()
{
    ParticleEmitter* pNext = mNext;
    mNext = 0;
    delete this;
    return pNext;
}

bool ParticleEmitter::Update(float fTime)
{
    if (mNext && !mNext->Update(fTime))
    {
        mNext = mNext->DeleteAndReturnNext();
    }

    if (!mFirstInfo)
    {
        return true;
    }

    const float fLifeTime = mClass->mTransformer.mLifeTime;
    if (mFirstInfo->mStartTime + mSpawnDelay > mStopTime)
    {
        return false;
    }

    if (mAmbientSound.GetPlaying())
    {
        mAmbientSound.Update(&mClass->mAmbientSound, &mFirstInfo->mMatrix.GetTranslation(),
                             &mFirstInfo->mVelocity);
    }
    else if (!mSoundStarted)
    {
        mAmbientSound.Play(&mClass->mAmbientSound, &mFirstInfo->mMatrix.GetTranslation(),
                           &mFirstInfo->mVelocity, true);
        mSoundStarted = 1;
    }

    ParticleEmitterInfoData* pInfo = mFirstInfo;
    while (fTime > pInfo->mStartTime + mSpawnDelay + fLifeTime)
    {
        PblRandom rand(mSeed);
        rand.GetInt();
        mSeed = rand.GetInt();
        mSpawnDelay += mClass->mBurstDelay.GetValue(rand);
        int iCount = (int)(mClass->mBurstCount.GetValue(rand) + 0.5f);
        if (iCount > 128)
        {
            iCount = 128;
        }
        mParticleCount += (short)iCount;
        if (mMaxParticles != -1 && mParticleCount >= mMaxParticles)
        {
            return false;
        }

        while (mSpawnDelay > mFirstInfo->mLifeTime)
        {
            ParticleEmitterInfoData* pNext = mFirstInfo->mNext;
            if (!pNext)
            {
                break;
            }
            pNext->mPrev = mFirstInfo->mPrev;
            if (mFirstInfo->mPrev)
            {
                mFirstInfo->mPrev->mNext = pNext;
            }
            mSpawnDelay -= mFirstInfo->mLifeTime;
            mFirstInfo->Release();
            mFirstInfo = pNext;
        }
        pInfo = mFirstInfo;
    }
    return true;
}

void ParticleEmitter::Render(float fTime)
{
    if (mClass->mGeometry.mType == ParticleGeometry::PT_EMITTER)
    {
        RenderAsEmitter(fTime);
        return;
    }
    if (!mFirstInfo)
    {
        return;
    }

    PblRandom rand(0);
    ParticleEmitterInfoData* pInfo = mFirstInfo;
    unsigned int uSeed = mSeed;
    float fDelay = mSpawnDelay;
    short sCount = mParticleCount;

    PblMatrix mat = pInfo->mMatrix;
    mat.SetTranslation(mat.GetTranslation() + pInfo->mVelocity * fDelay);
    while (fDelay > pInfo->mLifeTime && pInfo->mNext)
    {
        fDelay -= pInfo->mLifeTime;
        pInfo = pInfo->mNext;
        mat = pInfo->mMatrix;
        mat.SetTranslation(mat.GetTranslation() + pInfo->mVelocity * fDelay);
    }

    PblMatrix matFirst;
    if (mClass->mNoRegisterStep)
    {
        ParticleEmitterInfoData* pLast = mFirstInfo;
        while (pLast->mNext)
        {
            pLast = pLast->mNext;
        }
        matFirst = pLast->mMatrix;
    }
    else
    {
        matFirst = mat;
    }

    mClass->mGeometry.Begin();
    int iNum = 0;
    bool bLastBurst = false;
    for (;;)
    {
        const float fStart = pInfo->mStartTime + fDelay;
        if (fTime < fStart || !(mStopTime > fStart))
        {
            break;
        }
        if (mMaxParticles != -1 && sCount >= mMaxParticles)
        {
            break;
        }
        if (iNum >= 127)
        {
            break;
        }

        rand.SetSeed(uSeed);
        rand.GetInt();
        uSeed = rand.GetInt();
        const float fBurstDelay = mClass->mBurstDelay.GetValue(rand);
        int iBurst = (int)(mClass->mBurstCount.GetValue(rand) + 0.5f);
        if (iBurst > 128)
        {
            iBurst = 128;
        }
        if (mMaxParticles != -1)
        {
            iBurst = Min(iBurst, mMaxParticles - sCount);
        }

        unsigned int uParticleSeed = uSeed;
        PblRandom spawnRand(mSpawnerSeed ^ 0xC71C2830u);
        for (int i = 0; i < iBurst; ++i, ++sCount)
        {
            if (iNum >= 127)
            {
                break;
            }
            rand.SetSeed(uParticleSeed);
            rand.GetInt();
            uParticleSeed = rand.GetInt();
            if (mClass->mGeometry.mType != ParticleGeometry::PT_STREAK && !ParticleSystem::IsLodActive(sCount & 3))
            {
                continue;
            }

            Particle& particle = sParticleCache[iNum];
            const float fAge = fTime - (pInfo->mStartTime + fDelay);
            if (mClass->mNoRegisterStep)
            {
                mat = matFirst;
            }
            if (mClass->mWorldAlignedFlag)
            {
                for (int r = 0; r < 3; ++r)
                {
                    mat[r] = gMatrixIdentity[r];
                    mat.m[r][3] = 0.0f;
                }
            }
            mClass->mSpawner.SetupParticle(particle, mat, spawnRand.GetInt(), sCount, fAge, PblVector3(mSize, mSize, mSize), PblVector3(mSize, mSize, mSize), mSize, pInfo->mVelocity, mInheritVelocityFactor, mClass->mNoRegisterStep);
            particle.mInfoData = pInfo;
            sParticleCache[i].mFrameIndex = mClass->mGeometry.mType == ParticleGeometry::PT_ANIMATED ? 0 : -1;
            if (mClass->mGeometry.mType == ParticleGeometry::PT_STREAK)
            {
                particle.mRotation[0] *= fTime;
            }
            const float fBorn = pInfo->mStartTime + fDelay;
            if (mClass->mSpawner.mFadeInTime > fBorn)
            {
                const float fFade = fBorn / mClass->mSpawner.mFadeInTime;
                for (int k = 0; k < mClass->mSpawner.mNumColors; ++k)
                {
                    particle.mColor[k].a *= fFade;
                }
            }
            ++iNum;
        }
        if (bLastBurst)
        {
            break;
        }

        fDelay += fBurstDelay;
        mat.SetTranslation(mat.GetTranslation() + pInfo->mVelocity * fBurstDelay);
        while (fDelay > pInfo->mLifeTime && pInfo->mNext)
        {
            fDelay -= pInfo->mLifeTime;
            pInfo = pInfo->mNext;
            mat = pInfo->mMatrix;
            mat.SetTranslation(mat.GetTranslation() + pInfo->mVelocity * fDelay);
        }
        if (fDelay > pInfo->mLifeTime && !pInfo->mNext)
        {
            bLastBurst = true;
            fDelay = 0.0f;
            mat = pInfo->mMatrix;
            mat.m[3][3] = 1.0f;
        }
    }

    for (int i = 0; i < iNum; ++i)
    {
        Particle& particle = sParticleCache[i];
        mClass->mTransformer.Update(particle, mSize);
        if (mClass->mGeometry.mType == ParticleGeometry::PT_ANIMATED)
        {
            const int iTotal = (int)mClass->mGeometry.mTotalFrames;
            int iFrame = (int)(particle.mLifeTime / mClass->mGeometry.mTimePerFrame);
            if (mClass->mGeometry.mLooping)
            {
                iFrame %= iTotal;
            }
            else if (iFrame >= iTotal)
            {
                iFrame = -1;
            }
            particle.mFrameIndex = (char)iFrame;
        }
        else
        {
            particle.mFrameIndex = -1;
        }
    }

    RedColorValue emitterColor = mColor;
    for (int i = 0; i < iNum; ++i)
    {
        for (int k = 0; k < mClass->mSpawner.mNumColors; ++k)
        {
            sParticleCache[i].mColor[k] *= emitterColor;
        }
    }

    if (mClass->mGeometry.mType != ParticleGeometry::PT_STREAK || iNum >= 3)
    {
        for (int i = 0; i < iNum; ++i)
        {
            mClass->mGeometry.Render(sParticleCache[i], i == iNum - 1);
        }
    }
}

void ParticleEmitter::RenderAsEmitter(float fTime)
{
    if (!mFirstInfo)
    {
        return;
    }

    ParticleEmitterInfoData* pInfo = mFirstInfo;
    unsigned int uSeed = mSeed;
    float fDelay = mSpawnDelay;
    short sCount = mParticleCount;

    PblMatrix mat = pInfo->mMatrix;
    mat.SetTranslation(mat.GetTranslation() + pInfo->mVelocity * fDelay);
    while (fDelay > pInfo->mLifeTime && pInfo->mNext)
    {
        fDelay -= pInfo->mLifeTime;
        pInfo = pInfo->mNext;
        mat = pInfo->mMatrix;
        mat.SetTranslation(mat.GetTranslation() + pInfo->mVelocity * fDelay);
    }

    PblMatrix matFirst;
    if (mClass->mNoRegisterStep)
    {
        ParticleEmitterInfoData* pLast = mFirstInfo;
        while (pLast->mNext)
        {
            pLast = pLast->mNext;
        }
        matFirst = pLast->mMatrix;
    }

    mClass->mGeometry.Begin();
    int iNum = 0;
    for (;;)
    {
        const float fStart = pInfo->mStartTime + fDelay;
        if (!(fTime >= fStart))
        {
            break;
        }
        if (mMaxParticles != -1 && sCount >= mMaxParticles)
        {
            break;
        }
        if (!(mStopTime > fStart) || sCount >= 31)
        {
            break;
        }

        PblRandom rand(uSeed);
        rand.GetInt();
        uSeed = rand.GetInt();
        const ParticleEmitterClass* const pClass = mClass;
        const float fBurstDelay = pClass->mBurstDelay.GetValue(rand);
        int iBurst = (int)(pClass->mBurstCount.GetValue(rand) + 0.5f);
        if (iBurst > 128)
        {
            iBurst = 128;
        }
        if (mMaxParticles != -1)
        {
            iBurst = Min(iBurst, mMaxParticles - sCount);
        }

        unsigned int uParticleSeed = uSeed;
        PblRandom spawnRand(mSpawnerSeed ^ 0xC71C2830u);
        for (int i = 0; i < iBurst && sCount < 31; ++i)
        {
            if (iNum >= 128)
            {
                continue;
            }
            PblRandom particleRand(uParticleSeed);
            particleRand.GetInt();
            uParticleSeed = particleRand.GetInt();
            const float fAge = fTime - (pInfo->mStartTime + fDelay);
            if (mClass->mNoRegisterStep)
            {
                mat = matFirst;
            }
            if (mClass->mWorldAlignedFlag)
            {
                for (int r = 0; r < 3; ++r)
                {
                    mat[r] = gMatrixIdentity[r];
                    mat.m[r][3] = 0.0f;
                }
            }
            if (!mClass->mGeometry.mEmitterClass)
            {
                return;
            }
            mClass->mGeometry.mEmitterClass->SetNextSeed(uParticleSeed);

            ParticleEmitterObject* pChild = &sPEO;
            pChild->Reset(mClass->mGeometry.mEmitterClass, mSpawnerSeed + sCount * 10);
            pChild->SetChildFlag();

            Particle particle;
            Particle step;
            float fStepTime = 0.0f;
            float fStepDelta = 0.3f;
            mClass->mSpawner.SetupParticle(particle, mat, spawnRand.GetInt(), sCount, fAge, PblVector3(mSize, mSize, mSize), PblVector3(mSize, mSize, mSize), mSize, pInfo->mVelocity, mInheritVelocityFactor, mClass->mNoRegisterStep);
            particle.mInfoData = pInfo;
            if (fAge >= 0.0f)
            {
                do
                {
                    step = particle;
                    step.mLifeTime = fStepTime;
                    mClass->mTransformer.Update(step, mSize);
                    pChild->AttachEffectToVector(&step.mPosition, false);
                    ParticleEmitterObject::sForceRegisterStep = true;
                    pChild->Update(fStepDelta > fStepTime ? fStepTime : fStepDelta);
                    ParticleEmitterObject::sForceRegisterStep = false;
                    if (fStepTime == fAge)
                    {
                        break;
                    }
                    fStepTime += 0.3f;
                    if (fStepTime > fAge)
                    {
                        fStepDelta -= fStepTime - fAge;
                        fStepTime = fAge;
                    }
                } while (fAge >= fStepTime);
            }

            for (int k = 0; k < mClass->mSpawner.mNumColors; ++k)
            {
                step.mColor[k] *= mColor;
            }
            pChild->SetEmitterColor(step.mColor[0]);
            pChild->Render_(0, 1.0f, 0);
            ++iNum;
            ++sCount;
        }

        fDelay += fBurstDelay;
        mat.SetTranslation(mat.GetTranslation() + pInfo->mVelocity * fBurstDelay);
        while (fDelay > pInfo->mLifeTime && pInfo->mNext)
        {
            fDelay -= pInfo->mLifeTime;
            pInfo = pInfo->mNext;
            mat = pInfo->mMatrix;
            mat.SetTranslation(mat.GetTranslation() + pInfo->mVelocity * fDelay);
        }
    }
}

void ParticleEmitter::Register(ParticleEmitterInfoData* pInfo)
{
    ParticleEmitter* p = this;
    do
    {
        pInfo->AddRef();
        if (!p->mFirstInfo)
        {
            p->mFirstInfo = pInfo;
        }
        p = p->mNext;
    } while (p);
}

ParticleEmitterObject::ParticleEmitterObject()
    : RedSceneObject(&noloddata)
{
    mbAddedToScene = true;
    mReflectionEnable = true;
}

bool ParticleEmitterObject::IsReflected() const
{
    return mReflectionEnable;
}

ParticleEmitterObject sPEO;

void ParticleEmitter::Cleanup()
{
    sPEO.DeleteEmitter();
}

void ParticleEmitterClass::SetNextSeed(unsigned int uSeed)
{
    mNextSeed = uSeed;
    if (mNext)
    {
        mNext->SetNextSeed(uSeed);
    }
}

Particle sParticleCache[128];

Particle sEmitterCache[32];
