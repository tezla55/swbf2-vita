#pragma once

#include <stddef.h>

#include "Thread.h"
#include "RedEngineFL/Interface/RedInterfaceScreen.h"
#include "RedEngineFL/Interface/RedTextElement.h"

class EntityItem;

namespace ItemTimerDisplay
{

class DisplayThread : public Thread
{
public:

    DisplayThread() {}

    virtual bool Update(float fDeltaTime);

    int mJoystickIndex;
    int mItemTimerCount;
    EntityItem* mItemArray[8];
    RedScreenGroupElement mItemGroup[8];
    RedTextElement mItemText[8];
};

void Create();
void Destroy();
void Init();
void Reset();
void AddItemTimer(EntityItem* pItem);
void RemoveItemTimer(EntityItem* pItem);
void HideAll();

}
