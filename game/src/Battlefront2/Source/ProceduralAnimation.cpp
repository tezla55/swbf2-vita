#include <new>
#include <d3dx9math.h>
#include <string.h>
#include "PebbleFL/Common/PblVector.h"
#include "PebbleFL/Common/PblHermite.h"

#include "ProceduralAnimation.h"
#include "CollisionManager.h"
#include "CollisionObject.h"
#include "GameObject.h"
#include "NetGame.h"
#include "NetPacket.h"
#include "TreeGrid.h"
#include "PebbleFL/Common/PblChunk.h"
#include "PebbleFL/Common/PblFile.h"

bool* PAAnimationGroup::EnterClient()
{
    return mActive = &mClientActive;
}

bool* PAAnimationGroup::LeaveClient()
{
    return mActive = &mHostActive;
}

void PAAnimationGroup::ClientGeometryCreated(CollisionObject* pHost, CollisionObject* pClient)
{
    if (!pHost || !pClient)
    {
        return;
    }
    for (int i = 0; i < 255; ++i)
    {
        if (sPAAnims[i].mHostGeometry == pHost)
        {
            sPAAnims[i].mClientGeometry = pClient;
        }
    }
    for (int h = 0; h < mNumHierarchies; ++h)
    {
        if (mHierarchies[h]->mRoot.mHostGeometry == pHost)
        {
            mHierarchies[h]->mRoot.mClientGeometry = pClient;
        }
        for (int n = 0; n < mHierarchies[h]->mNumObjs; ++n)
        {
            if (mHierarchies[h]->mObjs[n].mHostGeometry == pHost)
            {
                mHierarchies[h]->mObjs[n].mClientGeometry = pClient;
            }
        }
    }
}

extern PblVector3 gVectorZero;
extern bool netIsLocalTurn;
extern bool netFrameLock;

void PAManagerInterpolator::Destroy()
{
    if (!netFrameLock)
    {
        DeactivateThread();
    }
}

bool PAManagerInterpolator::Update(float)
{
    mIsFrameUpdate = true;
    if (mNextTotalTurnTime > 0.0f)
    {
        float fRemaining = mTotalTurnTime - mTotalFrameTime - mNextTotalTurnTime;
        mTotalTurnTime = mNextTotalTurnTime;
        mNextTotalTurnTime = 0.0f;
        mTotalFrameTime = 0.0f;
        PAManager::sInstance->Update(fRemaining);
    }
    float fTurnRatio = NetGame::GetTurnRatio();
    PAManager::sInstance->Update(mTotalTurnTime * fTurnRatio - mTotalFrameTime);
    mIsFrameUpdate = false;
    mTotalFrameTime = mTotalTurnTime * fTurnRatio;
    return true;
}

void PAManager::CreateClient()
{
    pamanagerInterpolator.Create();
    if (NetGame::IsOneWorld())
    {
        sInstance->DeactivateThread();
        sInstance->ActivateThread(-99, PER_TURN);
    }
    else
    {
        sClientInstance = new PAManager;
    }
}

void PAManager::DestroyClient()
{
    if (NetGame::IsOneWorld())
    {
        pamanagerInterpolator.Destroy();
    }
    delete sClientInstance;
    sClientInstance = NULL;
}

void PAManager::EnterClient()
{
    if (NetGame::IsOneWorld())
    {
        return;
    }
    sInstance = sClientInstance;
    for (PblHashTable<PAAnimationGroup, 32>::Itor it = PAAnimationGroup::_HashTable.Begin();
         it != PAAnimationGroup::_HashTable.End(); ++it)
    {
        (*it).EnterClient();
    }
    for (int i = 0; i < 255; ++i)
    {
        sPAAnims[i].mTimer = &sPAAnims[i].mClientTimer;
        sPAAnims[i].mGeometry = &sPAAnims[i].mClientGeometry;
    }
    for (int i = 0; i < PAAnimationGroup::mNumHierarchies; ++i)
    {
        PAHierarchy& hierarchy = *PAAnimationGroup::mHierarchies[i];
        hierarchy.mRoot.mGeometry = &hierarchy.mRoot.mClientGeometry;
        for (int j = 0; j < hierarchy.mNumObjs; ++j)
        {
            hierarchy.mObjs[j].mGeometry = &hierarchy.mObjs[j].mClientGeometry;
        }
    }
}

