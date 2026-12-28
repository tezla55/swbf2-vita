#include "PebbleFL/Common/PblMath.h"
#include <d3dx9math.h>
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "EntityItem.h"
#include "Character.h"
#include "CollisionBody.h"
#include "CollisionManager.h"
#include "CollisionModel.h"
#include "CollisionPrimitive.h"
#include "FLEffect.h"
#include "GameModel.h"
#include "RedEngineFL/Graphics/RedModel.h"
#include "EntityLight.h"
#include "NetGame.h"
#include "NetPacket.h"
#include "PebbleFL/Common/PblVector.h"
#include "RedEngineFL/Application/pc/pcFLRender.h"
#include "RedEngineFL/Portals/Portal.h"

bool EntityItem::NoDisplayLifeTimer() const
{
    return mClass->mNoLifeSpanDisplay;
}

extern PblVector3 gVectorZero;

extern bool netFrameLock;
extern bool netIsLocalTurn;
extern bool netIsLateTurn;

PblMatrix NormalMatrix(const PblVector3& vDir, const PblVector3& vNormal, const PblVector3& vPos);

PblHash EntityItemClass::rttiHashEntityItemClass("EntityItemClass");

const char EntityItemClass::rttiNameEntityItemClass[] = "EntityItemClass";

EntityItemClass::EntityItemClass(unsigned int uHash)
    : GameObjectClass(uHash)
{
    mNoLifeSpanDisplay = false;

    RedColor colorLight;
    colorLight.b = 0;
    colorLight.g = 0;
    colorLight.r = 0;
    colorLight.a = 0;
    m_colorLight = colorLight;

    m_bDynamicLighting = true;

    mLifeSpan = FLT_MAX;
    mGravity = 1.0f;
    mRebound = 0.3f;
    mFriction = 0.5f;
    m_uiLightOdfNameHash = 0;
    m_fRadiusLight = 0.0f;
    mTrailEffect = 0;
}

EntityItemClass::EntityItemClass(EntityItemClass* pBase, unsigned int uHash)
    : GameObjectClass(pBase, uHash)
{
    mLifeSpan = pBase->mLifeSpan;
    mNoLifeSpanDisplay = pBase->mNoLifeSpanDisplay;
    mGravity = pBase->mGravity;
    mRebound = pBase->mRebound;
    mFriction = pBase->mFriction;
    m_uiLightOdfNameHash = pBase->m_uiLightOdfNameHash;
    m_colorLight = pBase->m_colorLight;
    m_fRadiusLight = pBase->m_fRadiusLight;
    mTrailEffect = pBase->mTrailEffect;
    mCollisionSound = pBase->mCollisionSound;
    mCollisionFoliageSound = pBase->mCollisionFoliageSound;
    mCollisionWaterSound = pBase->mCollisionWaterSound;
}

EntityItemClass::~EntityItemClass()
{
}

