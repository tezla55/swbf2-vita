#include "CaptureDisplay.h"
#include "CameraManager.h"
#include "Character.h"
#include "CommandPost.h"
#include "CommandPostManager.h"
#include "GameLoop.h"
#include "GameObject.h"
#include "NetGame.h"
#include "ToolTips.h"

#include "SoundFL/source/win/sndengine.h"
#include "PebbleFL/Common/PblTime.h"
#include "FLInputManager.h"
#include "GameVoiceChat.h"
#include "GameVoiceChatNode.h"
#include "GameVoiceChatUtil.h"
#include "VoiceChatNode.h"
#include "VoiceChatTransport.h"
#include "Battlefront2/Platform/Pc/pcSpawnDisplay.h"
#include "RedEngineFL/input/RedKeyboard.h"
#include "SoundFL/source/sndthreadupdate.h"
#include "BootDisplay.h"
#include "BoundaryManager.h"
#include "Cloth.h"
#include "CollisionMesh.h"
#include "EntityHologram.h"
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

namespace FLRenderer
{
void AddInterfaceElement(unsigned int hView, RedScreenGroupElement* pElement, float fX, float fY,
                         bool bUseSafeZone);
}

void CaptureDisplay::Create()
{
    sInstance[0] = new CaptureDisplay;
}

CaptureDisplay::CaptureDisplay()
{
    mCanRender = true;
    mOwner = 0;
    mSplitRatio = 0.0f;
    mFlagGroup.Enable(false);
    mFlagGroup.SetPosition(0.0f, -30.0f);
    mFlagTop.Enable(true);
    mFlagTop.SetStyle(RedBitmapElement::BITMAP_STYLE_SHADOW);
    mFlagBottom.Enable(true);
    mFlagBottom.SetStyle(RedBitmapElement::BITMAP_STYLE_SHADOW);
    mFlagBottom.SetPosition(0.0f, 64.0f);
    mFlagLocked.Enable(true);
    mFlagLocked.SetStyle(RedBitmapElement::BITMAP_STYLE_SHADOW);
    mFlagGroup.AddElement(&mFlagTop);
    mFlagGroup.AddElement(&mFlagBottom);
    mFlagGroup.AddElement(&mFlagLocked);
}

CaptureDisplay::~CaptureDisplay()
{
}

void CaptureDisplay::Init()
{
    mFlagTop.SetTexture(0x621cb6df  );
    mFlagBottom.SetTexture(0x621cb6df  );
    mFlagLocked.SetTexture(0x7f0688e4  );
    mVisible = false;
}

void CaptureDisplay::Bind(unsigned int uiViewport)
{
    mViewport = uiViewport;
    if (CameraManager::sInstance->m_iNumCam > 1)
    {
        mFlagGroup.Scale(0.75f);
    }
    mJoystickIndex = uiViewport;
    FLRenderer::AddInterfaceElement(CameraManager::sInstance->m_hView[uiViewport], &mFlagGroup,
                                    RedInterfaceScreen::RIGHT, RedInterfaceScreen::CENTER, true);
    ActivateThread(-1, PER_LOCAL_TURN);
}

void CaptureDisplay::Show(Character* pOwner)
{
    if (!mOwner)
    {
        mVisible = true;
        mOwner = pOwner;
    }
}

void CaptureDisplay::Hide(Character* pOwner)
{
    if (pOwner == mOwner)
    {
        mVisible = false;
        mOwner = 0;
        mFlagGroup.Enable(false);
    }
}

void CaptureDisplay::EnableViewport(int iViewport, bool bEnable)
{
    CaptureDisplay* pDisplay = sInstance[0];
    if (pDisplay && pDisplay->mViewport == iViewport)
    {
        pDisplay->mCanRender = bEnable;
        if (!bEnable)
        {
            pDisplay->Hide(pDisplay->mOwner);
        }
    }
}

