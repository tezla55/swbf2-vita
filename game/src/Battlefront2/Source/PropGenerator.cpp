#include "PebbleFL/Common/PblMath.h"
#include "PropGenerator.h"
#include "PebbleFL/Common/PblVector.h"

#include <float.h>
#include <math.h>

#include "CameraManager.h"
#include "PropModelMesh.h"
#include "PebbleFL/Common/PblChunk.h"
#include "PebbleFL/Common/PblFile.h"
#include "RedEngineFL/Application/RedTerrain.h"
#include "RedEngineFL/Graphics/RedCamera.h"
#include "RedEngineFL/Application/RedPath.h"
#include "PebbleFL/Common/PblRandom.h"
#include "Entity.h"

PblMatrix DirectionMatrix(const PblVector3& vDir, const PblVector3& vUp, const PblVector3& vPos);

namespace PropGenerator
{

PropClusterInfo* mClusterMap;

float mClusterCellWidth;

PropCluster** mClusterObjectArray;

int mNumClusterObjects;

int mClusterMapWidth;

bool mInitFlag;

bool mLoaded;

PropLayer mPropLayers[4];

PblMatrix m_amCamera[1];

PropGeneratorThread mThread;

unsigned int mSeed;

float mLayerCellWidthAspect;

int mLayerMapWidth;

float mLayerCellWidth;

float mClusterCellWidthAspect;
}

static const float mRandValues[256] = {
    0.288184f, 0.826782f, 0.788031f, 0.086964f, 0.348232f, 0.374394f,
    0.593966f, 0.67877f, 0.297205f, 0.563011f, 0.270326f, 0.445829f,
    0.346563f, 0.373405f, 0.109531f, 0.276601f, 0.580298f, 0.395091f,
    0.53165f, 0.636767f, 0.132068f, 0.081265f, 0.70544f, 0.136522f,
    0.909862f, 0.229348f, 0.975774f, 0.790865f, 0.582175f, 0.997894f,
    0.552188f, 0.064337f, 0.378356f, 0.154947f, 0.7062f, 0.030019f,
    0.874316f, 0.635953f, 0.493055f, 0.845912f, 0.404209f, 0.739388f,
    0.263503f, 0.001823f, 0.988716f, 0.538189f, 0.481244f, 0.039883f,
    0.920558f, 0.335143f, 0.611659f, 0.701829f, 0.397852f, 0.240334f,
    0.097461f, 0.706163f, 0.845955f, 0.198798f, 0.686874f, 0.60832f,
    0.8184f, 0.046489f, 0.629991f, 0.446967f, 0.617565f, 0.422694f,
    0.508908f, 0.129568f, 0.02569f, 0.617019f, 0.717279f, 0.760321f,
    0.786873f, 0.679067f, 0.854909f, 0.363607f, 0.730664f, 0.36894f,
    0.553008f, 0.706077f, 0.677887f, 0.776687f, 0.495739f, 0.170491f,
    0.51932f, 0.688814f, 0.653675f, 0.884437f, 0.107839f, 0.030001f,
    0.994799f, 0.557066f, 0.854674f, 0.958133f, 0.188667f, 0.726957f,
    0.170389f, 0.440775f, 0.06936f, 0.374233f, 0.141208f, 0.391219f,
    0.872848f, 0.100072f, 0.081328f, 0.69223f, 0.514394f, 0.326714f,
    0.851823f, 0.685605f, 0.421626f, 0.221108f, 0.086783f, 0.955685f,
    0.688894f, 0.295316f, 0.717297f, 0.484931f, 0.56854f, 0.886796f,
    0.433918f, 0.5097f, 0.56471f, 0.971699f, 0.97823f, 0.654336f,
    0.645332f, 0.014291f, 0.404137f, 0.171713f, 0.337875f, 0.80564f,
    0.699506f, 0.368343f, 0.724531f, 0.494684f, 0.408788f, 0.542181f,
    0.60243f, 0.264802f, 0.147239f, 0.011254f, 0.324523f, 0.359022f,
    0.147367f, 0.061225f, 0.086754f, 0.406992f, 0.228232f, 0.89004f,
    0.677139f, 0.256821f, 0.82822f, 0.877763f, 0.952395f, 0.764937f,
    0.991924f, 0.75973f, 0.557725f, 0.247079f, 0.451744f, 0.531157f,
    0.655394f, 0.54354f, 0.194847f, 0.161305f, 0.677723f, 0.901798f,
    0.156095f, 0.445353f, 0.370116f, 0.129652f, 0.927581f, 0.572084f,
    0.639752f, 0.721994f, 0.625387f, 0.235517f, 0.975574f, 0.914334f,
    0.304201f, 0.368616f, 0.455181f, 0.866215f, 0.560398f, 0.827182f,
    0.604264f, 0.427626f, 0.214236f, 0.602076f, 0.624209f, 0.191557f,
    0.21177f, 0.387883f, 0.753486f, 0.785809f, 0.137119f, 0.586147f,
    0.778447f, 0.60718f, 0.975714f, 0.0713f, 0.959176f, 0.451172f,
    0.019141f, 0.297416f, 0.885989f, 0.740319f, 0.052215f, 0.573901f,
    0.032234f, 0.30428f, 0.212904f, 0.588264f, 0.018997f, 0.914807f,
    0.165731f, 0.504077f, 0.857353f, 0.028735f, 0.479274f, 0.212256f,
    0.683775f, 0.442086f, 0.348399f, 0.563789f, 0.754341f, 0.808447f,
    0.051835f, 0.662032f, 0.713346f, 0.224721f, 0.785737f, 0.542703f,
    0.401959f, 0.337394f, 0.76384f, 0.819696f, 0.722537f, 0.672422f,
    0.724848f, 0.124836f, 0.32424f, 0.141892f, 0.237667f, 0.419709f,
    0.125547f
};

