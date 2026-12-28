#include <d3dx9math.h>
#include "CollisionMesh.h"

#include <float.h>
#include <math.h>

#include "PebbleFL/Common/PblMatrix.h"
#include "PebbleFL/Common/PblVector.h"
#include "PebbleFL/Common/PblChunk.h"
#include "PebbleFL/Common/PblFile.h"
#include <string.h>
#include <stdlib.h>

#include "CameraManager.h"
#include "Cloth.h"
#include "GameModel.h"
#include "HUDElement.h"
#include "HUDManager.h"
#include "Music.h"
#include "PebbleFL/Common/PblConfig.h"
#include "PebbleFL/Common/PblHashTable.h"
#include "RedEngineFL/Application/pc/pcFLRender.h"
#include "RedEngineFL/Graphics/RedAmbientLight.h"
#include "RedEngineFL/Graphics/RedColor.h"
#include "RedEngineFL/Graphics/RedDirectionalLight.h"
#include "RedEngineFL/Graphics/RedLight.h"
#include "RedEngineFL/Interface/RedInterfaceScreen.h"
#include "RedEngineFL/Memory/RedMemoryPool.h"
#include "RedEngineFL/Util/ext/basearray.h"
#include "RedEngineFL/Memory/RedMemory.h"
#include "RedEngineFL/Util/RedAnimation.h"
#include "GameMemory.h"
#include "Zephyr/Source/ZephyrAnimBank.h"
#include "Zephyr/Source/ZephyrAnimBankReader.h"
#include "Zephyr/Source/ZephyrAnimJoint.h"
#include "Zephyr/Source/ZephyrCommon.h"
#include "Zephyr/Source/ZephyrFile.h"
#include "Zephyr/Source/ZephyrSkeletonShared.h"
#include "Zephyr/Source/ZephyrSkinReader.h"
#include "Zephyr/Source/ZephyrSkinShared.h"
#include "EntitySoldier.h"
#include "RedEngineFL/Util/RedStack.h"

char sCurrentCollision[32];

unsigned int __cdecl strlcpy(char* pcDest, char const* pcSource, unsigned int uiSize);

struct CollisionSizeData
{
    char mName[32];
    int mSize;
};

CollisionSizeData mTopCollision[25];
int __cdecl _topCollisionCallback(const void* pA, const void* pB);

unsigned char sCurrentRenderHandleWasNull;

unsigned char sRenderStateReset;

unsigned int sCurrentRenderHandle;

void CollisionMesh::Render(const PblMatrix&) const
{
    sRenderStateReset = 0;
    sCurrentRenderHandleWasNull = sCurrentRenderHandle == 0;
    sCurrentRenderHandle = 0;
}

CollisionMesh::CollisionMesh()
{
    mNameHash = 0;
    mPoslList = 0;
    mRoot = 0;
    mPoslCount = 0;
    mDrawThisLeaf = 0;
    mMask = 0;
}

CollisionMesh::~CollisionMesh()
{
    delete[] mRoot;
    delete[] mPoslList;
}

PblBox CollisionMesh::GetWorldspaceAABB(const PblMatrix& matrix) const
{
    PblBox aabb(mAABB.GetMin(), mAABB.GetMax());
    float fMinX = FLT_MAX;
    float fMinY = FLT_MAX;
    float fMinZ = FLT_MAX;
    float fMaxX = -FLT_MAX;
    float fMaxY = -FLT_MAX;
    float fMaxZ = -FLT_MAX;
    for (int i = 0; i < 8; ++i)
    {
        PblVector3 v = matrix.ApplyTransform(aabb.GetBoxCorner(i));
        if (fMinX > v.x)
        {
            fMinX = v.x;
        }
        if (fMinY > v.y)
        {
            fMinY = v.y;
        }
        if (fMinZ > v.z)
        {
            fMinZ = v.z;
        }
        if (v.x > fMaxX)
        {
            fMaxX = v.x;
        }
        if (v.y > fMaxY)
        {
            fMaxY = v.y;
        }
        if (v.z > fMaxZ)
        {
            fMaxZ = v.z;
        }
    }
    return PblBox(fMinX, fMinY, fMinZ, fMaxX, fMaxY, fMaxZ);
}

static const float EPSILON = 0.00001f;

