#include <math.h>
#include <d3dx9math.h>

#include "LightningBoltEffect.h"
#include "Battlefront2Lod.h"
#include "Aimer.h"
#include "Controllable.h"
#include "GameObject.h"
#include "NetGame.h"
#include "PebbleFL/Common/PblConfig.h"
#include "PebbleFL/Common/PblHashTable.h"
#include "PebbleFL/Common/PblRandom.h"
#include "RedEngineFL/Application/pc/pcRedParticle.h"
#include "PebbleFL/Common/PblMath.h"

LightningBoltEffect* LightningBoltEffect::sInstance;

void LightningBoltEffect::Create()
{
    if (!sInstance)
    {
        sInstance = new LightningBoltEffect();
        sInstance->Activate(0);
    }
}

MemoryPool LightningBoltEffectObject::sMemoryPool("LightningBoltEffectObject", sizeof(LightningBoltEffectObject));

namespace
{

inline Controllable* GetControllable(GameObject* pObject)
{
    typedef Controllable*(__thiscall * GetControllableFn)(GameObject*);
    return pObject->GetControllable();
}

inline void ReadColor(const PblConfig::Data& data, RedColor& color)
{
    color.Set(data.GetUint8Arg(0), data.GetUint8Arg(1), data.GetUint8Arg(2),
              data.GetNumArgs() > 3 ? data.GetUint8Arg(3) : (unsigned char)0xff);
}
}

bool LightningBoltEffectObject::IsEffectActive() const
{
    return true;
}

void LightningBoltEffect::Destroy()
{
    if (sInstance)
    {
        delete sInstance;
        sInstance = 0;
    }
}

LightningBoltEffect::~LightningBoltEffect()
{
}

FLEffectClass* LightningBoltEffect::BuildClass(PblConfig& config) const
{
    LightningBoltEffectClass* pClass = new LightningBoltEffectClass(config);
    const_cast<PblList<LightningBoltEffectClass>&>(mClasses).AddLast(&pClass->mNode, pClass);
    return pClass;
}

void LightningBoltEffect::Render(int)
{
}

void LightningBoltEffect::CreateClient()
{
    if (sInstance)
    {
        for (PblList<LightningBoltEffectClass>::Itor it(sInstance->mClasses);
             (LightningBoltEffectClass*)it; ++it)
        {
            LightningBoltEffectClass* pClass = it;
            pClass->DeactivateThread();
            NetGame::EnterClient();
            pClass->ActivateThread(0, PER_FRAME);
            NetGame::LeaveClient();
        }
    }
}

