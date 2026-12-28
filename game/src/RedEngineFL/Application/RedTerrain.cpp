#include <d3dx9math.h>
#include "RedTerrain.h"
#include <new>
#include <math.h>
#include <string.h>

#include "PebbleFL/Common/PblChunk.h"
#include "PebbleFL/Common/PblFile.h"
#include "PebbleFL/Common/PblHashTable.h"
#include "PebbleFL/Common/PblVector.h"
#include "RedEngineFL/Memory/RedMemory.h"
#include "Battlefront2/Source/GameMemory.h"
#include "Battlefront2/Source/CollisionObject.h"
#include "Battlefront2/Source/CollisionManager.h"
#include "RedWater.h"

#include <float.h>

bool PointInSphere(const PblVector3& vPoint, const PblVector3& vCenter, float fRadius);

bool PointInSphere(const PblVector3& vPoint, const PblVector3& vCenter, float fRadius)
{
    return SquaredLength(vPoint - vCenter) < fRadius * fRadius;
}

static const float EPSILON = 0.001f;

static inline int Log2(int i)
{
    int iLog = -1;
    for (; i; i >>= 1)
    {
        ++iLog;
    }
    return iLog;
}

int RedTerrain::_iPointsPerDimensionLog2;

int RedTerrain::_iPatchesPerDimensionLog2;

int RedTerrain::_iHeightPatchesPerDimensionLog2;

int RedTerrain::_iPatchPointsPerDimensionLog2;

int RedTerrain::_iHeightPatchPointsPerDimensionLog2;

int RedTerrain::_iNumPointsLog2;

int RedTerrain::_iNumPatchesLog2;

int RedTerrain::_iNumHeightPatchesLog2;

int RedTerrain::_iNumHeightPatchPointsLog2;

int RedTerrain::_iPointsPerDimensionMask;

int RedTerrain::_iPatchesPerDimensionMask;

int RedTerrain::_iHeightPatchesPerDimensionMask;

int RedTerrain::_iPatchPointsPerDimensionMask;

int RedTerrain::_iHeightPatchPointsPerDimensionMask;

int RedTerrain::_iNumPointsMask;

int RedTerrain::_iNumPatchesMask;

int RedTerrain::_iNumHeightPatchesMask;

int RedTerrain::_iNumHeightPatchPointsMask;

int RedTerrain::_iNumLayers;

int RedTerrain::_iNumDecalTextures;

int RedTerrain::_iNumDecalTiles;

float RedTerrain::_fHeightScale;

float RedTerrain::_fHeightMax;

float RedTerrain::_fHeightMin;

float RedTerrain::_fMetersPerPoint;

float RedTerrain::_fPointsPerMeter;

float RedTerrain::_fTerrainCenterX;

float RedTerrain::_fTerrainCenterZ;

unsigned char* RedTerrain::_puiHeight;

unsigned int* RedTerrain::_puiScorch;

unsigned char* RedTerrain::_puiLuminosity;

unsigned int RedTerrain::_uiDetailTextureHash;

float RedTerrain::_fLayerMetersPerTexture[16];

unsigned int RedTerrain::_uiLayerTextureHash[16];

unsigned int RedTerrain::_uiDecalTextureHash[16];

float RedTerrain::_uiLayerTextureRotation[16];

unsigned char RedTerrain::_uiLayerTextureOrientation[16];

RedTerrain::DecalTile* RedTerrain::_pDecalTile;

bool RedTerrain::_bTreeHoles;

bool RedTerrain::RenderDetail = true;

RedTerrain::HeightExpand* RedTerrain::_pHeightExpand;

RedTerrain::HeightMinMax* RedTerrain::_pHeightMinMax;

bool RedTerrain::mTerrainColorDarkeningFlag;

unsigned char* RedTerrain::_Foliage;

int RedTerrain::_iPointsPerDimension;

int RedTerrain::_iPatchesPerDimension;

int RedTerrain::_iHeightPatchesPerDimension;