unsigned int u8tof32_hex[256] = {
    0x00000000, 0x3b808080, 0x3c008080, 0x3c40c0c1, 0x3c808080, 0x3ca0a0a1, 0x3cc0c0c1, 0x3ce0e0e1,
    0x3d008080, 0x3d109091, 0x3d20a0a1, 0x3d30b0b1, 0x3d40c0c1, 0x3d50d0d1, 0x3d60e0e1, 0x3d70f0f1,
    0x3d808080, 0x3d888889, 0x3d909091, 0x3d989899, 0x3da0a0a1, 0x3da8a8a9, 0x3db0b0b1, 0x3db8b8b9,
    0x3dc0c0c1, 0x3dc8c8c9, 0x3dd0d0d1, 0x3dd8d8d9, 0x3de0e0e1, 0x3de8e8e9, 0x3df0f0f1, 0x3df8f8f9,
    0x3e008080, 0x3e048485, 0x3e088889, 0x3e0c8c8d, 0x3e109091, 0x3e149495, 0x3e189899, 0x3e1c9c9d,
    0x3e20a0a1, 0x3e24a4a5, 0x3e28a8a9, 0x3e2cacad, 0x3e30b0b1, 0x3e34b4b5, 0x3e38b8b9, 0x3e3cbcbd,
    0x3e40c0c1, 0x3e44c4c5, 0x3e48c8c9, 0x3e4ccccd, 0x3e50d0d1, 0x3e54d4d5, 0x3e58d8d9, 0x3e5cdcdd,
    0x3e60e0e1, 0x3e64e4e5, 0x3e68e8e9, 0x3e6ceced, 0x3e70f0f1, 0x3e74f4f5, 0x3e78f8f9, 0x3e7cfcfd,
    0x3e808080, 0x3e828283, 0x3e848485, 0x3e868687, 0x3e888889, 0x3e8a8a8b, 0x3e8c8c8d, 0x3e8e8e8f,
    0x3e909091, 0x3e929293, 0x3e949495, 0x3e969697, 0x3e989899, 0x3e9a9a9b, 0x3e9c9c9d, 0x3e9e9e9f,
    0x3ea0a0a1, 0x3ea2a2a3, 0x3ea4a4a5, 0x3ea6a6a7, 0x3ea8a8a9, 0x3eaaaaab, 0x3eacacad, 0x3eaeaeaf,
    0x3eb0b0b1, 0x3eb2b2b3, 0x3eb4b4b5, 0x3eb6b6b7, 0x3eb8b8b9, 0x3ebababb, 0x3ebcbcbd, 0x3ebebebf,
    0x3ec0c0c1, 0x3ec2c2c3, 0x3ec4c4c5, 0x3ec6c6c7, 0x3ec8c8c9, 0x3ecacacb, 0x3ecccccd, 0x3ecececf,
    0x3ed0d0d1, 0x3ed2d2d3, 0x3ed4d4d5, 0x3ed6d6d7, 0x3ed8d8d9, 0x3edadadb, 0x3edcdcdd, 0x3edededf,
    0x3ee0e0e1, 0x3ee2e2e3, 0x3ee4e4e5, 0x3ee6e6e7, 0x3ee8e8e9, 0x3eeaeaeb, 0x3eececed, 0x3eeeeeef,
    0x3ef0f0f1, 0x3ef2f2f3, 0x3ef4f4f5, 0x3ef6f6f7, 0x3ef8f8f9, 0x3efafafb, 0x3efcfcfd, 0x3efefeff,
    0x3f008080, 0x3f018182, 0x3f028283, 0x3f038384, 0x3f048485, 0x3f058586, 0x3f068687, 0x3f078788,
    0x3f088889, 0x3f09898a, 0x3f0a8a8b, 0x3f0b8b8c, 0x3f0c8c8d, 0x3f0d8d8e, 0x3f0e8e8f, 0x3f0f8f90,
    0x3f109091, 0x3f119192, 0x3f129293, 0x3f139394, 0x3f149495, 0x3f159596, 0x3f169697, 0x3f179798,
    0x3f189899, 0x3f19999a, 0x3f1a9a9b, 0x3f1b9b9c, 0x3f1c9c9d, 0x3f1d9d9e, 0x3f1e9e9f, 0x3f1f9fa0,
    0x3f20a0a1, 0x3f21a1a2, 0x3f22a2a3, 0x3f23a3a4, 0x3f24a4a5, 0x3f25a5a6, 0x3f26a6a7, 0x3f27a7a8,
    0x3f28a8a9, 0x3f29a9aa, 0x3f2aaaab, 0x3f2babac, 0x3f2cacad, 0x3f2dadae, 0x3f2eaeaf, 0x3f2fafb0,
    0x3f30b0b1, 0x3f31b1b2, 0x3f32b2b3, 0x3f33b3b4, 0x3f34b4b5, 0x3f35b5b6, 0x3f36b6b7, 0x3f37b7b8,
    0x3f38b8b9, 0x3f39b9ba, 0x3f3ababb, 0x3f3bbbbc, 0x3f3cbcbd, 0x3f3dbdbe, 0x3f3ebebf, 0x3f3fbfc0,
    0x3f40c0c1, 0x3f41c1c2, 0x3f42c2c3, 0x3f43c3c4, 0x3f44c4c5, 0x3f45c5c6, 0x3f46c6c7, 0x3f47c7c8,
    0x3f48c8c9, 0x3f49c9ca, 0x3f4acacb, 0x3f4bcbcc, 0x3f4ccccd, 0x3f4dcdce, 0x3f4ececf, 0x3f4fcfd0,
    0x3f50d0d1, 0x3f51d1d2, 0x3f52d2d3, 0x3f53d3d4, 0x3f54d4d5, 0x3f55d5d6, 0x3f56d6d7, 0x3f57d7d8,
    0x3f58d8d9, 0x3f59d9da, 0x3f5adadb, 0x3f5bdbdc, 0x3f5cdcdd, 0x3f5dddde, 0x3f5ededf, 0x3f5fdfe0,
    0x3f60e0e1, 0x3f61e1e2, 0x3f62e2e3, 0x3f63e3e4, 0x3f64e4e5, 0x3f65e5e6, 0x3f66e6e7, 0x3f67e7e8,
    0x3f68e8e9, 0x3f69e9ea, 0x3f6aeaeb, 0x3f6bebec, 0x3f6ceced, 0x3f6dedee, 0x3f6eeeef, 0x3f6feff0,
    0x3f70f0f1, 0x3f71f1f2, 0x3f72f2f3, 0x3f73f3f4, 0x3f74f4f5, 0x3f75f5f6, 0x3f76f6f7, 0x3f77f7f8,
    0x3f78f8f9, 0x3f79f9fa, 0x3f7afafb, 0x3f7bfbfc, 0x3f7cfcfd, 0x3f7dfdfe, 0x3f7efeff, 0x3f800000,
};
static float* const u8tof32_lut = (float*)u8tof32_hex;