LightningBoltEffectClass::LightningBoltEffectClass(PblConfig& config)
{
    mTexture = 0xE812F405u  ;
    mWidth = 2.0f;
    mFadeTime = 1.0f;
    mBreakDistance = 2.0f;
    mTextureSize = 5.0f;
    mSpreadFactor = 1.0f;
    mMaxBranches = 5;
    mBranchFactor = 0.3f;
    mBranchSpreadFactor = 0.8f;
    mBranchLength = 4.0f;
    mInterpolationSpeed = 10.0f;
    mNumChildren = 3;
    mChildBreakDistance = 1.5f;
    mChildTextureSize = 3.0f;
    mChildWidth = 0.3f;
    mChildSpreadFactor = 1.0f;
    mColor.Set(255, 255, 255, 255);
    mChildColor.Set(255, 255, 255, 255);

    while (!config.IsDone())
    {
        PblConfig::Data data = config.ReadNextData();
        switch (data.GetId())
        {
        case 0x3D7E6258u:
            ReadColor(data, mColor);
            break;
        case 0x33271FF0u:
            ReadColor(data, mChildColor);
            break;
        case 0x3C6468F4u:
            mTexture = PblHash(data.GetStringArg(0));
            break;
        case 0x95876E1Fu:
            mWidth = data.GetFloatArg(0);
            break;
        case 0xA40F930Au:
            mFadeTime = data.GetFloatArg(0);
            break;
        case 0xDBE276E9u:
            mSpreadFactor = data.GetFloatArg(0);
            break;
        case 0x9B2BB6E8u:
            mInterpolationSpeed = data.GetFloatArg(0);
            break;
        case 0xCEC9B326u:
            mBranchFactor = data.GetFloatArg(0);
            break;
        case 0x43523A69u:
            mBranchSpreadFactor = data.GetFloatArg(0);
            break;
        case 0xF609F595u:
            mBranchLength = data.GetFloatArg(0);
            break;
        case 0xFD127D8Du:
            mMaxBranches = (int)data.GetFloatArg(0);
            break;
        case 0x8F813993u:
            mBreakDistance = data.GetFloatArg(0);
            break;
        case 0x309878ADu:
            mTextureSize = data.GetFloatArg(0);
            break;
        case 0xC37B68ABu:
            mChildBreakDistance = data.GetFloatArg(0);
            break;
        case 0x17E40BE5u:
            mChildTextureSize = data.GetFloatArg(0);
            break;
        case 0x30BB2F27u:
            mChildWidth = data.GetFloatArg(0);
            break;
        case 0x8366BEF1u:
            mChildSpreadFactor = data.GetFloatArg(0);
            break;
        case 0xD80BDB3Cu:
            mNumChildren = (int)data.GetFloatArg(0);
            break;
        }
    }

    if (mMaxBranches > 10)
    {
        mMaxBranches = 10;
    }

    Thread::ActivateThread(0, PER_FRAME);
}

LightningBoltEffectClass::~LightningBoltEffectClass()
{
    mObjects.Clear();
    mNode.GetList()->Remove(&mNode);
}

FLEffectObject* LightningBoltEffectClass::BuildEffect()
{
    LightningBoltEffectObject* pObject = LightningBoltEffectObject::Create(this);
    if (pObject)
    {
        mObjects.AddLast(&pObject->mNode, pObject);
    }
    return pObject;
}

bool LightningBoltEffectClass::Update(float fDeltaTime)
{
    PblList<LightningBoltEffectObject>::Itor it(mObjects);
    while (LightningBoltEffectObject* pObject = it)
    {
        ++it;
        if (!pObject->UpdateBolt(fDeltaTime))
        {
            delete pObject;
        }
    }
    return true;
}

LightningBoltEffectObject* LightningBoltEffectObject::Create(const LightningBoltEffectClass* pClass)
{
    if (sMemoryPool.mUsed >= sMemoryPool.GetCount())
    {
        return 0;
    }
    if (!NetGame::IsEnabled() || NetGame::IsClient() ||
        (NetGame::IsOneWorld() && !NetGame::IsDedicated()))
    {
        return new LightningBoltEffectObject(pClass);
    }
    return 0;
}

LightningBoltEffectObject::LightningBoltEffectObject(const LightningBoltEffectClass* pClass)
    : RedSceneObject(&largeEffectLodData)
{
    mClass = const_cast<LightningBoltEffectClass*>(pClass);
    mLifeTime = pClass->mFadeTime;
    mRandSeed = PblRandom::GetGlobalInt();
    mRandSeed2 = PblRandom::GetGlobalInt();
    mInterpolation = 0.0f;
    mStrength = 1.0f;
    mGameObject = 0;
}

LightningBoltEffectObject::~LightningBoltEffectObject()
{
    mClass->mObjects.Remove(&mNode);
}

