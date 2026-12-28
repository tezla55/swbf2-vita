#include <stdarg.h>
#include <stdio.h>

#include "HUDEvent.h"
#include "HUDEventQueue.h"
#include "GameLoop.h"
#include "HUDItem.h"
#include "PebbleFL/Common/PblHashTable.h"

PblListSingle HUD::EventClass::sList;

HUD::EventClass::EventClass(unsigned int uHashID, Type eType, char const* const pName,
                            bool bFreeName)
    : mHashID(uHashID)
    , mType(eType)
{
    mRefCount = 1;
    mFreeName = bFreeName;

    mName = 0;

    HUD::CopyName(&mName, pName, 1);

    sList.AddLast(&mNode);
}

HUD::EventClass* HUD::EventClass::Create(Type eType, const char* pFormat, ...)
{
    char acName[0x400];

    va_list args;
    va_start(args, pFormat);
    _vsnprintf(acName, sizeof(acName), pFormat, args);
    va_end(args);

    return new EventClass(PblHash(acName), eType, acName, true);
}

HUD::EventHandler::EventHandler()
    : mFunc(0)
    , mData(0)
    , mClass(0)
{
}

HUD::EventHandler::~EventHandler()
{
    if (mNode.IsAttached())
    {
        mNode.Remove();
    }
}

void HUD::EventHandler::Init(void (*const pFunc)(const Event&, void* const), void* const pData)
{
    mFunc = pFunc;
    mData = pData;
}

void HUD::EventHandler::HandleEvent(const Event& event) const
{
    mFunc(event, mData);
}

HUD::EventClass::Type HUD::EventClass::GetType() const
{
    return mType;
}

void HUD::EventClass::Send(const Event& event) const
{

    for (PblListDouble::Itor itor(mHandlerList);
         itor.GetNode() != mHandlerList.GetTerminator(); ++itor)
    {
        const EventHandler* pHandler = (EventHandler*)(
            itor.GetNode()->GetObjectA(&mHandlerList, offsetof(EventHandler, mNode)));
        pHandler->HandleEvent(event);
    }
}

HUD::Event::Event(const EventClass* const pClass, bool bValue)
{
    mClass = const_cast<EventClass*>(pClass);
    mData.boolValue = bValue;
}

HUD::Event::Event(const EventClass* const pClass, float fValue)
{
    mClass = const_cast<EventClass*>(pClass);
    mData.floatValue = fValue;
}

HUD::Event::Event(const EventClass* const pClass, int iValue)
{
    mClass = const_cast<EventClass*>(pClass);
    mData.intValue = iValue;
}

HUD::Event::Event(const EventClass* const pClass, const RedColor* const pColor)
{
    mClass = const_cast<EventClass*>(pClass);
    mData.color = const_cast<RedColor*>(pColor);
}

HUD::Event::Event(const EventClass* const pClass, const PblVector3* const pVector)
{
    mClass = const_cast<EventClass*>(pClass);
    mData.vector3 = const_cast<PblVector3*>(pVector);
}

HUD::Event::Event(const EventClass* const pClass, const RedModel* const pModel)
{
    mClass = const_cast<EventClass*>(pClass);
    mData.model = const_cast<RedModel*>(pModel);
}

HUD::Event::Event(const EventClass* const pClass, const wchar_t* const pString)
{
    mClass = const_cast<EventClass*>(pClass);
    mData.string = (unsigned short*)pString;
}

void HUD::Event::Send() const
{
    mClass->Send(*this);
}

const HUD::EventClass* HUD::Event::GetClass() const
{
    return mClass;
}

float HUD::Event::GetDataFloat() const
{
    switch (mClass->GetType())
    {
    case EventClass::type_Int:
        return (float)mData.intValue;
    case EventClass::type_Uint:
        return (float)mData.intValue;
    case EventClass::type_Float:
        return mData.floatValue;
    default:
        return 0.0f;
    }
}

bool HUD::Event::GetDataBool() const
{
    switch (mClass->GetType())
    {
    case EventClass::type_Bool:
        return mData.boolValue;
    case EventClass::type_Int:
    case EventClass::type_Uint:
    case EventClass::type_Float:
        return mData.uintValue != 0;
    default:
        return false;
    }
}