static const float MAX_CLUSTER_DISTANCE = 100.0f;

static util::Vector<float> afScore;

template bool util::BaseArray<float>::Reserve_(int, bool);

template float* util::TypedArrayAllocator<float, util::NewAllocator>::Allocate_(int& riCount);

void PropGenerator::Init()
{
    m_amCamera[0] = gMatrixIdentity;
    mLayerCellWidth = 16.0f;
    mLayerCellWidthAspect = 1.0f / 16.0f;
    mLayerMapWidth = 512;
    mClusterMap = 0;
    mClusterMapWidth = 0;
    mClusterCellWidth = 0.0f;
    mClusterCellWidthAspect = 0.0f;
    mSeed = 0;
    mThread.ActivateThread(0, PER_FRAME);
    mInitFlag = true;
    mLoaded = false;
}

void PropGenerator::Cleanup()
{
    afScore.Clear();
    mThread.DeactivateThread();

    if (mClusterMap)
    {
        delete[] mClusterMap;
        mClusterMap = 0;
    }

    if (mClusterObjectArray)
    {
        while (mNumClusterObjects)
        {
            mClusterObjectArray[--mNumClusterObjects]->DeleteObjects();
        }
        delete[] mClusterObjectArray;
        mClusterObjectArray = 0;
    }

    for (int i = 0; i < 4; i++)
    {
        mPropLayers[i].Clear();
    }

    PropObject::ClearObjectCaches();
    mInitFlag = false;
}

bool PropGenerator::PropGeneratorThread::Update(float fDeltaTime)
{
    PropGenerator::Update();
    return true;
}

bool flushClusterObjs_ = true;

void PropGenerator::SortClusters()
{
    int iNumCameras = CameraManager::Instance()->GetNumCameras();

    int iFirst = 0;
    for (int i = 0; i < mNumClusterObjects; i++)
    {
        if (mClusterObjectArray && mClusterObjectArray[i]->mMapIndex == -1)
        {
            if (i != iFirst)
            {
                PropCluster* pSwap = mClusterObjectArray[iFirst];
                mClusterObjectArray[iFirst] = mClusterObjectArray[i];
                mClusterObjectArray[i] = pSwap;
            }
            iFirst++;
        }
    }

    int iNum = mNumClusterObjects - iFirst;
    if (iNum <= 1)
    {
        return;
    }

    if (afScore.GetSize() < iNum)
    {
        afScore.SetSize(iNum);
    }

    for (int i = 0; i < iNum; i++)
    {
        PropCluster* pCluster = mClusterObjectArray[iFirst + i];
        afScore[i] = FLT_MAX;
        for (int iCam = 0; iCam < iNumCameras; iCam++)
        {
            if (!(pCluster->mWasRenderedFlag & (1 << iCam)))
            {
                continue;
            }
            float fDist = SquaredLength(pCluster->GetRenderPos() - m_amCamera[iCam].GetTranslation());
            if (fDist < afScore[i])
            {
                afScore[i] = fDist;
            }
        }
    }

    for (int i = 0; i < iNum - 1; i++)
    {
        for (int j = i; j < iNum; j++)
        {
            float fI = afScore[i];
            float fJ = afScore[j];
            if (fJ > fI)
            {
                afScore[i] = fJ;
                afScore[j] = fI;
                PropCluster* pSwap = mClusterObjectArray[iFirst + i];
                mClusterObjectArray[iFirst + i] = mClusterObjectArray[iFirst + j];
                mClusterObjectArray[iFirst + j] = pSwap;
            }
        }
    }

    afScore.Clear();
}

