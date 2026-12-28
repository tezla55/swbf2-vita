#include "CollisionBody.h"
#include "PebbleFL/Common/PblVector.h"

#include <math.h>
#include <stdio.h>
#include <d3dx9math.h>

#include "PebbleFL/Common/PblChunk.h"
#include "PebbleFL/Common/PblFile.h"
#include "RedEngineFL/Graphics/RedPose.h"
#include "CollisionMesh.h"
#include "CollisionModel.h"
#include "CollisionObject.h"
#include "CollisionPrimitive.h"

static inline const PblVector3& LastPosition(const CollisionObject* pObject)
{
    return pObject->mLastPosition;
}

PblHashTable<CollisionBodyPrimitive, 1024> CollisionBodyPrimitive::_HashTable;

bool CollisionBody::CheckForCollision(CollisionObject*, CollisionObject*, const CollisionBody*, Restrictor*)
{
    return false;
}

bool CollisionBodyPrimitive::CheckForCollision(CollisionObject* pObject, CollisionObject* pOtherObject,
                                               const CollisionBody* pOtherBody, Restrictor* pRestrictor)
{
    PblMatrix matrix = GetWorldMatrix(pObject->GetMatrix(), pObject->GetPose());
    PblMatrix otherMatrix = pOtherBody->GetWorldMatrix(pOtherObject->GetMatrix(), pOtherObject->GetPose());
    return pOtherBody->ReceiveCollision(matrix, mPrimitive, pObject, otherMatrix, pOtherObject, pRestrictor);
}

bool CollisionBodyMesh::CollideTerrain(const PblMatrix&, PblVector3&, float&, PblVector3&) const
{
    return false;
}

CollisionBody::CollisionBody(const char* pcName, const PblMatrix& matrix, unsigned int uiParentHashName)
{
    mName = PblHash(pcName);
    mMatrix = matrix;
    mParentHashName = uiParentHashName;
    mMask = 0;
}

CollisionBody::~CollisionBody()
{
}

void CollisionBody::Init(const char* pcName, const PblMatrix& matrix, unsigned int uiParentHashName)
{
    mName = PblHash(pcName);
    mMatrix = matrix;
    mParentHashName = uiParentHashName;
    mMask = 0;
}

PblMatrix CollisionBody::GetLocalMatrix(const RedPose* pPose) const
{
    if (pPose && mParentHashName)
    {
        const PblMatrix* pParent = pPose->Find(mParentHashName);
        if (pParent)
        {
            return mMatrix * *pParent;
        }
    }
    return mMatrix;
}

PblMatrix CollisionBody::GetWorldMatrix(const PblMatrix& matrix, const RedPose* pPose) const
{
    return GetLocalMatrix(pPose) * matrix;
}

float CollisionBody::GetHeight() const
{
    return 0.0f;
}

CollisionBodyPrimitive::CollisionBodyPrimitive()
    : CollisionBody(NULL, gMatrixIdentity, 0)
{
    mMask = 0;
    bIsMesh = false;
}

CollisionBodyPrimitive::CollisionBodyPrimitive(CollisionPrimitive primitive, const char* pcName,
                                               const PblMatrix& matrix, unsigned int uiParentHashName)
    : CollisionBody(pcName, matrix, uiParentHashName)
{
    mPrimitive = primitive;
    mMask = 0;
    bIsMesh = false;
}

void CollisionBodyPrimitive::Init(CollisionPrimitive primitive, const char* pcName, const PblMatrix& matrix,
                                  unsigned int uiParentHashName)
{
    mPrimitive = primitive;
    CollisionBody::Init(pcName, matrix, uiParentHashName);
}

bool CollisionBodyPrimitive::RayTest(const RedPose* pPose, const PblVector3& vStart, const PblVector3& vEnd,
                                     float fLength)
{
    return mPrimitive.RayTest(GetLocalMatrix(pPose), vStart, vEnd, fLength);
}

float CollisionBodyPrimitive::RayHit(const RedPose* pPose, const PblVector3& vStart, const PblVector3& vEnd,
                                     float fLength, PblVector3* pNormal, float fRadius)
{
    return mPrimitive.RayHit(GetLocalMatrix(pPose), vStart, vEnd, fLength, pNormal, fRadius);
}

bool CollisionBodyPrimitive::CollideTerrain(const PblMatrix& matrix, PblVector3& vNormal, float& fDepth,
                                            PblVector3& vPos) const
{
    return mPrimitive.CollideTerrain(matrix, vNormal, fDepth, vPos);
}

