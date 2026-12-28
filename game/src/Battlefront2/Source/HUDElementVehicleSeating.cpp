#include <stdio.h>

#include "HUDElementVehicleSeating.h"
#include "CameraManager.h"
#include "Character.h"
#include "Controllable.h"
#include "GameObject.h"
#include "NetGame.h"
#include "RedEngineFL/Graphics/RedModel.h"
#include "RedEngineFL/Interface/RedFont.h"
#include "RedEngineFL/Util/RedLocalizeDB.h"

static const unsigned int kModel3DHash = 0x1eccdefd  ;
static const unsigned int kTextHash = 0xbde64e3e  ;

const char* const HUD::ElementVehicleSeating::sMarkerNames[4] = { "Empty", "Self", "Player", "AI" };

const char* const HUD::ElementVehicleSeating::sMarkerTextNames[4] = { "EmptyText", "SelfText", "PlayerText",
                                                                      "AIText" };

const unsigned int HUD::ElementVehicleSeating::sHPNames[16] = {
    0x963caf2a  , 0x9b7f89f3  , 0x9fbe9444  , 0x81f9c441  , 0x8538d9f6  , 0x887bff2f  , 0x8cbae298  , 0xb4f55f25  ,
    0xb0344292  , 0x66f171f7  , 0x62306c40  , 0x6f734a99  , 0x6bb2572e  , 0x75f5072b  , 0x71341a9c  , 0x7c773c45   };

HUD::ElementVehicleSeating::Factory::Factory()
    : HUD::ElementGroupPlayer::Factory(0x6A89B43Au  )
{
    mName = "VehicleSeating";
}

bool HUD::ElementVehicleSeating::SeatingMarker::SetProperty(const unsigned int uHashID, const void* pValue)
{
    bool bResult = ElementModel3D::SetProperty(uHashID, pValue);
    if (bResult && mSeatingDisplay)
    {
        mSeatingDisplay->Clear();
    }
    return bResult;
}

bool HUD::ElementVehicleSeating::SeatingText::SetProperty(const unsigned int uHashID, const void* pValue)
{
    bool bResult = ElementText::SetProperty(uHashID, pValue);
    if (bResult && mSeatingDisplay)
    {
        mSeatingDisplay->Clear();
    }
    return bResult;
}

void* HUD::ElementVehicleSeating::GetParent()
{
    return this;
}

HUD::ElementVehicleSeating::~ElementVehicleSeating()
{
}

HUD::Item* HUD::ElementVehicleSeating::Factory::CreateItem(const char* const pName, ItemCallback pCallback,
                                                           void* const pUserData)
{
    HUD::Item* pItem = new ElementVehicleSeating(pName, pCallback, pUserData);
    if (pItem)
    {
        return pItem->SetFactory(this);
    }
    return 0;
}

HUD::ElementVehicleSeating::ElementVehicleSeating(const char* const pName, Factory::ItemCallback pCallback,
                                                  void* const pUserData)
    : HUD::ElementGroupPlayer(*(RedGroupElement*)this, pName, pCallback, pUserData)
{
    mChanged = false;

    const HUD::Item::Factory* pMarkerFactory = HUD::Item::Factory::FindByHashID(kModel3DHash);
    const HUD::Item::Factory* pTextFactory = HUD::Item::Factory::FindByHashID(kTextHash);

    unsigned int i;
    for (i = 0; i < 4; ++i)
    {
        mMarkerTemplates[i].HUD::Item::SetName(sMarkerNames[i]);
        mMarkerTemplates[i].SetDynamicallyAllocated(false);
        mMarkerTemplates[i].SetWriteEnabled(false);
        mMarkerTemplates[i].mSeatingDisplay = this;
        SeatingMarker* pMarker = &mMarkerTemplates[i];
        if (pMarker)
            ((HUD::Item*)pMarker)->SetFactory(pMarkerFactory);

        mMarkerTextTemplate[i].HUD::Item::SetName(sMarkerTextNames[i]);
        mMarkerTextTemplate[i].SetDynamicallyAllocated(false);
        mMarkerTextTemplate[i].SetWriteEnabled(false);
        mMarkerTextTemplate[i].mSeatingDisplay = this;
        SeatingText* pText = &mMarkerTextTemplate[i];
        if (pText)
            ((HUD::Item*)pText)->SetFactory(pTextFactory);
    }

    for (i = 0; i < 10; ++i)
    {
        SeatingMarker* pMarker = &mSeatingMarkers[i];
        pMarker->SetDynamicallyAllocated(false);
        pMarker->SetWriteEnabled(false);
        pMarker->SetFactory(pMarkerFactory);
        RedGroupElement::AddElement(pMarker);

        SeatingText* pText = &mSeatingText[i];
        pText->SetDynamicallyAllocated(false);
        pText->SetWriteEnabled(false);
        pText->SetFactory(pTextFactory);
        RedGroupElement::AddElement(pText);

        mSeatingState[i] = seatingState_None;
    }

    mBackdrop.HUD::Item::SetName("Backdrop");
    mBackdrop.SetDynamicallyAllocated(false);
    mBackdrop.SetWriteEnabled(false);
    mBackdrop.SetFactory(pMarkerFactory);
    RedGroupElement::AddElement(&mBackdrop);

    sSeatingDisplays.AddLast(&mNode);
}

