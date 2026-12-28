#include <new>
#include <float.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "HUDItem.h"
#include "HUDEvent.h"
#include "PebbleFL/Common/PblHashTable.h"
#include "PebbleFL/Common/PblUnicode.h"

static char* sDefaultNames[2] = { "", "Unnamed" };

bool HUD::Item::WriteEnabled() const
{
    return mWriteEnabled;
}

HUD::Item::Factory::Type HUD::Item::GetType() const
{
    return Factory::type_Item;
}

void HUD::File::WriteTabs(unsigned int uTabs)
{
    for (unsigned int i = uTabs; i; --i)
    {
        WriteString("    ");
    }
}

void HUD::File::WriteStringf(const char* pFormat, ...)
{
    char acBuffer[1024];
    va_list args;
    va_start(args, pFormat);
    _vsnprintf(acBuffer, sizeof(acBuffer), pFormat, args);
    WriteString(acBuffer);
}

void HUD::File::WriteProperty(const char* const pName, unsigned int uTabs,
                              const char* const pValue, const char* const pDefault)
{
    if (pValue && strlen(pValue) && strcmp(pValue, pDefault))
    {
        WriteTabs(uTabs);
        WriteStringf("%s(\"%s\")\n", pName, pValue);
    }
}

void HUD::File::WriteProperty(const char* const pName, unsigned int uTabs, int iValue,
                              int iDefault)
{
    if (iValue != iDefault)
    {
        WriteTabs(uTabs);
        WriteStringf("%s(%d)\n", pName, iValue);
    }
}

void HUD::File::WriteProperty(const char* const pName, unsigned int uTabs, int iValue0,
                              int iValue1, int iValue2, int iDefault0, int iDefault1,
                              int iDefault2)
{
    if (iValue0 != iDefault0 || iValue1 != iDefault1 || iValue2 != iDefault2)
    {
        WriteTabs(uTabs);
        WriteStringf("%s(%d, %d, %d)\n", pName, iValue0, iValue1, iValue2);
    }
}

void HUD::File::WriteProperty(const char* const pName, unsigned int uTabs, float fValue,
                              float fDefault)
{
    if (fValue != fDefault)
    {
        WriteTabs(uTabs);
        WriteStringf("%s(%f)\n", pName, fValue);
    }
}

void HUD::File::WriteProperty(const char* const pName, unsigned int uTabs, float fValue0,
                              float fValue1, float fDefault0, float fDefault1)
{
    if (fValue0 != fDefault0 || fValue1 != fDefault1)
    {
        WriteTabs(uTabs);
        WriteStringf("%s(%f, %f)\n", pName, fValue0, fValue1);
    }
}

void HUD::File::WriteProperty(const char* const pName, unsigned int uTabs, float fValue0,
                              float fValue1, float fValue2, float fDefault0, float fDefault1,
                              float fDefault2)
{
    if (fValue0 != fDefault0 || fValue1 != fDefault1 || fValue2 != fDefault2)
    {
        WriteTabs(uTabs);
        WriteStringf("%s(%f, %f, %f)\n", pName, fValue0, fValue1, fValue2);
    }
}

void HUD::File::WriteProperty(const char* const pName, unsigned int uTabs, float fValue0,
                              float fValue1, float fValue2, float fValue3, float fDefault0,
                              float fDefault1, float fDefault2, float fDefault3)
{
    if (fValue0 != fDefault0 || fValue1 != fDefault1 || fValue2 != fDefault2 ||
        fValue3 != fDefault3)
    {
        WriteTabs(uTabs);
        WriteStringf("%s(%f, %f, %f, %f)\n", pName, fValue0, fValue1, fValue2, fValue3);
    }
}

HUD::Item::Factory::Property::Data::Data()
{
    mName = "Unknown";
    mHashID = 0;
    mType = type_Invalid;
}

HUD::Item::Factory::Property::Property()
{
    mData = new Data();
}

HUD::Item::Factory::Property::~Property()
{
    if (mData)
    {
        delete mData;
        mData = 0;
    }
}

