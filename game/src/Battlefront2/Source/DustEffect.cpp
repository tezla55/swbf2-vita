#include <d3dx9math.h>
#include "DustEffect.h"

#include <math.h>
#include <stdio.h>

#include "Battlefront2Lod.h"
#include "CameraManager.h"
#include "NetGame.h"
#include "PebbleFL/Common/PblHeap.h"
#include "PebbleFL/Common/PblRandom.h"
#include "RedEngineFL/Graphics/RedCamera.h"
#include "RedEngineFL/Util/RedSceneManager.h"
#include "RedEngineFL/Graphics/PC/pcRedRenderer.h"
#include "PebbleFL/Common/PblMath.h"

class PblMatrix;
extern PblMatrix gMatrixIdentity;

static const float FADE_IN_PERCENT = 0.3f;
static const float FADE_OUT_PERCENT = 0.5f;

class CloudClusterObjectLodData : public RedLodData
{
public:
    CloudClusterObjectLodData()
    {
        _LodCost[0] = 0;
        _LodCost[1] = 0;
        _LodCost[2] = 0;
        _LodCost[3] = 0;
        _LodBitmask = 7;
        _LodClass = -1;
    }
};

CloudClusterObjectLodData cloudClusterObjectLodData;

PblList<DustEffectClass> DustEffectClass::sDustEffectClasses;

PblList<DustEffect> DustEffectClass::sDustEffects;

DustEffect::DustEffect(DustEffectClass* pClass, const PblMatrix& matrix)
    : RedSceneObject(&cloudClusterObjectLodData)
{
    mClass = pClass;
    mMatrix = gMatrixIdentity;

    mMatrix.SetYAxis(matrix.GetYAxis() * pClass->mHeightScale);

    mMatrix.SetXAxis(Normalize(CrossProduct(-mMatrix.GetZAxis(), mMatrix.GetYAxis())));

    mMatrix.SetZAxis(Normalize(CrossProduct(mMatrix.GetXAxis(), mMatrix.GetYAxis())));

    mMatrix.SetTranslation(matrix.GetTranslation());

    SetRenderPos(mMatrix.GetTranslation());
    SetRenderRadius(mClass->mBoundingRadius);
    AddToScene();

    DustEffectClass::sDustEffects.AddLast(&mEffectNode, this);
}

DustEffect::~DustEffect()
{
}

void DustEffect::Render(unsigned char ucViewport, float fDist, unsigned int uiFlags)
{
    if (uiFlags & 0x200000)
    {
        return;
    }

    const RedCamera* pCamera = RedRenderer::GetCamera();
    const PblMatrix& camMatrix = pCamera->GetMatrix();

    if (mClass->mCameraDistance > 0.0f)
    {
        mMatrix.SetTranslation(camMatrix.m[3][0], mMatrix.m[3][1], camMatrix.m[3][2], 1.0f);
        SetRenderPos(mMatrix.GetTranslation());
    }

    PblVector3 vToCamera = camMatrix.GetTranslation() - mMatrix.GetTranslation();
    float fDistance = DotProduct(vToCamera, camMatrix[2]) + mClass->mBoundingRadius;

    if (fDistance < mClass->mMinDistance || fDistance > mClass->mMaxDistance)
    {
        return;
    }

    float fAlpha = (mClass->mMaxDistance - fDistance) * 0.005f;
    fAlpha = Min(fAlpha, 1.0f);
    if (mClass->mMinDistance > 0.0f && mClass->mMinDistance + 100.0f > fDistance)
    {
        fAlpha = (fDistance - mClass->mMinDistance) * 0.01f;
    }
    if (fAlpha > 0.0f)
    {
        mClass->Render(mMatrix, fAlpha, uiFlags);
    }
}

void DustEffectClass::CreateClient()
{
    for (PblList<DustEffect>::Itor it(sDustEffects); it; ++it)
    {
        it->Deactivate();
    }
    NetGame::EnterClient();
    for (PblList<DustEffect>::Itor it(sDustEffects); it; ++it)
    {
        it->Activate();
    }
    NetGame::LeaveClient();

    for (PblList<DustEffectClass>::Itor it(sDustEffectClasses); it; ++it)
    {
        DustEffectClass* pClass = it;
        if (pClass->mParticle)
        {
            pClass->Deactivate();
            pClass->DeactivateThread();
        }
    }
    NetGame::EnterClient();
    for (PblList<DustEffectClass>::Itor it(sDustEffectClasses); it; ++it)
    {
        DustEffectClass* pClass = it;
        if (pClass->mParticle)
        {
            pClass->Activate(10000);
            pClass->ActivateThread(0, PER_FRAME);
        }
    }
    NetGame::LeaveClient();
}

