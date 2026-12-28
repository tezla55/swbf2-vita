#include "PebbleFL/Common/PblMath.h"
#include <d3dx9math.h>
#include <float.h>
#include <math.h>
#include <string.h>

#include "ConnectivityGraph.h"
#include "AIUtil.h"
#include "ConnectivityGraphFollower.h"
#include "Controllable.h"
#include "ControllerManager.h"
#include "EventInfo.h"
#include "UnitController.h"
#include "PebbleFL/Common/PblChunk.h"
#include "PebbleFL/Common/PblFile.h"
#include "PebbleFL/Common/PblMatrix.h"
#include "PebbleFL/Common/PblRandom.h"

#include "RedEngineFL/Memory/RedMemory.h"

#include "ZlibFL/zlib.h"

static char sDiscardedRecordLabel[16];

ConnectivityGraph* ConnectivityGraphManager::mGraph;

ConnectivityNode::ConnectivityNode()
{
    memset(mBranchingTable, 0, sizeof(mBranchingTable));
}

ConnectivityNode::~ConnectivityNode()
{
    for (int i = 0; i < 5; ++i)
    {
        for (int j = 0; j < 4; ++j)
        {
            if (mBranchingTable[i][j])
            {
                delete[] mBranchingTable[i][j];
                return;
            }
        }
    }
}

PblVector3 ConnectivityNode::GetRandomPointInside(float fBuffer) const
{
    float fRadius = Max(0.0f, w - fBuffer);
    const PblVector3 vDir = Normalize(PblRandom::GetSim().GetVector3());
    const PblVector3 vOffset(vDir.x * fRadius, vDir.y * fRadius, vDir.z * fRadius);
    return PblVector3(x + vOffset.x, y + vOffset.y, z + vOffset.z);
}

const ConnectivityArc* ConnectivityNode::GetRandomArc(const ConnectivityArc* pExclude,
                                                      const ConnectivityGraph& graph,
                                                      unsigned int uFlags) const
{
    int iCount = 0;
    for (int i = 0; i < kMaxArcs; ++i)
    {
        if (mArcs[i] == 0xFF)
        {
            break;
        }
        if ((uFlags & graph.GetArc(mArcs[i])->mAllowTypes) && graph.GetArc(mArcs[i]) != pExclude)
        {
            ++iCount;
        }
    }
    if (iCount == 0)
    {
        return pExclude;
    }

    int iPick = PblRandom::GetSim().GetInt() % iCount;
    for (int i = 0; i < kMaxArcs; ++i)
    {
        const ConnectivityArc* pArc = graph.GetArc(mArcs[i]);
        if ((uFlags & pArc->mAllowTypes) && pArc != pExclude && --iPick < 0)
        {
            return pArc;
        }
    }
    return 0;
}

bool ConnectivityNode::HasClosedDynamicArc(const ConnectivityGraph& graph, unsigned int uFlags)
{
    for (int i = 0; i < kMaxArcs; ++i)
    {
        if (mArcs[i] == 0xFF)
        {
            return false;
        }
        const ConnectivityArc* pArc = graph.GetArc(mArcs[i]);
        if ((uFlags & pArc->mAllowTypes) && !graph.GetNextArc(0, *pArc->n1, *pArc->n2, uFlags)
            && !graph.GetNextArc(0, *pArc->n2, *pArc->n1, uFlags))
        {
            return true;
        }
    }
    return false;
}

void ConnectivityNode::Read(PblFileChunk& chunk, int iNumNodes)
{
    chunk._pFile->ReadData(sDiscardedRecordLabel, 16);
    PblVector3 pos;
    pos.x = chunk._pFile->ReadFloat();
    pos.y = chunk._pFile->ReadFloat();
    pos.z = chunk._pFile->ReadFloat();
    SetCenter(pos);
    w = chunk._pFile->ReadFloat();
    chunk._pFile->ReadData(mArcs, 8);
    memset(mBranchingTable, 0, sizeof(mBranchingTable));

    unsigned char aCounts[5];
    chunk._pFile->ReadData(aCounts, 5);
    const int iSize = iNumNodes * (aCounts[0] + aCounts[1] + aCounts[2] + aCounts[3] + aCounts[4]);
    if (iSize > 0)
    {
        unsigned char* pData = new unsigned char[iSize];
        chunk._pFile->ReadData(pData, iSize);
        for (int i = 0; i < 5; ++i)
        {
            for (int j = 0; j < aCounts[i]; ++j)
            {
                mBranchingTable[i][j] = pData;
                pData += iNumNodes;
            }
        }
    }
}

