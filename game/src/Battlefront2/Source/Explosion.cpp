#include <string.h>
#include <d3dx9math.h>
#include <math.h>
#include "PebbleFL/Common/PblVector.h"
#include <stdio.h>
#include <stdlib.h>

#include "Explosion.h"
#include "CameraManager.h"
#include "ChaseCamera.h"
#include "Chunk.h"
#include "ParticleEmitter.h"
#include "CollisionManager.h"
#include "Controllable.h"
#include "DeathCamera.h"
#include "Entity.h"
#include "EntityMine.h"
#include "FishEffect.h"
#include "GameObject.h"
#include "LightFlash.h"
#include "NetGame.h"
#include "Trackable.h"
#include "WaterEffect.h"
#include "PebbleFL/Common/PblMath.h"
#include "PebbleFL/Common/PblQuaternion.h"
#include "PebbleFL/Common/PblRandom.h"
#include "RedEngineFL/Application/RedWater.h"
#include "RedEngineFL/Graphics/RedMaterial.h"
#include "CollisionBody.h"
#include "CollisionPrimitive.h"
#include "FLEffect.h"
#include "GameModel.h"
#include "PebbleFL/Common/PblChunk.h"
#include "PebbleFL/Common/PblFile.h"
#include "RedEngineFL/Graphics/RedModel.h"

static int sCurrentTrail = -1;

static int sCurrentSmoke = -1;

Ordnance* ExplosionClass::Build(const OrdnanceDesc&)
{
    return 0;
}

ExplosionClass::ExplosionClass(unsigned int uHash)
    : Factory<Ordnance, ExplosionClass, OrdnanceDesc>(uHash),
      mDamage(DamageOwner(0, 0, 0, 0, 0, 1.0f), 0.0f)
{
    mDamageRadius[0] = 0.0f;
    mDamageRadius[1] = 0.0f;
    mRumbleLight = 0.0f;
    mRumbleHeavy = 0.0f;
    mRumbleLength = 0.0f;
    mShake = 0.0f;
    mShakeRadius[0] = 0.0f;
    mShakeRadius[1] = 0.0f;
    mShakeLength = 0.5f;
    mPersonScale = 1.0f;
    mVehicleScale = 1.0f;
    mShieldScale = 1.0f;
    mPush = 0.0f;
    mPushRadius[0] = 0.0f;
    mPushRadius[1] = 0.0f;
    mPushDeadOnly = true;
    mNumEffects = 0;
    memset(mEffects, 0, sizeof(mEffects));
    mDecalHash = 0;
    mWaterEffectHash = 0;
    mShieldEffectHash = 0x6B369C5Fu  ;
    mNumChunks = 0;

    mChunkDescriptor.Init();

    mInitialChunkSpeedMin = -1.0f;
    mInitialChunkSpeedMax = -1.0f;
    mChunkStartDistance = 0.0f;
    mLightColor = RedColor::BLACK;
    mDoDamageToOwner = true;
    mLightRadius = 0.0f;
    mLightDuration = 0.0f;
    mVisibleRadius = 60.0f;
}