int RedTerrain::_iPatchPointsPerDimension;

int RedTerrain::_iHeightPatchPointsPerDimension;

int RedTerrain::_iNumPoints;

int RedTerrain::_iNumPatches;

int RedTerrain::_iNumHeightPatches;

int RedTerrain::_iNumPatchPoints;

int RedTerrain::_iNumHeightPatchPoints;

bool sForceHiDetail;

float RedTerrain::GetHeight(int iX, int iZ)
{
    if (!_bEnable)
    {
        return -1000.0f;
    }
    return (float)RedTerrain::GetHeightUnscaled(iX, iZ) * _fHeightScale;
}

RedTerrain::Hole::Hole() : TreeGridObject(-1)
{
    SetObjectData(0, COLL_HOLE);
    iNumPlanes = 0;
    aPlanes = 0;
}

float RedTerrain::GetHoleHeight(float fX, float fZ)
{
    const PblVector3 vPos(fX, GetInterpolatedHeight(fX, fZ), fZ);
    if (PointInHole(vPos))
    {
        return -300.0f;
    }
    return vPos.y;
}

float RedTerrain::GetInterpolatedHeight(float fX, float fZ)
{
    const float fMax = (float)(_iPointsPerDimension - 1) * _fMetersPerPoint;
    const float fPosX = Clamp(fX + _fTerrainCenterX, 0.0f, fMax);
    const float fPosZ = Clamp(fZ + _fTerrainCenterZ, 0.0f, fMax);

    const float fGridX = fPosX * _fPointsPerMeter;
    const float fGridZ = fPosZ * _fPointsPerMeter;
    const int iX = (int)fGridX;
    const int iZ = (int)fGridZ;
    const float fFracX = fGridX - (float)iX;
    const float fFracZ = fGridZ - (float)iZ;

    if (iZ & 1)
    {
        if (1.0f - fFracZ > fFracX)
        {
            const float fH0 = GetHeight(iX, iZ);
            const float fH = (GetHeight(iX + 1, iZ) - fH0) * fFracX + fH0;
            return fH + (GetHeight(iX, iZ + 1) - fH0) * fFracZ;
        }
        const float fH0 = GetHeight(iX + 1, iZ + 1);
        const float fH = (GetHeight(iX, iZ + 1) - fH0) * (1.0f - fFracX) + fH0;
        return fH + (GetHeight(iX + 1, iZ) - fH0) * (1.0f - fFracZ);
    }
    if (fFracZ > fFracX)
    {
        const float fH0 = GetHeight(iX, iZ + 1);
        const float fH = (GetHeight(iX + 1, iZ + 1) - fH0) * fFracX + fH0;
        return fH + (GetHeight(iX, iZ) - fH0) * (1.0f - fFracZ);
    }
    const float fH0 = GetHeight(iX + 1, iZ);
    const float fH = (GetHeight(iX + 1, iZ + 1) - fH0) * fFracZ;
    return fH + ((GetHeight(iX, iZ) - fH0) * (1.0f - fFracX) + fH0);
}

float RedTerrain::GetInterpolatedLight(float fX, float fZ)
{
    const float fHalf = _fMetersPerPoint * 0.5f;
    const int iZ = (int)((fZ - fHalf + _fTerrainCenterZ) * _fPointsPerMeter + 0.5f);
    const float fFracZ = (fZ - ((float)iZ * _fMetersPerPoint - _fTerrainCenterZ)) * _fPointsPerMeter;

    const float fL00 = GetLight(fX - fHalf, fZ - fHalf);
    const float fL10 = GetLight(fX + fHalf, fZ - fHalf);
    const float fL01 = GetLight(fX - fHalf, fZ + fHalf);
    const float fL11 = GetLight(fX + fHalf, fZ + fHalf);

    const int iX = (int)((fX - fHalf + _fTerrainCenterX) * _fPointsPerMeter + 0.5f);
    const float fFracX = (fX - ((float)iX * _fMetersPerPoint - _fTerrainCenterX)) * _fPointsPerMeter;
    const float fA = (fL01 - fL00) * fFracZ + fL00;
    const float fB = (fL11 - fL10) * fFracZ + fL10;
    return (fB - fA) * fFracX + fA;
}