void DustEffectClass::Render(int value)
{
}

bool DustEffectClass::UpdateParticle(DustParticle& particle, float fDeltaTime,
                                     const PblVector3& vWind)
{
    particle.mTime += fDeltaTime;
    if (particle.mTime > particle.mLifeTime)
    {
        return false;
    }

    particle.mColor.a = mColor.a;
    particle.mPos += vWind + particle.mVel * fDeltaTime;

    float fFadeIn = particle.mLifeTime * FADE_IN_PERCENT;
    if (particle.mTime < fFadeIn)
    {
        particle.mColor.a *= particle.mTime / fFadeIn;
    }
    else
    {
        float fRemaining = particle.mLifeTime - particle.mTime;
        float fFadeOut = particle.mLifeTime * FADE_OUT_PERCENT;
        if (fRemaining < fFadeOut)
        {
            particle.mColor.a *= fRemaining / fFadeOut;
        }
    }

    if (mRadiusFadeMin > 0.0f)
    {
        float fDist2 = particle.mPos.x * particle.mPos.x + particle.mPos.z * particle.mPos.z;
        if (fDist2 > mRadiusFadeMin * mRadiusFadeMin)
        {
            if (fDist2 > mRadiusFadeMax * mRadiusFadeMax)
            {
                return false;
            }
            float fDist = (float)sqrt((double)fDist2);
            particle.mColor.a *= 1.0f - (fDist - mRadiusFadeMin) / (mRadiusFadeMax - mRadiusFadeMin);
        }
    }
    return true;
}

void DustEffectClass::SpawnParticle(DustParticle& particle)
{
    {
        const float fRandomZ = PblRandom::_Global.GetFloat();
        const float fRandomY = PblRandom::_Global.GetFloat();
        const float fRandomX = PblRandom::_Global.GetFloat();
        particle.mPos.x = (mPosMax.x - mPosMin.x) * fRandomX + mPosMin.x;
        particle.mPos.y = (mPosMax.y - mPosMin.y) * fRandomY + mPosMin.y;
        particle.mPos.z = (mPosMax.z - mPosMin.z) * fRandomZ + mPosMin.z;
    }

    if (mCameraDistance > 0.0f)
    {
        const PblMatrix& camMatrix = CameraManager::sInstance->mRedCamera[0]->GetMatrix();
        PblVector3 vForward = -camMatrix.GetZAxis();
        vForward.y = 0.0f;
        const PblVector3 vRight = camMatrix[0];
        const float fHeight = particle.mPos.y;
        particle.mPos = vRight * particle.mPos.x + vForward * (mCameraDistance + particle.mPos.z);
        particle.mPos.y = fHeight;
    }

    particle.mColor.a = 0.0f;
    {
        const float fRandomZ = PblRandom::_Global.GetFloat();
        const float fRandomY = PblRandom::_Global.GetFloat();
        const float fRandomX = PblRandom::_Global.GetFloat();
        particle.mVel.x = (mVelMax.x - mVelMin.x) * fRandomX + mVelMin.x;
        particle.mVel.y = (mVelMax.y - mVelMin.y) * fRandomY + mVelMin.y;
        particle.mVel.z = (mVelMax.z - mVelMin.z) * fRandomZ + mVelMin.z;
    }
    particle.mSize = (mSizeMax - mSizeMin) * PblRandom::_Global.GetFloat() + mSizeMin;
    particle.mLifeTime = (mLifeTimeMax - mLifeTimeMin) * PblRandom::_Global.GetFloat() + mLifeTimeMin;
    particle.mTime = 0.0f;

    mDustSound.Play(&particle.mPos, 0, false, true);
}