CollisionTreeLeaf* sDrawThisLeaf;

CollisionAABB sDrawThisAABB;

void CollisionAABB::Init(const CollisionAABB& parent, const CompressedAABB& compressed)
{
    PblVector3 dim = parent.GetDim();
    PblVector3 fltmin(u8tof32_lut[compressed.boxmin.x],
                            u8tof32_lut[compressed.boxmin.y],
                            u8tof32_lut[compressed.boxmin.z]);
    PblVector3 fltmax(u8tof32_lut[compressed.boxmax.x],
                            u8tof32_lut[compressed.boxmax.y],
                            u8tof32_lut[compressed.boxmax.z]);
    boxmin = parent.boxmin + dim * fltmin;
    boxmax = parent.boxmin + dim * fltmax;
}

int RayConvexPoly_intersect(const PblVector3& vStart, const PblVector3& vDir, const PblVector3* const pVerts, int iNumVerts,
               const unsigned short* const pIndices, float& fT)
{
    PblVector3 v0 = pVerts[pIndices[0]];
    PblVector3 vPrev = pVerts[pIndices[1]];
    PblVector3 v2 = pVerts[pIndices[2]];
    PblVector3 e1 = vPrev - v0;
    PblVector3 e2 = v2 - v0;
    PblVector3 vNormal = Normalize(CrossProduct(e1, e2));

    float fDenom = DotProduct(vDir, vNormal);
    if (fDenom > -EPSILON)
    {
        return 0;
    }
    float t = DotProduct(v0 - vStart, vNormal) / fDenom;
    if (0.0f > t || t > fT)
    {
        return 0;
    }
    PblVector3 p = vStart + t * vDir;

    PblVector3 vFrom = v0;
    PblVector3 vTo = vPrev;
    PblVector3 vEdge = vTo - vFrom;
    PblVector3 vOff = p - vFrom;
    PblVector3 vSide = CrossProduct(vEdge, vOff);
    if (0.0f > DotProduct(vSide, vNormal))
    {
        return 0;
    }
    for (int i = 2; i < iNumVerts; ++i)
    {
        vFrom = vTo;
        vTo = pVerts[pIndices[i]];
        vEdge = vTo - vFrom;
        vOff = p - vFrom;
        vSide = CrossProduct(vEdge, vOff);
        if (0.0f > DotProduct(vSide, vNormal))
        {
            return 0;
        }
    }
    vFrom = vTo;
    vTo = v0;
    vEdge = vTo - vFrom;
    vOff = p - vFrom;
    vSide = CrossProduct(vEdge, vOff);
    if (0.0f > DotProduct(vSide, vNormal))
    {
        return 0;
    }
    fT = t;
    return 1;
}