ExplosionClass::ExplosionClass(ExplosionClass* pParent, unsigned int uHash)
    : Factory<Ordnance, ExplosionClass, OrdnanceDesc>(pParent, uHash),
      mDamage(DamageOwner(0, 0, 0, 0, 0, 1.0f), 0.0f)
{
    mDamage = pParent->mDamage;
    mDamageRadius[0] = pParent->mDamageRadius[0];
    mDamageRadius[1] = pParent->mDamageRadius[1];
    mRumbleLight = pParent->mRumbleLight;
    mRumbleHeavy = pParent->mRumbleHeavy;
    mRumbleLength = pParent->mRumbleLength;
    mShake = pParent->mShake;
    mShakeRadius[0] = pParent->mShakeRadius[0];
    mShakeRadius[1] = pParent->mShakeRadius[1];
    mShakeLength = pParent->mShakeLength;
    mPersonScale = pParent->mPersonScale;
    mVehicleScale = pParent->mVehicleScale;
    mShieldScale = pParent->mShieldScale;
    mPush = pParent->mPush;
    mPushRadius[0] = pParent->mPushRadius[0];
    mPushRadius[1] = pParent->mPushRadius[1];
    mPushDeadOnly = pParent->mPushDeadOnly;
    memcpy(mEffects, pParent->mEffects, sizeof(mEffects));
    mNumEffects = pParent->mNumEffects;
    mDecalHash = pParent->mDecalHash;
    mWaterEffectHash = pParent->mWaterEffectHash;
    mShieldEffectHash = pParent->mShieldEffectHash;
    mSound = pParent->mSound;
    mNumChunks = pParent->mNumChunks;
    mChunkDescriptor = pParent->mChunkDescriptor;
    mInitialChunkSpeedMin = pParent->mInitialChunkSpeedMin;
    mInitialChunkSpeedMax = pParent->mInitialChunkSpeedMax;
    mChunkStartDistance = pParent->mChunkStartDistance;
    mLightColor = pParent->mLightColor;
    mLightRadius = pParent->mLightRadius;
    mLightDuration = pParent->mLightDuration;
    mVisibleRadius = pParent->mVisibleRadius;
    mDoDamageToOwner = pParent->mDoDamageToOwner;
}

ExplosionClass::~ExplosionClass()
{
}

void ExplosionClass::Read(PblFileChunk& chunk)
{
    char acBuffer[128];
    ExplosionClass* pClass = 0;

    while (!chunk.IsDone())
    {
        PblFileChunk child = chunk.ReadNextChild();
        switch (child._iId)
        {
        case CHUNK_ID('T', 'Y', 'P', 'E'):
        {
            const unsigned int uType = PblHash(child.ReadString(acBuffer, sizeof(acBuffer)));
            if (Find(uType))
            {
                return;
            }
            pClass = pClass->Derive(uType);
            break;
        }
        case CHUNK_ID('B', 'A', 'S', 'E'):
            pClass = Find(PblHash(child.ReadString(acBuffer, sizeof(acBuffer))));
            break;
        case CHUNK_ID('P', 'R', 'O', 'P'):
        {
            const unsigned int uProperty = child._pFile->Read32();
            const char* pcValue = child.ReadString(acBuffer, sizeof(acBuffer));
            pClass->SetProperty(uProperty, pcValue);
            break;
        }
        }
    }
}