void ConnectivityArc::Read(PblFileChunk& chunk, ConnectivityGraph& graph)
{
    chunk._pFile->ReadData(sDiscardedRecordLabel, 16);
    n1 = &graph.mNodes[(unsigned char)chunk._pFile->Read8()];
    n2 = &graph.mNodes[(unsigned char)chunk._pFile->Read8()];
    mAllowTypes = chunk._pFile->Read32();
    mFlags = chunk._pFile->Read32();
}

bool ConnectivityNode::IsPointInside(const PblVector3& v) const
{
    const float fDX = x - v.x;
    const float fDZ = z - v.z;
    if (w * w > fDX * fDX + fDZ * fDZ)
    {
        return true;
    }
    return false;
}

bool ConnectivityArc::IsPointInside(const PblVector3& v) const
{
    if (SquaredLengthXZ(v - mBoundingCenter) > mBoundingRadius * mBoundingRadius)
    {
        return false;
    }
    PblVector3 B = n1->GetCenter();
    PblVector3 M = n2->GetCenter() - n1->GetCenter();
    float t = DotProduct(v - B, M) / DotProduct(M, M);
    if (t < 0.0f || t > 1.0f)
    {
        return false;
    }
    if (Length(v - (B + t * M)) < (1.0f - t) * n1->w + n2->w * t)
    {
        return true;
    }
    return false;
}

float ConnectivityArc::GetDistFrom(const PblVector3& v) const
{
    const PblVector3 vA = n1->GetCenter();
    const PblVector3 vAB = n2->GetCenter() - n1->GetCenter();
    const float fT = DotProduct(v - vA, vAB) / DotProduct(vAB, vAB);
    if (fT >= 0.0f && fT <= 1.0f)
    {
        const float fRadius = (1.0f - fT) * n1->w + n2->w * fT;
        const float fDX = v.x - (vAB.x * fT + vA.x);
        const float fDY = v.y - (vAB.y * fT + vA.y);
        const float fDZ = v.z - (vAB.z * fT + vA.z);
        const float fDist = PblMath::Sqrt(fDX * fDX + fDY * fDY + fDZ * fDZ);
        if (fRadius > fDist)
        {
            return 0.0f;
        }
        return fDist - fRadius;
    }

    float fDist;
    if (fT < 0.0f)
    {
        fDist = PblMath::Sqrt((v.x - n1->x) * (v.x - n1->x) + (v.y - n1->y) * (v.y - n1->y)
                      + (v.z - n1->z) * (v.z - n1->z))
                - n1->w;
    }
    else
    {
        fDist = PblMath::Sqrt((v.x - n2->x) * (v.x - n2->x) + (v.y - n2->y) * (v.y - n2->y)
                      + (v.z - n2->z) * (v.z - n2->z))
                - n2->w;
    }
    return fDist > 0.0f ? fDist : 0.0f;
}

ConnectivityGraph::ConnectivityGraph()
    : mNodes(0),
      mMaxNodes(0),
      mArcs(0),
      mMaxArcs(0),
      mAllowTypes(0),
      mDynamicGroupCnt(0),
      mPatchList(0),
      mDynamicArcListCnt(0),
      mDynamicArcList(0),
      mDynamicArcState(0),
      mPatchData(0),
      mDynamicArcUnzipBuffer(0),
      mDynamicArcUnzipBufferSize(0)
{
    memset(mDynamicArcsInGroup, 0, sizeof(mDynamicArcsInGroup));
}

ConnectivityGraph::~ConnectivityGraph()
{
    delete[] mDynamicArcUnzipBuffer;
    delete[] mPatchData;
    delete[] mPatchList;
    delete[] mDynamicArcList;
    delete[] mArcs;
    delete[] mNodes;
}