float BoxDistSq(const PblVector3& vPoint, const CollisionAABB& aabb)
{
    PblVector3 Vector = vPoint - aabb.GetMidPoint();
    return DotProduct(Vector, Vector);
}

CollisionAABB* CopyCollisionAABB(CollisionAABB* pThis, const CollisionAABB& src)
{
    pThis->boxmin = src.boxmin;
    pThis->boxmax = src.boxmax;
    return pThis;
}

bool CollisionMesh::_RayTestAABB(const PblVector3& vStart, const PblVector3& vDir, float fLength, const CollisionAABB& aabb,
                PblVector3& vCoord) const
{
    bool Inside = true;
    int WhichPlane;
    int i;
    float MaxT[3] = { -1.0f, -1.0f, -1.0f };
    PblVector3 MinB = aabb.GetMin();
    PblVector3 MaxB = aabb.GetMax();
    PblVector3 origin = vStart;
    PblVector3 dir = vDir;
    PblVector3 coord;

    for (i = 0; i < 3; ++i)
    {
        if (origin(i) < MinB(i))
        {
            coord(i) = MinB(i);
            Inside = false;
            if (dir(i) != 0.0f)
            {
                MaxT[i] = (MinB(i) - origin(i)) / dir(i);
            }
        }
        else if (origin(i) > MaxB(i))
        {
            coord(i) = MaxB(i);
            Inside = false;
            if (dir(i) != 0.0f)
            {
                MaxT[i] = (MaxB(i) - origin(i)) / dir(i);
            }
        }
    }
    if (Inside)
    {
        vCoord = origin;
        return true;
    }
    WhichPlane = 0;
    for (i = 1; i < 3; ++i)
    {
        if (MaxT[i] > MaxT[WhichPlane])
        {
            WhichPlane = i;
        }
    }
    if (MaxT[WhichPlane] < 0.0f)
    {
        return false;
    }
    if (MaxT[WhichPlane] > fabsf(fLength / dir(WhichPlane)))
    {
        return false;
    }
    for (i = 0; i < 3; ++i)
    {
        if (i != WhichPlane)
        {
            coord(i) = dir(i) * MaxT[WhichPlane] + origin(i);
            if (coord(i) < MinB(i) - EPSILON || coord(i) > MaxB(i) + EPSILON)
            {
                return false;
            }
        }
    }
    PblVector3 Ray = coord - origin;
    if (SquaredLength(Ray) > fLength * fLength)
    {
        return false;
    }
    vCoord = coord;
    return true;
}

int CollisionMesh::_RayHit(const PblVector3& vStart, const PblVector3& vDir, float fLength, CollisionTreeNode* pNode, const CollisionAABB& aabb, float& fT, CollisionTreeNode** ppHitLeaf) const
{
    const CollisionMesh* pMesh = (const CollisionMesh*)this;
    PblVector3 vCoord;
    if (pNode && CollisionMesh::_RayTestAABB(vStart, vDir, fT, aabb, vCoord))
    {
        if (!pNode->IsLeaf())
        {
            CollisionAABB lAABB(aabb, (pNode + 1)->aabb);
            CollisionAABB gAABB(aabb, ((CollisionTreeNode*)pNode->data)->aabb);
            if (BoxDistSq(vStart, lAABB) < BoxDistSq(vStart, gAABB))
            {
                const int iFirst = ((CollisionMesh*)pMesh)->_RayHit(vStart, vDir, fLength, (pNode + 1), lAABB, fT, ppHitLeaf);
                const int iSecond = ((CollisionMesh*)pMesh)->_RayHit(vStart, vDir, fLength, ((CollisionTreeNode*)pNode->data), gAABB, fT, ppHitLeaf);
                return (iSecond | iFirst) != 0;
            }
            const int iFirst = ((CollisionMesh*)pMesh)->_RayHit(vStart, vDir, fLength, ((CollisionTreeNode*)pNode->data), gAABB, fT, ppHitLeaf);
            const int iSecond = ((CollisionMesh*)pMesh)->_RayHit(vStart, vDir, fLength, (pNode + 1), lAABB, fT, ppHitLeaf);
            return (iFirst | iSecond) != 0;
        }

        float t = fT;
        if (RayConvexPoly_intersect(vStart, vDir, pMesh->mPoslList, pNode->numVerts, ((CollisionTreeLeaf*)pNode)->GetIndexPointer(),
                        t))
        {
            if (fT > t)
            {
                fT = t;
                sDrawThisLeaf = (CollisionTreeLeaf*)pNode;
                *ppHitLeaf = pNode;
                sDrawThisAABB.SetMin(aabb.GetMin());
                sDrawThisAABB.SetMax(aabb.GetMax());
            }
            return 1;
        }
    }
    return 0;
}