void EntityItemClass::SetProperty(unsigned int uProperty, const char* pszValue)
{
    switch (uProperty)
    {
    case 0x7C7C544B:
    {
        sscanf(pszValue, "%f", &mLifeSpan);
            break;
    }
    case 0x039975BE:
    {
        mNoLifeSpanDisplay = atoi(pszValue) != 0;
            break;
    }
    case 0xC28F0C96:
    {
        mCollisionSound.SetID(pszValue, false, false);
            break;
    }
    case 0xEDC6251A:
    {
        mCollisionSound.SetID(pszValue, false, false);
            break;
    }
    case 0x2297E47D:
    {
        mCollisionWaterSound.SetID(pszValue, false, false);
            break;
    }
    case 0x7E71E2C6:
    {
        if (*pszValue)
        {
            mTrailEffect = FLEffect::Get(PblHash(pszValue));
        }
        else
        {
            mTrailEffect = 0;
        }
            break;
    }
    case 0xD209FF45:
    {
        sscanf(pszValue, "%f", &mGravity);
            break;
    }
    case 0x678DE338:
    {
        sscanf(pszValue, "%f", &mRebound);
            break;
    }
    case 0xA51BE2BB:
    {
        sscanf(pszValue, "%f", &mFriction);
            break;
    }
    case 0xE369687E:
    {
        m_uiLightOdfNameHash = PblHash(pszValue);
            break;
    }
    case 0x746CE73E:
    {
        int r, g, b, a;
        int iCount = sscanf(pszValue, "%d %d %d %d", &r, &g, &b, &a);
        RedColor color;
        if (iCount >= 4)
        {
            color.b = (unsigned char)(b * a / 255);
            color.g = (unsigned char)(g * a / 255);
            color.r = (unsigned char)(r * a / 255);
        }
        else if (iCount == 3)
        {
            color.b = (unsigned char)b;
            color.g = (unsigned char)g;
            color.r = (unsigned char)r;
        }
        else
        {
            return;
        }
        color.a = 255;
        m_colorLight = color;
            break;
    }
    case 0x2776564D:
    {
        sscanf(pszValue, "%f", &m_fRadiusLight);
            break;
    }
    case 0x47C86B4A:
    {
        GameObjectClass::SetProperty(0x47C86B4A  , pszValue);
        if (mCollisionModel.GetNumBodies() == 0 && mModel)
        {
            const PblBox& box = mModel->_mModel->_TotalBoundingBox;
            CollisionPrimitive primitive;
            primitive.SetBox((box._vMax.x - box._vMin.x) * 0.5f, (box._vMax.y - box._vMin.y) * 0.5f,
                             (box._vMax.z - box._vMin.z) * 0.5f, Length(box._vMax - box._vMin) * 0.5f);
            PblMatrix matrix = gMatrixIdentity;
            matrix.m[3][0] = (box._vMin.x + box._vMax.x) * 0.5f;
            matrix.m[3][1] = (box._vMin.y + box._vMax.y) * 0.5f;
            matrix.m[3][2] = (box._vMin.z + box._vMax.z) * 0.5f;
            matrix.m[3][3] = 1.0f;
            mCollisionModel.AddBody(new CollisionBodyPrimitive(primitive, "main_body", matrix, 0));
        }
            break;
    }
    default:
    {
        GameObjectClass::SetProperty(uProperty, pszValue);
            break;
    }
    }
}

EntityClass* EntityItemClass::Derive(unsigned int uHash)
{
    return new EntityItemClass(this, uHash);
}

PblHash EntityItem::rttiHashEntityItem("EntityItem");

const char EntityItem::rttiNameEntityItem[] = "EntityItem";

Entity* EntityItemClass::Build(const EntityDesc& desc)
{
    EntityItem* pItem = new EntityItem(this, desc);
    if (pItem)
    {
        pItem->AddItemToCollisionManager();
        pItem->ActivatePhysics();
        pItem->BuildEffects();
    }
    return pItem;
}

