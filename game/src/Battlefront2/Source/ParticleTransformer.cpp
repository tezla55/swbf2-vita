#include "ParticleTransformer.h"
#include "Particle.h"

MemoryPool ParticleTransformer::PositionTransformer::sMemoryPool("ParticleTransformer::PositionTransformer",
                                                                 sizeof(ParticleTransformer::PositionTransformer));

MemoryPool ParticleTransformer::SizeTransformer::sMemoryPool("ParticleTransformer::SizeTransformer",
                                                             sizeof(ParticleTransformer::SizeTransformer));

MemoryPool ParticleTransformer::RotationTransformer::sMemoryPool("ParticleTransformer::RotationTransformer",
                                                                 sizeof(ParticleTransformer::RotationTransformer));

MemoryPool ParticleTransformer::ColorTransformer::sMemoryPool("ParticleTransformer::ColorTransformer",
                                                              sizeof(ParticleTransformer::ColorTransformer));

ParticleTransformer::ParticleTransformer()
{
    mPositionTrans = 0;
    mSizeTrans[0] = 0;
    mRotationTrans[0] = 0;
    mColorTrans[0] = 0;
    mNumColorTrans = 0;
    mNumRotationTrans = 0;
    mNumSizeTrans = 0;
}

ParticleTransformer::~ParticleTransformer()
{
    delete mPositionTrans;

    for (int i = 0; i < 1; ++i)
    {
        if (mSizeTrans[i])
        {
            delete mSizeTrans[i];
            mSizeTrans[i] = 0;
        }
    }
    for (int i = 0; i < 1; ++i)
    {
        if (mRotationTrans[i])
        {
            delete mRotationTrans[i];
            mRotationTrans[i] = 0;
        }
    }
    for (int i = 0; i < 1; ++i)
    {
        if (mColorTrans[i])
        {
            delete mColorTrans[i];
            mColorTrans[i] = 0;
        }
    }
}

bool ParticleTransformer::Update(Particle& particle, float fDeltaTime) const
{
    if (particle.mLifeTime >= mLifeTime)
    {
        return false;
    }

    if (mPositionTrans)
    {
        mPositionTrans->Update(particle.mPosition, particle.mVelocity, particle.mLifeTime, fDeltaTime);
    }
    else
    {
        const PblVector3 vMove = particle.mVelocity * particle.mLifeTime;
        particle.mPosition.x += vMove.x;
        particle.mPosition.y += vMove.y;
        particle.mPosition.z += vMove.z;
    }

    for (int i = 0; i < mNumSizeTrans; ++i)
    {
        mSizeTrans[i]->Update(particle.mSize[i], particle.mLifeTime);
    }

    for (int i = 0; i < mNumRotationTrans; ++i)
    {
        mRotationTrans[i]->Update(particle.mRotation[i], particle.mRotVelocity[i], particle.mLifeTime);
    }

    if (mNumRotationTrans == 0)
    {
        particle.mRotation[0] += particle.mRotVelocity[0] * particle.mLifeTime;
    }

    for (int i = 0; i < mNumColorTrans; ++i)
    {
        mColorTrans[i]->Update(particle.mColor[i], particle.mLifeTime);
    }

    return true;
}

void ParticleTransformer::PositionTransformer::Update(PblVector3& position, PblVector3& velocity, float fTime,
                                                      float fDeltaTime) const
{
    float fScale = GetScale(fTime);
    float fStep = (fScale < 1.0f ? fScale : 1.0f) * 0.5f * mLifeTime;

    position += velocity * fStep;

    switch (mType)
    {
    case ACCELERATE:
        if (fScale >= 1.0f)
        {
            velocity.x += mData.mAccelerate.mAccX * fDeltaTime;
            velocity.y += mData.mAccelerate.mAccY * fDeltaTime;
            velocity.z += mData.mAccelerate.mAccZ * fDeltaTime;
        }
        else
        {
            velocity.x += mData.mAccelerate.mAccX * fScale * fDeltaTime;
            velocity.y += mData.mAccelerate.mAccY * fScale * fDeltaTime;
            velocity.z += mData.mAccelerate.mAccZ * fScale * fDeltaTime;
        }
        break;
    case REACH:
        if (fScale >= 1.0f)
        {
            velocity.x = mData.mReach.mVelX * fDeltaTime;
            velocity.y = mData.mReach.mVelY * fDeltaTime;
            velocity.z = mData.mReach.mVelZ * fDeltaTime;
        }
        else
        {
            velocity *= (1.0f - fScale);
            velocity.x += mData.mReach.mVelX * fScale * fDeltaTime;
            velocity.y += mData.mReach.mVelY * fScale * fDeltaTime;
            velocity.z += mData.mReach.mVelZ * fScale * fDeltaTime;
        }
        break;
    case SCALE:
        if (fScale >= 1.0f)
        {
            velocity *= mData.mScale.mScale;
        }
        else
        {
            velocity = velocity * (1.0f - fScale) + velocity * mData.mScale.mScale * fScale;
        }
        break;
    }

    position += velocity * fStep;

    if (fScale > 1.0f)
    {
        if (mNextState)
        {
            ((const PositionTransformer*)mNextState)->Update(position, velocity, fTime - mLifeTime, fDeltaTime);
        }
        else
        {
            float fRest = (fScale - 1.0f) * mLifeTime;
            position += velocity * fRest;
        }
    }
}