void CollisionBodyPrimitive::Render(const PblMatrix& matrix) const
{
    mPrimitive.Render(matrix);
}

bool CollisionBodyPrimitive::ReceiveCollision(const PblMatrix& matrix, const CollisionPrimitive& primitive,
                                              CollisionObject* pObject, const PblMatrix& otherMatrix,
                                              CollisionObject* pOtherObject, Restrictor*) const
{
    CollisionObject::sCollidingWithMesh = false;
    CollisionResult& result = CollisionModel::sCollisionResult;
    return primitive.CheckForCollision(matrix, pObject->GetPosition() - LastPosition(pObject), mPrimitive,
                                       otherMatrix, pOtherObject->GetPosition() - LastPosition(pOtherObject),
                                       result.mSeparationNormal, result.mOverlap);
}

void CollisionBodyPrimitive::Read(PblFileChunk& chunk)
{
    char acBaseName[128];
    char acName[128];
    char acParentName[128];
    char acPrimName[128];
    PblMatrix matrix;
    int iNumPrims = 0;
    int iPrim = 0;
    unsigned char ucMask = 0;

    while (!chunk.IsDone())
    {
        PblFileChunk child = chunk.ReadNextChild();
        switch (child._iId)
        {
        case CHUNK_ID('I', 'N', 'F', 'O'):
            child.ReadString(acBaseName, 128);
            iNumPrims = child._pFile->Read32();
            break;
        case CHUNK_ID('P', 'R', 'N', 'T'):
            child.ReadString(acParentName, 128);
            break;
        case CHUNK_ID('X', 'F', 'R', 'M'):
            matrix.m[0][0] = child._pFile->ReadFloat();
            matrix.m[0][1] = child._pFile->ReadFloat();
            matrix.m[0][2] = child._pFile->ReadFloat();
            matrix.m[0][3] = 0.0f;
            matrix.m[1][0] = child._pFile->ReadFloat();
            matrix.m[1][1] = child._pFile->ReadFloat();
            matrix.m[1][2] = child._pFile->ReadFloat();
            matrix.m[1][3] = 0.0f;
            matrix.m[2][0] = child._pFile->ReadFloat();
            matrix.m[2][1] = child._pFile->ReadFloat();
            matrix.m[2][2] = child._pFile->ReadFloat();
            matrix.m[2][3] = 0.0f;
            matrix.m[3][0] = child._pFile->ReadFloat();
            matrix.m[3][1] = child._pFile->ReadFloat();
            matrix.m[3][2] = child._pFile->ReadFloat();
            matrix.m[3][3] = 1.0f;
            break;
        case CHUNK_ID('D', 'A', 'T', 'A'):
        {
            int iType = child._pFile->Read32();
            float f0 = child._pFile->ReadFloat();
            float f1 = child._pFile->ReadFloat();
            float f2 = child._pFile->ReadFloat();
            if (iPrim < iNumPrims)
            {
                _snprintf(acPrimName, 127, "%s%d", acBaseName, iPrim);
                unsigned int uiHash = PblHash(acPrimName);
                if (!_HashTable.Find(uiHash))
                {
                    CollisionPrimitive primitive;
                    switch (iType)
                    {
                    case 0:
                    case 1:
                    case 3:
                        primitive.SetSphere(f0);
                        break;
                    case 2:
                        primitive.SetCylinder(f0, f1);
                        break;
                    case 4:
                        primitive.SetBox(f0, f1, f2, -1.0f);
                        break;
                    }
                    CollisionBodyPrimitive* pBody =
                        new CollisionBodyPrimitive(primitive, acName, matrix, PblTEMPHash(acParentName));
                    if (ucMask)
                    {
                        pBody->SetMask(ucMask);
                    }
                    _HashTable.Store(uiHash, pBody);
                }
            }
            ++iPrim;
            break;
        }
        case CHUNK_ID('N', 'A', 'M', 'E'):
            child.ReadString(acName, 128);
            break;
        case CHUNK_ID('M', 'A', 'S', 'K'):
            ucMask = child._pFile->Read8();
            break;
        }
    }
}

float CollisionBodyPrimitive::GetRadius() const
{
    switch (mPrimitive.mType)
    {
    case CollisionPrimitive::AXIS_ALIGNED_CYLINDER:
    case CollisionPrimitive::CYLINDER:
        return sqrtf(mPrimitive.mHeight * 0.25f * mPrimitive.mHeight + mPrimitive.mRadius * mPrimitive.mRadius);
    default:
        return mPrimitive.mRadius;
    }
}