void HUD::Item::Factory::Property::Init(char* pName, PblListSingle& list, int iMin, int iMax)
{
    if (!mData)
    {
        return;
    }

    mData->mName = pName;
    mData->mHashID = PblHash(pName);
    mData->mType = type_Int;
    mData->mInfo.intRange.minValue = iMin;
    mData->mInfo.intRange.maxValue = iMax;

    list.AddLast(&mNode);
}

void HUD::Item::Factory::Property::Init(char* pName, PblListSingle& list,
                                        float fMin, float fMax, float fStep)
{
    if (!mData)
    {
        return;
    }

    mData->mName = pName;
    mData->mHashID = PblHash(pName);
    mData->mType = type_Float;
    mData->mInfo.floatRange.minValue = fMin;
    mData->mInfo.floatRange.maxValue = fMax;
    mData->mInfo.floatRange.stepValue = fStep;

    list.AddLast(&mNode);
}

void HUD::Item::Factory::Property::Init(char* pName, PblListSingle& list,
                                        char** ppEnumStrings,
                                        unsigned int uMinValue, unsigned int uMaxValue)
{
    if (!mData)
    {
        return;
    }

    mData->mName = pName;
    mData->mHashID = PblHash(pName);
    mData->mType = type_Enum;
    mData->mInfo.enumRange.enumStrings = ppEnumStrings;
    mData->mInfo.enumRange.minValue = uMinValue;
    mData->mInfo.enumRange.maxValue = uMaxValue;

    list.AddLast(&mNode);
}

void HUD::Item::Factory::Property::Init(char* pName, PblListSingle& list, Type eType)
{
    if (!mData)
    {
        return;
    }

    mData->mName = pName;
    mData->mHashID = PblHash(pName);
    mData->mType = eType;

    switch (mData->mType)
    {
    case type_Vector2:
    case type_Vector3:
    case type_Vector4:
        for (int i = 0; i < 4; ++i)
        {
            mData->mInfo.vectorRange.range[i].minValue = -FLT_MAX;
            mData->mInfo.vectorRange.range[i].maxValue = FLT_MAX;
            mData->mInfo.vectorRange.range[i].stepValue = 1.0f;
        }
        break;
    }

    list.AddLast(&mNode);
}

void HUD::Item::Factory::Property::InitVectorRange(Axis eAxis, const float fMin,
                                                   const float fMax, const float fStep)
{
    if (!mData)
    {
        return;
    }

    mData->mInfo.vectorRange.range[eAxis - 1].minValue = fMin;
    mData->mInfo.vectorRange.range[eAxis - 1].maxValue = fMax;
    mData->mInfo.vectorRange.range[eAxis - 1].stepValue = fStep;
}

const char* HUD::Item::Factory::Property::GetName() const
{
    return mData ? mData->mName : 0;
}

unsigned int HUD::Item::Factory::Property::GetHashID() const
{
    return mData ? mData->mHashID : 0;
}

HUD::Item::Factory::Property::Type HUD::Item::Factory::Property::GetType() const
{
    return mData ? mData->mType : type_Invalid;
}

unsigned int HUD::Item::Factory::Property::GetMinEnumValue() const
{
    return mData ? mData->mInfo.enumRange.minValue : 0;
}

unsigned int HUD::Item::Factory::Property::GetMaxEnumValue() const
{
    return mData ? mData->mInfo.enumRange.maxValue : 0;
}

float HUD::Item::Factory::Property::GetMinFloatValue() const
{
    return mData ? mData->mInfo.floatRange.minValue : 0.0f;
}

float HUD::Item::Factory::Property::GetMaxFloatValue() const
{
    return mData ? mData->mInfo.floatRange.maxValue : 0.0f;
}

float HUD::Item::Factory::Property::GetStepFloatValue() const
{
    return mData ? mData->mInfo.floatRange.stepValue : 0.0f;
}

int HUD::Item::Factory::Property::GetMinIntValue() const
{
    return mData ? mData->mInfo.intRange.minValue : 0;
}

int HUD::Item::Factory::Property::GetMaxIntValue() const
{
    return mData ? mData->mInfo.intRange.maxValue : 0;
}