EntityItem::EntityItem(EntityItemClass* pClass, const EntityDesc& desc)
    : GameObject(pClass, desc, COLL_ITEM, &pClass->mModel->_mLodData)
    , mVelocity(gVectorZero)
    , mStationary(false)
    , mClass(pClass)
    , mLifeTimer(pClass->mLifeSpan)
    , mOwner(0)
    , m_pLight(0)
{
    ((RedSceneObject&)(*this)).Activate();

    if (!NetGame::IsEnabled() || NetGame::IsClient())
    {
        if (pClass->m_uiLightOdfNameHash)
        {
            m_pLight = EntityLightClass::Build(pClass->m_uiLightOdfNameHash);
            if (pClass->m_fRadiusLight > 0.0f)
            {
                m_pLight->SetOmniLightRadius(pClass->m_fRadiusLight);
            }
            if (pClass->m_colorLight.a > 0)
            {
                m_pLight->SetColor(pClass->m_colorLight);
            }
            PblMatrix matrix = gMatrixIdentity;
            matrix.SetTranslation(mMatrix.GetTranslation());
            if (m_pLight->_fBeamLength > 0.0f)
            {
                matrix[0] = gVectorUnitX;
                matrix.m[0][3] = 0.0f;
                matrix[1] = -gVectorUnitZ;
                matrix.m[1][3] = 0.0f;
                matrix[2] = gVectorUnitY;
                matrix.m[2][3] = 0.0f;
            }
            m_pLight->SetMatrix(matrix);
            m_pLight->TurnOn();
        }
        else if (pClass->m_fRadiusLight > 0.0f && pClass->m_colorLight.a > 0)
        {
            m_pLight = new EntityLight();
            m_pLight->SetColor(pClass->m_colorLight);
            m_pLight->SetOmniLightRadius(pClass->m_fRadiusLight);
            m_pLight->SetHaloRadius(0.0f);
            m_pLight->SetFlareIntensity(0.0f);
            PblMatrix matrix = gMatrixIdentity;
            matrix.SetTranslation(mMatrix.GetTranslation());
            m_pLight->SetMatrix(matrix);
            m_pLight->TurnOn();
        }
    }

    const bool bNetBuildsTrail =
        !NetGame::IsEnabled() || NetGame::IsClient() || (NetGame::IsOneWorld() && NetGame::IsHost());
    if (pClass->mTrailEffect && bNetBuildsTrail)
    {
        mTrailEmitterObj = pClass->mTrailEffect->BuildEffect();
        if (mTrailEmitterObj)
        {
            mTrailEmitterObj->AttachEffectToVector((const PblVector3*)mMatrix.m[3], true);
            mTrailEmitterObj->SetOrientation(mMatrix.GetZAxis());
        }
    }
    else
    {
        mTrailEmitterObj = 0;
    }

    SetPortalActive(false);
    pvs::IManager::GetInstance().UnregisterDynamic(*this);
}

EntityItem::~EntityItem()
{
    delete m_pLight;
    if (mTrailEmitterObj)
    {
        mTrailEmitterObj->DeactivateEffect();
    }
    RemoveFromScene();
}

const PblVector3& EntityItem::GetVelocity() const
{
    return mVelocity;
}

void EntityItem::SetVelocity(const PblVector3& vVelocity)
{
    mVelocity = vVelocity;
}

bool EntityItem::Update(float fDeltaTime)
{
    mLifeTimer -= fDeltaTime;
    if (!(-1.0f >= mLifeTimer) && IsAlive())
    {
        if (!mStationary)
        {
            float fHalfDrop = mClass->mGravity * -9.8f * 0.5f * fDeltaTime;
            mVelocity.y += fHalfDrop;
            SetPosition(mVelocity * fDeltaTime + GetPosition());
            mVelocity.y += fHalfDrop;
            if (!(NetGame::IsEnabled() && (netEnabledNext && netClientActive)) && mMatrix.m[3][1] < -1000.0f)
            {
                Kill();
                return false;
            }
        }

        if (netFrameLock || !NetGame::IsEnabled())
        {
            return true;
        }
        if (!((netEnabledNext && netClientActive) && netIsLocalTurn))
        {
            if (!NetGame::IsHost() || !NetGame::IsOneWorld() || netIsLateTurn)
            {
                return true;
            }
            if (mNetUniqueId >= 0)
            {
                mNetUniqueId = NetGame::GetHostWorldUniqueId(mNetUniqueId, this);
            }
        }
        gameObjectInterpolator.SetNext(mNetUniqueId, mStationary ? 0 : &mMatrix);
        return true;
    }
    if (NetGame::IsEnabled() && (netEnabledNext && netClientActive))
    {
        return true;
    }
    return false;
}

