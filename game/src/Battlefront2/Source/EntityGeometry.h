#pragma once

#include "PebbleFL/Common/PblHashTable.h"

#include <stddef.h>

#include "CollisionModel.h"
#include "CollisionObject.h"
#include "Entity.h"
#include "FoleyFX.h"
#include "GameModel.h"
#include "PebbleFL/Common/PblMatrix.h"
#include "PebbleFL/Common/PblVector.h"
#include "RedEngineFL/Util/RedSceneObject.h"

class AttachedEffects;
class AttachedEffectsClass;
class CollisionBodyPrimitive;
class GameModel;
class GameObject;
class RedLodData;
class RedPose;

class ChunkDescriptor
{
public:

    void Init();

    PblMatrix mMatrix;
    PblVector3 mVelocity;
    GameModel* mModel;
    CollisionBodyPrimitive* mPrimitive;
    unsigned char mMaxTerrainCollisions;
    unsigned int mTerrainImpactEffect;

    int mPhysicsType;
    PblVector3 mOmega;
    PblVector3 mGravity;
    CollisionModel* mFullCollisionModel;
    float mCoefficientOfRestitution;
    float mCoefficientOfFriction;
    float mSimpleFrictionConstant;
    float mMinDeathCollisionSpeed;
    bool mForceZeroYAxisVelocity;
    float mMaxStaticLifetime;
    unsigned int mTrailEffect[3];
    unsigned int mSmokeEffect[3];
    unsigned int mTrailAttachPoints[3];
    unsigned int mSmokeAttachPoints[3];
    bool mNoBuildingCollisions;
    bool mKeepSoldierCollisions;
    float mLinearDamping;
    float mAngularDamping;
};

class EntityGeometryClass : public EntityClass,
                            public FoleyFXCollideeClass,
                            public FoleyFXColliderClass
{
public:
    static const int kMaxChunks = 10;

    struct HitLocationData
    {
        int mBodyId;
        float mDamageMultiplier;
    };

    EntityGeometryClass(unsigned int uHash);

    EntityGeometryClass(EntityGeometryClass* pBase, unsigned int uHash);
    virtual ~EntityGeometryClass();

    virtual void SetProperty(unsigned int uProperty, const char* pszValue);
    virtual const GameModel* GetModel();

    int GetNumChunks();

    virtual bool IsRtti(unsigned int uRtti) const;

    virtual unsigned int GetDerivedRtti() const;
    virtual const char* GetDerivedRttiName() const;

    virtual void PostReadSetup();

    float GetPriorityMod() { return _fPriorityMod; }
    const PblVector3& GetTargetPointOffset() const { return mTargetPointOffset; }

protected:

    bool AddBuildingCollision(const char* pszValue);
    bool AddVehicleCollision(const char* pszValue);
    bool AddTerrainCollision(const char* pszValue);
    bool AddOrdnanceCollision(const char* pszValue);
    bool AddSoldierCollision(const char* pszValue);
    bool AddTargetableCollision(const char* pszValue);

public:

    static PblHash rttiHashEntityGeometryClass;
    static const char rttiNameEntityGeometryClass[];

    ChunkDescriptor* mChunkDescriptors[kMaxChunks];
    CollisionModel* mFullChunkCollisions[kMaxChunks];
    float mInitialChunkSpeed[kMaxChunks];
    float mChunkVelocityFactor[kMaxChunks];
    float mChunkUpFactor[kMaxChunks];
    bool m_bDynamicLighting;
    float mMaxShadowLength;
    float _fPriorityMod;
    unsigned int mChunkAttachPoints[kMaxChunks];
    GameModel* mModel;
    int mLODClass;
    CollisionModel mCollisionModel;
    float mPotentialCollisionRadius;
    HitLocationData* mHitLocations;
    int mNumHitLocations;
    AttachedEffectsClass* m_pAttachedEffectsClass;
    PblVector3 mTargetPointOffset;
};

class EntityGeometry : public EntityEx, public CollisionObject, public RedSceneObject
{
public:
    EntityGeometry(EntityGeometryClass* pClass, const EntityDesc& desc, CollisionObjectType eType,
                   const RedLodData* pLodData);

    virtual bool IsRtti(unsigned int uRtti) const;
    virtual unsigned int GetDerivedRtti() const;
    virtual const char* GetDerivedRttiName() const;
    virtual ~EntityGeometry();
    virtual void SetProperty(unsigned int uProperty, const char* pszValue);

    virtual Entity* GetEntity() { return this; }

    virtual const Entity* GetEntity() const { return this; }

    virtual GameObject* GetGameObject() { return 0; }

    virtual const GameObject* GetGameObject() const { return 0; }

    virtual const CollisionObject* GetCollisionObject() const { return this; }

    virtual CollisionObject* GetCollisionObject() { return this; }

    virtual const GameModel* GetModel() const { return mModel; }

    virtual void SetModel(const GameModel* pModel)
    {
        mModel = const_cast<GameModel*>(pModel);
        _pLodData = &mModel->_mLodData;
    }
    virtual void SetupPose(RedPose& pose) const;
    virtual const PblVector3& GetVelocity() const;

    virtual void SetVelocity(const PblVector3&) {}
    virtual int GetTargetBodyID(const PblVector3& vPos, const PblVector3& vDir) const;
    virtual PblVector3 GetTargetPoint(const PblVector3& vPos, const PblVector3& vDir, int iBodyId) const;
    virtual PblVector3 GetTargetPointMissVector() const;

    virtual const PblVector3& GetPosition() const { return mMatrix.GetTranslation(); }

    virtual void SetPosition(const PblVector3& vPos);

    virtual void SetMatrix(const PblMatrix& matrix);
    virtual float GetSmallestCollisionDim() const;

    virtual const PblMatrix& GetMatrix() const { return mMatrix; }

    virtual const RedPose* GetPose() const { return 0; }

    void BuildEffects();

    bool SetupShadow(const GameObject* pObject, const GameModel* pModel, unsigned char ucLod,
                     unsigned int& uFlags, unsigned int uShadowTexture);

    void SetupLightingState(unsigned int& uFlags);

    void CreateChunkCluster(float fScale);

    PblMatrix mMatrix;
    GameModel* mModel;
    float mSmallestCollisionDim;
    AttachedEffects* m_pAttachedEffects;

    static PblHash rttiHashEntityGeometry;

    static unsigned int GetRtti() { return rttiHashEntityGeometry; }
    static const char rttiNameEntityGeometry[];
};

inline bool EntityGeometry::IsRtti(unsigned int uRtti) const
{
    if (rttiHashEntityGeometry == uRtti)
    {
        return true;
    }
    return EntityEx::IsRtti(uRtti);
}

inline bool EntityGeometryClass::IsRtti(unsigned int uRtti) const
{
    if (rttiHashEntityGeometryClass == uRtti)
    {
        return true;
    }
    return EntityClass::IsRtti(uRtti);
}

inline unsigned int EntityGeometry::GetDerivedRtti() const
{
    return rttiHashEntityGeometry;
}

inline const char* EntityGeometry::GetDerivedRttiName() const
{
    return rttiNameEntityGeometry;
}

inline unsigned int EntityGeometryClass::GetDerivedRtti() const
{
    return rttiHashEntityGeometryClass;
}

inline const char* EntityGeometryClass::GetDerivedRttiName() const
{
    return rttiNameEntityGeometryClass;
}