void PAManager::LeaveClient()
{
    if (NetGame::IsOneWorld())
    {
        return;
    }
    sInstance = sHostInstance;
    for (PblHashTable<PAAnimationGroup, 32>::Itor it = PAAnimationGroup::_HashTable.Begin();
         it != PAAnimationGroup::_HashTable.End(); ++it)
    {
        (*it).LeaveClient();
    }
    for (int i = 0; i < 255; ++i)
    {
        sPAAnims[i].mTimer = &sPAAnims[i].mHostTimer;
        sPAAnims[i].mGeometry = &sPAAnims[i].mHostGeometry;
    }
    for (int i = 0; i < PAAnimationGroup::mNumHierarchies; ++i)
    {
        PAHierarchy& hierarchy = *PAAnimationGroup::mHierarchies[i];
        hierarchy.mRoot.mGeometry = &hierarchy.mRoot.mHostGeometry;
        for (int j = 0; j < hierarchy.mNumObjs; ++j)
        {
            hierarchy.mObjs[j].mGeometry = &hierarchy.mObjs[j].mHostGeometry;
        }
    }
}
void ReadMatrix(NetPktGroup& group, PblMatrix& matrix);
void WriteMatrix(NetPktGroup& group, const PblMatrix& matrix);

PAHierarchy::PAHierarchy()
{
    mRoot.mObjHash = 0;
    mRoot.mHostGeometry = 0;
    mRoot.mGeometry = &mRoot.mHostGeometry;
    mRoot.mClientGeometry = 0;
    memcpy(&mRoot.mLocalMatrix, &gMatrixIdentity, sizeof(mRoot.mLocalMatrix));
}

void __cdecl PAAnimationGroup::ReadHierarchy(PblFileChunk& chunk)
{
    while (!chunk.IsDone())
    {
        PblFileChunk child = chunk.ReadNextChild();
        if (child._iId != CHUNK_ID('I', 'N', 'F', 'O'))
        {
            continue;
        }
        const int iNodeCount = (signed char)child._pFile->Read8();
        if (iNodeCount < 2 || PAAnimationGroup::mNumHierarchies == 32)
        {
            continue;
        }

        PAHierarchy* pHierarchy = new PAHierarchy;
        const int iNumObjs = iNodeCount - 1;
        pHierarchy->mNumObjs = iNumObjs;
        PAAnimationGroup::mHierarchies[PAAnimationGroup::mNumHierarchies++] = pHierarchy;
        PAHierarchyNode* pAlloc = new PAHierarchyNode[iNumObjs];
        PAHierarchyNode* pNodes;
        if (pAlloc)
        {
            PAHierarchyNode* pNode = pAlloc;
            for (int n = iNumObjs - 1; n >= 0; --n)
            {
                pNode->mObjHash = 0;
                pNode->mHostGeometry = 0;
                pNode->mClientGeometry = 0;
                pNode->mGeometry = &pNode->mHostGeometry;
                memcpy(&pNode->mLocalMatrix, &gMatrixIdentity, sizeof(pNode->mLocalMatrix));
                ++pNode;
            }
            pNodes = pAlloc;
        }
        else
        {
            pNodes = 0;
        }
        pHierarchy->mObjs = pNodes;
        char acName[128];
        pHierarchy->mRoot.mObjHash = PblHash(child.ReadString(acName, sizeof(acName)));
        for (int i = 0; i < pHierarchy->mNumObjs; ++i)
        {
            pHierarchy->mObjs[i].mObjHash = PblHash(child.ReadString(acName, sizeof(acName)));
        }
    }
}

unsigned char sNextAvailableKey;

unsigned char sNextAvailableAnim;

PABaseKey sPAKeys[255];

PAAnimationData sPAAnims[255];

PblHashTable<PAAnimation, 32> PAAnimation::_HashTable;

PblHashTable<PAAnimationGroup, 32> PAAnimationGroup::_HashTable;

int PAAnimationGroup::mNumHierarchies;

PAHierarchy* PAAnimationGroup::mHierarchies[32];

PAManager* PAManager::sHostInstance;

PAManager* PAManager::sClientInstance;