bool LightningBoltEffectObject::UpdateBolt(float fDeltaTime)
{
    mLifeTime -= fDeltaTime;
    if (mLifeTime <= 0.0f)
    {
        return false;
    }

    mInterpolation += mClass->mInterpolationSpeed * fDeltaTime;
    if (mInterpolation > 1.0f)
    {
        mRandSeed = mRandSeed2;
        mInterpolation -= 1.0f;
        mRandSeed2 = PblRandom::GetGlobalInt();
    }

    if (mGameObject && GetControllable(mGameObject) && GetControllable(mGameObject)->GetAimer(0))
    {
        PblVector3 vFirePos = mGameObject->GetControllable()->GetAimer(0)->mFirePos;
        AttachEffectToVector(&vFirePos, false);
    }

    if (!_bActive)
    {
        PblVector3 vDelta = m_mWorldMatrix.GetTranslation() - mTargetPos;
        SetRenderPos(mTargetPos + vDelta * 0.5f);
        SetRenderRadius(PblMath::Sqrt(vDelta.x * vDelta.x + vDelta.y * vDelta.y + vDelta.z * vDelta.z) * 0.5f);
        Activate();
    }
    return true;
}

bool LightningBoltEffectObject::SetOrdnanceOwner(GameObject* pObject)
{
    if (!pObject || !GetControllable(pObject))
    {
        return false;
    }

    mGameObject = pObject;
    PblVector3 vFirePos = GetControllable(mGameObject)->GetAimer(0)->mFirePos;
    AttachEffectToVector(&vFirePos, false);
    return true;
}

void LightningBoltEffectObject::Render(unsigned char, float, unsigned int)
{
    PblVector3 vStart = m_mWorldMatrix.GetTranslation();
    float fMinZ = mTargetPos.z > vStart.z ? vStart.z : mTargetPos.z;
    float fMinY = mTargetPos.y > vStart.y ? vStart.y : mTargetPos.y;
    float fMinX = mTargetPos.x > vStart.x ? vStart.x : mTargetPos.x;
    float fMaxZ = vStart.z > mTargetPos.z ? vStart.z : mTargetPos.z;
    float fMaxY = vStart.y > mTargetPos.y ? vStart.y : mTargetPos.y;
    float fMaxX = vStart.x > mTargetPos.x ? vStart.x : mTargetPos.x;
    PblVector3 vMax(fMaxX + 128.0f, fMaxY + 128.0f, fMaxZ + 128.0f);
    PblVector3 vMin(fMinX - 128.0f, fMinY - 128.0f, fMinZ - 128.0f);
    RedParticleRenderer::SubmitBounds(vMin, vMax);
    RedParticleRenderer::SubmitTexture(mClass->mTexture, BLEND_ADDITIVE, 0);

    float fFade = mLifeTime * 2.0f / mClass->mFadeTime;
    fFade = Min(fFade, 1.0f);
    float fAlpha = (mStrength * 0.5f + 0.5f) * fFade;
    float fWidthScale = mStrength * 0.7f + 0.3f;

    Render(vStart, mTargetPos, mClass->mWidth * fWidthScale, mClass->mSpreadFactor, mRandSeed,
           mRandSeed2, mInterpolation,
           RedColor(mClass->mColor, (unsigned char)(int)(mClass->mColor.a * fAlpha)),
           mClass->mBreakDistance, mClass->mTextureSize,
           mClass->mBranchFactor, mClass->mMaxBranches, mClass->mBranchSpreadFactor,
           mClass->mBranchLength);

    if (mClass->mNumChildren > 0)
    {
        for (int i = 0; i < Max((int)(mClass->mNumChildren * mStrength), 1); ++i)
        {
            Render(vStart, mTargetPos, mClass->mChildWidth * fWidthScale,
                   mClass->mChildSpreadFactor, PblRandom::GetGlobalInt(),
                   PblRandom::GetGlobalInt(), 0.0f,
                   RedColor(mClass->mChildColor, (unsigned char)(int)(mClass->mChildColor.a * fAlpha)),
                   mClass->mChildBreakDistance,
                   mClass->mChildTextureSize, mClass->mBranchFactor, mClass->mMaxBranches,
                   mClass->mBranchSpreadFactor, mClass->mBranchLength);
        }
    }

    RedParticleRenderer::RenderAll();
}