float HUD::Item::Factory::Property::GetMinVectorValue(Axis eAxis) const
{
    return mData ? mData->mInfo.vectorRange.range[eAxis - 1].minValue : 0.0f;
}

float HUD::Item::Factory::Property::GetMaxVectorValue(Axis eAxis) const
{
    return mData ? mData->mInfo.vectorRange.range[eAxis - 1].maxValue : 0.0f;
}

float HUD::Item::Factory::Property::GetStepVectorValue(Axis eAxis) const
{
    return mData ? mData->mInfo.vectorRange.range[eAxis - 1].stepValue : 0.0f;
}

PblListDouble HUD::Item::Factory::sList;

HUD::Item::Factory::Factory(unsigned int uHashID)
    : mHashID(uHashID)
{
    mType = type_Item;
    mName = "Unnamed";
    sList.AddFirst(&mNode);
}

HUD::Item::Factory::~Factory()
{
}

HUD::Item::Factory::Type HUD::Item::Factory::GetType() const
{
    return mType;
}

const char* HUD::Item::Factory::GetName() const
{
    return mName;
}

const HUD::Item::Factory::Property* HUD::Item::Factory::PropertyGetFirst() const
{
    if (mProperties.IsEmpty())
    {
        return 0;
    }
    return (const Property*)(
        mProperties.GetFirst()->GetObjectA(&mProperties, offsetof(Property, mNode)));
}

const HUD::Item::Factory::Property* HUD::Item::Factory::PropertyGetLast() const
{
    if (mProperties.IsEmpty())
    {
        return 0;
    }
    const PblListSingle::Node* pLast = 0;
    for (const PblListSingle::Node* pNode = mProperties.mHead.mNext;
         pNode != &mProperties.mHead; pNode = pNode->mNext)
    {
        pLast = pNode;
    }
    return pLast == &mProperties.mHead ? 0 : (const Property*)pLast;
}

const HUD::Item::Factory::Property* HUD::Item::Factory::PropertyGetNext(
    const Property* const pProperty) const
{
    PblListSingle::Node* const node = pProperty->mNode.GetNext();
    return (const Property*)node->GetObjectA(&mProperties, offsetof(Property, mNode));
}

const HUD::Item::Factory::Property* HUD::Item::Factory::PropertyGetPrevious(
    const Property* const pProperty) const
{
    return (const Property*)(
        pProperty->mNode.GetPrevious()->GetObjectA(&mProperties, offsetof(Property, mNode)));
}

HUD::Item::Factory* HUD::Item::Factory::FindByHashID(unsigned int uHashID)
{
    for (PblListDouble::Itor itor(sList); itor.GetNode() != sList.GetTerminator(); ++itor)
    {
        Factory* pFactory = (Factory*)(
            itor.GetNode()->GetObjectA(&sList, offsetof(Factory, mNode)));
        if (pFactory->mHashID == uHashID)
        {
            return pFactory;
        }
    }
    return 0;
}

void HUD::Item::Factory::DestroyAll()
{
    PblListDouble::Node* pNode = sList.mTerminator.mNext;
    while (pNode != &sList.mTerminator)
    {
        Factory* pFactory = (Factory*)((char*)pNode - offsetof(Factory, mNode));
        pNode = pNode->mNext;
        delete pFactory;
    }
    sList.Clear();
}

PblListSingle HUD::Item::sList;

HUD::Item::Item(const char* const pName, Factory::ItemCallback pCallback,
                void* const pUserData)
    : mNameHash(0), mName(0), mNameDisplay(0)
{
    mWriteEnabled = true;
    if (pName)
    {
        SetName(pName);
    }
    sList.AddLast(&mItemNode);
    if (pCallback)
    {
        pCallback(this, pUserData);
    }
}

HUD::Item::~Item()
{
    if (mNameDisplay != mName)
    {
        FreeName(&mNameDisplay);
    }
    FreeName(&mName);
    mItemNode.Remove();
}

unsigned int HUD::Item::GetNameHash() const
{
    return mNameHash;
}

char* HUD::Item::sEventFilter;

unsigned int HUD::Item::sEventIndex;