PAManager* PAManager::sInstance;

PAManagerInterpolator pamanagerInterpolator;

PAAnimation::PAAnimation()
{
    mNumRotKeys = 0;
    mStartRotKey = 0;
    mLoop = false;
    mLocalTranslation = false;
    mTotalTime = 0.0f;
    mNumPosKeys = 0;
    mStartPosKey = 0;
}

PAAnimation::~PAAnimation()
{
}

void PAAnimation::Read(PblFileChunk& chunk)
{
    PAAnimation* pAnim = NULL;
    while (!chunk.IsDone())
    {
        PblFileChunk child = chunk.ReadNextChild();
        unsigned int uiId = child._iId;
        if (uiId == CHUNK_ID('P', 'O', 'S', 'K') || uiId == CHUNK_ID('R', 'O', 'T', 'K'))
        {
            if (!pAnim)
            {
                return;
            }
            PABaseKey key;
            key.mTime = child._pFile->ReadFloat();
            key.mVal.x = child._pFile->ReadFloat();
            key.mVal.y = child._pFile->ReadFloat();
            key.mVal.z = child._pFile->ReadFloat();
            switch (child._pFile->Read8())
            {
            case 1:
                key.mTransition = PA_LINEAR;
                break;
            case 2:
                key.mTransition = PA_SPLINE;
                break;
            default:
                key.mTransition = PA_POP;
                break;
            }
            key.mSlope0.x = child._pFile->ReadFloat();
            key.mSlope0.y = child._pFile->ReadFloat();
            key.mSlope0.z = child._pFile->ReadFloat();
            key.mSlope1.x = child._pFile->ReadFloat();
            key.mSlope1.y = child._pFile->ReadFloat();
            key.mSlope1.z = child._pFile->ReadFloat();
            if (uiId == CHUNK_ID('R', 'O', 'T', 'K'))
            {
                pAnim->AddRotationKey(key);
            }
            else
            {
                pAnim->AddPositionKey(key);
            }
        }
        else if (uiId == CHUNK_ID('I', 'N', 'F', 'O'))
        {
            char acName[128];
            char* pcName = child.ReadString(acName, 128);
            float fTotalTime = child._pFile->ReadFloat();
            bool bLoop = child._pFile->Read8() != 0;
            bool bLocalTranslation = child._pFile->Read8() != 0;
            pAnim = new PAAnimation;
            if (!pAnim)
            {
                return;
            }
            pAnim->SetAnimationInfo(bLoop, bLocalTranslation, fTotalTime);
            unsigned int uiHash = PblHash(pcName);
            if (!_HashTable.Find(uiHash))
            {
                _HashTable.Store(uiHash, pAnim);
            }
        }
    }
}

void PAAnimation::SetAnimationInfo(bool bLoop, bool bLocalTranslation, float fTotalTime)
{
    mLoop = bLoop;
    mLocalTranslation = bLocalTranslation;
    mTotalTime = fTotalTime;
}

bool PAAnimation::AddPositionKey(const PABaseKey& key)
{
    if (sNextAvailableKey >= 255)
    {
        return false;
    }
    if (!mNumPosKeys)
    {
        mStartPosKey = sNextAvailableKey;
    }
    ++mNumPosKeys;
    sPAKeys[sNextAvailableKey++] = key;
    return true;
}

bool PAAnimation::AddRotationKey(const PABaseKey& key)
{
    if (sNextAvailableKey >= 255)
    {
        return false;
    }
    if (!mNumRotKeys)
    {
        mStartRotKey = sNextAvailableKey;
    }
    ++mNumRotKeys;
    sPAKeys[sNextAvailableKey++] = key;
    return true;
}