int GetLowestBitIndex(unsigned int uBits)
{
    int iIndex = 0;
    if (uBits)
    {
        while (!(uBits & 1))
        {
            uBits >>= 1;
            ++iIndex;
        }
    }
    return iIndex;
}

int ConnectivityGraph::GetIndexFromNode(const ConnectivityNode& node) const
{
    for (int i = 0; i < mMaxNodes; ++i)
    {
        if (&mNodes[i] == &node)
        {
            return i;
        }
    }
    return 0;
}

int ConnectivityGraph::GetIndexFromArc(const ConnectivityArc& arc) const
{
    for (int i = 0; i < mMaxArcs; ++i)
    {
        if (&mArcs[i] == &arc)
        {
            return i;
        }
    }
    return 0;
}

const ConnectivityArc* ConnectivityGraph::GetNextArc(const ConnectivityArc* pCurArc,
                                                     const ConnectivityNode& from,
                                                     const ConnectivityNode& to,
                                                     unsigned int uFlags) const
{
    if (!(uFlags & mAllowTypes))
    {
        return 0;
    }
    const int iType = GetLowestBitIndex(uFlags);
    const int iTo = GetIndexFromNode(to);
    int iTotal = 31;
    unsigned int uCurSlot = 8;
    if (pCurArc)
    {
        const int iArc = GetIndexFromArc(*pCurArc);
        for (uCurSlot = 0; uCurSlot < ConnectivityNode::kMaxArcs; ++uCurSlot)
        {
            if (from.mArcs[uCurSlot] == iArc)
            {
                break;
            }
        }
        for (int i = 0; i < 4; ++i)
        {
            const unsigned char* pTable = from.mBranchingTable[iType][i];
            if (!pTable)
            {
                break;
            }
            const unsigned int uEntry = pTable[iTo];
            if (!uEntry)
            {
                break;
            }
            if ((uEntry & 7) == uCurSlot)
            {
                iTotal = 31 - (uEntry >> 3);
                if (iTotal > 0)
                {
                    break;
                }
                return from.GetRandomArc(pCurArc, *this, uFlags);
            }
        }
    }

    if (!((from.mBranchingTable[iType][0] && from.mBranchingTable[iType][0][iTo])
          || (from.mBranchingTable[iType][1] && from.mBranchingTable[iType][1][iTo])
          || (from.mBranchingTable[iType][2] && from.mBranchingTable[iType][2][iTo])
          || (from.mBranchingTable[iType][3] && from.mBranchingTable[iType][3][iTo])))
    {
        return 0;
    }
    int iPick = PblRandom::GetSim().GetInt() % iTotal;
    for (int i = 0; i < 4; ++i)
    {
        const unsigned char* pTable = from.mBranchingTable[iType][i];
        if (!pTable)
        {
            break;
        }
        const unsigned int uEntry = pTable[iTo];
        if (!uEntry)
        {
            break;
        }
        iPick -= uEntry >> 3;
        if (iPick <= 0 && (uEntry & 7) != uCurSlot)
        {
            return &mArcs[from.mArcs[uEntry & 7]];
        }
    }
    return 0;
}

