#include "PropModel.h"
#include "PebbleFL/Common/PblMatrix.h"
#include "PebbleFL/Common/PblChunk.h"
#include "PebbleFL/Common/PblFile.h"

class PblMatrix;
extern PblMatrix gMatrixIdentity;

class PropObjectMesh
{
public:
    static void ClearCache();
};

PblVector3 PropObject::GetPos()
{
    return gVectorUnitY * -16384.0f;
}

const PblMatrix& PropObject::GetMatrix()
{
    return gMatrixIdentity;
}

void PropModel::CreateCollisionObject(float, float, float)
{
}

PropObject::PropObject()
{
}

PropObject::~PropObject()
{
}

void PropObject::ClearObjectCaches()
{
    PropObjectMesh::ClearCache();
}

PropModel::PropModel()
    : mMaxDist(1000.0f),
      mFrequency(1.0f),
      mStiffness(0.0f)
{
}

PropModel::~PropModel()
{
}

void PropModel::ReadData(unsigned int uiHash, int iVersion, PblFileChunk& chunk)
{
    switch (uiHash)
    {
    case 0x2fb31c01:
        mFrequency = chunk._pFile->ReadFloat();
        break;
    case 0x39f85b7d:
        mMaxDist = chunk._pFile->ReadFloat();
        break;
    case 0x495f91ae:
        mStiffness = chunk._pFile->ReadFloat();
        break;
    }
}