void HUD::Item::GetFilteredEventName(const char* const pName, char* const pBuffer,
                                     unsigned int uSize)
{
    if (sEventFilter)
    {
        const char* pSrc = pName;
        const char* pFilter = sEventFilter;
        while (*pSrc == *pFilter && *pSrc && *pFilter)
        {
            ++pSrc;
            ++pFilter;
        }
        if (*pFilter == '%')
        {
            const unsigned int uLen = (unsigned int)(pSrc - pName);
            memcpy(pBuffer, pName, uLen);
            pBuffer[uLen] = 0;
            _snprintf(pBuffer + uLen, uSize - 1, "%d", sEventIndex);
            while (*pSrc >= '0' && *pSrc <= '9' && *pSrc)
            {
                ++pSrc;
            }
            strlcat(pBuffer, pSrc, uSize - 1);
            return;
        }
    }
    strncpy(pBuffer, pName, uSize - 1);
}

HUD::EventClass* HUD::EventHandler::GetRegisteredClass() const
{
    return mClass;
}

void HUD::EventClass::UnregisterEventHandler(HUD::EventHandler& handler)
{
    handler.mNode.Remove();
    handler.mClass = 0;
}

void HUD::Item::SetEvent(const char* pName, EventHandler& handler)
{
    if (handler.GetRegisteredClass())
    {
        handler.GetRegisteredClass()->UnregisterEventHandler(handler);
    }
    if (pName)
    {
        EventClass* pClass = EventClass::FindByHashID(PblHash(pName));
        if (pClass)
        {
            pClass->RegisterEventHandler(handler);
        }
    }
}

void HUD::Item::SetEventFilter(const char* const pFilter, unsigned int uIndex)
{
    sEventFilter = (char*)pFilter;
    sEventIndex = uIndex;
}

void HUD::Item::SetName(const char* const pName)
{
    mNameHash = PblHash(pName);
    if (mNameDisplay != mName)
    {
        FreeName(&mNameDisplay);
    }
    FreeName(&mName);

    char acName[512];
    GetFilteredEventName(pName, acName, sizeof(acName));
    CopyName(&mName, acName, 1);
    if (!mNameDisplay)
    {
        mNameDisplay = mName;
    }
}

const char* HUD::Item::GetName() const
{
    return mName;
}

HUD::Item* HUD::Item::GetFirst()
{
    PblListSingle::Node* pNode = sList.mHead.mNext;
    if (pNode == &sList.mHead)
    {
        return 0;
    }
    return (Item*)((char*)pNode - offsetof(Item, mItemNode));
}

HUD::Item* HUD::Item::GetNext(Item* const pItem)
{
    PblListSingle::Node* pNode = pItem->mItemNode.mNext;
    if (pNode == &sList.mHead)
    {
        return 0;
    }
    return (Item*)((char*)pNode - offsetof(Item, mItemNode));
}

void HUD::Item::SetDisplayName(const char* const pName)
{
    if (mNameDisplay == mName)
    {
        mNameDisplay = 0;
    }
    FreeName(&mNameDisplay);
    CopyName(&mNameDisplay, pName, 0);
}

const char* HUD::Item::GetDisplayName() const
{
    return mNameDisplay;
}

HUD::Item* HUD::Item::SetFactory(const Factory* const pFactory)
{
    mFactory = pFactory;
    return this;
}

const HUD::Item::Factory* HUD::Item::GetFactory() const
{
    return mFactory;
}

