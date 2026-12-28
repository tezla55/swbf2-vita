#include <d3dx9math.h>
#include "ParticleSpawner.h"

#include "PebbleFL/Common/PblRandom.h"
#include "PebbleFL/Common/PblMath.h"

#include "Particle.h"

void SetupRotationResult(PblVector3& vDir, const ParticleSpawner::RotationData& data,
                int iIndex, float fTime, PblRandom& rand)
{
    const float fStartX = data.mStartX.GetValue(rand);
    const float fMoveX = data.mMoveX.GetValue(rand);
    const float fStartMoveX = data.mStartMoveX.GetValue(rand);
    float fAngle = (fMoveX * fTime + fStartX) + (float)iIndex * fStartMoveX;
    if (fAngle != 0.0f)
    {
        vDir.x = PblMath::Sin(fAngle);
    }

    const float fStartY = data.mStartY.GetValue(rand);
    const float fMoveY = data.mMoveY.GetValue(rand);
    const float fStartMoveY = data.mStartMoveY.GetValue(rand);
    fAngle = (fMoveY * fTime + fStartY) + (float)iIndex * fStartMoveY;
    if (fAngle != 0.0f)
    {
        vDir.y = PblMath::Sin(fAngle);
    }

    const float fStartZ = data.mStartZ.GetValue(rand);
    const float fMoveZ = data.mMoveZ.GetValue(rand);
    const float fStartMoveZ = data.mStartMoveZ.GetValue(rand);
    fAngle = (fMoveZ * fTime + fStartZ) + (float)iIndex * fStartMoveZ;
    if (fAngle != 0.0f)
    {
        vDir.z = PblMath::Sin(fAngle);
    }
}

ParticleSpawner::ParticleSpawner()
{
    mDirectionType = SPAWN_NONE;
    mDirectionData.mRotationData.mStartX.Setup(0.0f, 1.0f);
    mDirectionData.mRotationData.mStartY.Setup(0.0f, 1.0f);
    mDirectionData.mRotationData.mStartZ.Setup(0.0f, 1.0f);
    mDirectionData.mRotationData.mMoveX.Setup(1.5f);
    mDirectionData.mRotationData.mMoveY.Setup(0.0f);
    mDirectionData.mRotationData.mMoveZ.Setup(1.2f);
    mDirectionData.mRotationData.mStartMoveX.Setup(0.033f);
    mDirectionData.mRotationData.mStartMoveY.Setup(0.073f);
    mDirectionData.mRotationData.mStartMoveZ.Setup(0.093f);
    mOffset.mPositionX.Setup(0.0f);
    mOffset.mPositionY.Setup(0.0f);
    mOffset.mPositionZ.Setup(0.0f);
    mPositionDirectionScale.Setup(5.0f);
    mVelocityDirectionScale.Setup(0.01f);
    mInheritVelocityFactor.Setup(0.0f);
    mNumSizes = 1;
    mSize[0].Setup(0.3f);
    mNumColors = 1;
    mRed[0].Setup(0.9f, 1.0f);
    mGreen[0].Setup(0.9f, 1.0f);
    mBlue[0].Setup(0.9f, 1.0f);
    mAlpha[0].Setup(0.5f);
    mFadeInTime = 0.0f;
    mUseHSV = false;
    mNumRotations = 1;
    mStartRotation[0].Setup(0.0f, 360.0f);
    mRotVelocity[0].Setup(-50.0f, 50.0f);
    mDirectionalColorFlag = false;
    mCache = 0;
    mSeed = PblRandom::GetGlobalInt();
}

void SetupSpread(PblVector3& v, const ParticleSpawner::SpreadData& data, PblRandom& rand)
{
    v.x = data.mPositionX.GetValue(rand);
    v.y = data.mPositionY.GetValue(rand);
    v.z = data.mPositionZ.GetValue(rand);
}

void NormalizeSafe(PblVector3& v)
{
    if (v.x == 0.0f && v.y == 0.0f && v.z == 0.0f)
    {
        v.y = 1.0f;
        return;
    }
    PblVector3 vNorm;
    D3DXVec3Normalize(reinterpret_cast<D3DXVECTOR3*>(&vNorm), reinterpret_cast<const D3DXVECTOR3*>(&v));
    v = vNorm;
}