bool PAAnimation::GetKeys(float fTime, PABaseKey& key0, PABaseKey& key1, bool bRotation, unsigned char,
                          unsigned char* pKeyIndex) const
{
    unsigned char ucNumKeys;
    unsigned char ucStartKey;
    if (bRotation)
    {
        ucNumKeys = mNumRotKeys;
        ucStartKey = mStartRotKey;
    }
    else
    {
        ucNumKeys = mNumPosKeys;
        ucStartKey = mStartPosKey;
    }
    if (!ucNumKeys)
    {
        return false;
    }

    if (mLoop)
    {
        while (fTime > mTotalTime)
        {
            fTime -= mTotalTime;
        }
    }
    else if (fTime > mTotalTime)
    {
        if (pKeyIndex)
        {
            *pKeyIndex = ucNumKeys - 1;
        }
        key1 = sPAKeys[ucStartKey + ucNumKeys - 1];
        key0 = key1;
        return true;
    }

    for (unsigned char i = 0; i < ucNumKeys; ++i)
    {
        if (fTime >= sPAKeys[ucStartKey + i].mTime)
        {
            if (i == ucNumKeys - 1)
            {
                if (pKeyIndex)
                {
                    *pKeyIndex = i;
                }
                key0 = sPAKeys[ucStartKey + i];
                if (mLoop)
                {
                    key1 = sPAKeys[ucStartKey];
                }
                else
                {
                    key1 = key0;
                }
                return true;
            }
            if (sPAKeys[ucStartKey + i + 1].mTime > fTime)
            {
                if (pKeyIndex)
                {
                    *pKeyIndex = i;
                }
                key0 = sPAKeys[ucStartKey + i];
                key1 = sPAKeys[ucStartKey + i + 1];
                return true;
            }
        }
    }
    return false;
}

void PAAnimation::InterpolateKeys(PABaseKey key0, PABaseKey key1, float fTime, PABaseKey& result) const
{
    float fElapsed = fTime - key0.mTime;
    float fSpan = 1.0f;
    if (key1.mTime > key0.mTime)
    {
        fSpan = key1.mTime - key0.mTime;
    }
    else if (mTotalTime > key0.mTime)
    {
        fSpan = mTotalTime - key0.mTime;
    }

    switch (key0.mTransition)
    {
    case PA_POP:
        result = key0;
        break;
    case PA_LINEAR:
    {
        float fT = fElapsed / fSpan;
        result.mVal = key0.mVal * (1.0f - fT) + key1.mVal * fT;
        break;
    }
    case PA_SPLINE:
    {
        PblHermiteVector3 spline(key0.mVal, key1.mVal, key0.mSlope0, key0.mSlope1, fSpan);
        result.mVal = spline.getValue(fElapsed);
        break;
    }
    }
}

