#pragma once

#include "PebbleFL/Common/PblHashTable.h"

#include <stddef.h>

#include "EntityGeometry.h"
#include "GameSound.h"
#include "RedEngineFL/Graphics/RedColor.h"

class AttachedEffects;
class EntityCloth;
class GameModel;
class RedModel;
class RedShadowProxy;

class EntityPropClass : public EntityGeometryClass
{
public:

    struct AttachedOdfData
    {
        PblMatrix mMatrix;
        EntityClass* mClass;
        float mDistance;
    };

    EntityPropClass(unsigned int uHash);

    EntityPropClass(EntityPropClass* pBase, unsigned int uHash);

    virtual ~EntityPropClass();
    virtual EntityClass* Derive(unsigned int uHash);
    virtual Entity* Build(const EntityDesc& desc);
    virtual bool IsRtti(unsigned int uRtti) const;
    virtual unsigned int GetDerivedRtti() const;
    virtual const char* GetDerivedRttiName() const;
    virtual void SetProperty(unsigned int uProperty, const char* pszValue);

    static PblHash rttiHashEntityPropClass;
    static const char rttiNameEntityPropClass[];

    bool m_bDynamicLighting;
    RedModel* mDestroyedModel;
    RedModel* mLowResModel;
    AttachedOdfData* mAttachedOdfs;
    int mNumAttachedOdfs;
    RedColor mGeometryColorMin;
    RedColor mGeometryColorMax;
    float mSwingAmount;
    float mSwingSpeed;
    GameSound mAttachedSound;
    GameSound mStartMovementSound;
    GameSound mStopMovementSound;
    PblVector3 mSoundOffset;
    bool mUseHSVFlag : 1;
    bool mReflected : 1;
    bool mAttachedSoundOnlyMoving : 1;
};

void ConvertHSVtoRGB(float* pR, float* pG, float* pB, float fH, float fS, float fV);

class EntityProp : public EntityGeometry
{
public:

    void AddToClient();

    EntityProp(EntityPropClass* pClass, const EntityDesc& desc);

    virtual bool IsRtti(unsigned int uRtti) const;
    virtual unsigned int GetDerivedRtti() const;
    virtual const char* GetDerivedRttiName() const;
    virtual ~EntityProp();
    virtual void SetProperty(unsigned int uProperty, const char* pszValue);
    virtual void Kill();

    virtual void Render(unsigned char ucViewport, float fDist, unsigned int uiFlags);
    virtual const PblMatrix& GetBBoxMatrix() const;
    virtual const PblBox& GetBBox() const;

    virtual void RecalculateAABB();

    void UpdateSound();
    static void UpdateSoundCall(void* pProp) { ((EntityProp*)pProp)->UpdateSound(); }

    static PblHash rttiHashEntityProp;

    static unsigned int GetRtti() { return rttiHashEntityProp; }
    static const char rttiNameEntityProp[];

    EntityCloth* mClothPiece[8];
    PblVector3 mPrevPos;
    RedShadowProxy* mShadowProxy;
    RedColor mGeometryColor;
    GameSoundControllable mAttachedSound;
    EntityPropClass* mClass;
    bool mMoving : 1;
};

inline bool EntityProp::IsRtti(unsigned int uRtti) const
{
    if (rttiHashEntityProp == uRtti)
    {
        return true;
    }
    return reinterpret_cast<const EntityGeometry*>(this)->EntityGeometry::IsRtti(uRtti);
}

inline bool EntityPropClass::IsRtti(unsigned int uRtti) const
{
    if (rttiHashEntityPropClass == uRtti)
    {
        return true;
    }
    return EntityClass::IsRtti(uRtti);
}

inline unsigned int EntityProp::GetDerivedRtti() const
{
    return rttiHashEntityProp;
}

inline const char* EntityProp::GetDerivedRttiName() const
{
    return rttiNameEntityProp;
}

inline unsigned int EntityPropClass::GetDerivedRtti() const
{
    return rttiHashEntityPropClass;
}

inline const char* EntityPropClass::GetDerivedRttiName() const
{
    return rttiNameEntityPropClass;
}