void ExplosionClass::SetProperty(unsigned int uProperty, const char* pszValue)
{
    switch (uProperty)
    {
    case 0x59e94c40:
    case 0x47d0e794:
        sscanf(pszValue, "%f", &mDamage.mBaseValue);
        break;
    case 0x0bb94602:
        sscanf(pszValue, "%f", &mDamage.mHealthScale[0]);
        break;
    case 0x9aa17a49:
        sscanf(pszValue, "%f", &mDamage.mHealthScale[1]);
        break;
    case 0x338a07cd:
        sscanf(pszValue, "%f", &mDamage.mHealthScale[2]);
        break;
    case 0x6ccdc5ef:
        sscanf(pszValue, "%f", &mDamage.mHealthScale[3]);
        break;
    case 0xc37970cf:
    {
        float fScale;
        sscanf(pszValue, "%f", &fScale);
        mDamage.mHealthScale[0] = fScale;
        mDamage.mHealthScale[1] = fScale;
        mDamage.mHealthScale[2] = fScale;
        break;
    }
    case 0xa0bb60ce:
    {
        float fScale;
        sscanf(pszValue, "%f", &fScale);
        mDamage.mHealthScale[3] = fScale;
        mDamage.mHealthScale[4] = fScale;
        mDamage.mHealthScale[5] = fScale;
        mDamage.mHealthScale[6] = fScale;
        break;
    }
    case 0x02168f61:
    {
        float fScale;
        sscanf(pszValue, "%f", &fScale);
        mDamage.mHealthScale[4] = fScale;
        mDamage.mHealthScale[5] = fScale;
        mDamage.mHealthScale[6] = fScale;
        break;
    }
    case 0xd0545c72:
        sscanf(pszValue, "%f", &mDamage.mShieldScale);
        break;
    case 0xded40df6:
        sscanf(pszValue, "%f", &mDamageRadius[0]);
        break;
    case 0xb68798a6:
    case 0xa23b939d:
        sscanf(pszValue, "%f", &mDamageRadius[1]);
        break;
    case 0xbd8bb2f5:
        sscanf(pszValue, "%f", &mShake);
        break;
    case 0x4954490d:
        sscanf(pszValue, "%f", &mShakeRadius[0]);
        break;
    case 0xd634b283:
    case 0x125399a6:
        sscanf(pszValue, "%f", &mShakeRadius[1]);
        break;
    case 0x25b787e5:
        sscanf(pszValue, "%f", &mShakeLength);
        break;
    case 0x876fffdd:
        sscanf(pszValue, "%f", &mPush);
        break;
    case 0x96301ec5:
        sscanf(pszValue, "%f", &mPushRadius[0]);
        break;
    case 0x19b5e2bb:
    case 0x71262ebe:
        sscanf(pszValue, "%f", &mPushRadius[1]);
        break;
    case 0x26d8bec1:
        mPushDeadOnly = atoi(pszValue) != 0;
        break;
    case 0x0be13b2f:
        mDoDamageToOwner = atoi(pszValue) != 0;
        break;
    case 0x6e6e8d54:
        if (*pszValue && mNumEffects < 5)
        {
            mEffects[mNumEffects++] = FLEffect::Get(PblHash(pszValue));
        }
        break;
    case 0xde15f6ae:
        if (*pszValue)
        {
            mDecalHash = PblHash(pszValue);
        }
        else
        {
            mDecalHash = 0;
        }
        break;
    case 0x87733801:
        if (*pszValue)
        {
            mWaterEffectHash = PblHash(pszValue);
        }
        else
        {
            mWaterEffectHash = 0;
        }
        break;
    case 0xddb924a1:
        if (*pszValue)
        {
            mShieldEffectHash = PblHash(pszValue);
        }
        else
        {
            mShieldEffectHash = 0;
        }
        break;
    case 0xf350b4e5:
        mSound.SetID(pszValue, false, false);
        break;
    case 0xf54f2869:
    {
        unsigned short uValue;
        sscanf(pszValue, "%hu", &uValue);
        mNumChunks = (unsigned char)uValue;
        break;
    }
    case 0xda328455:
    {
        mChunkDescriptor.Init();
        mChunkDescriptor.mModel = GameModel::_HashTable.Find(PblHash(pszValue));

        char acName[128];
        _snprintf(acName, 127, "%s0", pszValue);
        acName[127] = 0;
        mChunkDescriptor.mPrimitive = CollisionBodyPrimitive::_HashTable.Find(PblHash(acName));
        _snprintf(acName, 127, "%s1", pszValue);
        acName[127] = 0;
        if (!mChunkDescriptor.mPrimitive || CollisionBodyPrimitive::Find(PblHash(acName)))
        {
            const PblBox box = mChunkDescriptor.mModel->_mModel->_TotalBoundingBox;
            PblVector3 vCenter = (box._vMin + box._vMax) * 0.5f;
            CollisionPrimitive primitive;
            PblMatrix matrix = gMatrixIdentity;
            float fHalfX = (float)fabs((double)(box._vMax.x - box._vMin.x)) * 0.5f;
            float fHalfY = (float)fabs((double)(box._vMax.y - box._vMin.y)) * 0.5f;
            float fHalfZ = (float)fabs((double)(box._vMax.z - box._vMin.z)) * 0.5f;
            primitive.SetSphere(PblMath::Sqrt(fHalfX * fHalfX + fHalfY * fHalfY + fHalfZ * fHalfZ));
            matrix.SetTranslation(vCenter);
            mChunkDescriptor.mPrimitive = new CollisionBodyPrimitive(primitive, "", matrix, 0);
        }
        sCurrentSmoke = 0;
        sCurrentTrail = 0;
        break;
    }
    case 0x0a157be2:
    {
        unsigned short uValue;
        sscanf(pszValue, "%hu", &uValue);
        mChunkDescriptor.mMaxTerrainCollisions = (unsigned char)uValue;
        break;
    }
    case 0x048f1226:
        mChunkDescriptor.mTerrainImpactEffect = PblHash(pszValue);
        break;
    case 0xc8e32dc3:
    {
        const unsigned int uType = PblHash(pszValue);
        switch (uType)
        {
        case 0x2648cd55:
            mChunkDescriptor.mPhysicsType = 3;
            break;
        case 0xd290c23b:
            mChunkDescriptor.mPhysicsType = 2;
            break;
        default:
            mChunkDescriptor.mPhysicsType = uType != 0xff79b33c  ;
            break;
        }
        break;
    }
    case 0x166f6939:
    {
        float x, y, z;
        sscanf(pszValue, "%f %f %f", &x, &y, &z);
        mChunkDescriptor.mOmega.x = x;
        mChunkDescriptor.mOmega.y = y;
        mChunkDescriptor.mOmega.z = z;
        break;
    }
    case 0xd0259d88:
    {
        float x, y, z;
        sscanf(pszValue, "%f %f %f", &x, &y, &z);
        mChunkDescriptor.mGravity.x = x;
        mChunkDescriptor.mGravity.y = y;
        mChunkDescriptor.mGravity.z = z;
        break;
    }
    case 0x94f0544b:
        if (sCurrentTrail <= 2u)
        {
            mChunkDescriptor.mTrailEffect[sCurrentTrail] = PblHash(pszValue);
            ++sCurrentTrail;
        }
        break;
    case 0xd350c3de:
        if (sCurrentSmoke <= 2u)
        {
            mChunkDescriptor.mSmokeEffect[sCurrentSmoke] = PblHash(pszValue);
            ++sCurrentSmoke;
        }
        break;
    case 0x945d1d15:
        sscanf(pszValue, "%f %f", &mInitialChunkSpeedMin, &mInitialChunkSpeedMax);
        break;
    case 0xcd61e401:
        sscanf(pszValue, "%f", &mChunkStartDistance);
        break;
    case 0x746ce73e:
    {
        int r, g, b, a;
        int iCount = sscanf(pszValue, "%d %d %d %d", &r, &g, &b, &a);
        RedColor color;
        if (iCount >= 4)
        {
            color.a = 255;
            color.b = (unsigned char)(b * a / 255);
            color.g = (unsigned char)(g * a / 255);
            color.r = (unsigned char)(r * a / 255);
            mLightColor = color;
        }
        else if (iCount == 3)
        {
            color.b = (unsigned char)b;
            color.g = (unsigned char)g;
            color.r = (unsigned char)r;
            color.a = 255;
            mLightColor = color;
        }
        break;
    }
    case 0x2776564d:
        sscanf(pszValue, "%f", &mLightRadius);
        break;
    case 0x6370a66b:
        sscanf(pszValue, "%f", &mLightDuration);
        break;
    case 0x53a81b7f:
        sscanf(pszValue, "%f", &mVisibleRadius);
        break;
    }
}