const PblVector3 RedTerrain::GetInterpolatedNormal(float fX, float fZ)
{
    const float fMax = (float)(_iPointsPerDimension - 1) * _fMetersPerPoint;
    float fPosX = fX + _fTerrainCenterX;
    if (fPosX < 0.0f)
    {
        fPosX = 0.0f;
    }
    else if (fPosX > fMax)
    {
        fPosX = fMax;
    }
    float fPosZ = fZ + _fTerrainCenterZ;
    if (fPosZ < 0.0f)
    {
        fPosZ = 0.0f;
    }
    else if (fPosZ > fMax)
    {
        fPosZ = fMax;
    }

    const float fGridX = fPosX * _fPointsPerMeter;
    const float fGridZ = fPosZ * _fPointsPerMeter;
    const int iX = (int)fGridX;
    const int iZ = (int)fGridZ;
    const float fFracX = fGridX - (float)iX;
    const float fFracZ = fGridZ - (float)iZ;
    const float fM = _fMetersPerPoint;

    if (iZ & 1)
    {
        if (1.0f - fFracZ > fFracX)
        {
            const PblVector3 p0(0.0f, GetHeight(iX, iZ), 0.0f);
            const PblVector3 a = PblVector3(fM, GetHeight(iX + 1, iZ), 0.0f) - p0;
            const PblVector3 b = PblVector3(0.0f, GetHeight(iX, iZ + 1), fM) - p0;
            return Normalize(CrossProduct(b, a));
        }
        else
        {
            const PblVector3 p0(fM, GetHeight(iX + 1, iZ + 1), fM);
            const PblVector3 a = PblVector3(0.0f, GetHeight(iX, iZ + 1), fM) - p0;
            const PblVector3 b = PblVector3(fM, GetHeight(iX + 1, iZ), 0.0f) - p0;
            return Normalize(CrossProduct(b, a));
        }
    }
    else if (fFracZ > fFracX)
    {
        const PblVector3 p0(0.0f, GetHeight(iX, iZ + 1), fM);
        const PblVector3 a = PblVector3(0.0f, GetHeight(iX, iZ), 0.0f) - p0;
        const PblVector3 b = PblVector3(fM, GetHeight(iX + 1, iZ + 1), fM) - p0;
        return Normalize(CrossProduct(b, a));
    }
    else
    {
        const PblVector3 p0(fM, GetHeight(iX + 1, iZ), 0.0f);
        const PblVector3 a = PblVector3(fM, GetHeight(iX + 1, iZ + 1), fM) - p0;
        const PblVector3 b = PblVector3(0.0f, GetHeight(iX, iZ), 0.0f) - p0;
        return Normalize(CrossProduct(b, a));
    }
}

float RedTerrain::GetLight(float fX, float fZ)
{
    const int iX = (int)((fX + _fTerrainCenterX) * _fPointsPerMeter + 0.5f);
    const int iZ = (int)((fZ + _fTerrainCenterZ) * _fPointsPerMeter + 0.5f);
    return (float)_puiLuminosity[iX * _iPointsPerDimension + iZ] * (1.0f / 255.0f);
}