float CollisionMesh::RayHit(const PblVector3& vStart, const PblVector3& vDir, float fLength, PblVector3* pNormal) const
{
    CollisionTreeNode* pHitLeaf = 0;
    float fT = fLength;
    if (!_RayHit(vStart, vDir, fLength, mRoot, mAABB, fT, &pHitLeaf) || !pHitLeaf)
    {
        return 1.0f;
    }
    if (pNormal)
    {
        const unsigned short* pIndices = ((CollisionTreeLeaf*)pHitLeaf)->GetIndexPointer();
        const PblVector3 v0 = mPoslList[pIndices[0]];
        const PblVector3& v1 = mPoslList[pIndices[1]];
        const PblVector3& v2 = mPoslList[pIndices[2]];
        const PblVector3 e1(v1.x - v0.x, v1.y - v0.y, v1.z - v0.z);
        const PblVector3 e2(v2.x - v0.x, v2.y - v0.y, v2.z - v0.z);
        PblVector3 vCross = CrossProduct(e1, e2);
        PblVector3 vNormal;
        D3DXVec3Normalize(reinterpret_cast<D3DXVECTOR3*>(&vNormal), reinterpret_cast<const D3DXVECTOR3*>(&vCross));
        *pNormal = vNormal;
    }
    return fT / fLength;
}

bool CollisionMesh::RayTest(const PblVector3& vStart, const PblVector3& vDir, float fLength) const
{
    PblVector3 vHit;
    if (_RayTestAABB(vStart, vDir, fLength, mAABB, vHit))
    {
        return true;
    }
    return false;
}

void CollisionTreeNode::AddAllocPool(int iBytes, int iIndices)
{
    membytes = 0;
    memtotal = iBytes;
    memblock = new char[iBytes];
    nodes = 0;
    leafs = 0;
    indexpool = (unsigned short*)(memblock + iBytes - 2 * iIndices);
}

CollisionTreeNode* ReadTree(PblFileChunk& chunk)
{
    PblFileChunk child = chunk.ReadNextChild();
    switch (child._iId)
    {
    case CHUNK_ID('N', 'O', 'D', 'E'):
    {
        CollisionTreeBranch* pBranch = new CollisionTreeBranch;
        child._pFile->ReadData(&pBranch->aabb, 6);
        pBranch->SetLChild(ReadTree(chunk));
        pBranch->SetGChild(ReadTree(chunk));
        return pBranch;
    }
    case CHUNK_ID('L', 'E', 'A', 'F'):
    {
        unsigned char uNumVerts = child._pFile->Read8();
        CollisionTreeLeaf* pLeaf = new CollisionTreeLeaf(uNumVerts);
        child._pFile->ReadData(&pLeaf->aabb, 6);
        unsigned short* pIndices = pLeaf->GetIndexPointer();
        pIndices[0] = child._pFile->Read16();
        for (int i = pLeaf->numVerts - 1; i > 0; --i)
        {
            pIndices[i] = child._pFile->Read16();
        }
        return pLeaf;
    }
    }
    return 0;
}

void CollisionMesh::ClearAll()
{
    _HashTable.Clear();
    memset(mTopCollision, 0, sizeof(mTopCollision));
}