HUD::Event::Event(const EventClass* const pClass, const RedTexture* const pTexture)
{
    mClass = const_cast<EventClass*>(pClass);
    mData.texture = const_cast<RedTexture*>(pTexture);
}

const char* HUD::EventHandler::GetRegisteredClassName(bool bEmptyIfMissing) const
{
    if (mClass)
    {
        return mClass->GetName();
    }
    return bEmptyIfMissing ? "" : 0;
}

const char* HUD::EventClass::GetName() const
{
    return mName;
}

HUD::EventClass* HUD::EventClass::GetFirst()
{
    PblListSingle::Node* node = sList.mHead.mNext;
    return node == &sList.mHead ? 0 : reinterpret_cast<EventClass*>(reinterpret_cast<char*>(node) - offsetof(EventClass, mNode));
}

HUD::EventClass* HUD::EventClass::GetLast()
{
    if (sList.mHead.mNext != &sList.mHead)
    {
        PblListSingle::Node* last = 0;
        for (PblListSingle::Node* node = sList.GetFirst(); node != sList.GetTerminator(); node = node->GetNext())
        {
            last = node;
        }
        if (last != &sList.mHead)
        {
            return reinterpret_cast<EventClass*>(reinterpret_cast<char*>(last) - offsetof(EventClass, mNode));
        }
    }
    return 0;
}

HUD::EventClass* HUD::EventClass::GetNext(EventClass* pEvent)
{
    PblListSingle::Node* node = pEvent->mNode.mNext;
    return node == &sList.mHead ? 0 : reinterpret_cast<EventClass*>(reinterpret_cast<char*>(node) - offsetof(EventClass, mNode));
}

HUD::EventClass* HUD::EventClass::GetPrevious(EventClass* pEvent)
{
    return (EventClass*)(pEvent->mNode.GetPrevious()->GetObjectA(
        &sList, offsetof(EventClass, mNode)));
}

void HUD::EventQueue::AddEvent(const HUD::Event* pEvent, float fDelay)
{
    if (!pEvent)
    {
        return;
    }
    for (int i = 0; i < 32; ++i)
    {
        HUD::DelayedEvent& slot = HUD::gEventList[i];
        if (slot.activationTime < 0.0f)
        {
            slot.e = *pEvent;
            slot.activationTime = GameLoop::GetMissionTime() + fDelay;
            return;
        }
    }
}

void HUD::Event::SendDelayed(float fDelay) const
{
    HUD::EventQueue::AddEvent(this, fDelay);
}

HUD::EventClass::~EventClass()
{
    if (mFreeName)
    {
        FreeName(&mName);
    }
    mHandlerList.Clear();
}

void HUD::EventClass::RegisterEventHandler(EventHandler& handler)
{
    if (handler.mNode.IsAttached())
    {
        handler.mNode.Remove();
    }
    mHandlerList.AddLast(&handler.mNode);
    handler.mClass = this;
}

unsigned int HUD::EventClass::AddRef()
{
    return ++mRefCount;
}

HUD::EventClass* HUD::EventClass::FindByHashID(unsigned int uHashID)
{
    for (PblListSingle::Itor itor(sList);
         itor.GetNode() != sList.GetTerminator(); ++itor)
    {
        EventClass* pEvent = (EventClass*)(
            itor.GetNode()->GetObjectA(&sList, offsetof(EventClass, mNode)));
        if (pEvent->mHashID == uHashID)
        {
            return pEvent;
        }
    }
    return 0;
}

void HUD::EventClass::DestroyAll()
{
    PblListSingle::Node* pNode = sList.mHead.mNext;
    while (pNode != &sList.mHead)
    {
        EventClass* pEvent = (EventClass*)((char*)pNode - offsetof(EventClass, mNode));
        pNode = pNode->mNext;
        delete pEvent;
    }
    sList.Clear();
}

HUD::Event::Data HUD::Event::GetData() const
{
    return mData;
}

HUD::Event::Event(const EventClass* const pClass, unsigned int uValue)
{
    mClass = const_cast<EventClass*>(pClass);
    mData.uintValue = uValue;
}