bool RedTerrain::PointInHole(const PblVector3& vPos)
{
    if (!_bEnable)
    {
        return false;
    }

    static PblVector3 vLastPos(FLT_MAX, FLT_MAX, FLT_MAX);

    static bool bLastInHole;
    if (vPos == vLastPos)
    {
        return bLastInHole;
    }
    vLastPos = vPos;
    bLastInHole = false;

    const int iX = (int)((vPos.x + _fTerrainCenterX) * _fPointsPerMeter);
    const int iZ = (int)((vPos.z + _fTerrainCenterZ) * _fPointsPerMeter);
    const int iPatch = (iX >> _iHeightPatchPointsPerDimensionLog2) +
                       ((iZ >> _iHeightPatchPointsPerDimensionLog2) << _iHeightPatchesPerDimensionLog2);
    const unsigned char uiHoles = _pHeightExpand[iPatch].uiFlags & 0xf;
    if (!uiHoles)
    {
        return false;
    }
    const int iQuadrant = ((iX >> (_iHeightPatchPointsPerDimensionLog2 - 1)) & 1) |
                          ((iZ >> (_iHeightPatchPointsPerDimensionLog2 - 2)) & 2);
    if (!(uiHoles & (1 << iQuadrant)))
    {
        return false;
    }

    if (_bTreeHoles)
    {
        HoleCallbackData data;
        data.vPoint = vPos;
        data.fRadius = 0.01f;
        data.pbInHole = &bLastInHole;
        CollisionManager::GetTreeGrid()->CallbackOnSphere(vPos, 0.01f, RedTerrain::PointInHoleCallback, &data);
    }
    else
    {
        for (PblList<Hole>::Itor it = _HoleList.Begin(); it; ++it)
        {
            Hole* pHole = it;
            if (PointInSphere(vPos, pHole->GetCollisionCenter(), pHole->GetCollisionRadius()) &&
                PointInVolume(vPos, pHole->aPlanes, pHole->iNumPlanes))
            {
                bLastInHole = true;
                return true;
            }
        }
    }
    return bLastInHole;
}

bool PointInVolume(const PblVector3& vPoint, const PblVector4* aPlanes, int iNumPlanes)
{
    for (int i = 0; i < iNumPlanes; ++i)
    {
        if (aPlanes[i].y * vPoint.y + aPlanes[i].x * vPoint.x + aPlanes[i].z * vPoint.z + aPlanes[i].w > 0.0f)
        {
            return false;
        }
    }
    return true;
}

void RedTerrain::ProcessHoles(void (__cdecl *callback)(void*))
{
    if (!_bTreeHoles)
    {
        return;
    }
    for (PblList<Hole>::Itor it = _HoleList.Begin(); it; ++it)
    {
        Hole* pHole = it;
        callback(pHole);
    }
}

float RedTerrain::RayHit(const PblVector3& vStart, const PblVector3& vEnd, float fA, float fB)
{
    if (!_bEnable)
    {
        return 1.0f;
    }

    const float fDeltaX = vStart.x - vEnd.x;
    const float fDeltaZ = vStart.z - vEnd.z;
    if ((fDeltaX < 0.0f ? -fDeltaX : fDeltaX) < EPSILON && (fDeltaZ < 0.0f ? -fDeltaZ : fDeltaZ) < EPSILON)
    {
        if (vEnd.y >= vStart.y)
        {
            return 1.0f;
        }
        const float fHeight = GetInterpolatedHeight(vStart.x, vStart.z);
        if (fHeight > vStart.y)
        {
            return 1.0f;
        }
        const float fT = (fHeight - vStart.y) / (vEnd.y - vStart.y);
        if (fT > 1.0f)
        {
            return 1.0f;
        }
        if (PointInHole(PblVector3(vStart.x, fHeight, vStart.z)))
        {
            return 1.0f;
        }
        return fT;
    }

    bool bAbove = true;
    if (GetInterpolatedHeight(vStart.x, vStart.z) > vStart.y)
    {
        bAbove = false;
    }
    return _RayHit(vStart, vEnd, fA, fB, bAbove);
}