void HUD::ElementVehicleSeating::Read(PblConfig& config, Factory::ItemCallback pCallback,
                                      void* const pUserData)
{
    while (!config.IsDone())
    {
        PblConfig::Data data = config.ReadNextData();
        if (config.m_pChunk->PeekNextChildId() == CHUNK_ID('S', 'C', 'O', 'P'))
        {
            bool bFound = false;
            for (unsigned int i = 0; i < 4; ++i)
            {
                if (mMarkerTemplates[i].GetNameHash() == data.GetId())
                {
                    PblConfig scope(config.ReadNextScope(), true);
                    mMarkerTemplates[i].Read(scope, 0, 0);
                    bFound = true;
                    break;
                }
                if (mMarkerTextTemplate[i].GetNameHash() == data.GetId())
                {
                    PblConfig scope(config.ReadNextScope(), true);
                    mMarkerTextTemplate[i].Read(scope, 0, 0);
                    bFound = true;
                    break;
                }
            }

            if (!bFound)
            {
                if (mBackdrop.GetNameHash() == data.GetId())
                {
                    PblConfig scope(config.ReadNextScope(), true);
                    mBackdrop.Read(scope, 0, 0);
                }
                else
                {
                    ReadChild(config, data, pCallback, pUserData);
                }
            }
        }
        else
        {
            ReadData(config, data);
        }
    }

    const PblVector3& vPos = RedGroupElement::GetPosition();
    float fX = vPos.x;
    if (CameraManager::Instance()->GetNumCameras() <= 1)
    {
        fX = ConvertWideScreenX(fX, sViewportWidth, sViewportHeight);
    }
    RedGroupElement::SetPosition(fX, vPos.y, vPos.z);

    PostReadSetup();
}

void HUD::ElementVehicleSeating::PostReadSetup()
{
    char buffer[256];
    for (unsigned int i = 0; i < 4; ++i)
    {
        _snprintf(buffer, sizeof(buffer), "%s.%s", GetName(), mMarkerTemplates[i].GetName());
        mMarkerTemplates[i].SetDisplayName(buffer);
        _snprintf(buffer, sizeof(buffer), "%s.%s", GetName(), mMarkerTextTemplate[i].GetName());
        mMarkerTextTemplate[i].SetDisplayName(buffer);
    }
    _snprintf(buffer, sizeof(buffer), "%s.%s", GetName(), mBackdrop.GetName());
    mBackdrop.SetDisplayName(buffer);
}

bool HUD::ElementVehicleSeating::ReadData(PblConfig& config, PblConfig::Data& data)
{
    return HUD::ElementGroupPlayer::ReadData(config, data);
}