bool DustEffectClass::Update(float fDeltaTime)
{
    PblVector3 vWind(0.0f, 0.0f, 0.0f);
    if (mCameraDistance > 0.0f)
    {
        const PblMatrix& camMatrix = CameraManager::sInstance->mRedCamera[0]->GetMatrix();
        vWind = mOldCamPos - camMatrix.GetTranslation();
        if (SquaredLength(vWind) > 100.0f)
        {
            vWind.SetAll(0.0f);
        }
        mOldCamPos = camMatrix.GetTranslation();
    }

    mTimer += fDeltaTime;
    for (int i = 0; i < mNumParticles; ++i)
    {
        if (!UpdateParticle(mParticle[i], fDeltaTime, vWind))
        {
            SpawnParticle(mParticle[i]);
        }
    }
    return true;
}

DustEffectClass::DustEffectClass(unsigned int uHash)
    : Thread()
    , EntityClass(uHash)
    , Renderable()
{
    mParticle = 0;
    mNumParticles = 50;
    mBoundingRadius = 64.0f;
    mPosMin.x = -20.0f;
    mPosMin.y = -1.0f;
    mPosMin.z = -20.0f;
    mPosMax.x = 20.0f;
    mPosMax.y = 1.0f;
    mPosMax.z = 20.0f;
    mVelMin.x = -3.0f;
    mVelMin.y = -1.0f;
    mVelMin.z = -3.0f;
    mVelMax.x = 3.0f;
    mVelMax.y = 1.0f;
    mVelMax.z = 3.0f;
    mSizeMin = 10.0f;
    mSizeMax = 15.0f;
    mLifeTimeMin = 2.0f;
    mLifeTimeMax = 3.0f;
    mColor = RedColorValue(1.0f, 1.0f, 1.0f, 1.0f);
    mRenderData = 0;
    mTextureHash = 0xAA3E3A1Fu  ;
    mRadiusFadeMin = -1.0f;
    mRadiusFadeMax = -1.0f;
    mHeightScale = 0.2f;
    mTimer = 0.0f;
    mCameraDistance = -1.0f;
    mMinDistance = 0.0f;

    sDustEffectClasses.AddLast(&mClassNode, this);

    mOldCamPos.x = mOldCamPos.y = mOldCamPos.z = 0.0f;
}

DustEffectClass::~DustEffectClass()
{
    if (mParticle)
    {
        delete mParticle;
    }
    DestroyRenderData();
}

void DustEffectClass::SetProperty(unsigned int uProperty, const char* pszValue)
{
    switch (uProperty)
    {
    case 0x3c6468f4:
        mTextureHash = PblHash(pszValue);
        break;

    case 0x38b0b50d:
    {
        float fX, fY, fZ;
        sscanf(pszValue, "%f %f %f", &fX, &fY, &fZ);
        mPosMax.x = fX;
        mPosMax.y = fY;
        mPosMax.z = fZ;
        break;
    }

    case 0x3d7e6258:
        sscanf(pszValue, "%f %f %f %f", &mColor.r, &mColor.g, &mColor.b, &mColor.a);
        break;

    case 0x597c1bb7:
    {
        float fX, fY, fZ;
        sscanf(pszValue, "%f %f %f", &fX, &fY, &fZ);
        mPosMin.x = fX;
        mPosMin.y = fY;
        mPosMin.z = fZ;
        break;
    }

    case 0x4e2c3b35:
        sscanf(pszValue, "%f", &mCameraDistance);
        break;

    case 0x5d8b6dab:
        sscanf(pszValue, "%f", &mColor.a);
        break;

    case 0x80ba1308:
        sscanf(pszValue, "%f", &mSizeMax);
        break;

    case 0x80887a6f:
        sscanf(pszValue, "%f", &mRadiusFadeMin);
        break;

    case 0x6e74d661:
        sscanf(pszValue, "%f", &mRadiusFadeMax);
        break;

    case 0x9d399b92:
        sscanf(pszValue, "%f", &mLifeTimeMax);
        break;

    case 0xb10f20ca:
    {
        float fX, fY, fZ;
        sscanf(pszValue, "%f %f %f", &fX, &fY, &fZ);
        mVelMin.x = fX;
        mVelMin.y = fY;
        mVelMin.z = fZ;
        break;
    }

    case 0xa7bcb86c:
    {
        float fX, fY, fZ;
        sscanf(pszValue, "%f %f %f", &fX, &fY, &fZ);
        mVelMax.x = fX;
        mVelMax.y = fY;
        mVelMax.z = fZ;
        break;
    }

    case 0xb4368857:
        mDustSound.SetID(pszValue, false, false);
        break;

    case 0xcaaa3778:
        sscanf(pszValue, "%f", &mHeightScale);
        break;

    case 0xbd9397ec:
        sscanf(pszValue, "%f", &mLifeTimeMin);
        break;

    case 0xb835cf50:
        sscanf(pszValue, "%f", &mMinDistance);
        break;

    case 0xd133f7da:
        if (sscanf(pszValue, "%i", &mNumParticles))
        {
            mNumParticles = (unsigned int)mNumParticles / CameraManager::sInstance->m_iNumCam;
        }
        break;

    case 0xeaebcf6e:
        sscanf(pszValue, "%f", &mSizeMin);
        break;

    case 0xe6915cf6:
        sscanf(pszValue, "%f", &mMaxDistance);
        break;

    default:
        EntityClass::SetProperty(uProperty, pszValue);
        break;
    }
}

