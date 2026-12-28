#include "BoundaryManager.h"

#include "PebbleFL/Common/PblChunk.h"
#include "PebbleFL/Common/PblFile.h"
#include "PebbleFL/Common/PblVector.h"
#include "RedEngineFL/Application/RedPath.h"

#include "SoundFL/source/win/sndengine.h"
#include "PebbleFL/Common/PblTime.h"
#include "FLInputManager.h"
#include "NetGame.h"
#include "GameVoiceChat.h"
#include "GameVoiceChatNode.h"
#include "GameVoiceChatUtil.h"
#include "VoiceChatNode.h"
#include "VoiceChatTransport.h"
#include "Battlefront2/Platform/Pc/pcSpawnDisplay.h"
#include "RedEngineFL/input/RedKeyboard.h"
#include "SoundFL/source/sndthreadupdate.h"
#include "BootDisplay.h"
#include "CaptureDisplay.h"
#include "Cloth.h"
#include "CollisionMesh.h"
#include "EntityHologram.h"
#include "GameLoop.h"
#include "GrassPatch.h"
#include "LeafPatch.h"
#include "LockOnManager.h"
#include "LuaScript.h"
#include "MessageDisplay.h"
#include "MuzzleFlash.h"
#include "OrdnanceGrapplingHook.h"
#include "OrdnanceTowCable.h"
#include "ParticleEmitter.h"
#include "ParticleEmitterObject.h"
#include "PatrolPath.h"
#include "PauseMenu.h"
#include "ScreenTransition.h"
#include "SkyDome.h"
#include "SpectatorDisplay.h"
#include "StatIconDisplay.h"
#include "Tracker.h"
#include "VehicleSpawn.h"
#include "Battlefront2/Platform/Pc/pcGrassPatch.h"
#include "Battlefront2/Platform/Pc/pcLeafPatch.h"
#include "RedEngineFL/Application/pc/pcRedShadowProxy.h"
#include "RedEngineFL/Application/RedTerrain.h"
#include "RedEngineFL/Graphics/PC/pcRedShader.h"
#include "RedEngineFL/Interface/RedGlyphCacheElement.h"
#include "RedEngineFL/Interface/RedInterfaceElement.h"
#include "RedEngineFL/Util/RedLocalizeDB.h"
#include "RedEngineFL/Util/ext/IAllocator.h"
#include "RedEngineFL/Util/ext/hashtable.h"
#include "PebbleFL/Common/PblRegion.h"
#include "CollisionManager.h"
#include "CommandLine.h"
#include "GameMovie.h"
#include "ProceduralAnimation.h"
#include "ShellLoop.h"
#include "RedEngineFL/Interface/RedShadowBlob.h"

void BoundaryManager::PlayOutOfBoundsVoiceOver(int iTeam)
{
    mOutOfBounds[iTeam - 1].Play(0, 0, false, true);
}

void BoundaryManager::Create()
{
    sInstance = new BoundaryManager;
}

BoundaryManager::BoundaryManager()
    : mBoundaries(0)
{
}

BoundaryManager::~BoundaryManager()
{
    while (mBoundaries)
    {
        Boundary* pNext = mBoundaries->mNext;
        delete mBoundaries;
        mBoundaries = pNext;
    }
}

void BoundaryManager::Read(PblFileChunk& chunk)
{
    while (!chunk.IsDone())
    {
        PblFileChunk data = chunk.ReadNextChild();
        const unsigned int uHash = data._pFile->Read32();
        data._pFile->Read8();

        if (uHash == 0x54eacca7  )
        {
            PblFileChunk scope = chunk.ReadNextChild();
            while (!scope.IsDone())
            {

                data = scope.ReadNextChild();
                const unsigned int uItemHash = data._pFile->Read32();
                data._pFile->Read8();

                if (uItemHash == 0x84874d36  )
                {
                    AddPath(data._pFile->Read32());
                }
            }
        }
    }
}

void BoundaryManager::AddPath(unsigned int uPathID)
{
    const RedPath* pPath = RedPath::Find(uPathID);
    if (pPath)
    {
        Boundary* pBoundary = new Boundary(pPath);
        pBoundary->mNext = mBoundaries;
        mBoundaries = pBoundary;
    }
}

bool BoundaryManager::IsOutOfBounds(const PblVector3& vPos)
{
    if (!mBoundaries)
    {
        return false;
    }
    float x = vPos.x;
    float z = vPos.z;
    for (Boundary* pBoundary = mBoundaries; pBoundary; pBoundary = pBoundary->mNext)
    {
        if (pBoundary->IsInBounds(x, z))
        {
            return false;
        }
    }
    return true;
}

Boundary::Boundary(const RedPath* pPath)
    : mNext(0)
{
    mCount = pPath->GetNumPoints();
    mEdges = new Edge[mCount];
    AddEdge(0, pPath->GetPointPosition(mCount - 1), pPath->GetPointPosition(0));

    PblVector3 vPrev = pPath->GetPointPosition(0);
    for (int i = 1; i < mCount; ++i)
    {
        const PblVector3& vPoint = pPath->GetPointPosition(i);
        AddEdge(i, vPrev, vPoint);
        vPrev = vPoint;
    }
}

Boundary::~Boundary()
{
    delete[] mEdges;
}

bool Boundary::IsInBounds(float x, float z)
{
    for (int i = 0; i < mCount; ++i)
    {
        if ((z - mEdges[i].z) * mEdges[i].nz + (x - mEdges[i].x) * mEdges[i].nx > 0.0f)
        {
            return false;
        }
    }
    return true;
}

void Boundary::AddEdge(int i, const PblVector3& vStart, const PblVector3& vEnd)
{
    const float fStartX = vStart.x;
    const float fStartZ = vStart.z;
    const float fEndX = vEnd.x;
    const float fEndZ = vEnd.z;
    mEdges[i].x = fStartX;
    mEdges[i].z = fStartZ;
    mEdges[i].nx = -(fEndZ - fStartZ);
    mEdges[i].nz = fEndX - fStartX;
}

void BoundaryManager::Destroy()
{
    delete sInstance;
    sInstance = 0;
}

void BoundaryManager::SetOutOfBoundsVoiceOverID(int iTeam, const char* pName)
{
    mOutOfBounds[iTeam - 1].SetID(pName, false, false);
}

BoundaryManager* BoundaryManager::sInstance;