void EntityItem::Render(unsigned char ucLod, float fAlpha, unsigned int uiFlags)
{
    if (-1.0f >= mLifeTimer)
    {
        return;
    }

    float fFade = 1.0f;
    const float fLife = mLifeTimer + 1.0f;
    if (!(fLife > 1.0f))
    {
        fFade = fLife;
    }
    RedColor color;
    color.b = 0xff;
    color.g = 0xff;
    color.r = 0xff;
    color.a = (unsigned char)(int)(fAlpha * 255.0f * fFade);

    if (!mClass->m_bDynamicLighting)
    {
        uiFlags |= 0x80;
    }
    else
    {
        uiFlags &= ~0x80;
    }

    static PblHash sPlayerShadow("player_shadow");
    SetupShadow(this, mModel, ucLod, uiFlags, sPlayerShadow);

    const PblMatrix* pMatrix = &mMatrix;
    PblMatrix mInterpolated;
    if (!netFrameLock && NetGame::IsEnabled())
    {
        mInterpolated = mMatrix;
        gameObjectInterpolator.GetMatrix(mNetUniqueId, mInterpolated);
        pMatrix = &mInterpolated;
    }
    mModel->Render(ucLod, fAlpha, pMatrix, 0, color, uiFlags, 0);
    if (uiFlags & 0x200000)
    {
        return;
    }

    PblMatrix mReflection;
    if (FLRenderer::IsReflected(GetRenderPos(), _Sphere.w, mReflection, false))
    {
        const PblMatrix mBase = *pMatrix;
        PblMatrix mWorld;
        mWorld = mBase * mReflection;
        mReflection = mWorld;
        mModel->Render(ucLod, fAlpha, &mReflection, 0, color, (uiFlags & ~0x10000) | 0x10000100, 0);
    }
}

bool EntityItem::CollisionCallback(const CollisionResult* pResult, CollisionObject* pOther,
                                   Restrictor* pRestrictor)
{
    if (mStationary)
    {
        return false;
    }

    if (pOther->GetCollisionType() == COLL_LEAFPATCH)
    {
        mClass->mCollisionFoliageSound.Play((const PblVector3*)mMatrix.m[3], 0, false, true);
    }

    if (pOther->GetCollisionType() != COLL_SOFT && pOther->GetCollisionType() != COLL_RIGID)
    {
        const PblVector3& vNormal = pResult->mSeparationNormal;
        float fDot = DotProduct(vNormal, mVelocity);
        if (fDot < 0.0f)
        {
            if (pOther->GetCollisionType() == COLL_WATER)
            {
                mClass->mCollisionWaterSound.Play((const PblVector3*)mMatrix.m[3], 0, false, true);
            }
            else
            {
                mClass->mCollisionSound.Play((const PblVector3*)mMatrix.m[3], 0, false, true);
            }
            if (fDot > -1.0f)
            {
                mMatrix = NormalMatrix(mMatrix.GetZAxis(), vNormal,
                                     mMatrix.GetTranslation());
                mVelocity = gVectorZero;
                mStationary = true;
                CollisionManager::DeactivateItem(this);
            }
            else
            {
                float fRebound = mClass->mRebound;
                float fFriction = mClass->mFriction * fDot;
                mVelocity -= vNormal * fDot;
                float fScale = -(fFriction * (fRebound + 1.0f) / PblMath::Sqrt(mVelocity.x * mVelocity.x + mVelocity.y * mVelocity.y +
                                                           mVelocity.z * mVelocity.z));
                if (!(1.0f > fScale))
                {
                    fScale = 1.0f;
                }
                mVelocity -= mVelocity * fScale;
                float fBounce = fRebound * fDot;
                mVelocity -= vNormal * fBounce;
            }
        }
    }
    return CollisionObject::CollisionCallback(pResult, pOther, pRestrictor);
}

void EntityItem::ActivatePhysics()
{
    ActivateThread(-1, PER_TURN);
}

void EntityItem::SetPosition(const PblVector3& vPosition)
{
    EntityGeometry::SetPosition(vPosition);
    if (m_pLight)
    {
        m_pLight->FLEffectObject::SetPosition(GetPosition());
    }
}

float EntityItem::GetMaxSpeed() const
{
    return 0.0f;
}

float EntityItem::GetMaxStrafe() const
{
    return 0.0f;
}

bool EntityItem::IsSuitableEnemy() const
{
    return false;
}

void EntityItem::DeactivatePhysics()
{
    DeactivateThread();
}

void EntityItem::SetMatrix(const PblMatrix& matrix)
{
    EntityGeometry::SetMatrix(matrix);
    if (m_pLight)
    {
        m_pLight->FLEffectObject::SetPosition(GetPosition());
    }
}