void CollisionMesh::_Read(PblFileChunk& chunk)
{
    int iNumNodes = -1;
    int iNumLeafs = -1;
    int iNumIndices = -1;
    mPoslCount = 0;
    while (!chunk.IsDone())
    {
        PblFileChunk child = chunk.ReadNextChild();
        switch (child._iId)
        {
        case CHUNK_ID('N', 'A', 'M', 'E'):
        {
            char acName[128];
            child.ReadString(acName, 128);
            strlcpy(sCurrentCollision, acName, 32);
            mNameHash = PblHash(acName);
            if (_HashTable.Find(PblHash(sCurrentCollision)))
            {
                return;
            }
            break;
        }
        case CHUNK_ID('T', 'R', 'E', 'E'):
        {
            int iBytes = 2 * (iNumIndices + 6 * (iNumNodes + iNumLeafs));
            if (iBytes > mTopCollision[0].mSize)
            {
                strlcpy(mTopCollision[0].mName, sCurrentCollision, 32);
                mTopCollision[0].mSize = iBytes;
                qsort(mTopCollision, 25, sizeof(CollisionSizeData), _topCollisionCallback);
            }
            CollisionTreeNode::AddAllocPool(iBytes, iNumIndices);
            mRoot = ReadTree(child);
            break;
        }
        case CHUNK_ID('N', 'O', 'D', 'E'):
        {
            char acName[128];
            child.ReadString(acName, 128);
            break;
        }
        case CHUNK_ID('P', 'O', 'S', 'I'):
            mPoslList = new PblVector3[mPoslCount];
            for (unsigned int i = 0; i < mPoslCount; ++i)
            {
                const float x = child._pFile->ReadFloat();
                mPoslList[i].x = x;
                const float y = child._pFile->ReadFloat();
                mPoslList[i].y = y;
                const float z = child._pFile->ReadFloat();
                mPoslList[i].z = z;
            }
            break;
        case CHUNK_ID('M', 'A', 'S', 'K'):
            mMask = child._pFile->Read8();
            break;
        case CHUNK_ID('I', 'N', 'F', 'O'):
        {
            mPoslCount = child._pFile->Read32();
            iNumNodes = child._pFile->Read32();
            iNumLeafs = child._pFile->Read32();
            iNumIndices = child._pFile->Read32();
            PblVector3 vMin, vMax;
            vMin.x = child._pFile->ReadFloat();
            vMin.y = child._pFile->ReadFloat();
            vMin.z = child._pFile->ReadFloat();
            vMax.x = child._pFile->ReadFloat();
            vMax.y = child._pFile->ReadFloat();
            vMax.z = child._pFile->ReadFloat();
            mAABB.boxmin = vMin;
            mAABB.boxmax = vMax;
            break;
        }
        }
    }
}

void CollisionMesh::Read(PblFileChunk& chunk)
{
    CollisionMesh* pMesh = new CollisionMesh;
    pMesh->_Read(chunk);
    if (!CollisionMesh::_HashTable.Find(pMesh->GetName()))
    {
        CollisionMesh::_HashTable.Store(pMesh->GetName(), pMesh);
    }
    else
    {
        delete pMesh;
    }
}

int __cdecl _topCollisionCallback(const void* pA, const void* pB)
{
    const int iA = ((const int*)pA)[8];
    const int iB = ((const int*)pB)[8];
    if (iA > iB)
    {
        return 1;
    }
    return iA < iB ? -1 : 0;
}

char* CollisionTreeNode::memblock;

unsigned int CollisionTreeNode::membytes;

unsigned int CollisionTreeNode::memtotal;

unsigned short* CollisionTreeNode::indexpool;

int CollisionTreeNode::nodes;

int CollisionTreeNode::leafs;

PblHashTable<CollisionMesh, 1024> CollisionMesh::_HashTable;