float PropGenerator::CalcDistScore_(const PropCluster* pCluster, const PblVector3& vPos, bool bAllCameras)
{
    float fBest = 10000000.0f;
    int iNumCameras = CameraManager::Instance()->GetNumCameras();
    for (int iCam = 0; iCam < iNumCameras; iCam++)
    {
        if (!bAllCameras && !(pCluster->mWasRenderedFlag & (1 << iCam)))
        {
            continue;
        }
        float fDist = SquaredLength(vPos - m_amCamera[iCam].GetTranslation());
        if (fDist < fBest)
        {
            fBest = fDist;
        }
    }
    return fBest;
}

extern "C" int g_r0PropBoundOld;
extern "C" float g_r0CamJump, g_r0CamYaw, g_r0CamPitch;
extern "C" void Stage4Log(const char* fmt, ...);

void PropGenerator::Update()
{
    if (!mLoaded)
    {
        return;
    }

    if (flushClusterObjs_)
    {
        FlushClusterObjects_();
    }

    int iNumCameras = CameraManager::Instance()->GetNumCameras();

    static unsigned s_uCalls, s_uPeak, s_uSkips;
    if (g_r0CamJump > 0.0f)
    {
        if (++s_uCalls % 300 == 0)
        {
            Stage4Log("R0CAMJUMP %u updates: %d clusters, most used in one update %u, skipped %u", s_uCalls, mNumClusterObjects, s_uPeak, s_uSkips);
        }

        static float s_fOffset, s_fYaw;
        s_fOffset = s_fOffset > 600.0f ? 0.0f : s_fOffset + g_r0CamJump;
        s_fYaw += g_r0CamYaw * 0.0174533f;
        const float fPitch = g_r0CamPitch * 0.0174533f * sinf(s_uCalls * 0.05f);
        RedCamera* pCam = CameraManager::Instance()->GetCamera(0);
        PblMatrix mTest = pCam->GetMatrix();
        PblVector3 vFwd(-mTest.GetZAxis().x, 0.0f, -mTest.GetZAxis().z);
        const PblVector3 vPos = mTest.GetTranslation() + vFwd * s_fOffset;
        if (g_r0CamYaw != 0.0f || g_r0CamPitch != 0.0f)
        {
            const PblVector3 vZ(cosf(fPitch) * sinf(s_fYaw), sinf(fPitch), cosf(fPitch) * cosf(s_fYaw));
            const PblVector3 vX(cosf(s_fYaw), 0.0f, -sinf(s_fYaw));
            const PblVector3 vY(vZ.y * vX.z, vZ.z * vX.x - vZ.x * vX.z, -vZ.y * vX.x);
            for (int i = 0; i < 3; ++i)
            {
                mTest.m[0][i] = (&vX.x)[i];
                mTest.m[1][i] = (&vY.x)[i];
                mTest.m[2][i] = (&vZ.x)[i];
            }
        }
        mTest.SetTranslation(vPos);
        pCam->SetMatrix(mTest);
    }

    for (int iCam = 0; iCam < iNumCameras; iCam++)
    {
        const PblMatrix& mCamera = CameraManager::Instance()->GetCamera(iCam)->GetMatrix();
        PblMatrix& mLast = m_amCamera[iCam];

        if (SquaredLength(mCamera.GetTranslation() - mLast.GetTranslation()) > 40000.0f ||
            mLast.m[2][0] * mCamera.m[2][0] + mLast.m[2][1] * mCamera.m[2][1] +
                    mLast.m[2][2] * mCamera.m[2][2] < 0.7f)
        {
            for (int i = 0; i < mNumClusterObjects; i++)
            {
                mClusterObjectArray[i]->mWasRenderedFlag &= ~(1 << iCam);
                PropCluster* pCluster = mClusterObjectArray[i];
                if (!pCluster->mWasRenderedFlag && pCluster->mMapIndex != -1)
                {
                    mClusterMap[pCluster->mMapIndex].mOwner = 0;
                    mClusterObjectArray[i]->DeleteObjects();
                }
            }
        }

        mLast = mCamera;
    }

    SortClusters();

    PblVector3 avStart[4];
    PblVector3 avDir[4];
    PblVector3 avSide[4];
    float afSlope[4];
    float afOffset[4];
    float afDirLength[4];
    float afSideLength[4];
    float afNextDist[4];
    int iNumLines = 0;

    for (int iCam = 0; iCam < iNumCameras; iCam++)
    {
        RedCamera* pCamera = CameraManager::Instance()->GetCamera(iCam);
        float fNear, fFar, fWidth, fHeight;
        pCamera->GetFrustum(fNear, fFar, fWidth, fHeight);

        float fScale = 1.0f / (fNear * 2.0f * pCamera->GetZoom());
        float fTanHeight = fScale * fHeight;
        float fTanWidth = fScale * fWidth;
        float fSecWidth = sqrtf(1.0f / (fTanWidth * fTanWidth) + 1.0f);
        float fSecHeight = sqrtf(1.0f / (fTanHeight * fTanHeight) + 1.0f);

        const PblMatrix& m = m_amCamera[iCam];
        const PblVector3& vRight = m.GetXAxis();
        const PblVector3& vUp = m.GetYAxis();
        const PblVector3& vAt = m.GetZAxis();
        const PblVector3& vPos = m.GetTranslation();
        bool bAtUp = vAt.y > 0.0f;

        PblVector3 vWidthStart = vPos + vAt * (mClusterCellWidth * fSecWidth * 0.5f);
        PblVector3 vHeightStart = vPos + vAt * (mClusterCellWidth * fSecHeight * 0.5f);
        float fWidthOffset = (fSecWidth - 1.0f) * mClusterCellWidth * 0.5f;
        float fHeightOffset = (fSecHeight - 1.0f) * mClusterCellWidth * 0.5f;

        if ((vUp.y + vAt.y * fTanHeight > 0.0f) == bAtUp)
        {
            avStart[iNumLines] = vWidthStart;
            avDir[iNumLines] = -vAt + vUp * fTanHeight;
            avSide[iNumLines] = vRight;
            afSlope[iNumLines] = fTanWidth;
            afOffset[iNumLines] = fWidthOffset;
            iNumLines++;
        }
        if ((vAt.y * fTanHeight - vUp.y > 0.0f) == bAtUp)
        {
            avStart[iNumLines] = vWidthStart;
            avDir[iNumLines] = -vAt - vUp * fTanHeight;
            avSide[iNumLines] = -vRight;
            afSlope[iNumLines] = fTanWidth;
            afOffset[iNumLines] = fWidthOffset;
            iNumLines++;
        }
        if ((vRight.y + vAt.y * fTanWidth > 0.0f) == bAtUp)
        {
            avStart[iNumLines] = vHeightStart;
            avDir[iNumLines] = -vAt + vRight * fTanWidth;
            avSide[iNumLines] = -vUp;
            afSlope[iNumLines] = fTanHeight;
            afOffset[iNumLines] = fHeightOffset;
            iNumLines++;
        }
        if ((vAt.y * fTanWidth - vRight.y > 0.0f) == bAtUp)
        {
            avStart[iNumLines] = vHeightStart;
            avDir[iNumLines] = -vAt - vRight * fTanWidth;
            avSide[iNumLines] = vUp;
            afSlope[iNumLines] = fTanHeight;
            afOffset[iNumLines] = fHeightOffset;
            iNumLines++;
        }
    }

    for (int i = 0; i < iNumLines; i++)
    {
        afNextDist[i] = 0.0f;
        avDir[i].SetY(0.0f);
        avStart[i].SetY(0.0f);
        avSide[i].SetY(0.0f);
        afDirLength[i] = PblMath::Sqrt(avDir[i].x * avDir[i].x + avDir[i].z * avDir[i].z);
        afSideLength[i] = PblMath::Sqrt(avSide[i].x * avSide[i].x + avSide[i].z * avSide[i].z);
    }

    float fStep = mClusterCellWidth * 0.7071f;
    float fMaxDist;
    if (CameraManager::Instance()->GetNumCameras() > 1)
    {
        fMaxDist = mClusterCellWidth + 50.0f;
    }
    else
    {
        fMaxDist = mClusterCellWidth * 2.0f + 100.0f;
    }

    int iNextCluster = 0;
    for (float fDist = 0.0f; fDist < fMaxDist; fDist += fStep)
    {
        for (int i = 0; i < iNumLines; i++)
        {
            if (afNextDist[i] > fDist)
            {
                continue;
            }

            float fLineDist = afOffset[i] + fDist;
            float fHalfWidth = afSlope[i] * fLineDist;
            float fX = avStart[i].x + avDir[i].x * fLineDist;
            float fZ = avStart[i].z + avDir[i].z * fLineDist;
            int iNumSteps = (int)(afSideLength[i] * fHalfWidth * 2.0f / fStep + 0.999f);
            if (iNumSteps < 1)
            {
                iNumSteps = 1;
            }
            float fSideStep = fHalfWidth * 2.0f / (float)iNumSteps;

            for (int iStep = 0; iStep <= iNumSteps; iStep++)
            {
                float fSide = (float)iStep * fSideStep - fHalfWidth;
                int iIndex = GetClusterIndex(fX + avSide[i].x * fSide, -(fZ + avSide[i].z * fSide));
                if (iIndex < 0 || !mClusterMap[iIndex].mLayerInfo || mClusterMap[iIndex].mOwner)
                {
                    continue;
                }

                int iCellZ = iIndex / mClusterMapWidth;
                int iCellX = iIndex - iCellZ * mClusterMapWidth;
                float fHalfMap = (float)mClusterMapWidth * 0.5f;
                float fCellX = ((float)iCellX - fHalfMap + 0.5f) * mClusterCellWidth;
                float fCellZ = ((float)iCellZ - fHalfMap + 0.5f) * mClusterCellWidth;

                if (iNextCluster >= mNumClusterObjects)
                {
                    static int s_iHits;
                    if (++s_iHits <= 20 || s_iHits % 1000 == 0)
                    {
                        Stage4Log("R0PROPBOUND %s hit %d: cluster %d of %d, entry %p", g_r0PropBoundOld ? "OLD reads past the end" : "stopped",
                                  s_iHits, iNextCluster, mNumClusterObjects, g_r0PropBoundOld ? mClusterObjectArray[iNextCluster] : 0);
                    }
                    if (!g_r0PropBoundOld)
                    {
                        return;
                    }
                }
                PropCluster* pCluster = mClusterObjectArray[iNextCluster++];
                if ((unsigned)iNextCluster > s_uPeak) s_uPeak = iNextCluster;

                if (pCluster->mMapIndex != -1)
                {
                    PblVector3 vCellPos(fCellX, 10.0f, -fCellZ);
                    float fNewScore = CalcDistScore_(pCluster, vCellPos, true);
                    if (!(fNewScore <= CalcDistScore_(pCluster, pCluster->GetRenderPos(), false)))
                    {
                        ++s_uSkips;
                        continue;
                    }
                    mClusterMap[pCluster->mMapIndex].mOwner = 0;
                    pCluster->DeleteObjects();
                }

                pCluster->Setup(iIndex, fCellX, fCellZ);
                mClusterMap[iIndex].mOwner = pCluster->mId;
                if (iNextCluster >= mNumClusterObjects)
                {
                    return;
                }
            }

            if (afDirLength[i] * fMaxDist > fStep * 0.5f)
            {
                afNextDist[i] = fStep * 0.5f / afDirLength[i] + fDist;
            }
            else
            {
                afNextDist[i] = fMaxDist + 1.0f;
            }
        }
    }

    ResetClusterRenderedFlags();
}