bool ConnectivityGraph::Read(PblFileChunk& chunk)
{
    while (!chunk.IsDone())
    {
        PblFileChunk child = chunk.ReadNextChild();
        switch (child._iId)
        {
        case CHUNK_ID('I', 'N', 'F', 'O'):
            mMaxNodes = child._pFile->Read16();
            mMaxArcs = child._pFile->Read16();
            child._pFile->Read16();
            mNodes = new ConnectivityNode[mMaxNodes];
            mArcs = new ConnectivityArc[mMaxArcs];
            break;
        case CHUNK_ID('N', 'O', 'D', 'E'):
            for (int i = 0; i < mMaxNodes; ++i)
            {
                mNodes[i].Read(child, mMaxNodes);
            }
            break;
        case CHUNK_ID('A', 'R', 'C', 'S'):
            for (int i = 0; i < mMaxArcs; ++i)
            {
                mArcs[i].Read(child, *this);
                mAllowTypes |= mArcs[i].mAllowTypes;
            }
            break;
        }
    }

    for (int i = 0; i < mMaxNodes; ++i)
    {
        mNodes[i].mAllowTypes = 0;
        for (int j = 0; j < ConnectivityNode::kMaxArcs; ++j)
        {
            if (mNodes[i].mArcs[j] != 0xFF)
            {
                mNodes[i].mAllowTypes |= mArcs[mNodes[i].mArcs[j]].mAllowTypes;
            }
        }
    }

    for (int i = 0; i < mMaxArcs; ++i)
    {
        const ConnectivityNode* pN1 = mArcs[i].n1;
        const ConnectivityNode* pN2 = mArcs[i].n2;
        const PblVector3 vDelta = pN2->GetCenter() - pN1->GetCenter();
        PblVector3 vDir;
        D3DXVec3Normalize(reinterpret_cast<D3DXVECTOR3*>(&vDir), reinterpret_cast<const D3DXVECTOR3*>(&vDelta));

        pN1 = mArcs[i].n1;
        const PblVector3 vStart = pN1->GetCenter() - vDir * pN1->w;
        pN2 = mArcs[i].n2;
        const PblVector3 vEnd = pN2->GetCenter() + vDir * pN2->w;
        mArcs[i].mBoundingCenter = (vEnd + vStart) * 0.5f;

        pN1 = mArcs[i].n1;
        pN2 = mArcs[i].n2;
        float fRadius = Length(vStart - mArcs[i].mBoundingCenter);
        if (!(fRadius > pN1->w))
        {
            fRadius = pN1->w;
        }
        if (!(fRadius > pN2->w))
        {
            fRadius = pN2->w;
        }
        mArcs[i].mBoundingRadius = fRadius;
    }

    return mMaxArcs && mMaxNodes;
}

bool ConnectivityGraph::ReadPatch(PblFileChunk& chunk)
{
    mDynamicGroupCnt = chunk._pFile->Read8();
    if (mDynamicGroupCnt > 8)
    {
        mDynamicGroupCnt = 0;
        return false;
    }
    chunk._pFile->ReadData(mDynamicArcsInGroup, mDynamicGroupCnt);
    mDynamicArcListCnt = chunk._pFile->Read8();
    mDynamicArcList = new unsigned int[mDynamicArcListCnt];
    chunk._pFile->ReadData(mDynamicArcList, mDynamicArcListCnt * 4);

    const int iNumPatches = 1 << mDynamicGroupCnt;
    mPatchList = new ConnectivityGraphPatch*[iNumPatches];
    char* pData = new char[chunk.GetSize() + (iNumPatches * 4 - mDynamicArcListCnt) * 4
                           - mDynamicGroupCnt - 2];
    mPatchData = pData;
    mDynamicArcUnzipBufferSize = 0;
    for (int i = 0; i < iNumPatches; ++i)
    {
        ConnectivityGraphPatch* pPatch = (ConnectivityGraphPatch*)(((unsigned int)pData + 15) & ~15u);
        mPatchList[i] = pPatch;
        const int iUncompressed = chunk._pFile->Read32();
        mPatchList[i]->mUncompressedSize = iUncompressed;
        mDynamicArcUnzipBufferSize = Max(mDynamicArcUnzipBufferSize, iUncompressed);
        const int iCompressed = chunk._pFile->Read32();
        mPatchList[i]->mCompressedSize = iCompressed;
        chunk._pFile->ReadData(mPatchList[i]->mCompressedData, iCompressed);
        pData = (char*)pPatch + iCompressed + 8;
    }
    mDynamicArcUnzipBuffer = new unsigned char[mDynamicArcUnzipBufferSize];
    return true;
}

