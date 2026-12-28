extern "C" { extern int g_r0PopLog; void Stage2Log(const char*, ...); }
#include <string.h>

#include "GameModel.h"
#include "PebbleFL/Common/PblChunk.h"
#include "PebbleFL/Common/PblFile.h"
#include "PebbleFL/Common/PblVector.h"
#include "RedEngineFL/Application/pc/pcRedDebug.h"
#include "RedEngineFL/Graphics/PC/pcRedRenderer.h"
#include "RedEngineFL/Graphics/RedCamera.h"
#include "RedEngineFL/Graphics/RedColor.h"
#include "RedEngineFL/Graphics/RedModel.h"
#include "RedEngineFL/Graphics/RedSkeleton.h"

extern bool sLoadLowDetailModels;

PblHashTable<GameModel, 1024> GameModel::_HashTable;

GameModel::GameModel()
{
    for (int i = 3; i >= 0; --i)
    {
        _mLod[i] = 0;
    }
    _mModel = 0;
    for (int i = 3; i >= 0; --i)
    {
        _iLodCost[i] = 0;
    }
}

void GameModel::Render(unsigned char lod, float fAlpha, const PblMatrix* pMatrix, const RedPose* pPose,
                       const RedColor& color, unsigned int uiFlags, RedShadingPose* pShadingPose) const
{
    const RedModel* pModel = _mLod[lod];
    if (!pModel)
    {
        pModel = _mLod[0];
    }
    if (!pModel)
    {
        pModel = _mLod[1];
    }
    if (!pModel)
    {
        pModel = _mLod[2];
    }
    if (!pModel)
    {
        return;
    }

    pModel->Render(pMatrix, pPose,
                   fAlpha < 1.0f ? RedColor(color, (unsigned char)(int)((float)color.a * fAlpha)) : color,
                   uiFlags, pShadingPose);
}

void GameModel::PrintDebugInfo(const RedModel* pModel, const PblVector3& vPos)
{
    const PblMatrix& mCamera = RedRenderer::GetCamera()->GetMatrix();
    const PblVector3 vForward(-mCamera.m[2][0], -mCamera.m[2][1], -mCamera.m[2][2]);
    float fDist = DotProduct(vPos - mCamera.GetTranslation(), vForward);
    if (fDist > 0.0f && fDist < 100.0f)
    {
        int iNumVtx = pModel->_uiNumStripVtx;
        RedColor color = { 0xff, 0xff, 0xff, 0xff };
        if (iNumVtx > 100)
        {
            if (iNumVtx > 1000)
            {
                color = RedColor::RED;
            }
            else if (iNumVtx > 500)
            {
                color = RedColor::YELLOW;
            }
            RedDebug::SetPrintfData(color, RedGlyphCacheElement::TEXT_STYLE_SHADOW);
            RedDebug::Printf3D(vPos, "V:%d", iNumVtx);
        }

        int iNumSegments = pModel->_iNumSegments;
        if (iNumSegments > 6)
        {
            color = RedColor::RED;
        }
        else if (iNumSegments > 4)
        {
            color = RedColor::YELLOW;
        }
        else
        {
            color = RedColor::WHITE;
        }
        RedDebug::SetPrintfData(color, RedGlyphCacheElement::TEXT_STYLE_SHADOW);
        PblVector3 vText = vPos + PblVector3(0.0f, fDist * 0.02f + 0.5f, 0.0f);
        RedDebug::Printf3D(vText, "S:%d", iNumSegments);
    }
}

bool GameModel::_Read(PblFileChunk& chunk)
{
    char acName[256];
    char acModel[256];
    char r0Lowd[64] = "";

    while (!chunk.IsDone())
    {
        PblFileChunk child = chunk.ReadNextChild();
        switch (child._iId)
        {
        case CHUNK_ID('L', 'O', 'D', '2'):
            child.ReadString(acModel, 256);
            _mLod[2] = RedModel::_HashTable.Find(PblHash(acModel));
            _iLodCost[2] = child._pFile->Read32();
            if (!_mLod[0] && !_mLod[1])
            {
                _mModel = _mLod[2];
            }
            break;

        case CHUNK_ID('L', 'O', 'D', '1'):
            child.ReadString(acModel, 256);
            _mLod[1] = RedModel::_HashTable.Find(PblHash(acModel));
            _iLodCost[1] = child._pFile->Read32();
            if (!_mLod[0])
            {
                _mModel = _mLod[1];
            }
            break;

        case CHUNK_ID('L', 'O', 'D', '0'):
            child.ReadString(acModel, 256);
            _mLod[0] = RedModel::_HashTable.Find(PblHash(acModel));
            _mModel = _mLod[0];
            _iLodCost[0] = child._pFile->Read32();
            break;

        case CHUNK_ID('L', 'O', 'W', 'D'):
            child.ReadString(acModel, 256);
            strncpy(r0Lowd, acModel, 63); r0Lowd[63] = 0;
            if (!sLoadLowDetailModels)
            {
                _mLod[3] = RedModel::_HashTable.Find(PblHash(acModel));
                _iLodCost[3] = child._pFile->Read32();
            }
            break;

        case CHUNK_ID('N', 'A', 'M', 'E'):
            child.ReadString(acName, 256);
            _uiNameHash = PblHash(acName);
            if (_HashTable.Find(_uiNameHash))
            {
                return false;
            }
            _HashTable.Store(_uiNameHash, this);
            break;

        case CHUNK_ID('I', 'N', 'F', 'O'):
        {
            _iLodType = child._pFile->Read32();
            _fLodBias = child._pFile->ReadFloat();
            mClothCount = child._pFile->Read32();
            unsigned int i;
            for (i = 0; i < mClothCount; ++i)
            {
                child.ReadString(acName, 256);
                mClothList[i] = PblHash(acName);
            }
            for (i = mClothCount; i < 8; ++i)
            {
                mClothList[i] = 0;
            }
            break;
        }
        }
    }

    _strnicmp(acName, "coll_", 5);
    _pSkeleton = (RedSkeleton*)RedSkeleton::Find(_uiNameHash);
    if (_strnicmp(acName, "coll_", 5) != 0)
    {
        _mLodData = ModelLodData(_iLodType, _mLod[0], _mLod[1], _mLod[2], _mLod[3]);
        if (g_r0PopLog)
            Stage2Log("R0POPMODEL %s lod=%d%d%d%d lowd=%s%s type=%d bias=%.2f", acName, _mLod[0] != 0, _mLod[1] != 0, _mLod[2] != 0, _mLod[3] != 0,
                      r0Lowd[0] ? r0Lowd : "-", (r0Lowd[0] && !_mLod[3]) ? " MISSING" : "", _iLodType, (double)_fLodBias);
    }
    else
    {
        _mLodData = NoLodData();
    }

    if (!_mLod[0])
    {
        _mLod[0] = _mLod[1] ? _mLod[1] : _mLod[2];
    }
    if (!_mLod[1])
    {
        _mLod[1] = _mLod[2] ? _mLod[2] : _mLod[0];
    }
    if (!_mLod[2])
    {
        _mLod[2] = _mLod[1] ? _mLod[1] : _mLod[0];
    }
    if (!_mLod[0])
    {
        _mLod[0] = _mLod[3];
    }
    if (!_mLod[1])
    {
        _mLod[1] = _mLod[3];
    }
    if (!_mLod[2])
    {
        _mLod[2] = _mLod[3];
    }
    return true;
}

void GameModel::Read(PblFileChunk& chunk)
{
    GameModel* pModel = new GameModel;
    if (!pModel->_Read(chunk))
    {
        delete pModel;
    }
}