namespace TreeLine
{
void CreateTreeLine(PblFileChunk& chunk);
}
void CreateTreeLineOnPath(unsigned int uPathName, PblFileChunk& chunk);

void PropGenerator::FlushClusterObjects_()
{
    if (!mClusterObjectArray)
    {
        return;
    }

    flushClusterObjs_ = false;
    for (int i = 0; i < mNumClusterObjects; i++)
    {
        if (!mClusterObjectArray[i]->mWasRenderedFlag)
        {
            for (int iLayer = 0; iLayer < 4; iLayer++)
            {
                mClusterObjectArray[i]->UncreateObjects(iLayer);
            }
        }
    }
}

void PropGenerator::ResetClusterRenderedFlags()
{
    if (!mClusterObjectArray)
    {
        return;
    }

    for (int i = 0; i < mNumClusterObjects; i++)
    {
        mClusterObjectArray[i]->mWasRenderedFlag = 0;
    }
}

namespace PropGenerator
{

static unsigned char GetLayers(int x, int z)
{
    if (x < 0 || x >= mLayerMapWidth || z < 0 || z >= mLayerMapWidth)
    {
        return 0;
    }

    const unsigned char* pFoliage = RedTerrain::_Foliage;
    if (!pFoliage)
    {
        return 0;
    }

    const unsigned char ucLayers = pFoliage[(x + z * mLayerMapWidth) >> 1];
    if (x & 1)
    {
        return ucLayers & 0xf;
    }
    return ucLayers >> 4;
}
}