EntityClass* DustEffectClass::Derive(unsigned int uHash)
{
    return new DustEffectClass(uHash);
}

void DustEffectClass::CalcBoundingRadius()
{
    float fHalfSize = mSizeMax * 0.5f;
    mBoundingRadius = fHalfSize;
    if (mRadiusFadeMin > 0.0f)
    {
        mBoundingRadius = mRadiusFadeMax + fHalfSize;
        return;
    }

    float fPosMin = PblMath::Sqrt(mPosMin.x * mPosMin.x + mPosMin.y * mPosMin.y + mPosMin.z * mPosMin.z);
    float fPosMax = PblMath::Sqrt(mPosMax.x * mPosMax.x + mPosMax.y * mPosMax.y + mPosMax.z * mPosMax.z);
    float fPos = fPosMax > fPosMin ? fPosMax : fPosMin;
    float fVelMin = PblMath::Sqrt(mVelMin.x * mVelMin.x + mVelMin.y * mVelMin.y + mVelMin.z * mVelMin.z);
    float fVelMax = PblMath::Sqrt(mVelMax.x * mVelMax.x + mVelMax.y * mVelMax.y + mVelMax.z * mVelMax.z);
    float fVel = fVelMax > fVelMin ? fVelMax : fVelMin;
    mBoundingRadius = mLifeTimeMax * fVel + fPos + fHalfSize;
}

bool DustEffectClass::Init()
{
    if (IsThreadActive())
    {
        return true;
    }
    if (mNumParticles <= 0)
    {
        return false;
    }

    mParticle = new DustParticle[mNumParticles];
    for (int i = 0; i < mNumParticles; ++i)
    {
        SpawnParticle(mParticle[i]);
        mParticle[i].mLifeTime = PblRandom::_Global.GetFloat() * mParticle[i].mLifeTime;
        mParticle[i].mColor = mColor;
        mParticle[i].mTime = 0.0f;
    }

    CalcBoundingRadius();
    CreateRenderData();
    ActivateThread(0, PER_FRAME);
    Activate(10000);
    mRenderHeap = new PblHeap<DustEffect*, float>(80, 100000.0f, 0);
    return true;
}

Entity* DustEffectClass::Build(const EntityDesc& desc)
{
    if (!Init())
    {
        return 0;
    }
    return new DustEffect(this, desc.mMatrix);
}

void DustEffectClass::Reset()
{
    for (PblList<DustEffectClass>::Itor it(sDustEffectClasses); it; ++it)
    {
        it->DestroyRenderData();
    }
    sDustEffectClasses.Clear();
    sDustEffects.Clear();
}

template void PblList<DustEffectClass>::Clear();

template void PblList<DustEffect>::Clear();

CloudClusterClass::CloudClusterClass(unsigned int uHash)
    : EntityClass(uHash)
{
    mNumDustEffectsInCluster = 0;
    mHorizontalSpread = 60.0f;
    mVerticalSpread = 30.0f;
    mBoundingRadius = 200.0f;
}

CloudClusterClass::~CloudClusterClass()
{
}