int ConnectivityGraph::ClassifyPoint(const PblVector3& v, const ConnectivityNode** ppNode,
                                     const ConnectivityArc** ppArc, unsigned int uFlags) const
{
    if (!(uFlags & mAllowTypes))
    {
        return 0;
    }
    float fBest = 10000.0f;
    for (int i = 0; i < mMaxNodes; ++i)
    {
        const ConnectivityNode* pNode = &mNodes[i];
        if ((uFlags & pNode->mAllowTypes) && fBest > pNode->w && pNode->IsPointInside(v))
        {
            fBest = pNode->w;
            *ppNode = pNode;
        }
    }
    if (fBest < 10000.0f)
    {
        return 1;
    }

    fBest = 10000.0f;
    for (int i = 0; i < mMaxArcs; ++i)
    {
        ConnectivityArc* pArc = &mArcs[i];
        if (!(pArc->mFlags & 7) && (uFlags & pArc->mAllowTypes)
            && fBest > pArc->GetNodeRadiusSum() && pArc->IsPointInside(v))
        {
            fBest = pArc->GetNodeRadiusSum();
            *ppArc = pArc;
        }
    }
    if (fBest < 10000.0f)
    {
        return 2;
    }
    *ppNode = 0;
    *ppArc = 0;
    return 0;
}

const ConnectivityArc* ConnectivityGraph::FindClosestArc(const PblVector3& v, unsigned int uFlags) const
{
    if (!(uFlags & mAllowTypes))
    {
        return 0;
    }
    const ConnectivityArc* pBest = 0;
    float fBest = FLT_MAX;
    for (int i = 0; i < mMaxArcs; ++i)
    {
        if ((uFlags & mArcs[i].mAllowTypes) && !(mArcs[i].mFlags & 1))
        {
            const float fReach = mArcs[i].mBoundingRadius + fBest;
            if (!(SquaredLength(mArcs[i].mBoundingCenter - v) > fReach * fReach))
            {
                const float fDist = mArcs[i].GetDistFrom(v);
                if (fBest > fDist)
                {
                    fBest = fDist;
                    pBest = &mArcs[i];
                }
            }
        }
    }
    return pBest;
}

const ConnectivityArc* ConnectivityGraph::GetArc(int iIndex) const
{
    return &mArcs[iIndex];
}

const ConnectivityNode* ConnectivityGraph::GetNode(int iIndex) const
{
    return &mNodes[iIndex];
}

int ConnectivityGraph::_GetGroupFromName(unsigned int uName) const
{
    int iInGroup = 0;
    int iGroup = 0;
    for (int i = 0; i < mDynamicArcListCnt; ++i)
    {
        if (mDynamicArcList[i] == uName)
        {
            return iGroup;
        }
        if (++iInGroup >= mDynamicArcsInGroup[iGroup])
        {
            ++iGroup;
            iInGroup = 0;
        }
    }
    return -1;
}

unsigned int ConnectivityGraph::_GetDynamicArcBits(unsigned int* puNames, int iNumNames)
{
    unsigned int uBits = 0;
    for (int i = 0; i < iNumNames; ++i)
    {
        const int iGroup = _GetGroupFromName(puNames[i]);
        if (iGroup >= 0)
        {
            uBits |= 1 << iGroup;
        }
    }
    return uBits;
}

void ConnectivityGraph::ToggleDynamicArcs(unsigned int* puNames, int iNumNames,
                                          unsigned int* puGroups, int iNumGroups)
{
    unsigned int uBits = _GetDynamicArcBits(puNames, iNumNames);
    for (int i = iNumGroups - 1; i >= 0; --i)
    {
        uBits |= 1 << (puGroups[i] - 1);
    }
    _SetDynamicArcState(mDynamicArcState ^ uBits);
}

void ConnectivityGraph::BlockDynamicArcs(unsigned int* puNames, int iNumNames,
                                         unsigned int* puGroups, int iNumGroups)
{
    unsigned int uBits = _GetDynamicArcBits(puNames, iNumNames);
    for (int i = iNumGroups - 1; i >= 0; --i)
    {
        uBits |= 1 << (puGroups[i] - 1);
    }
    _SetDynamicArcState(mDynamicArcState | uBits);
}

void ConnectivityGraph::UnblockDynamicArcs(unsigned int* puNames, int iNumNames,
                                           unsigned int* puGroups, int iNumGroups)
{
    unsigned int uBits = _GetDynamicArcBits(puNames, iNumNames);
    for (int i = iNumGroups - 1; i >= 0; --i)
    {
        uBits |= 1 << (puGroups[i] - 1);
    }
    _SetDynamicArcState(mDynamicArcState & ~uBits);
}

