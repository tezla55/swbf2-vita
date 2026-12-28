#pragma once

#include <stddef.h>
#include <string.h>

#include "PebbleFL/Common/PblHashTable.h"
extern "C" void Stage2Log(const char* fmt, ...);
extern "C" void Stage2Stack(const char* tag);
#include "PebbleFL/Common/PblVector.h"

class PblFileChunk;
class PblMatrix;

class CompressedVector3
{
public:
    unsigned char x;
    unsigned char y;
    unsigned char z;
};

class CompressedAABB
{
public:
    CompressedVector3 boxmin;
    CompressedVector3 boxmax;
};

class CollisionTreeNode
{
public:

    static void* operator new(unsigned int uSize)
    {
        void* p = memblock + membytes;
        membytes += uSize;
        return p;
    }

    static void AddAllocPool(int iBytes, int iIndices);

    bool IsLeaf() { return isleaf != 0; }

    static char* memblock;
    static unsigned int membytes;
    static unsigned int memtotal;
    static unsigned short* indexpool;
    static int nodes;
    static int leafs;

    unsigned int data;
    CompressedAABB aabb;
    unsigned char numVerts;
    unsigned char isleaf;
};

class CollisionTreeBranch : public CollisionTreeNode
{
public:
    CollisionTreeBranch()
    {
        ++nodes;
        numVerts = 0;
        isleaf = 0;
        data = 0;
    }
    void SetLChild(CollisionTreeNode*) {}
    void SetGChild(CollisionTreeNode* pChild) { data = (unsigned int)pChild; }
};

class CollisionTreeLeaf : public CollisionTreeNode
{
public:

    CollisionTreeLeaf(unsigned char uNumVerts)
    {
        ++leafs;
        numVerts = uNumVerts;
        data = (unsigned int)indexpool;
        indexpool += uNumVerts;
        isleaf = 1;
    }
    unsigned short* GetIndexPointer() { return (unsigned short*)data; }
};

class CollisionAABB
{
public:
    CollisionAABB() {}
    CollisionAABB(const CollisionAABB& parent, const CompressedAABB& compressed)
    {
        Init(parent, compressed);
    }

    void Init(const CollisionAABB& parent, const CompressedAABB& compressed);

    void SetMin(const PblVector3& value) { boxmin = value; }
    void SetMax(const PblVector3& value) { boxmax = value; }

    PblVector3 GetMin() const { return boxmin; }
    PblVector3 GetMax() const { return boxmax; }
    PblVector3 GetDim() const { return boxmax - boxmin; }

    PblVector3 GetMidPoint() const { return 0.5f * (boxmin + boxmax); }

    PblVector3 boxmin;
    PblVector3 boxmax;
};

template <int N> class PolyListContainer;
class CollisionMeshCache;
class EntitySoldier;

class CollisionMesh
{
public:

    bool _RayTestAABB(const PblVector3& vStart, const PblVector3& vDir, float fLength,
                             const CollisionAABB& aabb, PblVector3& vCoord) const;
    int _RayHit(const PblVector3& vStart, const PblVector3& vDir, float fLength, CollisionTreeNode* pNode,
                const CollisionAABB& aabb, float& fT, CollisionTreeNode** ppHitLeaf) const;
    void __GetTriHits(const PblVector3& vPos, float fRadius2, const PblVector3& vMin, const PblVector3& vMax,
                      CollisionTreeNode* pNode, const CollisionAABB& aabb, PolyListContainer<100>& list,
                      CollisionMeshCache* pCache) const;
    CollisionMeshCache* _GetTriHits(const PblVector3& vPos, float fRadius, const PblVector3& vMin,
                                    const PblVector3& vMax, PolyListContainer<100>& list,
                                    EntitySoldier* pSoldier) const;
    CollisionMeshCache* GetTriHits(const PblVector3& vPos, float fRadius, const PblVector3& vMin,
                                   const PblVector3& vMax, PolyListContainer<100>& list,
                                   EntitySoldier* pSoldier) const;
    CollisionMesh();
    virtual ~CollisionMesh();

    static PblHashTable<CollisionMesh, 1024> _HashTable;
    static void ClearAll();

    static const CollisionMesh* Find(unsigned int uHash)
    {
        return _HashTable.Find(uHash);
    }

    void _Read(PblFileChunk& chunk);

    static void Read(PblFileChunk& chunk);

    unsigned int GetName() const { return mNameHash; }
    unsigned char Get8BitMask() const { return mMask; }
    bool RayTest(const PblVector3&, const PblVector3&, float) const;
    float RayHit(const PblVector3&, const PblVector3&, float, PblVector3*) const;
    void Render(const PblMatrix&) const;