void PAAnimation::CalculateNextMatrix(float fDeltaTime, float& fTime, const PblMatrix& start,
                                      PblMatrix& result) const
{
    if (!mLoop && fDeltaTime < 0.0f && fTime >= mTotalTime && pamanagerInterpolator.mIsFrameUpdate)
    {
        return;
    }

    if (!mLocalTranslation)
    {
        fTime += fDeltaTime;
        if (mLoop)
        {
            while (fTime > mTotalTime)
            {
                fTime -= mTotalTime;
            }
        }
        else if (fTime > mTotalTime)
        {
            fTime = mTotalTime;
        }

        result = start;
        PABaseKey nextRotKey;
        PABaseKey lastRotKey;
        if (GetKeys(fTime, lastRotKey, nextRotKey, true, 0, NULL))
        {
            PABaseKey interpRot;
            InterpolateKeys(lastRotKey, nextRotKey, fTime, interpRot);
            PblMatrix rotM = gMatrixIdentity;
            rotM.RotateX(interpRot.mVal.x);
            rotM.RotateY(interpRot.mVal.y);
            rotM.RotateZ(interpRot.mVal.z);
            result = rotM * result;
        }

        PABaseKey nextPosKey;
        PABaseKey lastPosKey;
        if (GetKeys(fTime, lastPosKey, nextPosKey, false, 0, NULL))
        {
            PABaseKey interpPos;
            InterpolateKeys(lastPosKey, nextPosKey, fTime, interpPos);
            PblVector3 tmpPos = start.GetTranslation();
            tmpPos += interpPos.mVal.x * start.GetXAxis();
            tmpPos += interpPos.mVal.y * start.GetYAxis();
            tmpPos += interpPos.mVal.z * start.GetZAxis();
            result.SetTranslation(tmpPos);
        }
        return;
    }

    if (mLoop)
    {
        while (fTime > mTotalTime)
        {
            fTime -= mTotalTime;
        }
    }
    else if (fTime > mTotalTime)
    {
        fTime = mTotalTime;
    }

    PABaseKey nextPosKey;
    PABaseKey lastPosKey;
    unsigned char posKey0;
    PblVector3 prevPos;
    if (GetKeys(fTime, lastPosKey, nextPosKey, false, 0, &posKey0))
    {
        PABaseKey interpPos;
        InterpolateKeys(lastPosKey, nextPosKey, fTime, interpPos);
        prevPos = interpPos.mVal;
    }

    static const float stepSize = 0.0166667f;
    float nextTime = fTime;
    float finalTime = fTime + fDeltaTime;
    do
    {
        if (nextTime <= mTotalTime && nextTime + stepSize > mTotalTime)
        {
            result.SetTranslation(start.GetTranslation());
            prevPos.x = 0.0f;
            prevPos.y = 0.0f;
            prevPos.z = 0.0f;
        }

        nextTime += stepSize;
        float fT = nextTime;
        if (fT > finalTime)
        {
            fT = finalTime;
        }
        if (mLoop)
        {
            while (fT > mTotalTime)
            {
                fT -= mTotalTime;
            }
        }

        PABaseKey nextRotKey;
        PABaseKey lastRotKey;
        unsigned char rotKey0;
        if (GetKeys(fT, lastRotKey, nextRotKey, true, 0, &rotKey0))
        {
            PblMatrix relM = gMatrixIdentity;
            PABaseKey interpRot;
            InterpolateKeys(lastRotKey, nextRotKey, fT, interpRot);
            relM.RotateX(interpRot.mVal.x);
            relM.RotateY(interpRot.mVal.y);
            relM.RotateZ(interpRot.mVal.z);
            PblVector3 tmpPos = result.GetTranslation();
            result = relM * start;
            result.SetTranslation(tmpPos);
        }

        PblVector3 dPos = gVectorZero;
        if (GetKeys(fT, lastPosKey, nextPosKey, false, 0, &posKey0))
        {
            PABaseKey interpPos;
            InterpolateKeys(lastPosKey, nextPosKey, fT, interpPos);
            dPos = interpPos.mVal - prevPos;
            prevPos = interpPos.mVal;
        }

        PblVector3 tmpPos = result.GetTranslation();
        tmpPos += dPos.x * result.GetXAxis();
        tmpPos += dPos.y * result.GetYAxis();
        tmpPos += dPos.z * result.GetZAxis();
        result.SetTranslation(tmpPos);
    } while (nextTime < finalTime);
    fTime = finalTime;
}

void PAAnimation::Update(float fDeltaTime, float& fTime, CollisionObject* pObject, const PblMatrix& start) const
{
    if (pObject->CanProcedurallyAnimate())
    {
        PblMatrix matrix = pObject->GetMatrix();
        CalculateNextMatrix(fDeltaTime, fTime, start, matrix);
        pObject->SetMatrix(matrix);
    }
    PAAnimationGroup::UpdateTreeGrid(pObject);
}

PAAnimationGroup::PAAnimationGroup()
    : mActive(&mHostActive), mHostActive(false), mClientActive(false), mEndTime(-1.0f), mStartAnim(0),
      mNumAnims(0), mStopWhenControlled(false), mDisableHierarchies(false)
{
}

PAAnimationGroup::~PAAnimationGroup()
{
}

bool PAAnimationGroup::AddAnimation(unsigned int uiAnimHash, unsigned int uiObjHash)
{
    const unsigned char ucAnim = sNextAvailableAnim;
    if (ucAnim >= 255)
    {
        return false;
    }
    if (!mNumAnims)
    {
        mStartAnim = ucAnim;
    }
    ++mNumAnims;
    sPAAnims[ucAnim].mAnimHash = uiAnimHash;
    sPAAnims[ucAnim].mObjHash = uiObjHash;
    sPAAnims[ucAnim].mTimer = &sPAAnims[ucAnim].mHostTimer;
    *sPAAnims[ucAnim].mTimer = 0.0f;
    sPAAnims[ucAnim].mClientTimer = 0.0f;
    sPAAnims[ucAnim].mInitialMatrix = gMatrixIdentity;
    sPAAnims[ucAnim].mGeometry = &sPAAnims[ucAnim].mHostGeometry;
    *sPAAnims[ucAnim].mGeometry = NULL;
    sPAAnims[ucAnim].mClientGeometry = NULL;
    sNextAvailableAnim = ucAnim + 1;
    return true;
}