void CollisionMesh::__GetTriHits(const PblVector3& vPos, float fRadius2, const PblVector3& vMin, const PblVector3& vMax, CollisionTreeNode* pNode, const CollisionAABB& aabb, PolyListContainer<100>& list, CollisionMeshCache* pCache) const
{
    const CollisionMesh* pMesh = (const CollisionMesh*)this;
    RedStack stack;
    const PblVector3 boxMin = aabb.boxmin;
    const PblVector3 boxMax = aabb.boxmax;
    const float* pPos = &vPos.x;
    const float* pBoxMin = &boxMin.x;
    const float* pBoxMax = &boxMax.x;
    int i;
    if (pCache)
    {
        float fDist2 = 0.0f;
        for (i = 0; i < 3; ++i)
        {
            if (pPos[i] < pBoxMin[i])
            {
                fDist2 += (pPos[i] - pBoxMin[i]) * (pPos[i] - pBoxMin[i]);
            }
            else if (pPos[i] > pBoxMax[i])
            {
                fDist2 += (pPos[i] - pBoxMax[i]) * (pPos[i] - pBoxMax[i]);
            }
            if (fDist2 > fRadius2)
            {
                return;
            }
        }
    }
    else
    {
        for (i = 0; i < 3; ++i)
        {
            if ((&vMin.x)[i] > pBoxMax[i])
            {
                return;
            }
            if (pBoxMin[i] > (&vMax.x)[i])
            {
                return;
            }
        }
    }

    if (!pNode->isleaf)
    {
        CollisionAABB lAABB;
        {
            CollisionAABB childAABB(aabb, (pNode + 1)->aabb);
            lAABB = childAABB;
        }
        CollisionAABB gAABB;
        {
            CollisionAABB childAABB(aabb, ((CollisionTreeNode*)pNode->data)->aabb);
            gAABB = childAABB;
        }
        ((CollisionMesh*)pMesh)->__GetTriHits(vPos, fRadius2, vMin, vMax, pNode + 1, lAABB, list, pCache);
        ((CollisionMesh*)pMesh)->__GetTriHits(vPos, fRadius2, vMin, vMax, (CollisionTreeNode*)pNode->data, gAABB, list, pCache);
        return;
    }

    CollisionTreeLeaf* pLeaf = (CollisionTreeLeaf*)pNode;
    PblVector3* pVerts = (PblVector3*)stack.Alloc(100 * sizeof(PblVector3));
    int iNumVerts = pLeaf->numVerts;
    if (iNumVerts > 100)
    {
        iNumVerts = 100;
    }
    const unsigned short* pIndices = pLeaf->GetIndexPointer();
    for (i = 0; i < iNumVerts; ++i)
    {
        pVerts[i] = pMesh->mPoslList[pIndices[i]];
    }
    list.AddPolygon((unsigned char)iNumVerts, pVerts);
    if (pCache && pCache->mNumPolys < 70)
    {
        pCache->mPolys[pCache->mNumPolys++] = pLeaf;
    }
}

extern "C" { int g_r0TriCopyOld = 0; unsigned g_r0TriCopyHit = 0, g_r0TriCopyMiss = 0, g_r0TriCopyBad = 0, g_r0TriCopyPolys = 0; extern int g_r0CpuVerify; }
namespace
{
struct TriCopy
{
    const CollisionMeshCache* mCache;
    const CollisionMesh* mMesh;
    PblVector3 mPos;
    int mCachePolys;
    int mPolyCount;
    int mVertCount;
    unsigned char mNumVertices[72];
    PblVector3 mVertices[100];
};
TriCopy sTriCopies[256];

inline TriCopy& TriCopyFor(const CollisionMeshCache* pCache)
{
    return sTriCopies[((unsigned int)pCache >> 2) * 2654435761u >> 24];
}

void TriCopyStore(const CollisionMeshCache* pCache, const PolyListContainer<100>& list)
{
    TriCopy& copy = TriCopyFor(pCache);
    copy.mCache = 0;
    if (pCache->mNumPolys >= 70 || list.mPolyCount > 72 || list.mVertCount > 100)
    {
        return;
    }
    copy.mMesh = pCache->mMesh;
    copy.mPos = pCache->mInitialPos;
    copy.mCachePolys = pCache->mNumPolys;
    copy.mPolyCount = list.mPolyCount;
    copy.mVertCount = list.mVertCount;
    memcpy(copy.mNumVertices, list.mNumVerticesPerPoly, list.mPolyCount);
    memcpy(copy.mVertices, list.mVertices, list.mVertCount * sizeof(PblVector3));
    copy.mCache = pCache;
}

const TriCopy* TriCopyFind(const CollisionMeshCache* pCache)
{
    const TriCopy& copy = TriCopyFor(pCache);
    if (copy.mCache == pCache && copy.mMesh == pCache->mMesh && copy.mCachePolys == pCache->mNumPolys &&
        copy.mPos.x == pCache->mInitialPos.x && copy.mPos.y == pCache->mInitialPos.y &&
        copy.mPos.z == pCache->mInitialPos.z)
    {
        return &copy;
    }
    return 0;
}
}