void CloudClusterClass::SetProperty(unsigned int uProperty, const char* pszValue)
{
    switch (uProperty)
    {
    case 0xab409a38:
        ++mNumDustEffectsInCluster;
        mDustEffects[mNumDustEffectsInCluster - 1] =
            (DustEffectClass*)EntityClass::Find(PblHash(pszValue));
        break;

    case 0x458975f0:
        sscanf(pszValue, "%d", &mNumDustObjectsInEffects[mNumDustEffectsInCluster - 1]);
        break;

    case 0x26b090c2:
        sscanf(pszValue, "%f", &mHorizontalSpread);
        break;

    case 0xb0d0544c:
        sscanf(pszValue, "%f", &mVerticalSpread);
        break;

    default:
        EntityClass::SetProperty(uProperty, pszValue);
        break;
    }
}

EntityClass* CloudClusterClass::Derive(unsigned int uHash)
{
    return new CloudClusterClass(uHash);
}

Entity* CloudClusterClass::Build(const EntityDesc& desc)
{
    return new CloudClusterObject(this, desc.mMatrix.GetTranslation());
}

void CloudClusterClass::RenderDustEffects(const PblVector3& vPos, unsigned int uSeed, unsigned int uiFlags)
{
    PblMatrix matrix = gMatrixIdentity;
    PblRandom random = { uSeed ^ 0xc71c2830 };

    static PblHeap<int, float> positionHeap(20, 100000.0f, 0);

    static PblVector3 positions[20];
    const PblMatrix& camMatrix = RedRenderer::GetCamera()->GetMatrix();

    for (int i = 0; i < mNumDustEffectsInCluster; ++i)
    {
        if (!mDustEffects[i])
        {
            continue;
        }
        matrix[1] = PblVector3(0.0f, mDustEffects[i]->mHeightScale, 0.0f);
        matrix.m[1][3] = 0.0f;
        if (mDustEffects[i]->Init())
        {
            for (int j = 0; j < mNumDustObjectsInEffects[i]; ++j)
            {
                PblVector3 vOffset((random.GetFloat() - 0.5f) * mHorizontalSpread * 2.0f,
                                   (random.GetFloat() - 0.5f) * mVerticalSpread * 2.0f,
                                   (random.GetFloat() - 0.5f) * mHorizontalSpread * 2.0f);
                positions[j].x = vOffset.x;
                positions[j].y = vOffset.y;
                positions[j].z = vOffset.z;
                positions[j].x += vPos.x;
                positions[j].y += vPos.y;
                positions[j].z += vPos.z;
                const float fDistance = DotProduct(camMatrix.GetTranslation() - positions[j], camMatrix.GetZAxis());
                if (mDustEffects[i]->mMaxDistance > fDistance &&
                    (mDustEffects[i]->mMinDistance <= 0.0f || fDistance > mDustEffects[i]->mMinDistance))
                {
                    positionHeap.Push(j, fDistance);
                }
            }
        }
        while (!positionHeap.IsEmpty())
        {
            const float fDistance = positionHeap.Value(0);
            const PblVector3& vObject = positions[positionHeap.Get(0)];
            matrix.SetTranslation(vObject);
            float fAlpha = (mDustEffects[i]->mMaxDistance - fDistance) * 0.002f;
            if (!(1.0f > fAlpha))
            {
                fAlpha = 1.0f;
            }
            if (mDustEffects[i]->mMinDistance > 0.0f && mDustEffects[i]->mMinDistance + 200.0f > fDistance)
            {
                fAlpha = (fDistance - mDustEffects[i]->mMinDistance) * 0.005f * fAlpha;
            }
            mDustEffects[i]->Render(matrix, fAlpha * 0.9f, uiFlags);
            positionHeap.Pop();
        }
    }
}

CloudClusterObject::CloudClusterObject(CloudClusterClass* pClass, const PblVector3& vPosition)
    : RedSceneObject(&cloudClusterObjectLodData)
{
    mPosition = vPosition;
    mSeed = PblRandom::GetGlobalInt();
    mClass = pClass;
    SetRenderPos(mPosition);
    SetRenderRadius(mClass->mBoundingRadius);
    RedSceneObject* pObject = this;
    pObject->Activate();
}

CloudClusterObject::~CloudClusterObject()
{
}

void CloudClusterObject::Render(unsigned char ucViewport, float fDist, unsigned int uiFlags)
{
    if (uiFlags & 0x200000)
    {
        return;
    }
    if (!RedSceneManager::InTransparentPhase())
    {
        RedSceneManager::AddTransparentObject(this);
        return;
    }
    mClass->RenderDustEffects(mPosition, mSeed, uiFlags);
}