void RedTerrain::Read(PblFileChunk& chunk)
{
    const int iHeap = GameMemory::RunTimeHeap;
    DecalTile* pDecalTile = 0;
    HeightExpand* pHeightExpand = 0;
    HeightMinMax* pHeightMinMax = 0;
    unsigned char* pHeight = 0;
    char acName[256];

    for (int i = 0; i < 16; ++i)
    {
        _uiLayerTextureOrientation[i] = 0;
        _uiLayerTextureRotation[i] = 0;
    }

    while (!chunk.IsDone())
    {
        PblFileChunk child = chunk.ReadNextChild();
        PblFile* pFile = child._pFile;
        switch (child._iId)
        {
        case CHUNK_ID('I', 'N', 'F', 'O'):
        {
            _bEnable = true;
            _fMetersPerPoint = pFile->ReadFloat();
            _fHeightScale = pFile->ReadFloat();
            _fHeightMin = pFile->ReadFloat();
            _fHeightMax = pFile->ReadFloat();
            _iPointsPerDimension = pFile->Read16();
            _iPatchPointsPerDimension = pFile->Read16();
            _iHeightPatchPointsPerDimension = pFile->Read16();
            _iNumLayers = pFile->Read16();
            _iNumDecalTextures = pFile->Read16();
            _iNumDecalTiles = pFile->Read16();

            _iPatchesPerDimension = _iPointsPerDimension / _iPatchPointsPerDimension;
            _iHeightPatchesPerDimension = _iPointsPerDimension / _iHeightPatchPointsPerDimension;
            _iNumPoints = _iPointsPerDimension * _iPointsPerDimension;
            _iNumPatches = _iPatchesPerDimension * _iPatchesPerDimension;
            _iNumHeightPatches = _iHeightPatchesPerDimension * _iHeightPatchesPerDimension;
            _iNumPatchPoints = (_iPatchPointsPerDimension + 1) * (_iPatchPointsPerDimension + 1);
            _iNumHeightPatchPoints = _iHeightPatchPointsPerDimension * _iHeightPatchPointsPerDimension;

            _iPointsPerDimensionLog2 = Log2(_iPointsPerDimension);
            _iPatchesPerDimensionLog2 = Log2(_iPatchesPerDimension);
            _iHeightPatchesPerDimensionLog2 = Log2(_iHeightPatchesPerDimension);
            _iPatchPointsPerDimensionLog2 = Log2(_iPatchPointsPerDimension);
            _iHeightPatchPointsPerDimensionLog2 = Log2(_iHeightPatchPointsPerDimension);
            _iNumPointsLog2 = Log2(_iNumPoints);
            _iNumPatchesLog2 = Log2(_iNumPatches);
            _iNumHeightPatchesLog2 = Log2(_iNumHeightPatches);
            _iNumHeightPatchPointsLog2 = Log2(_iNumHeightPatchPoints);

            _iPointsPerDimensionMask = _iPointsPerDimension - 1;
            _iPatchesPerDimensionMask = _iPatchesPerDimension - 1;
            _iHeightPatchesPerDimensionMask = _iHeightPatchesPerDimension - 1;
            _iPatchPointsPerDimensionMask = _iPatchPointsPerDimension - 1;
            _iHeightPatchPointsPerDimensionMask = _iHeightPatchPointsPerDimension - 1;
            _iNumPointsMask = _iNumPoints - 1;
            _iNumPatchesMask = _iNumPatches - 1;
            _iNumHeightPatchesMask = _iNumHeightPatches - 1;
            _iNumHeightPatchPointsMask = _iNumHeightPatchPoints - 1;

            _fPointsPerMeter = 1.0f / _fMetersPerPoint;
            _fTerrainCenterX = (float)_iPointsPerDimension * _fMetersPerPoint * 0.5f;
            _fTerrainCenterZ = _fTerrainCenterX - _fMetersPerPoint;

            const int iOldHeap = RedSetCurrentHeap(iHeap);
            pHeightExpand = new HeightExpand[_iNumHeightPatches];
            mTerrainBytesUsed += _iNumHeightPatches * sizeof(HeightExpand);
            pHeightMinMax = new HeightMinMax[_iNumHeightPatches];
            mTerrainBytesUsed += _iNumHeightPatches * sizeof(HeightMinMax);
            pHeight = new unsigned char[_iPointsPerDimension * _iPointsPerDimension];
            mTerrainBytesUsed += _iPointsPerDimension * _iPointsPerDimension;
            unsigned int* puiScorch =
                new unsigned int[_iPointsPerDimension * _iPointsPerDimension / 4u];
            mTerrainBytesUsed += _iPointsPerDimension * _iPointsPerDimension * sizeof(unsigned int) / 4;
            if (_iNumDecalTiles)
            {
                pDecalTile = new DecalTile[_iNumDecalTiles];
                mTerrainBytesUsed += _iNumDecalTiles * sizeof(DecalTile);
            }
            else
            {
                pDecalTile = 0;
            }
            RedSetCurrentHeap(iOldHeap);

            _pHeightExpand = pHeightExpand;
            _pDecalTile = pDecalTile;
            _pHeightMinMax = pHeightMinMax;
            _puiHeight = pHeight;
            _puiScorch = puiScorch;
            for (int i = 0; i < (int)(_iPointsPerDimension * _iPointsPerDimension / 4u); ++i)
            {
                puiScorch[i] = 0;
            }
            break;
        }

        case CHUNK_ID('H', 'E', 'X', 'P'):
            for (int i = 0; i < _iNumHeightPatches; ++i)
            {
                pHeightExpand[i].uiShift = pFile->Read8();
                pHeightExpand[i].uiFlags = pFile->Read8();
                pHeightExpand[i].iOffset = pFile->Read16();
                pHeightMinMax[i].iMin = pFile->Read16();
                pHeightMinMax[i].iMax = pFile->Read16();
            }
            break;

        case CHUNK_ID('H', 'G', 'T', '8'):
        {
            unsigned char* p = pHeight;
            unsigned char* const pEnd = pHeight + _iNumPoints;
            while (p < pEnd)
            {
                const unsigned char uiCount = pFile->Read8();
                int iRun;
                if (uiCount & 0x80)
                {
                    const unsigned char uiValue = pFile->Read8();
                    iRun = uiCount - 127;
                    memset(p, uiValue, iRun);
                }
                else
                {
                    iRun = uiCount + 1;
                    pFile->ReadData(p, iRun);
                }
                p += iRun;
            }
            break;
        }

        case CHUNK_ID('L', 'U', 'M', 'I'):
        {
            const int iSize = child._iSize;
            const int iOldHeap = RedSetCurrentHeap(iHeap);
            unsigned char* pLum = new unsigned char[iSize];
            mTerrainBytesUsed += iSize;
            RedSetCurrentHeap(iOldHeap);
            _puiLuminosity = pLum;
            pFile->ReadData(pLum, iSize);
            break;
        }

        case CHUNK_ID('F', 'O', 'L', 'G'):
        {
            const int iSize = pFile->Read32();
            const int iOldHeap = RedSetCurrentHeap(iHeap);
            _Foliage = new unsigned char[iSize];
            RedSetCurrentHeap(iOldHeap);
            mTerrainBytesUsed += iSize;
            pFile->ReadData(_Foliage, iSize);
            break;
        }

        case CHUNK_ID('D', 'C', 'A', 'L'):
            for (int i = 0; i < _iNumDecalTiles; ++i)
            {
                DecalTile& tile = pDecalTile[i];
                tile.uiGridX = pFile->Read8();
                tile.uiGridZ = pFile->Read8();
                tile.uiTextureIndex = pFile->Read8();
                pFile->Read8();
                pFile->Read8();
                pFile->Read8();
                pFile->Read8();
                pFile->Read8();
                tile.uiLLv = pFile->Read16();
                tile.uiLLu = pFile->Read16();
                tile.uiLRv = pFile->Read16();
                tile.uiLRu = pFile->Read16();
                tile.uiULv = pFile->Read16();
                tile.uiULu = pFile->Read16();
                tile.uiURv = pFile->Read16();
                tile.uiURu = pFile->Read16();
            }
            break;

        case CHUNK_ID('S', 'C', 'A', 'L'):
            for (int i = 0; i < _iNumLayers; ++i)
            {
                _fLayerMetersPerTexture[i] = pFile->ReadFloat();
            }
            break;

        case CHUNK_ID('W', 'A', 'T', 'R'):
            RedWater::Read(child);
            break;

        case CHUNK_ID('L', 'T', 'E', 'X'):
            for (int i = 0; i < _iNumLayers; ++i)
            {
                child.ReadString(acName, sizeof(acName));
                _uiLayerTextureHash[i] = PblHash(acName);
            }
            break;

        case CHUNK_ID('D', 'T', 'E', 'X'):
            for (int i = 0; i < _iNumLayers; ++i)
            {
                child.ReadString(acName, sizeof(acName));
                _uiDecalTextureHash[i] = PblHash(acName);
            }
            break;

        case CHUNK_ID('D', 'T', 'L', 'X'):
            child.ReadString(acName, sizeof(acName));
            _uiDetailTextureHash = PblHash(acName);
            break;

        case CHUNK_ID('P', 'C', 'H', 'S'):
            _ReadPatchInfo(child);
            break;

        case CHUNK_ID('A', 'X', 'I', 'S'):
            for (int i = 0; i < _iNumLayers; ++i)
            {
                _uiLayerTextureOrientation[i] = pFile->Read8();
            }
            break;

        case CHUNK_ID('C', 'U', 'T', 'S'):
            while (!child.IsDone())
            {
                PblFileChunk cut = child.ReadNextChild();
                if (cut._iId == CHUNK_ID('I', 'N', 'F', 'O'))
                {
                    _bTreeHoles = cut._pFile->Read32() > 10;
                }
                else if (cut._iId == CHUNK_ID('C', 'U', 'T', 'R'))
                {
                    int iOldHeap = RedSetCurrentHeap(iHeap);
                    Hole* pHole = new Hole;
                    mTerrainBytesUsed += sizeof(Hole);
                    RedSetCurrentHeap(iOldHeap);

                    while (!cut.IsDone())
                    {
                        PblFileChunk part = cut.ReadNextChild();
                                                if (part._iId == CHUNK_ID('I', 'N', 'F', 'O'))
                        {
                            pHole->iNumPlanes = part._pFile->Read32();
                            const float fRadius = part._pFile->ReadFloat();
                            PblVector3 vCenter;
                            vCenter.x = part._pFile->ReadFloat();
                            vCenter.y = part._pFile->ReadFloat();
                            vCenter.z = part._pFile->ReadFloat();
                            pHole->SetCollisionCenter(vCenter);
                            pHole->SetCollisionRadius(fRadius);

                            iOldHeap = RedSetCurrentHeap(iHeap);
                            pHole->aPlanes = new PblVector4[pHole->iNumPlanes];
                            mTerrainBytesUsed += pHole->iNumPlanes * sizeof(PblVector4);
                            RedSetCurrentHeap(iOldHeap);
                        }
                        else if (part._iId == CHUNK_ID('P', 'L', 'N', 'S'))
                        {
                            for (int i = 0; i < pHole->iNumPlanes; ++i)
                            {
                                pHole->aPlanes[i].x = part._pFile->ReadFloat();
                                pHole->aPlanes[i].y = part._pFile->ReadFloat();
                                pHole->aPlanes[i].z = part._pFile->ReadFloat();
                                pHole->aPlanes[i].w = part._pFile->ReadFloat();
                            }
                        }
                    }

                    _HoleList.Add(&pHole->node, pHole);
                    if (_bTreeHoles)
                    {
                        CollisionManager::GetTreeGrid()->Add(
                            pHole, pHole->GetCollisionCenter(), pHole->GetCollisionRadius() * 2.0f);
                    }
                }
            }
            break;
        }
    }
}