bool ConnectivityGraph::IsDynamicArc(unsigned int uName) const
{
    for (int i = 0; i < mDynamicArcListCnt; ++i)
    {
        if (mDynamicArcList[i] == uName)
        {
            return true;
        }
    }
    return false;
}

bool ConnectivityGraph::CanGetThereFromHere_QuickButNotSoPerfectlyAccurateTest(
    UnitController* pCtrl, const PblVector3& vDest) const
{
    if (!pCtrl || !pCtrl->mOwner || !pCtrl->mOwner->GetGameObject())
    {
        return false;
    }

    const ProhibitFlag eType = (ProhibitFlag)AIUtil::GetAIType(pCtrl->mOwner->GetGameObject());
    if (eType == CGT_FLAG_FLYER)
    {
        return true;
    }
    const PblVector3& vFrom = pCtrl->mOwner->GetMatrix().GetTranslation();

    float fFromDist = FLT_MAX;
    float fToDist = FLT_MAX;
    ConnectivityNode* pFrom = 0;
    ConnectivityNode* pTo = 0;
    for (int i = 0; i < mMaxNodes; ++i)
    {
        if (mNodes[i].mAllowTypes & eType)
        {
            ConnectivityNode* pNode = &mNodes[i];
            float fDist = PblMath::Sqrt((vFrom.z - pNode->z) * (vFrom.z - pNode->z)
                                + (vFrom.x - pNode->x) * (vFrom.x - pNode->x))
                          - pNode->w;
            if (fDist < 0.0f)
            {
                fDist = 0.0f;
            }
            if (fFromDist > fDist)
            {
                fFromDist = fDist;
                pFrom = pNode;
            }
            const float fDist2 = (vDest.z - pNode->z) * (vDest.z - pNode->z)
                                 + (vDest.x - pNode->x) * (vDest.x - pNode->x);
            if (fToDist > fDist2)
            {
                fToDist = fDist2;
                pTo = pNode;
            }
        }
    }
    if (pFrom == pTo)
    {
        return true;
    }
    if ((fFromDist > pFrom->w * pFrom->w && pFrom->HasClosedDynamicArc(*this, eType))
        || (fToDist > pTo->w * pTo->w && pTo->HasClosedDynamicArc(*this, eType)))
    {
        return CanGetThereFromHere(pCtrl, vDest);
    }
    return GetNextArc(0, *pFrom, *pTo, eType) != 0;
}

bool ConnectivityGraph::CanGetThereFromHere(UnitController* pCtrl, const PblVector3& vDest) const
{
    if (!pCtrl || !pCtrl->mOwner || !pCtrl->mOwner->GetGameObject())
    {
        return false;
    }

    const ProhibitFlag eType = (ProhibitFlag)AIUtil::GetAIType(pCtrl->mOwner->GetGameObject());
    if (eType == CGT_FLAG_FLYER)
    {
        return true;
    }
    ConnectivityGraphFollower follower(pCtrl);
    if (!follower.SetDestination(this, pCtrl->mOwner->GetMatrix().GetTranslation(),
                                 vDest, eType))
    {
        return false;
    }
    int iLegs = 100;
    while (follower.GetCurrentDestination() != vDest)
    {
        if (--iLegs <= 0 || !follower.GotoNextLeg())
        {
            return false;
        }
    }
    return true;
}

const ConnectivityNode* ConnectivityGraph::GetRandomAccessibleNode(const UnitController* pCtrl) const
{
    if (!pCtrl || !pCtrl->mOwner || !((const Controllable*)pCtrl->mOwner)->GetGameObject())
    {
        return 0;
    }
    const ProhibitFlag eType =
        (ProhibitFlag)AIUtil::GetAIType(((const Controllable*)pCtrl->mOwner)->GetGameObject());
    if (eType == CGT_FLAG_FLYER)
    {
        return 0;
    }
    const PblVector3& vPos = pCtrl->mOwner->GetMatrix().GetTranslation();
    float fBest = FLT_MAX;
    const ConnectivityNode* pNearest = 0;
    for (int i = 0; i < mMaxNodes; ++i)
    {
        if (mNodes[i].mAllowTypes & eType)
        {
            const ConnectivityNode& node = mNodes[i];
            float fDist = PblMath::Sqrt((vPos.x - node.x) * (vPos.x - node.x)
                                + (vPos.z - node.z) * (vPos.z - node.z))
                          - node.w;
            if (fDist < 0.0f)
            {
                fDist = 0.0f;
            }
            if (fBest > fDist)
            {
                fBest = fDist;
                pNearest = &node;
            }
        }
    }
    for (int i = 0; i < 2 * mMaxNodes; ++i)
    {
        const ConnectivityNode* pNode = GetNode(PblRandom::GetGlobalInt() % mMaxNodes);
        if (pNode != pNearest && GetNextArc(0, *pNearest, *pNode, eType))
        {
            return pNode;
        }
    }
    return 0;
}