void ParticleSpawner::SetupParticle(Particle& particle, const PblMatrix& mat, unsigned int uSeed, int iIndex, float fAge, const PblVector3& aPositionScale, const PblVector3& aVelocityScale, float fSize, const PblVector3& vVelocity, float fInheritVelocity, bool bNoRegisterStep) const
{
    PblRandom rand(((unsigned int)iIndex * 0x40018FC9u + uSeed * 0x4000029Du) % 0x40000003u ^ 0xC71C2830u);
    SetupLocalParticle(particle, rand, iIndex);
    particle.mLod = (unsigned char)(iIndex & 3);

    PblVector3 v;
    D3DXVec3TransformCoord(reinterpret_cast<D3DXVECTOR3*>(&v), reinterpret_cast<const D3DXVECTOR3*>(&particle.mPosition), reinterpret_cast<const D3DXMATRIX*>(&mat));
    particle.mPosition = v;
    D3DXVec3TransformNormal(reinterpret_cast<D3DXVECTOR3*>(&v), reinterpret_cast<const D3DXVECTOR3*>(&particle.mVelocity), reinterpret_cast<const D3DXMATRIX*>(&mat));
    particle.mVelocity = v;

    const float fInherit = mInheritVelocityFactor.GetValue(rand) + fInheritVelocity;
    particle.mVelocity += vVelocity * fInherit;
    particle.mSize[0] *= fSize;
    particle.mUseHSV = mUseHSV;
    particle.mLifeTime = fAge;
    particle.mNoRegisterStep = bNoRegisterStep;
}

void ParticleSpawner::SetupLocalParticle(Particle& particle, PblRandom& rand, int iIndex) const
{
    PblVector3 vDir;
    switch (mDirectionType)
    {
    case ParticleSpawner::SPAWN_SPREAD:
        SetupSpread(vDir, mDirectionData.mSpreadData, rand);
        break;
    case ParticleSpawner::SPAWN_VORTEX:
        SetupRotationResult(vDir, mDirectionData.mRotationData, iIndex, 0.0f, rand);
        break;
    case ParticleSpawner::SPAWN_CIRCLE:
        SetupSpread(vDir, mDirectionData.mSpreadData, rand);
        NormalizeSafe(vDir);
        break;
    case ParticleSpawner::SPAWN_ROTATOR:
        SetupRotationResult(vDir, mDirectionData.mRotationData, iIndex, 0.0f, rand);
        NormalizeSafe(vDir);
        break;
    default:
        vDir.SetAll(0.0f);
        break;
    }

    PblVector3 vOffset;
    SetupSpread(vOffset, mOffset, rand);
    particle.mPosition = vOffset + vDir * mPositionDirectionScale.GetValue(rand);
    particle.mVelocity = vDir * mVelocityDirectionScale.GetValue(rand);
    particle.mSize[0] = mSize[0].GetValue(rand);
    particle.mColor[0].r = mRed[0].GetValue(rand);
    particle.mColor[0].g = mGreen[0].GetValue(rand);
    particle.mColor[0].b = mBlue[0].GetValue(rand);
    particle.mColor[0].a = mAlpha[0].GetValue(rand);
    particle.mRotation[0] = mStartRotation[0].GetValue(rand);
    particle.mRotVelocity[0] = mRotVelocity[0].GetValue(rand);
}

struct CachedSpawnedParticle
{
    PblVector3 mPos;
    float mSize;
    PblVector3 mVel;
    float mRot;
    float mRotVel;
    RedColorValue mColor;
    float mInheritVelocityFactor;
    ParticleSpawner* mSpawner;
};

class ParticleSpawnCache
{
public:

    ParticleSpawnCache() { mSpawner = 0; }

    ParticleSpawner* mSpawner;
    CachedSpawnedParticle mCache[1];

    static int mCurrentCache;
    static ParticleSpawnCache mCaches[1];
};

ParticleSpawnCache ParticleSpawnCache::mCaches[1];