void HUD::ElementVehicleSeating::UpdateSeatingState(unsigned int uSeat, SeatingState eState,
                                                    const unsigned short* const pText)
{
    if (mSeatingState[uSeat] == eState)
    {
        return;
    }

    const bool bEnable = eState != seatingState_None;
    PblVector3 vOffset;
    vOffset.x = 0.0f;
    vOffset.y = 0.0f;
    vOffset.z = 0.0f;
    float fTextOffset = 0.0f;
    SeatingMarker& rMarker = mSeatingMarkers[uSeat];
    SeatingText& rText = mSeatingText[uSeat];

    if (bEnable)
    {
        rMarker.HUD::Element::Enable(false);
        rMarker = mMarkerTemplates[eState - 1];
        rMarker.RedInterfaceElement::SetMatrix(mMarkerTemplates[eState - 1].m_mLocal);
        rText.HUD::Element::Enable(false);
        rText.HUD::ElementText::operator=(mMarkerTextTemplate[eState - 1]);
        rText.RedInterfaceElement::SetMatrix(mMarkerTextTemplate[eState - 1].m_mLocal);

        const RedModel* pModel = mBackdrop.GetModel();
        if (pModel)
        {
            PblMatrix mHardpoint;
            if (pModel->GetBoneMatrix(sHPNames[uSeat], mHardpoint))
            {
                float fDepth = mBackdrop.GetDepth();
                fDepth *= Red3DModelElementLite::GetDepthMultiplier(true);
                vOffset = mHardpoint.GetTranslation();
                vOffset.x = (1.0f / fDepth) * vOffset.x;
                vOffset.y = -((1.0f / fDepth) * vOffset.y);
            }
        }
        else
        {
            float fY = 0.0f;
            unsigned int i = uSeat;
            while (i > 0)
            {
                --i;
                const RedFont* pFont = mSeatingText[i].GetFont();
                fY -= pFont ? (float)pFont->GetHeight() : 0.0f;
            }
            vOffset.y = fY;
        }

        const RedFont* pFont = mSeatingText[uSeat].GetFont();
        fTextOffset = vOffset.y - (pFont ? (float)pFont->GetHeight() * 0.5f : 0.0f);
    }

    const PblVector3& vMarkerPos = rMarker.RedInterfaceElement::GetPosition();
    rMarker.RedInterfaceElement::SetPosition(
        PblVector3(vMarkerPos.x + vOffset.x, vMarkerPos.y + vOffset.y, vMarkerPos.z + vOffset.z));
    rMarker.RedInterfaceElement::Scale(0.4f, 0.4f);
    rMarker.HUD::Element::Enable(bEnable);

    const PblVector3& vTextPos = rText.RedInterfaceElement::GetPosition();
    rText.RedInterfaceElement::SetPosition(
        PblVector3(vTextPos.x + 0.0f, vTextPos.y + fTextOffset, vTextPos.z + 0.0f));
    rText.HUD::Element::Enable(pText && bEnable);
    rText.RedTextElement::SetText(pText, true);

    mSeatingState[uSeat] = eState;
    mChanged = true;
}

unsigned int HUD::ElementVehicleSeating::UpdateSeatingMarkers(const Character* const pCharacter,
                                                              const GameObject* const pObject)
{
    unsigned int uNumSeats = 0;
    unsigned int uSeat = 0;
    if (pObject)
    {
        for (PblList<Controllable>::Itor itor(pObject->GetControllableList()); (Controllable*)itor; ++itor)
        {
            if (uSeat >= 10)
            {
                return uNumSeats;
            }

            Controllable* pSeat = itor;
            const Controllable* pPilot = pSeat->GetPilot();
            const ControllableClass* pClass = pSeat->GetControllableClass();

            SeatingState eState;
            const Character* pPilotCharacter;
            if (pPilot)
            {
                if (pPilot->GetPlayerId() >= 0)
                {
                    pPilotCharacter = pPilot->mCharacter;
                    eState = pPilotCharacter != pCharacter ? seatingState_Player : seatingState_Self;
                }
                else
                {
                    eState = seatingState_AI;
                    pPilotCharacter = pPilot->mCharacter;
                }
            }
            else
            {
                eState = seatingState_Empty;
                pPilotCharacter = 0;
            }

            const unsigned short* pText;
            if (pClass)
            {
                if (eState != seatingState_Empty && pPilotCharacter)
                {
                    pText = pPilotCharacter->GetName();
                }
                else
                {
                    pText = RedLocalizeDB::Find(pClass->mLocalNameID, true);
                }
            }
            else
            {
                pText = 0;
            }

            UpdateSeatingState(uSeat, eState, pText);
            ++uSeat;
            ++uNumSeats;
        }
        if (uSeat >= 10)
        {
            return uNumSeats;
        }
    }

    for (; uSeat < 10; ++uSeat)
    {
        UpdateSeatingState(uSeat, seatingState_None, 0);
    }
    return uNumSeats;
}