void RedTerrain::SetForceHiDetail(bool bForce)
{
    sForceHiDetail = bForce;
}

float RedTerrain::_RayHit(const PblVector3& vStart, const PblVector3& vEnd, float fTolerance)
{
    float fBase = 0.0f;
    float fStep = 0.5f;
    PblVector3 vFrom = vStart;
    PblVector3 vTo = vEnd;
    const float fTolerance2 = fTolerance * fTolerance;

    while (SquaredLength(vFrom - vTo) > fTolerance2)
    {
        const PblVector3 vMid = (vTo + vFrom) * 0.5f;
        const float fAbove = GetInterpolatedHeight(vMid.x, vMid.z) - vMid.y;
        if (fAbove > fTolerance)
        {
            vTo = vMid;
        }
        else if (-fTolerance > fAbove)
        {
            vFrom = vMid;
            fBase += fStep;
        }
        else
        {
            break;
        }
        fStep *= 0.5f;
    }
    return fStep + fBase;
}

float RedTerrain::_RayHit(const PblVector3& vStart, const PblVector3& vEnd, float fA, float fB, bool& bAbove)
{
    if (SquaredLengthXZ(vStart - vEnd) > fB * fB)
    {
        const float fFirst = _RayHit(vStart, (vEnd + vStart) * 0.5f, fA, fB, bAbove);
        if (1.0f > fFirst)
        {
            return fFirst * 0.5f;
        }
        return _RayHit((vEnd + vStart) * 0.5f, vEnd, fA, fB, bAbove) * 0.5f + 0.5f;
    }

    if (GetInterpolatedHeight(vEnd.x, vEnd.z) > vEnd.y)
    {
        if (bAbove)
        {
            const float fT = _RayHit(vStart, vEnd, fA);
            if (!PointInHole(Interpolate(vStart, vEnd, fT)))
            {
                return fT;
            }
        }
        bAbove = false;
    }
    else
    {
        bAbove = true;
    }
    return 1.0f;
}