    PblBox GetWorldspaceAABB(const PblMatrix& matrix) const;

    unsigned int mNameHash;
    unsigned int mPoslCount;

    CollisionAABB mAABB;
    PblVector3* mPoslList;
    CollisionTreeNode* mRoot;
    CollisionTreeNode* mHitLeaf;
    unsigned char mMask;
    CollisionTreeLeaf* mDrawThisLeaf;
    CollisionAABB mDrawThisAABB;
};

class CollisionMeshCache
{
public:
    PblVector3 mInitialPos;
    PblVector3 lastPos;
    const CollisionMesh* mMesh;
    float aClosest;
    unsigned char mNumPolys;
    CollisionTreeLeaf* mPolys[70];
};

template <int N>
class PolyListContainer
{
public:

    PolyListContainer() {}

    void Clear()
    {
        mPolyCount = 0;
        mVertCount = 0;
    }

    void GetPolygon(int iPoly, int& iNumVerts, const PblVector3*& pVerts)
    {
        int iFirst = 0;
        for (int i = 0; i < iPoly; ++i)
        {
            iFirst += mNumVerticesPerPoly[i];
        }
        iNumVerts = mNumVerticesPerPoly[iPoly];
        pVerts = &mVertices[iFirst];
    }

    void AddPolygon(unsigned char uNumVerts, const PblVector3* pVerts)
    {
        static int sRef = 0;
        if (mPolyCount == N)
        {
            if (sRef < 100)
            {
                ++sRef;
                Stage2Log("POLYREF polyfull#%d list=%p vert=%d nv=%d", sRef, (void*)this,
                          mVertCount, (int)uNumVerts);
                Stage2Stack("POLYREF polyfull stack");
            }
            return;
        }
        if (mVertCount + uNumVerts >= 3 * N)
        {
            if (sRef < 100)
            {
                ++sRef;
                Stage2Log("POLYREF vertfull#%d list=%p poly=%d vert=%d nv=%d", sRef,
                          (void*)this, mPolyCount, mVertCount, (int)uNumVerts);
                Stage2Stack("POLYREF vertfull stack");
            }
            return;
        }
        for (int i = 0; i < uNumVerts; ++i)
        {
            mVertices[mVertCount + i] = pVerts[i];
        }
        mNumVerticesPerPoly[mPolyCount] = uNumVerts;
        mPolyCount++;
        mVertCount += uNumVerts;
    }

    void RemovePolygon(int iPoly)
    {
        static int sBad = 0;
        if (iPoly < 0 || iPoly >= mPolyCount)
        {
            if (sBad < 40)
            {
                ++sBad;
                Stage2Log("POLYBAD index iPoly=%d poly=%d vert=%d", iPoly, mPolyCount, mVertCount);
                Stage2Stack("POLYBAD index stack");
            }
            return;
        }
        mPolyCount--;
        mVertCount -= mNumVerticesPerPoly[iPoly];
        if (mPolyCount > iPoly)
        {
            int iFirst = 0;
            for (int i = 0; i < iPoly; ++i)
            {
                iFirst += mNumVerticesPerPoly[i];
            }
            int iNumVerts = mNumVerticesPerPoly[iPoly];
            int iCopyVerts = mVertCount - iFirst;
            if (iCopyVerts > 0 && iCopyVerts <= 3 * N)
            {
                memmove(&mVertices[iFirst], &mVertices[iFirst + iNumVerts],
                        iCopyVerts * sizeof(PblVector3));
            }
            else if (sBad < 40)
            {
                ++sBad;
                Stage2Log("POLYBAD remove iPoly=%d poly=%d vert=%d first=%d nv=%d skipped",
                          iPoly, mPolyCount, mVertCount, iFirst, iNumVerts);
            }
            memmove(&mNumVerticesPerPoly[iPoly], &mNumVerticesPerPoly[iPoly + 1], N - iPoly);
        }
        {
            int iInv = 0;
            for (int i = 0; i < mPolyCount; ++i) iInv += mNumVerticesPerPoly[i];
            if (iInv != mVertCount && sBad < 40)
            {
                ++sBad;
                Stage2Log("POLYBAD invariant poly=%d vert=%d inv=%d iPoly=%d",
                          mPolyCount, mVertCount, iInv, iPoly);
                Stage2Stack("POLYBAD invariant stack");
            }
        }
    }

    int mPolyCount;
    int mVertCount;
    unsigned char mNumVerticesPerPoly[N];
    PblVector3 mVertices[3 * N];
};

template <class T, int N>
struct StackArray
{
    int align;
    char buffer[sizeof(T) * N];

    T* GetPtr()
    {
        return reinterpret_cast<T*>(&align);
    }
};