void ParticleTransformer::DataTransformer::Update(float& fData, float fTime) const
{
    switch (mType)
    {
    case MOVE:
        fData += mData * (fTime > 1.0f) ? 1.0f : fTime;
        break;
    case REACH:
        if (fTime >= 1.0f)
        {
            fData = mData;
        }
        else
        {
            fData = (1.0f - fTime) * fData + mData * fTime;
        }
        break;
    case SCALE:
        if (fTime >= 1.0f)
        {
            fData *= mData;
        }
        else
        {
            fData = fData * mData * fTime + (1.0f - fTime) * fData;
        }
        break;
    }
}

void ParticleTransformer::SizeTransformer::Update(float& fSize, float fTime) const
{
    float fScale = GetScale(fTime);
    mData.Update(fSize, fScale);
    if (fScale > 1.0f && mNextState)
    {
        ((const SizeTransformer*)mNextState)->Update(fSize, fTime - mLifeTime);
    }
}

void ParticleTransformer::RotationTransformer::Update(float& fRotation, float& fRotVelocity, float fTime) const
{
    const RotationTransformer* pState = this;
    float fScale = pState->GetScale(fTime);
    pState->mData.Update(fRotVelocity, fScale);
    while (fScale > 1.0f && pState->mNextState)
    {
        fRotation += pState->mLifeTime * fRotVelocity;
        fTime -= pState->mLifeTime;
        pState = (const RotationTransformer*)pState->mNextState;
        fScale = pState->GetScale(fTime);
        pState->mData.Update(fRotVelocity, fScale);
    }
    fRotation += fRotVelocity * fTime;
}

void ParticleTransformer::ColorTransformer::Update(RedColorValue& color, float fTime) const
{
    float fScale = GetScale(fTime);

    switch (mType)
    {
    case MOVE:
        if (fScale >= 1.0f)
        {
            float r = mR + color.r;
            color.r = r < 0.0f ? 0.0f : (r > 1.0f ? 1.0f : r);
            float g = mG + color.g;
            color.g = g < 0.0f ? 0.0f : (g > 1.0f ? 1.0f : g);
            float b = mB + color.b;
            color.b = b < 0.0f ? 0.0f : (b > 1.0f ? 1.0f : b);
            float a = mA + color.a;
            color.a = a < 0.0f ? 0.0f : (a > 1.0f ? 1.0f : a);
        }
        else
        {
            float r = mR * fScale + color.r;
            color.r = r < 0.0f ? 0.0f : (r > 1.0f ? 1.0f : r);
            float g = mG * fScale + color.g;
            color.g = g < 0.0f ? 0.0f : (g > 1.0f ? 1.0f : g);
            float b = mB * fScale + color.b;
            color.b = b < 0.0f ? 0.0f : (b > 1.0f ? 1.0f : b);
            float a = mA * fScale + color.a;
            color.a = a < 0.0f ? 0.0f : (a > 1.0f ? 1.0f : a);
        }
        break;
    case REACH:
        if (fScale >= 1.0f)
        {
            color.r = mR;
            color.g = mG;
            color.b = mB;
            color.a = mA;
        }
        else
        {
            color.r = mR * fScale + color.r * (1.0f - fScale);
            color.g = mG * fScale + color.g * (1.0f - fScale);
            color.b = mB * fScale + color.b * (1.0f - fScale);
            color.a = mA * fScale + color.a * (1.0f - fScale);
        }
        break;
    }

    if (fScale > 1.0f && mNextState)
    {
        ((const ColorTransformer*)mNextState)->Update(color, fTime - mLifeTime);
    }
}