int PropGenerator::GetClusterIndex(float x, float z)
{
    int iX = (int)(x * mClusterCellWidthAspect + (float)(mClusterMapWidth >> 1));
    if (iX < 0 || iX >= mClusterMapWidth)
    {
        return -1;
    }
    int iZ = (int)(z * mClusterCellWidthAspect + (float)(mClusterMapWidth >> 1));
    if (iZ < 0 || iZ >= mClusterMapWidth)
    {
        return -1;
    }
    return iZ * mClusterMapWidth + iX;
}

void PropGenerator::Read(PblFileChunk& chunk)
{
    while (!chunk.IsDone())
    {
        PblFileChunk child = chunk.ReadNextChild();
        if (child._iId != CHUNK_ID('D', 'A', 'T', 'A'))
        {
            continue;
        }

        const unsigned int uiHash = child._pFile->Read32();
        child._pFile->Read8();

        switch (uiHash)
        {
        case 0x07a640f6:
        {
            const int iLayer = (int)child._pFile->ReadFloat();
            mPropLayers[iLayer].Clear();
            PblFileChunk layerChunk = chunk.ReadNextChild();
            mPropLayers[iLayer].Read(layerChunk);
            mLoaded = true;
            break;
        }
        case 0x40b06ff7:
        {
            PblFileChunk treeLineChunk = chunk.ReadNextChild();
            TreeLine::CreateTreeLine(treeLineChunk);
            break;
        }
        }
    }

    if (RedTerrain::_Foliage)
    {
        mLayerMapWidth = RedTerrain::_iPointsPerDimension / 2;
        mLayerCellWidth = RedTerrain::_fMetersPerPoint * 2.0f;
        mLayerCellWidthAspect = 1.0f / mLayerCellWidth;
        SetupClusters();
    }
    else
    {
        mLoaded = false;
    }
}

