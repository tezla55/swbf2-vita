#include "Entity.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "NetGame.h"
#include "PebbleFL/Common/PblChunk.h"
#include "PebbleFL/Common/PblFile.h"
#include "PebbleFL/Common/PblMath.h"
#include "RedEngineFL/Util/RedLocalizeDB.h"

PblHash Entity::rttiHashEntity("Entity");

const char Entity::rttiNameEntity[] = "Entity";

PblHash EntityEx::rttiHashEntityEx("EntityEx");

const char EntityEx::rttiNameEntityEx[] = "EntityEx";

PblHash EntityClass::rttiHashEntityClass("EntityClass");

const char EntityClass::rttiNameEntityClass[] = "EntityClass";

PblHashTable<EntityEx, 1024> EntityEx::mIdMap;

EntityClass::EntityClass(unsigned int uHash)
    : Factory<Entity, EntityClass, EntityDesc>(uHash)
{
    mLabel = 0;
    mIconTexture = 0;
    mHealthTexture = 0;
    mHUDModelID = 0;
    mRemoveFromMapWhenDead = false;
}

EntityClass::~EntityClass()
{
}

EntityClass::EntityClass(EntityClass* pParent, unsigned int uHash)
    : Factory<Entity, EntityClass, EntityDesc>(pParent, uHash)
{
    mLabel = pParent->mLabel;
    mIconTexture = pParent->mIconTexture;
    mHealthTexture = pParent->mHealthTexture;
    mHUDModelID = pParent->mHUDModelID;
    mMapParams = pParent->mMapParams;
    mRemoveFromMapWhenDead = pParent->mRemoveFromMapWhenDead;
}

void EntityClass::SetProperty(unsigned int uProperty, const char* pszValue)
{
    switch (uProperty)
    {
    case 0x0e8c3fe5:
        sscanf(pszValue, "%f", &mMapParams.mScale);
        break;
    case 0x7f8a4c00:
        sscanf(pszValue, "%f", &mMapParams.mSpeedMin);
        break;
    case 0x9576e6ea:
        sscanf(pszValue, "%f", &mMapParams.mSpeedMax);
        break;
    case 0x95eee380:
        sscanf(pszValue, "%f", &mMapParams.mViewRangeMin);
        mMapParams.mRangeViewCone = mMapParams.mViewRangeMin > mMapParams.mRangeViewCone
                                        ? mMapParams.mViewRangeMin
                                        : mMapParams.mRangeViewCone;
        break;
    case 0xabdb7e6a:
        sscanf(pszValue, "%f", &mMapParams.mViewRangeMax);
        break;
    case 0x9dc38d80:
        mMapParams.mTexture = PblHash(pszValue);
        break;
    case 0x29ef7150:
        sscanf(pszValue, "%f", &mMapParams.mTargetFadeTime);
        break;
    case 0x2382f4bf:
        sscanf(pszValue, "%f", &mMapParams.mRangeOverall);
        break;
    case 0x3f6ae0b3:
        sscanf(pszValue, "%f", &mMapParams.mRangeShooting);
        break;
    case 0x3ac4d4c8:
        sscanf(pszValue, "%f", &mMapParams.mRangeViewCone);
        break;
    case 0xbdd7449e:
    {
        float fAngle;
        sscanf(pszValue, "%f", &fAngle);
        mMapParams.mViewConeCosine = PblMath::Cos(fAngle * 0.5f);
        break;
    }
    case 0x8ddbeb4b:
        mIconTexture = PblHash(pszValue);
        break;
    case 0x0db7468e:
        mHealthTexture = PblHash(pszValue);
        break;
    case 0x8f8faeb3:
        mHUDModelID = PblHash(pszValue);
        break;
    case 0x58071137:
        mRemoveFromMapWhenDead = atoi(pszValue) != 0;
        break;
    }
}

void EntityClass::PostReadSetup()
{
}

void EntityClass::Read(PblFileChunk& chunk)
{
    char acBuffer[256];
    char acType[128];
    EntityClass* pClass = 0;

    while (!chunk.IsDone())
    {
        PblFileChunk child = chunk.ReadNextChild();
        switch (child._iId)
        {
        case CHUNK_ID('T', 'Y', 'P', 'E'):
        {
            memset(acType, 0, sizeof(acType));
            const unsigned int uType = PblHash(child.ReadString(acType, sizeof(acType)));
            if (Find(uType))
            {
                return;
            }

            pClass = pClass->Derive(uType);
            if (pClass)
            {
                _snprintf(acBuffer, 255, "entity.%s", acType);
                acBuffer[255] = 0;
                char* pcUnderscore = strchr(acBuffer, '_');
                if (pcUnderscore)
                {
                    *pcUnderscore = '.';
                }
                pClass->mLabel = (unsigned short*)RedLocalizeDB::Find(PblHash(acBuffer), true);
            }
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

    if (pClass)
    {
        pClass->PostReadSetup();
    }
}

void EntityEx::Store(unsigned int uId, EntityEx* pEntity)
{
    if (!(NetGame::IsEnabled() && NetGame::IsClient()))
    {
        mIdMap.Store(uId, pEntity);
    }
}

void EntityEx::Remove(unsigned int uId)
{
    if (!(NetGame::IsEnabled() && NetGame::IsClient()))
    {
        mIdMap.Remove(uId);
    }
}

EntityEx::EntityEx(unsigned int uId, EntityClass* pEntityClass)
{
    mId = uId;
    mEntityClass = pEntityClass;
    if (mId)
    {
        if (!(NetGame::IsEnabled() && NetGame::IsClient()))
        {
            mIdMap.Store(mId, this);
        }
    }
}

EntityEx::~EntityEx()
{
    if (mId)
    {
        if (!(NetGame::IsEnabled() && NetGame::IsClient()))
        {
            mIdMap.Remove(mId);
        }
    }
}
