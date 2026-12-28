#pragma once

#include "PebbleFL/Common/PblHashTable.h"

#include <stddef.h>

#include "Weapon.h"
#include "PebbleFL/Common/PblHashTable.h"

class WeaponCatapultClass : public WeaponClass
{
public:
    WeaponCatapultClass(unsigned int uHash);

    WeaponCatapultClass(WeaponCatapultClass* pBase, unsigned int uHash);

    virtual ~WeaponCatapultClass();

    static PblHash rttiHashWeaponCatapultClass;
    static const char rttiNameWeaponCatapultClass[];

    virtual WeaponClass* Derive(unsigned int uHash);
    virtual Weapon* Build(const WeaponDesc& desc);
    virtual bool IsRtti(unsigned int uRtti) const;
    virtual unsigned int GetDerivedRtti() const;
    virtual const char* GetDerivedRttiName() const;
    virtual void SetProperty(unsigned int uProperty, const char* pszValue);

    const RedModel* mOrdnanceModel;
    unsigned int mArmHash;
    float mCockedAngle;
};

#include "WeaponCannonInstance.h"

class EntityBuildingArmed;

class WeaponCatapult : public Weapon
{
public:
    WeaponCatapult(const WeaponCatapultClass* pClass, const WeaponDesc& desc);
    virtual ~WeaponCatapult();

    virtual bool IsRtti(unsigned int uRtti) const;
    virtual unsigned int GetDerivedRtti() const;
    virtual const char* GetDerivedRttiName() const;
    virtual void Render(const PblMatrix& matrix, const RedPose* pPose, const RedColor& color,
                        unsigned int uFlags, bool bArg) const;

protected:
    virtual void EnterFire();
    virtual bool UpdateFire(float fDeltaTime);
    virtual void EnterReload();
    virtual bool UpdateReload(float fDeltaTime);
    virtual void ExitReload();
    virtual bool CheckFire() const;
    virtual bool FireDone() const;

    virtual bool CheckReload() const;

    void SetArmAngle(float fAngle);

    bool Fire();

public:
    static PblHash rttiHashWeaponCatapult;
    static const char rttiNameWeaponCatapult[];

    PblMatrix mArmPoseMatrix;
    const WeaponCatapultClass* mCatapultClass;
    float mLastArmAngle;
    float mNextArmAngle;
    float mArmAccel;
    float mArmSpeed;
    float mCurrArmAngle;
    bool mShowOrdnance;
    EntityBuildingArmed* mCatapultBuilding;
};

inline bool WeaponCatapult::IsRtti(unsigned int uRtti) const
{
    if (rttiHashWeaponCatapult == uRtti)
    {
        return true;
    }
    return Weapon::IsRtti(uRtti);
}

inline unsigned int WeaponCatapult::GetDerivedRtti() const
{
    return rttiHashWeaponCatapult;
}

inline const char* WeaponCatapult::GetDerivedRttiName() const
{
    return rttiNameWeaponCatapult;
}

inline bool WeaponCatapultClass::IsRtti(unsigned int uRtti) const
{
    if (rttiHashWeaponCatapultClass == uRtti)
    {
        return true;
    }
    return WeaponClass::IsRtti(uRtti);
}

inline unsigned int WeaponCatapultClass::GetDerivedRtti() const
{
    return rttiHashWeaponCatapultClass;
}

inline const char* WeaponCatapultClass::GetDerivedRttiName() const
{
    return rttiNameWeaponCatapultClass;
}