void PropGenerator::SetupClusters()
{
    mClusterMapWidth = (mLayerMapWidth + 1) / 2;
    mClusterCellWidth = mLayerCellWidth * 2.0f;
    mClusterCellWidthAspect = 1.0f / mClusterCellWidth;
    mClusterMap = new PropClusterInfo[mClusterMapWidth * mClusterMapWidth];

    for (int z = 0; z < mClusterMapWidth; z++)
    {
        for (int x = 0; x < mClusterMapWidth; x++)
        {
            const int iIndex = z * mClusterMapWidth + x;
            mClusterMap[iIndex].Setup(x, z);
            const int iCellX = x * 2;

            for (int iLayer = 0; iLayer < 4; iLayer++)
            {
                if (!((mClusterMap[iIndex].mLayerInfo >> iLayer) & 1))
                {
                    continue;
                }

                SetRandSeed(iLayer + z * 2 + iIndex);
                int cz = z * 2;
                for (int nz = 0; nz < 2; nz++, cz++)
                {
                    int cx = iCellX;
                    for (int nx = 0; nx < 2; nx++, cx++)
                    {
                        if (!((GetLayers(cx, cz) >> iLayer) & 1))
                        {
                            continue;
                        }

                        for (int i = 0; i < mPropLayers[iLayer].mObjectsPerCell; i++)
                        {
                            mPropLayers[iLayer].CreateCollisionObjects(cx, cz, mLayerMapWidth >> 1, 0.0f);
                        }
                    }
                }
            }
        }
    }

    const float fCells = MAX_CLUSTER_DISTANCE / mClusterCellWidth + 5.0f;
    mNumClusterObjects = (int)(fCells * fCells);
    if (mNumClusterObjects > 254)
    {
        mNumClusterObjects = 254;
    }
    mClusterObjectArray = new PropCluster*[mNumClusterObjects];
    for (int i = 0; i < mNumClusterObjects; i++)
    {
        mClusterObjectArray[i] = new PropCluster;
        mClusterObjectArray[i]->Init((unsigned char)(i + 1), mClusterCellWidth * 0.707f);
    }
}