void PAAnimationGroup::Play()
{
    *mActive = true;
}

void PAAnimationGroup::Pause()
{
    *mActive = false;
}

void PAAnimationGroup::SetCurrentTime(float fTime)
{
    for (int i = mStartAnim; i < mStartAnim + mNumAnims; ++i)
    {
        *sPAAnims[i].mTimer = fTime;
    }
}

void PAAnimationGroup::SetEndTime(float fTime)
{
    mEndTime = fTime;
}

void PAAnimationGroup::UpdateStartPositions()
{
    for (int i = mStartAnim; i < mStartAnim + mNumAnims; ++i)
    {
        if (*sPAAnims[i].mGeometry)
        {
            sPAAnims[i].mInitialMatrix = (*sPAAnims[i].mGeometry)->GetMatrix();
        }
    }
}

void PAAnimationGroup::Read(PblFileChunk& chunk)
{
    PAAnimationGroup* pGroup = NULL;
    while (!chunk.IsDone())
    {
        PblFileChunk child = chunk.ReadNextChild();
        char acName[128];
        switch (child._iId)
        {
        case CHUNK_ID('N', 'O', 'H', 'I'):
            pGroup->mDisableHierarchies = true;
            break;
        case CHUNK_ID('A', 'N', 'I', 'M'):
        {
            if (!pGroup)
            {
                return;
            }
            unsigned int uiAnimHash = PblHash(child.ReadString(acName, 128));
            unsigned int uiObjHash = PblHash(child.ReadString(acName, 128));
            pGroup->AddAnimation(uiAnimHash, uiObjHash);
            break;
        }
        case CHUNK_ID('I', 'N', 'F', 'O'):
        {
            char* pcName = child.ReadString(acName, 128);
            pGroup = new PAAnimationGroup;
            if (!pGroup)
            {
                return;
            }
            if (!_HashTable.Find(PblHash(pcName)))
            {
                _HashTable.Store(PblHash(pcName), pGroup);
            }
            *pGroup->mActive = child._pFile->Read8() != 0;
            pGroup->mStopWhenControlled = child._pFile->Read8() != 0;
            break;
        }
        }
    }
}

void PAAnimationGroup::GeometryCreated(unsigned int uObjHash, CollisionObject* pObject,
                                       const PblMatrix& matrix)
{
    if (!uObjHash)
    {
        return;
    }

    for (int i = 0; i < 255; ++i)
    {
        if (sPAAnims[i].mObjHash == uObjHash)
        {
            *sPAAnims[i].mGeometry = pObject;
            sPAAnims[i].mInitialMatrix = matrix;
            pObject->mProcedurallyAnimated = true;
        }
    }

    for (int h = 0; h < mNumHierarchies; ++h)
    {
        if (mHierarchies[h]->mRoot.mObjHash == uObjHash)
        {
            *mHierarchies[h]->mRoot.mGeometry = pObject;
            pObject->mProcedurallyAnimated = true;
        }
        for (int n = 0; n < mHierarchies[h]->mNumObjs; ++n)
        {
            if (mHierarchies[h]->mObjs[n].mObjHash == uObjHash)
            {
                *mHierarchies[h]->mObjs[n].mGeometry = pObject;
                pObject->mProcedurallyAnimated = true;
            }
            CollisionObject* pRoot = *mHierarchies[h]->mRoot.mGeometry;
            if (pRoot && *mHierarchies[h]->mObjs[n].mGeometry)
            {
                PblMatrix inverse = pRoot->GetMatrix().GetInverseFast();
                mHierarchies[h]->mObjs[n].mLocalMatrix =
                    (*mHierarchies[h]->mObjs[n].mGeometry)->GetMatrix() * inverse;
            }
        }
    }
}