ExplosionClass* ExplosionClass::Derive(unsigned int uHash)
{
    return new ExplosionClass(this, uHash);
}

void ExplosionClass::CreateExplosion(const PblVector3& aPos, const DamageOwner& aOwner, bool aFlying,
                                     CollisionObjectType aCollType)
{
    (void)aCollType;
    bool doClient;
    if (NetGame::IsEnabled() && !NetGame::IsClient() && !(NetGame::IsOneWorld() && NetGame::IsHost()))
    {
        doClient = false;
    }
    else
    {
        doClient = true;
    }
    const bool bCreateEffects =
        doClient && CameraManager::sInstance->IsInsideAnyCamera(aPos, mVisibleRadius, 400.0f);

    mSound.Play(&aPos, 0, false, true);

    float fWaterHeight;
    bool bUnderWater = RedWater::GetWaterHeight(aPos, fWaterHeight) && fWaterHeight + 0.3f >= aPos.y;

    int iEffect = (int)(mNumEffects * PblRandom::_Global.GetFloat());
    if (bCreateEffects)
    {
        if (bUnderWater)
        {
            if (mDamageRadius[1] > 0.0f)
            {
                float fSplashRadius = mDamageRadius[1] * 0.5f;
                fSplashRadius = fSplashRadius < 0.4f ? fSplashRadius : 0.4f;
                RedWater::AddWaterRing(aPos, fSplashRadius + 3.0f, fSplashRadius);
                if (mWaterEffectHash)
                {
                    WaterEffect::AddWaterEffect(mWaterEffectHash, aPos);
                }
                float fFish = mDamageRadius[1] * 0.5f;
                FishParticleManager::SpawnFloatingFish(aPos, fFish < 4.0f ? fFish : 4.0f,
                                                       (int)(fFish < 8.0f ? fFish : 8.0f) + 1);
            }
        }
        else
        {
            FLEffectClass* pEffectClass = mEffects[iEffect];
            if (pEffectClass)
            {
                FLEffectObject* pEffect = pEffectClass->BuildEffect();
                if (pEffect)
                {
                    pEffect->AttachEffectToVector(&aPos, false);
                }
            }
            if (mLightRadius > 0.0f && mLightDuration > 0.0f)
            {

                float fR = mLightColor.r * (1.0f / 255.0f) * 20.0f;
                float fG = mLightColor.g * (1.0f / 255.0f) * 20.0f;
                float fB = mLightColor.b * (1.0f / 255.0f) * 20.0f;
                float fA = mLightColor.a * (1.0f / 255.0f) * 20.0f;
                if (fR > 1.0f)
                {
                    fR = 1.0f;
                }
                if (fG > 1.0f)
                {
                    fG = 1.0f;
                }
                if (fB > 1.0f)
                {
                    fB = 1.0f;
                }
                if (fA > 1.0f)
                {
                    fA = 1.0f;
                }
                PblSphere sphere;
                sphere.x = aPos.x + 0.0f;
                sphere.y = aPos.y + 3.0f;
                sphere.z = aPos.z + 0.0f;
                sphere.w = mLightRadius * 3.0f;
                new LightFlash(sphere,
                               RedColor((unsigned char)(int)(fR * 255.0f), (unsigned char)(int)(fG * 255.0f),
                                        (unsigned char)(int)(fB * 255.0f), (unsigned char)(int)(fA * 255.0f)),
                               mLightDuration);
            }
        }
    }
    else if (doClient)
    {
        FLEffectClass* pEffectClass = mEffects[iEffect];
        if (pEffectClass && pEffectClass->mType == 1)
        {
            ((const ParticleEmitterClass*)pEffectClass)->mAmbientSound.Play(&aPos, 0, false, true);
        }
    }

    if (mNumChunks > 0)
    {
        ChunkCluster* chunkCluster = ChunkClusterManager::GetFreeCluster(false);
        if (chunkCluster)
        {
            chunkCluster->mParentClass = 0;
            for (int i = 0; i < mNumChunks; ++i)
            {
                if (i >= 10)
                {
                    break;
                }
                if (!mChunkDescriptor.mModel)
                {
                    continue;
                }
                mChunkDescriptor.mFullCollisionModel = 0;

                float sinPitch, cosPitch, sinYaw, cosYaw;
                PblMath::SinCos(&sinPitch, &cosPitch, PblRandom::GetSim().GetFloat() * PblMath::fTwoPi);
                PblMath::SinCos(&sinYaw, &cosYaw, PblRandom::GetSim().GetFloat() * PblMath::fTwoPi);
                PblVector3 vAxis(sinYaw * cosPitch, sinPitch, cosYaw * cosPitch);
                float fSinHalf, fCosHalf;
                PblMath::SinCos(&fSinHalf, &fCosHalf, PblRandom::GetSim().GetFloat() * PblMath::fTwoPi * 0.5f);
                PblQuaternion q;
                q._fX = fSinHalf * vAxis.x;
                q._fY = fSinHalf * vAxis.y;
                q._fZ = fSinHalf * vAxis.z;
                q._fS = fCosHalf;
                PblMatrix mRot(q, aPos);
                mChunkDescriptor.mMatrix = mRot;

                if (aFlying)
                {
                    if (mInitialChunkSpeedMin < 0.0f)
                    {
                        PblVector3 vRand;
                        vRand.x = (0.5f - PblRandom::GetSim().GetFloat()) * 2.0f;
                        vRand.y = (0.5f - PblRandom::GetSim().GetFloat()) * 2.0f;
                        vRand.z = (0.5f - PblRandom::GetSim().GetFloat()) * 2.0f;
                        PblVector3 vDir;
                        D3DXVec3Normalize(reinterpret_cast<D3DXVECTOR3*>(&vDir), reinterpret_cast<const D3DXVECTOR3*>(&vRand));
                        const float fSpeed = PblRandom::GetSim().GetFloat() * mPushRadius[1] + mPushRadius[1];
                        mChunkDescriptor.mVelocity = vDir * fSpeed;
                    }
                    else
                    {
                        PblVector3 vRand;
                        vRand.x = (0.5f - PblRandom::GetSim().GetFloat()) * 2.0f;
                        vRand.y = (0.5f - PblRandom::GetSim().GetFloat()) * 2.0f;
                        vRand.z = (0.5f - PblRandom::GetSim().GetFloat()) * 2.0f;
                        PblVector3 vDir;
                        D3DXVec3Normalize(reinterpret_cast<D3DXVECTOR3*>(&vDir), reinterpret_cast<const D3DXVECTOR3*>(&vRand));
                        const float fSpeed = PblRandom::GetSim().GetFloat() * (mInitialChunkSpeedMax - mInitialChunkSpeedMin) +
                                             mInitialChunkSpeedMin;
                        mChunkDescriptor.mVelocity = vDir * fSpeed;
                    }
                }
                else if (mInitialChunkSpeedMin < 0.0f)
                {
                    PblVector3 vRand;
                    vRand.x = (0.5f - PblRandom::GetSim().GetFloat()) * 2.0f;
                    vRand.y = (PblRandom::GetSim().GetFloat() + 1.0f) * 4.0f;
                    vRand.z = (0.5f - PblRandom::GetSim().GetFloat()) * 2.0f;
                    PblVector3 vDir;
                    D3DXVec3Normalize(reinterpret_cast<D3DXVECTOR3*>(&vDir), reinterpret_cast<const D3DXVECTOR3*>(&vRand));
                    const float fSpeed = PblRandom::GetSim().GetFloat() * mPushRadius[1] + mPushRadius[1];
                    mChunkDescriptor.mVelocity = vDir * fSpeed;
                }
                else
                {
                    PblVector3 vRand;
                    vRand.x = (0.5f - PblRandom::GetSim().GetFloat()) * 2.0f;
                    vRand.y = PblRandom::GetSim().GetFloat() + 0.5f;
                    vRand.z = (0.5f - PblRandom::GetSim().GetFloat()) * 2.0f;
                    PblVector3 vDir;
                    D3DXVec3Normalize(reinterpret_cast<D3DXVECTOR3*>(&vDir), reinterpret_cast<const D3DXVECTOR3*>(&vRand));
                    const float fSpeed = PblRandom::GetSim().GetFloat() * (mInitialChunkSpeedMax - mInitialChunkSpeedMin) +
                                         mInitialChunkSpeedMin;
                    mChunkDescriptor.mVelocity = vDir * fSpeed;
                }

                PblVector3 vOut;
                D3DXVec3Normalize(reinterpret_cast<D3DXVECTOR3*>(&vOut), reinterpret_cast<const D3DXVECTOR3*>(&mChunkDescriptor.mVelocity));
                mChunkDescriptor.mMatrix.SetTranslation(aPos + vOut * mChunkStartDistance);

                ChunkDescriptor tmpDesc(mChunkDescriptor);

                tmpDesc.mOmega = mChunkDescriptor.mOmega;
                tmpDesc.mNoBuildingCollisions = true;
                chunkCluster->AddChunk(tmpDesc);
            }
        }
    }

    if (mDamageRadius[1] <= 0.0f && mPushRadius[1] <= 0.0f)
    {
        return;
    }

    float maxRadius = mDamageRadius[1] > mPushRadius[1] ? mDamageRadius[1] : mPushRadius[1];
    GameObject* array[20];
    int count = CollisionManager::GetObjectsInRange(
        aPos, maxRadius, array, 20, 0,
        COLL_ITEM | COLL_SOFT | COLL_RIGID | COLL_STATIC | COLL_ATTACHED | COLL_SHIELD);

    DamageDesc damage = mDamage;
    damage.mDamageOwner = aOwner;

    while (count--)
    {
        if (!mDoDamageToOwner && aOwner.mGameObject &&
            array[count] == aOwner.mGameObject)
        {
            continue;
        }

        if (array[count]->GetCollisionType() == COLL_ITEM &&
            !array[count]->IsRtti(EntityMine::rttiHashEntityMine))
        {
            continue;
        }

        PblVector3 targetPos = array[count]->GetMatrix().GetTranslation();
        const CollisionObject* pCollision = array[count]->GetCollisionObject();
        if (pCollision)
        {
            targetPos = pCollision->GetCollisionCenter();
        }
        PblVector3 dir(targetPos.x - aPos.x, targetPos.y - aPos.y, targetPos.z - aPos.z);
        targetPos = array[count]->GetTargetPoint(aPos, dir, -1);

        const GameObject* ignore[1] = { array[count] };
        if (CollisionManager::RayTest(aPos, targetPos, ignore, 1, COLL_STATIC | COLL_TERRAIN))
        {
            continue;
        }

        if (mDamageRadius[1] > 0.0f)
        {
            array[count]->ApplyRadiusDamage(aPos, mDamageRadius[0], mDamageRadius[1], damage);
        }
        if (!mPushDeadOnly || !array[count]->IsAlive())
        {
            if (mPushRadius[1] > 0.0f)
            {
                array[count]->ApplyRadiusPush(aPos, mPushRadius[0], mPushRadius[1], mPush, false);
            }
        }
    }

    if (bCreateEffects && mShakeRadius[1] > 0.0f)
    {

        CameraManager* pManager = CameraManager::sInstance;
        Trackable* pTrackable = pManager->mCurGameCamera[0] == pManager->mDeathCamera[0]
                                    ? pManager->mDeathCamera[0]->mOwner
                                    : pManager->mChaseCamera[0]->mOwner;
        if (pTrackable)
        {
            GameObject* pTarget = pTrackable->GetGameObject();
            if (pTarget)
            {
                const PblVector3& vTarget = pTarget->GetCollisionObject()->GetPosition();
                float dx = vTarget.x - aPos.x;
                float dy = vTarget.y - aPos.y;
                float dz = vTarget.z - aPos.z;
                float length = PblMath::Sqrt(dx * dx + dy * dy + dz * dz);
                if (length > 0.0001f)
                {
                    float scale = pTarget->CalcRadiusEffect(length, mShakeRadius[0], mShakeRadius[1]);
                    if (scale > 0.0f)
                    {

                        scale = pTrackable->GetControllable()->GetControllableClass()->mShakeScale * scale;
                        float scaledShake = mShake * scale;
                        float scaledLength = mShakeLength * scale;
                        CameraManager::sInstance->ApplyShake(scaledShake, scaledLength);

                        pTrackable->GetControllable();
                    }
                }
            }
        }
    }
}

template Factory<Ordnance, ExplosionClass, OrdnanceDesc>::Factory(ExplosionClass*, unsigned int);
