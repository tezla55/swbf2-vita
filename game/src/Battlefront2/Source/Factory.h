#pragma once

#include "PebbleFL/Common/PblList.h"

class Entity;
class EntityClass;
struct EntityDesc;
class Ordnance;
class OrdnanceClass;
class ExplosionClass;
struct OrdnanceDesc;
class Weapon;
class WeaponClass;
struct WeaponDesc;

template <class TYPE, class CLASS, class DESC>
class Factory
{
public:
    Factory(unsigned int uHash);
    Factory(CLASS* pParent, unsigned int uHash);

    virtual ~Factory()
    {
        if (mNode._pList)
        {
            sList.Remove(&mNode);
        }
    }

    virtual CLASS* Derive(unsigned int uHash) = 0;
    virtual TYPE* Build(const DESC& desc) = 0;

    static CLASS* Find(unsigned int uHash);
    static void Reset();

    static CLASS* FindNetIndex(int iNetIndex);
    unsigned int GetId() const;
    unsigned int GetNetIndex() const { return mNetIndex; }

    typename PblList<Factory<TYPE, CLASS, DESC> >::Node mNode;
    CLASS* mParent;
    unsigned int mId;
protected:
    unsigned int mNetIndex;

public:

    static PblList<Factory<TYPE, CLASS, DESC> > sList;
    static unsigned int sCounter;
};

template <class TYPE, class CLASS, class DESC>
Factory<TYPE, CLASS, DESC>::Factory(unsigned int uHash)
{
    mParent = 0;
    mId = uHash;
    mNetIndex = sCounter++;
    sList.AddLast(&mNode, this);
}

template <class TYPE, class CLASS, class DESC>

PblList<Factory<TYPE, CLASS, DESC> > Factory<TYPE, CLASS, DESC>::sList;

template <class TYPE, class CLASS, class DESC>

unsigned int Factory<TYPE, CLASS, DESC>::sCounter;

template <class TYPE, class CLASS, class DESC>
inline void Factory<TYPE, CLASS, DESC>::Reset()
{
    sCounter = 0;
    sList.Clear();
}

template <class TYPE, class CLASS, class DESC>
Factory<TYPE, CLASS, DESC>::Factory(CLASS* pParent, unsigned int uHash)
{
    mParent = pParent;
    mId = uHash;
    mNetIndex = sCounter++;
    sList.AddLast(&mNode, this);
}

template <class TYPE, class CLASS, class DESC>
inline CLASS* Factory<TYPE, CLASS, DESC>::Find(unsigned int uHash)
{
    for (typename PblList<Factory<TYPE, CLASS, DESC> >::Itor it(sList.GetFirst()); it; ++it)
    {
        if (it->mId == uHash)
        {
            return (CLASS*)(&*it);
        }
    }
    return 0;
}

template Factory<Entity, EntityClass, EntityDesc>::Factory(unsigned int);

template Factory<Entity, EntityClass, EntityDesc>::Factory(EntityClass*, unsigned int);

template Factory<Ordnance, OrdnanceClass, OrdnanceDesc>::Factory(unsigned int);

template Factory<Weapon, WeaponClass, WeaponDesc>::Factory(unsigned int);

template Factory<Weapon, WeaponClass, WeaponDesc>::Factory(WeaponClass*, unsigned int);

template Factory<Ordnance, ExplosionClass, OrdnanceDesc>::Factory(unsigned int);