void PAAnimationGroup::GeometryDeleted(CollisionObject* pObject)
{
    for (int i = 0; i < 255; ++i)
    {
        if (*sPAAnims[i].mGeometry == pObject)
        {
            *sPAAnims[i].mGeometry = 0;
        }
    }

    for (int h = 0; h < mNumHierarchies; ++h)
    {
        PAHierarchy* pHierarchy = mHierarchies[h];
        if (*pHierarchy->mRoot.mGeometry == pObject)
        {
            *pHierarchy->mRoot.mGeometry = 0;
        }
        for (int n = 0; n < pHierarchy->mNumObjs; ++n)
        {
            if (*pHierarchy->mObjs[n].mGeometry == pObject)
            {
                *pHierarchy->mObjs[n].mGeometry = 0;
            }
        }
    }
}

void PAAnimationGroup::UpdateTreeGrid(CollisionObject* pObject)
{
    if (pObject && CollisionManager::sInstance && CollisionManager::sInstance->mTreeGrid &&
        pObject->IsInCollisionList())
    {
        const float f2dRadius = pObject->m2dRadius;
        CollisionManager::sInstance->mTreeGrid->Update(pObject, pObject->GetCollisionCenter(),
                                                       pObject->GetCollisionRadius() * 2.0f,
                                                       f2dRadius * 2.0f);
    }
}

void PAAnimationGroup::UpdateAnimations(float fDeltaTime)
{
    if (!*mActive || !mNumAnims)
    {
        return;
    }

    for (int i = mStartAnim; i < mStartAnim + mNumAnims; ++i)
    {
        PAAnimation* pAnim = PAAnimation::_HashTable.Find(sPAAnims[i].mAnimHash);
        if (!pAnim || !*sPAAnims[i].mGeometry)
        {
            continue;
        }

        if (mStopWhenControlled && (*sPAAnims[i].mGeometry)->GetGameObject() &&
            (*sPAAnims[i].mGeometry)->GetGameObject()->GetTeam())
        {
            *sPAAnims[i].mTimer = 0.0f;
            sPAAnims[i].mInitialMatrix = (*sPAAnims[i].mGeometry)->GetMatrix();
        }
        else if (mEndTime > 0.0f)
        {
            if (*sPAAnims[i].mTimer >= mEndTime)
            {
                *mActive = false;
            }
            else if (*sPAAnims[i].mTimer + fDeltaTime > mEndTime)
            {
                pAnim->Update(mEndTime - *sPAAnims[i].mTimer, *sPAAnims[i].mTimer, *sPAAnims[i].mGeometry, sPAAnims[i].mInitialMatrix);
                *mActive = false;
            }
            else
            {
                pAnim->Update(fDeltaTime, *sPAAnims[i].mTimer, *sPAAnims[i].mGeometry, sPAAnims[i].mInitialMatrix);
            }
        }
        else
        {
            pAnim->Update(fDeltaTime, *sPAAnims[i].mTimer, *sPAAnims[i].mGeometry, sPAAnims[i].mInitialMatrix);
        }

        PblMatrix matrix = (*sPAAnims[i].mGeometry)->GetMatrix();
        if (mDisableHierarchies)
        {
            continue;
        }

        for (int h = 0; h < mNumHierarchies; ++h)
        {
            if (mHierarchies[h]->mRoot.mObjHash != sPAAnims[i].mObjHash)
            {
                continue;
            }
            for (int n = 0; n < mHierarchies[h]->mNumObjs; ++n)
            {
                CollisionObject* pObject = *mHierarchies[h]->mObjs[n].mGeometry;
                if (pObject && pObject->CanProcedurallyAnimate())
                {
                    (*mHierarchies[h]->mObjs[n].mGeometry)->SetMatrix(mHierarchies[h]->mObjs[n].mLocalMatrix * matrix);
                    UpdateTreeGrid(*mHierarchies[h]->mObjs[n].mGeometry);
                }
            }
        }
    }
}

void PAAnimationGroup::WriteObject(NetPktGroup& group)
{
    group.Write(*mActive);
    if (!*mActive || !mNumAnims)
    {
        return;
    }

    for (int i = mStartAnim; i < mStartAnim + mNumAnims; ++i)
    {
        if (!*sPAAnims[i].mGeometry)
        {
            continue;
        }

        PAAnimation* pAnim = PAAnimation::Find(sPAAnims[i].mAnimHash);
        int iBits = 1;
        const int iDeciseconds = (int)(pAnim->mTotalTime * 10.0f);
        while ((1 << (iBits - 1)) < iDeciseconds && iBits < 32)
        {
            ++iBits;
        }
        group.WriteFixed(*sPAAnims[i].mTimer, 0.0f, pAnim->mTotalTime, iBits);
        if (pAnim->mLocalTranslation)
        {
            WriteMatrix(group, (*sPAAnims[i].mGeometry)->GetMatrix());
        }
    }
}