bool CaptureDisplay::Update(float fDeltaTime)
{
    Character* pChr = Character::FindPlayer(NetGame::GetLocalIndex(mViewport));
    if (!pChr)
    {
        return true;
    }

    if (mCanRender && pChr->mUnit && !GameLoop::IsGameOver())
    {
        if (!mVisible)
        {
            Show(pChr);
        }
    }
    else
    {
        if (!mVisible)
        {
            return true;
        }
        Hide(pChr);
    }
    if (!mVisible)
    {
        return true;
    }

    if (NetGame::IsEnabled() && !(NetGame::IsOneWorld() && NetGame::IsHost()))
    {
        return true;
    }

    UpdateClear();
    for (CommandPostItor itor = CommandPostManager::Instance()->GetItor(); itor; ++itor)
    {
        CommandPost* pPost = *itor;
        if (!(pPost->GetHoldPlayerMask() & (1 << pChr->mPlayerId)))
        {
            continue;
        }

        int iPostTeam = pPost->GetGameObject()->GetTeam();
        ToolTipType eTip = (iPostTeam == pChr->mTeamNumber) ? TTT_ApproachSelfCP : TTT_ApproachEnemyCP;
        if (iPostTeam == 0)
        {
            int iBiasTeam = pPost->GetBiasTeam();
            int iOtherTeam = 0;
            if (pPost->GetHoldTeam() < 0)
            {
                for (iOtherTeam = 1; iOtherTeam < 8; ++iOtherTeam)
                {
                    if (iOtherTeam != iBiasTeam && pPost->GetHoldCount(iOtherTeam) > 0)
                    {
                        break;
                    }
                }
            }
            UpdateCapture(pPost->GetBiasTeam(), iOtherTeam, pPost->GetCaptureRatio());
        }
        else if (iPostTeam != pChr->mTeamNumber)
        {
            UpdateNeutralize(iPostTeam, pPost->GetNeutralizeRatio());
        }
        if (eTip != TTT_NONE)
        {
            ToolTipsDisplay::sInstance->ShowTip(eTip, 0);
        }
        return true;
    }
    return true;
}

void CaptureDisplay::UpdateClear()
{
    mFlagGroup.Enable(false);
}

void CaptureDisplay::UpdateIcon()
{
    mFlagTop.SetColor(mColorTop);
    mFlagTop.SetTexCoords(0.0f, 0.0f, 1.0f, mSplitRatio, false);
    mFlagTop.SetRect(64.0f, mSplitRatio * 64.0f,
                     RedBitmapElement::BITMAP_HALIGN_RIGHT, RedBitmapElement::BITMAP_VALIGN_TOP);

    mFlagBottom.SetColor(mColorBottom);
    mFlagBottom.SetTexCoords(0.0f, mSplitRatio, 1.0f, 1.0f, false);
    mFlagBottom.SetRect(64.0f, (1.0f - mSplitRatio) * 64.0f,
                        RedBitmapElement::BITMAP_HALIGN_RIGHT, RedBitmapElement::BITMAP_VALIGN_BOTTOM);

    mFlagLocked.SetColor(RedColor::WHITE);
    mFlagLocked.SetTexCoords(0.0f, 0.0f, 1.0f, 1.0f, false);
    mFlagLocked.SetRect(64.0f, 64.0f,
                        RedBitmapElement::BITMAP_HALIGN_RIGHT, RedBitmapElement::BITMAP_VALIGN_TOP);
    mFlagLocked.Enable(false);
    if (mOwner)
    {
        mFlagLocked.Enable(false);
    }
    mFlagGroup.Enable(true);
}

void CaptureDisplay::UpdateCapture(int iTeam, int iOtherTeam, float fRatio)
{
    if (!mOwner)
    {
        return;
    }
    mSplitRatio = 1.0f - fRatio;
    if (iOtherTeam && !((int)(GameLoop::GetMissionTime() * 2.0f) & 1))
    {
        mColorTop = mOwner->mTeamPtr->GetColor(iOtherTeam);
    }
    else
    {
        mColorTop = mOwner->mTeamPtr->GetColor(0);
    }
    mColorBottom = mOwner->mTeamPtr->GetColor(iTeam);
    UpdateIcon();
}

void CaptureDisplay::UpdateNeutralize(int iTeam, float fRatio)
{
    if (!mOwner)
    {
        return;
    }
    mSplitRatio = fRatio;
    mColorTop = mOwner->mTeamPtr->GetColor(0);
    mColorBottom = mOwner->mTeamPtr->GetColor(iTeam);
    UpdateIcon();
}

CaptureDisplay* CaptureDisplay::sInstance[1];