void RedTerrain::Reset()
{
    _bEnable = false;
    _HoleList.Clear();
    mTerrainBytesUsed = 0;
}

template void PblList<RedTerrain::Hole>::Clear();

int RedTerrain::GetHeightUnscaled(int iX, int iZ)
{
    const int iPatch =
        ((iX & RedTerrain::_iPointsPerDimensionMask) >> RedTerrain::_iHeightPatchPointsPerDimensionLog2) +
        (((iZ & RedTerrain::_iPointsPerDimensionMask) >> RedTerrain::_iHeightPatchPointsPerDimensionLog2)
         << RedTerrain::_iHeightPatchesPerDimensionLog2);
    const RedTerrain::HeightExpand& expand = RedTerrain::_pHeightExpand[iPatch];
    const unsigned char* puiPatch =
        RedTerrain::_puiHeight + (iPatch << RedTerrain::_iNumHeightPatchPointsLog2);
    const int iPoint = (iX & RedTerrain::_iHeightPatchPointsPerDimensionMask) +
                       ((iZ & RedTerrain::_iHeightPatchPointsPerDimensionMask)
                        << RedTerrain::_iHeightPatchPointsPerDimensionLog2);
    return (puiPatch[iPoint] << expand.uiShift) + expand.iOffset;
}

bool RedTerrain::PointInHoleCallback(const TreeGridObject* pObject, TreeGridCallbackData* pData, float& fDist)
{
    const RedTerrain::Hole* pHole = (const RedTerrain::Hole*)pObject;
    HoleCallbackData* pHoleData = (HoleCallbackData*)pData;
    if (PointInVolume(pHoleData->vPoint, pHole->aPlanes, pHole->iNumPlanes))
    {
        *pHoleData->pbInHole = true;
        return false;
    }
    return true;
}

PblList<RedTerrain::Hole> RedTerrain::_HoleList;

bool RedTerrain::_bEnable;

int RedTerrain::mTerrainBytesUsed;