void HUD::ElementVehicleSeating::Update(const float fElapsed)
{
    if (mPlayerIndex >= 0)
    {
        unsigned int uNumSeats = 0;
        Character* pCharacter = NetGame::GetLocalPlayer(mPlayerIndex);
        if (pCharacter)
        {
            const Controllable* pControllable = pCharacter->GetControllable();
            const Controllable* pPilot = 0;
            if (pControllable)
            {
                pPilot = pControllable->GetPilot();
            }
            const GameObject* pPilotObject = pPilot ? pPilot->GetGameObject() : 0;
            const GameObject* pVehicle = pControllable ? pControllable->GetGameObject() : 0;
            uNumSeats = UpdateSeatingMarkers(pCharacter, pPilotObject == pVehicle ? 0 : pVehicle);
            if (!uNumSeats)
            {
                mBackdrop.SetModel(0u);
            }
        }
        mBackdrop.HUD::Element::Enable(uNumSeats != 0);
    }
    HUD::Element::Update(fElapsed);
}

HUD::ElementVehicleSeating* HUD::ElementVehicleSeating::FindByPlayerIndex(const int playerIndex)
{
    for (PblListSingle::Itor itor(sSeatingDisplays); itor.GetNode() != sSeatingDisplays.GetTerminator(); ++itor)
    {
        ElementVehicleSeating* pDisplay = (ElementVehicleSeating*)(
            itor.GetNode()->GetObjectA(&sSeatingDisplays, offsetof(ElementVehicleSeating, mNode)));
        if (pDisplay->mPlayerIndex == playerIndex)
        {
            return pDisplay;
        }
    }
    return 0;
}

void HUD::ElementVehicleSeating::Clear()
{
    for (unsigned int i = 0; i < 10; ++i)
    {
        UpdateSeatingState(i, seatingState_None, 0);
    }
}

bool HUD::ElementVehicleSeating::SetProperty(const unsigned int uHashID, const void* pValue)
{
    return HUD::ElementGroupPlayer::SetProperty(uHashID, pValue);
}

bool HUD::ElementVehicleSeating::GetProperty(const unsigned int uHashID, void* pValue)
{
    return HUD::ElementGroupPlayer::GetProperty(uHashID, pValue);
}

void HUD::ElementVehicleSeating::WriteData(HUD::File& file, unsigned int uTabs)
{
    float fX;
    if (CameraManager::sInstance->GetNumCameras() > 1)
    {
        fX = RedGroupElement::GetPosition().x;
    }
    else
    {
        fX = HUD::ConvertXForWideScreen(RedGroupElement::GetPosition().x, GetContainerViewWidth(), GetContainerViewHeight());
    }
    const PblVector3& vPosition = RedGroupElement::GetPosition();
    RedGroupElement::SetPosition(fX, vPosition.y, vPosition.z);
    HUD::ElementGroupPlayer::WriteData(file, uTabs);
    mBackdrop.Write(file, uTabs, mBackdrop.GetName());
    for (unsigned int i = 0; i < 4; ++i)
    {
        mMarkerTemplates[i].Write(file, uTabs, mMarkerTemplates[i].GetName());
        mMarkerTextTemplate[i].Write(file, uTabs, mMarkerTextTemplate[i].GetName());
    }
}

PblListSingle HUD::ElementVehicleSeating::sSeatingDisplays;