#include <string.h>
extern "C" int R0VitaCtlOn(void);
extern "C" void Stage4Log(const char* fmt, ...);
static const struct { const char* item; const char* prop; int arg; float v; } kR0Hud[] = {

    { "player1tooltipsGroup.BorderBox", "Rect", 1, 0.640000f },
    { "player1tooltipsTEXT", "Position", 1, 0.276250f },

    { "player1targetnamegroup", "Position", 1, 0.012799f },

    { "player1.heroSelect", "Position", 1, 0.790000f },
    { "player1.heroSelectMessage", "Color", 2, 255.0f },
    { "player1.heroSelectTimer", "Position", 1, -0.050000f },
    { "player1.heroSelectTimer", "Color", 0, 244.0f },
    { "player1.heroSelectTimer", "Color", 1, 244.0f },
    { "player1.heroSelectTimer", "Color", 2, 162.0f },
};
void R0HudFix(const char* pcName, PblConfig::Data& data)
{
    if (!pcName || !R0VitaCtlOn()) return;
    if (strstr(pcName, "tooltips") || strstr(pcName, "heroSelect") || strstr(pcName, "player1target"))
        Stage4Log("R0HUD %s id=%08x n=%u %.4f %.4f %.4f", pcName, data.GetId(), data.GetNumArgs(), data.GetFloatArg(0),
                  data.GetNumArgs() > 1 ? data.GetFloatArg(1) : 0.0, data.GetNumArgs() > 2 ? data.GetFloatArg(2) : 0.0);
    for (unsigned i = 0; i < sizeof(kR0Hud) / sizeof(kR0Hud[0]); ++i)
        if (data.GetId() == PblHash(kR0Hud[i].prop) && !strcmp(pcName, kR0Hud[i].item))
            *(float*)&data.m_auiArgs[kR0Hud[i].arg] = kR0Hud[i].v;
}

void HUD::Item::Read(PblConfig& config, Factory::ItemCallback pCallback,
                     void* const pUserData)
{
    while (!config.IsDone())
    {
        if (config.m_pChunk->PeekNextChildId() == CHUNK_ID('D', 'A', 'T', 'A'))
        {
            PblConfig::Data data = config.ReadNextData();
            R0HudFix(GetName(), data);
            ReadData(config, data);
        }
        else if (config.m_pChunk->PeekNextChildId() == CHUNK_ID('S', 'C', 'O', 'P'))
        {
            PblConfig scope(config.ReadNextScope(), true);
            Read(scope, pCallback, pUserData);
        }
    }
    PostReadSetup();
}

void HUD::Item::Write(HUD::File& file, unsigned int uTabs, const char* pType)
{
    file.WriteTabs(uTabs);
    if (!pType)
    {
        pType = GetFactory()->GetName();
    }
    file.WriteStringf("%s(\"%s\")\n", pType, GetName());
    file.WriteTabs(uTabs);
    ++uTabs;
    file.WriteString("{\n");
    WriteData(file, uTabs);
    file.WriteTabs(uTabs - 1);
    file.WriteString("}\n\n");
}

bool HUD::Item::ReadEvent(PblConfig::Data& data, EventHandler& handler)
{
    char acName[512];
    GetFilteredEventName(data.GetStringArg(0), acName, sizeof(acName));
    EventClass* pClass = EventClass::FindByHashID(PblHash(acName));
    if (pClass)
    {
        pClass->RegisterEventHandler(handler);
    }
    return true;
}

HUD::EventClass* HUD::Item::CreateEventA(const char* const pName, EventClass::Type eType)
{
    char acName[512];
    GetFilteredEventName(pName, acName, sizeof(acName));
    EventClass* pClass = EventClass::FindByHashID(PblHash(acName));
    if (pClass)
    {
        pClass->AddRef();
        return pClass;
    }
    return EventClass::Create(eType, acName);
}

void HUD::CopyName(char** ppDest, const char* const pSource, bool bUseUnnamed)
{
    if (pSource)
    {

        size_t uLength = strlen(pSource) + 1;

        *ppDest = new char[uLength];
        if (*ppDest)
        {
            strncpy(*ppDest, pSource, uLength);
        }
    }

    if (!*ppDest)
    {
        *ppDest = bUseUnnamed ? sDefaultNames[1] : sDefaultNames[0];
    }
}

void HUD::FreeName(char** ppName)
{
    if (*ppName)
    {
        bool bIsDefault = false;
        for (unsigned int i = 0; i < sizeof(sDefaultNames) / sizeof(sDefaultNames[0]); ++i)
        {
            if (*ppName == sDefaultNames[i])
            {
                bIsDefault = true;
                break;
            }
        }
        if (!bIsDefault)
        {
            delete[] *ppName;
        }
        *ppName = 0;
    }
}