void ConnectivityGraph::_SetDynamicArcState(unsigned int uState)
{
    uState &= (1 << mDynamicGroupCnt) - 1;
    if (mDynamicArcState == uState)
    {
        return;
    }
    if (mDynamicArcState)
    {
        _ApplyUnzipBufferPatch();
    }
    mDynamicArcState = uState;
    if (uState)
    {
        _UncompressPatch(uState);
        _ApplyUnzipBufferPatch();
    }
    AI::EventInfo info(AI::EVT_Path_DynamicCongraphChange);
    ControllerManager::BroadcastEvent(&info, 1000);
}

void* ConnectivityGraph::_zlibAlloc(void* pOpaque, unsigned int uItems, unsigned int uSize)
{
    const unsigned int uBytes = uItems * uSize;
    void* pMem = RedAllocFromHeap(__RedCurrHeap, uBytes, 0);
    if (pMem)
    {
        memset(pMem, 0, uBytes);
    }
    return pMem;
}

void ConnectivityGraph::_zlibFree(void* pOpaque, void* pAddress)
{
    RedFreeToHeap(__RedCurrHeap, pAddress, 0);
}

void ConnectivityGraph::_UncompressPatch(unsigned int uState)
{
    ConnectivityGraphPatch* pPatch = mPatchList[uState];
    z_stream stream;
    stream.zalloc = _zlibAlloc;
    stream.zfree = _zlibFree;
    stream.opaque = 0;
    if (inflateInit(&stream) != Z_OK)
    {
        return;
    }
    stream.next_in = (Bytef*)pPatch->mCompressedData;
    stream.avail_in = pPatch->mCompressedSize;
    stream.total_in = 0;
    stream.next_out = mDynamicArcUnzipBuffer;
    stream.avail_out = mDynamicArcUnzipBufferSize;
    stream.total_out = 0;
    inflate(&stream, Z_FINISH);
    inflateEnd(&stream);
}

void ConnectivityGraph::_ApplyUnzipBufferPatch()
{
    const unsigned char* pData = mDynamicArcUnzipBuffer;
    for (int i = 0; i < mMaxNodes; ++i)
    {
        if (*pData++)
        {
            ConnectivityNode& node = mNodes[i];
            for (int t = 0; t < CGT_NUMTYPES; ++t)
            {
                const int iNumTables = *pData++;
                for (int j = 0; j < iNumTables; ++j)
                {
                    for (int k = 0; k < mMaxNodes; ++k)
                    {
                        node.mBranchingTable[t][j][k] ^= *pData++;
                    }
                }
            }
        }
    }
}

void ConnectivityGraphManager::Init()
{
    mGraph = 0;
}

void ConnectivityGraphManager::Clean()
{
    mGraph = 0;
}

void ConnectivityGraphManager::ReadWorldGraph(PblFileChunk& chunk)
{
    if (mGraph)
    {
        delete mGraph;
        mGraph = 0;
    }
    mGraph = new ConnectivityGraph;
    if (!mGraph->Read(chunk))
    {
        delete mGraph;
        mGraph = 0;
    }
}

void ConnectivityGraphManager::ReadWorldPatch(PblFileChunk& chunk)
{
    if (mGraph)
    {
        mGraph->ReadPatch(chunk);
    }
}

ConnectivityGraph* ConnectivityGraphManager::GetWorldGraph(ConnectivityGraph::ProhibitFlag eFlag)
{
    if (mGraph && !(mGraph->mAllowTypes & eFlag))
    {
        return 0;
    }
    return mGraph;
}