void PropGenerator::AddObjectsFromClusterIndex(int iClusterIndex, int iLayer, PblList<PropObject>& objects)
{
    if (!((mClusterMap[iClusterIndex].mLayerInfo >> iLayer) & 1))
    {
        return;
    }

    const int z = iClusterIndex / mClusterMapWidth;
    const int x = iClusterIndex - z * mClusterMapWidth;
    const int iCellX = x * 2;
    const int iCellZ = z * 2;
    SetRandSeed(iClusterIndex + iCellZ + iLayer);
    int cz = iCellZ;
    for (int nz = 0; nz < 2; nz++, cz++)
    {
        int cx = iCellX;
        for (int nx = 0; nx < 2; nx++, cx++)
        {
            if (!((GetLayers(cx, cz) >> iLayer) & 1))
            {
                continue;
            }
            for (int i = 0; i < mPropLayers[iLayer].mObjectsPerCell; i++)
            {
                PropObject* pObject = mPropLayers[iLayer].CreateObject(cx, cz, mLayerMapWidth >> 1, 0.0f);
                if (pObject)
                {
                    objects.AddLast(&pObject->mNode, pObject);
                }
            }
        }
    }
}

void PropClusterInfo::Setup(int x, int z)
{
    const int iBaseX = x * 2;
    const int iBaseZ = z * 2;
    mLayerInfo = 0;
    for (int i = 0; i < 2; i++)
    {
        for (int j = 0; j < 2; j++)
        {
            mLayerInfo |= PropGenerator::GetLayers(iBaseX + i, iBaseZ + j);
        }
    }
    mOwner = mLayerInfo ? 0 : 0xff;
}

void PropGenerator::SetRandSeed(unsigned int uiSeed)
{
    mSeed = uiSeed;
}

float PropGenerator::GetRand()
{
    return mRandValues[(unsigned char)++mSeed];
}

void PropGenerator::GetTerrainY(float x, float z, float& y)
{
    y = RedTerrain::GetInterpolatedHeight(x, z);
}

float PropGenerator::GetLayerMaxDist(int iLayer)
{
    return mPropLayers[iLayer].mMaxDistance;
}

const PropObject* PropGenerator::FindPropObject(const PblVector3& vPos, bool bParam)
{
    const PropObject* pBest = 0;
    float fBestVis = FLT_MAX;
    for (int i = 0; i < mNumClusterObjects; ++i)
    {
        const PropCluster* pCluster = mClusterObjectArray[i];
        if (!pCluster->IsInScene())
        {
            continue;
        }
        if (SquaredLength(vPos - pCluster->GetRenderPos()) < 900.0f)
        {
            const PropObjectMesh* pObject =
                (const PropObjectMesh*)pCluster->FindPropObject(vPos, bParam);
            if (pObject)
            {
                float fVis = pObject->mModel->mAIVisFactorStand + pObject->mModel->mAIVisFactorCrouch;
                if (fVis < fBestVis)
                {
                    fBestVis = fVis;
                    pBest = pObject;
                }
            }
        }
    }
    return pBest;
}

const RedLodData* PropGenerator::GetLodData(int iIndex)
{
    unsigned char ucLayers = mClusterMap[iIndex].mLayerInfo;
    const RedLodData* pBest = 0;
    for (int i = 0; i < 4; i++)
    {
        if (!((ucLayers >> i) & 1))
        {
            continue;
        }
        const RedLodData* pLodData = mPropLayers[i].mLodData;
        if (pLodData && (!pBest || pLodData->mMaxDist > pBest->mMaxDist))
        {
            pBest = pLodData;
        }
    }
    return pBest;
}

template bool util::Vector<float>::SetSize(int);

namespace PropGenerator
{

void GetTerrainYAndNormal(float x, float z, float& y, PblVector3& vNormal)
{
    vNormal = RedTerrain::GetInterpolatedNormal(x, z);
    y = RedTerrain::GetInterpolatedHeight(x, z);
}

}