CollisionMeshCache* CollisionMesh::_GetTriHits(const PblVector3& vPos, float fRadius, const PblVector3& vMin, const PblVector3& vMax, PolyListContainer<100>& list, EntitySoldier* pSoldier) const
{
    const CollisionMesh* pMesh = (const CollisionMesh*)this;
    RedStack stack;
    list.Clear();
    CollisionMeshCache* pCache = NULL;
    bool bSearch = true;
    if (pSoldier)
    {
        PblVector3* pVerts = (PblVector3*)stack.Alloc(100 * sizeof(PblVector3));

        for (int i = 0; i < 3; ++i)
        {
            CollisionMeshCache* pEntry = &pSoldier->mCollisionMeshCache[i];
            if (pEntry->mMesh != pMesh)
            {
                continue;
            }
            pCache = pEntry;
            float fX = vPos.x - pCache->mInitialPos.x;
            float fY = vPos.y - pCache->mInitialPos.y;
            float fZ = vPos.z - pCache->mInitialPos.z;
            if (fRadius * (0.65f * 0.65f) * fRadius > fX * fX + fY * fY + fZ * fZ && pCache->mNumPolys < 70)
            {
                const TriCopy* pCopy = g_r0TriCopyOld ? 0 : TriCopyFind(pCache);
                if (pCopy && !g_r0CpuVerify)
                {
                    ++g_r0TriCopyHit;
                    g_r0TriCopyPolys += pCopy->mPolyCount;
                    list.mPolyCount = pCopy->mPolyCount;
                    list.mVertCount = pCopy->mVertCount;
                    memcpy(list.mNumVerticesPerPoly, pCopy->mNumVertices, pCopy->mPolyCount);
                    memcpy(list.mVertices, pCopy->mVertices, pCopy->mVertCount * sizeof(PblVector3));
                    bSearch = false;
                    break;
                }
                for (int k = 0; k < pCache->mNumPolys; ++k)
                {
                    CollisionTreeLeaf* pLeaf = pCache->mPolys[k];
                    int iNumVerts = pLeaf->numVerts;
                    if (iNumVerts > 100)
                    {
                        iNumVerts = 100;
                    }
                    const unsigned short* pIndices = pLeaf->GetIndexPointer();
                    for (int j = 0; j < iNumVerts; ++j)
                    {
                        pVerts[j] = pMesh->mPoslList[pIndices[j]];
                    }
                    list.AddPolygon((unsigned char)iNumVerts, pVerts);
                }
                if (!pCopy)
                {
                    ++g_r0TriCopyMiss;
                    if (!g_r0TriCopyOld)
                    {
                        TriCopyStore(pCache, list);
                    }
                }
                else
                {
                    ++g_r0TriCopyHit;
                    g_r0TriCopyPolys += pCopy->mPolyCount;
                    if (pCopy->mPolyCount != list.mPolyCount || pCopy->mVertCount != list.mVertCount ||
                        memcmp(pCopy->mNumVertices, list.mNumVerticesPerPoly, list.mPolyCount) ||
                        memcmp(pCopy->mVertices, list.mVertices, list.mVertCount * sizeof(PblVector3)))
                    {
                        ++g_r0TriCopyBad;
                    }
                }
                bSearch = false;
                break;
            }
        }
        if (!pCache)
        {
            pCache = &pSoldier->mCollisionMeshCache[0];
            for (int i = 0; i < 3; ++i)
            {
                CollisionMeshCache* pEntry = &pSoldier->mCollisionMeshCache[i];
                if (pEntry->mNumPolys < pCache->mNumPolys)
                {
                    pCache = pEntry;
                }
            }
            pCache->lastPos = vPos;
            pCache->aClosest = fRadius;
        }
    }
    if (bSearch)
    {
        if (pCache)
        {
            pCache->mInitialPos = vPos;
            pCache->mMesh = pMesh;
            pCache->mNumPolys = 0;
            ((CollisionMesh*)pMesh)->__GetTriHits(vPos, fRadius * (1.65f * 1.65f) * fRadius, vMin, vMax, pMesh->mRoot, pMesh->mAABB, list, pCache);
            if (!g_r0TriCopyOld)
            {
                TriCopyStore(pCache, list);
            }
        }
        else
        {
            ((CollisionMesh*)pMesh)->__GetTriHits(vPos, fRadius * fRadius, vMin, vMax, pMesh->mRoot, pMesh->mAABB, list, NULL);
        }
    }
    return pCache;
}

CollisionMeshCache* CollisionMesh::GetTriHits(const PblVector3& vPos, float fRadius, const PblVector3& vMin, const PblVector3& vMax, PolyListContainer<100>& list, EntitySoldier* pSoldier) const
{
    const CollisionMesh* pMesh = (const CollisionMesh*)this;
    return ((CollisionMesh*)pMesh)->_GetTriHits(vPos, fRadius, vMin, vMax, list, pSoldier);
}