void PAAnimationGroup::ReadObject(NetPktGroup& group)
{
    group.Read(*mActive);
    if (!*mActive || !mNumAnims)
    {
        return;
    }

    for (int i = mStartAnim; i < mStartAnim + mNumAnims; ++i)
    {
        if (!*sPAAnims[i].mGeometry)
        {
            continue;
        }
        PAAnimation* pAnim = PAAnimation::Find(sPAAnims[i].mAnimHash);
        int iBits = 1;
        const int iDeciseconds = (int)(pAnim->mTotalTime * 10.0f);
        while ((1 << (iBits - 1)) < iDeciseconds && iBits < 32)
        {
            ++iBits;
        }
        group.ReadFixed(*sPAAnims[i].mTimer, 0.0f, pAnim->mTotalTime, iBits);
        if (pAnim->mLocalTranslation)
        {
            PblMatrix matrix;
            ReadMatrix(group, matrix);
            if ((*sPAAnims[i].mGeometry)->CanProcedurallyAnimate())
            {
                (*sPAAnims[i].mGeometry)->SetMatrix(matrix);
            }
        }
        UpdateTreeGrid(*sPAAnims[i].mGeometry);
    }
}

void PAManager::ReadObjects(NetPktGroup& group)
{
    for (PblHashTable<PAAnimationGroup, 32>::Itor i = PAAnimationGroup::_HashTable.Begin();
         i != PAAnimationGroup::_HashTable.End(); ++i)
    {
        (*i).ReadObject(group);
    }
}

void PAManager::WriteObjects(NetPktGroup& group)
{
    for (PblHashTable<PAAnimationGroup, 32>::Itor i = PAAnimationGroup::_HashTable.Begin();
         i != PAAnimationGroup::_HashTable.End(); ++i)
    {
        (*i).WriteObject(group);
    }
}

void PAManagerInterpolator::Create()
{
    mIsFrameUpdate = false;
    mTotalTurnTime = 0.0f;
    mNextTotalTurnTime = 0.0f;
    mTotalFrameTime = 0.0f;
    if (!netFrameLock)
    {
        ActivateThread(0, PER_FRAME);
    }
}

PAManager::PAManager()
{
    ActivateThread(0, PER_TURN);
    if (NetGame::IsEnabled() && NetGame::IsOneWorld() && NetGame::IsHost())
    {
        pamanagerInterpolator.Create();
    }
}

PAManager::~PAManager()
{
}

void PAManager::Create()
{
    sInstance = sHostInstance = new PAManager;
    sClientInstance = NULL;
    PAAnimationGroup::mNumHierarchies = 0;
    for (int i = 0; i < 255; ++i)
    {
        sPAAnims[i].mHostGeometry = NULL;
        sPAAnims[i].mGeometry = &sPAAnims[i].mHostGeometry;
    }
}

void PAManager::Destroy()
{
    if (NetGame::IsEnabled() && NetGame::IsOneWorld() && NetGame::IsHost())
    {
        pamanagerInterpolator.Destroy();
    }
    delete sHostInstance;
    sHostInstance = NULL;
    sNextAvailableKey = 0;
    PAAnimation::_HashTable.Clear();
    sNextAvailableAnim = 0;
    PAAnimationGroup::_HashTable.Clear();
    PAAnimationGroup::mNumHierarchies = 0;
}

bool PAManager::Update(float fDeltaTime)
{
    if (netIsLocalTurn && !pamanagerInterpolator.mIsFrameUpdate)
    {
        pamanagerInterpolator.mNextTotalTurnTime += fDeltaTime;
    }

    for (PblHashTable<PAAnimationGroup, 32>::Itor i = PAAnimationGroup::_HashTable.Begin();
         i != PAAnimationGroup::_HashTable.End(); ++i)
    {
        (*i).UpdateAnimations(fDeltaTime);
    }
    return true;
}