PblMatrix CollisionBodyPrimitive::GetMomentOfInertia() const
{
    PblMatrix inertia = gMatrixIdentity;
    switch (mPrimitive.mType)
    {
    case CollisionPrimitive::BOX:
    {
        float fHeight2 = mPrimitive.mHeight * mPrimitive.mHeight;
        float fDepth2 = mPrimitive.mDepth * mPrimitive.mDepth;
        float fWidth2 = mPrimitive.mWidth * mPrimitive.mWidth;
        inertia.m[0][0] = (fHeight2 + fDepth2) * 0.33333f;
        inertia.m[2][2] = (fWidth2 + fHeight2) * 0.33333f;
        inertia.m[1][1] = (fWidth2 + fDepth2) * 0.33333f;
        break;
    }
    case CollisionPrimitive::AXIS_ALIGNED_CYLINDER:
    case CollisionPrimitive::CYLINDER:
    {
        float fXX = mPrimitive.mHeight * 0.08333f * mPrimitive.mHeight + mPrimitive.mRadius * 0.25f * mPrimitive.mRadius;
        inertia.m[0][0] = fXX;
        inertia.m[2][2] = fXX;
        inertia.m[1][1] = mPrimitive.mRadius * 0.5f * mPrimitive.mRadius;
        break;
    }
    default:
    {
        float fSphere = mPrimitive.mRadius * 0.4f * mPrimitive.mRadius;
        inertia.m[0][0] = fSphere;
        inertia.m[1][1] = fSphere;
        inertia.m[2][2] = fSphere;
        break;
    }
    }
    inertia.m[0][1] = 0.0f;
    inertia.m[0][2] = 0.0f;
    inertia.m[0][3] = 0.0f;
    inertia.m[1][0] = 0.0f;
    inertia.m[1][2] = 0.0f;
    inertia.m[1][3] = 0.0f;
    inertia.m[2][0] = 0.0f;
    inertia.m[2][1] = 0.0f;
    inertia.m[2][3] = 0.0f;
    return inertia;
}

float CollisionBodyPrimitive::GetHeight() const
{
    return mPrimitive.mHeight;
}

CollisionBodyMesh::CollisionBodyMesh(const CollisionMesh* pMesh, const char* pcName, const PblMatrix& matrix,
                                     unsigned int uiParentHashName)
    : CollisionBody(pcName, matrix, uiParentHashName)
{
    mMesh = const_cast<CollisionMesh*>(pMesh);
    mMask = pMesh->Get8BitMask();
    bIsMesh = true;
}

bool CollisionBodyMesh::RayTest(const RedPose*, const PblVector3& vStart, const PblVector3& vEnd, float fLength)
{
    return mMesh->RayTest(vStart, vEnd, fLength);
}

float CollisionBodyMesh::RayHit(const RedPose*, const PblVector3& vStart, const PblVector3& vEnd, float fLength,
                                PblVector3* pNormal, float)
{
    return mMesh->RayHit(vStart, vEnd, fLength, pNormal);
}

void CollisionBodyMesh::Render(const PblMatrix& matrix) const
{
    mMesh->Render(matrix);
}

bool CollisionBodyMesh::ReceiveCollision(const PblMatrix& matrix, const CollisionPrimitive& primitive,
                                         CollisionObject* pObject, const PblMatrix& meshMatrix,
                                         CollisionObject* pMeshObject, Restrictor* pRestrictor) const
{
    CollisionMeshCache* pCache = NULL;
    if (!primitive.InitMeshCollision(matrix, mMesh, meshMatrix, pObject, pCache))
    {
        return false;
    }

    CollisionObject::sCollidingWithMesh = true;
    bool bCollided = false;
    PblVector3 vLastPos = pObject->GetPosition();
    if (pCache)
    {
        pCache->aClosest += Length(pCache->lastPos - vLastPos);
        pCache->lastPos = vLastPos;
    }

    float fClosest = 100000.0f;
    if (pCache)
    {
        fClosest = pCache->aClosest;
    }

    CollisionResult& result = CollisionModel::sCollisionResult;
    while (primitive.CollideMesh(matrix, mMesh, meshMatrix, result.mSeparationNormal, result.mOverlap, fClosest))
    {
        if (pObject->CollisionCallback(&result, pMeshObject, pRestrictor))
        {
            PblVector3 vPos = pObject->GetPosition();
            PblVector3 vMove = vPos - vLastPos;
            vLastPos = vPos;
            fClosest += Length(vMove);
            CollisionPrimitive::MoveMeshTestPos(vMove);
            bCollided = true;
        }
    }

    if (pCache)
    {
        pCache->aClosest = fClosest;
    }
    return bCollided;
}