void LightningBoltEffectObject::Render(const PblVector3& vStart, const PblVector3& vEnd, float fWidth,
                                       float fSpread, unsigned int uiSeed, unsigned int uiSeed2,
                                       float fInterpolation, const RedColor& color,
                                       float fBreakDistance, float fTextureSize, float fBranchFactor,
                                       int iMaxBranches, float fBranchSpread,
                                       float fBranchLength) const
{
    PblRandom rand1(uiSeed ^ 0xC71C2830u);
    PblRandom rand2(uiSeed2 ^ 0xC71C2830u);

    PblVector3 avBranchStart[10];
    PblVector3 avBranchDir[10];
    float afBranchWidth[10];
    int iBranches = 0;

    PblVector3 vDir = vEnd - vStart;
    float fLength = Length(vDir);
    float fTexCoord = 0.0f;
    if (fLength <= 0.0f)
    {
        return;
    }

    vDir /= fLength;

    int iSegments = Max((int)(fLength / fBreakDistance), 3);
    if (iSegments > 100)
    {
        return;
    }

    float fSegLength = fLength / iSegments;
    float fWidthStep = fWidth / (iSegments + 1);
    float fTexStep = fSegLength / fTextureSize;

    RedParticleRenderer::TexCoords texCoords(0, 0, 0xff, 0xff);

    PblVector3 vPos = vStart;
    RedParticleRenderer::SubmitParticle(PIT_STREAK_HEAD, vPos, RedColor(color, 0), fWidth, 0.0f, texCoords,
                                        gVectorUnitX, gVectorUnitY);

    for (int i = 1; i < iSegments; ++i)
    {
        fTexCoord += fTexStep;
        vPos += vDir * fSegLength;

        PblVector3 vFrom((rand1.GetFloat() - 0.5f) * fSpread, (rand1.GetFloat() - 0.5f) * fSpread,
                         (rand1.GetFloat() - 0.5f) * fSpread);
        vFrom -= vDir * DotProduct(vFrom, vDir);

        PblVector3 vTo((rand2.GetFloat() - 0.5f) * fSpread, (rand2.GetFloat() - 0.5f) * fSpread,
                       (rand2.GetFloat() - 0.5f) * fSpread);
        vTo -= vDir * DotProduct(vTo, vDir);
        rand2.GetFloat();

        PblVector3 vOffset = Interpolate(vFrom, vTo, fInterpolation);
        RedParticleRenderer::SubmitParticle(PIT_STREAK, vPos + vOffset, color, fWidth, fTexCoord, texCoords,
                                            gVectorUnitX, gVectorUnitY);

        if (rand1.GetFloat() < fBranchFactor && iBranches < iMaxBranches)
        {
            avBranchStart[iBranches] = vPos + vOffset;
            avBranchDir[iBranches] = Normalize(vOffset + vDir * fBranchSpread);
            afBranchWidth[iBranches] = fWidth;
            ++iBranches;
        }
        fWidth -= fWidthStep;
    }

    RedParticleRenderer::SubmitParticle(PIT_STREAK_TAIL, vEnd, RedColor(color, 0), fWidth, fTexCoord + fTexStep,
                                        texCoords, gVectorUnitX, gVectorUnitY);

    for (int i = iBranches - 1; i >= 0; --i)
    {
        PblVector3 vBranchEnd = avBranchStart[i] + avBranchDir[i] * fBranchLength;
        Render(avBranchStart[i], vBranchEnd, afBranchWidth[i], fSpread, uiSeed + i + 1,
               uiSeed2 + i + 1, fInterpolation, color, fBreakDistance, fTextureSize,
               fBranchFactor * 0.5f, 0, fBranchSpread, fBranchLength * 0.5f);
    }
}

void LightningBoltEffectObject::SetStrength(float fStrength)
{
    mStrength = fStrength;
}

template void PblList<LightningBoltEffectObject>::Clear();
