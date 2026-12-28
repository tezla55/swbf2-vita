#include "StatIconDisplay.h"

void StatIconDisplay::Create()
{
    sInstance[0] = new StatIconDisplay;
}

StatIconDisplay::StatIconDisplay()
{
}

StatIconDisplay::~StatIconDisplay()
{
}

bool StatIconDisplay::Update(float fDeltaTime)
{
    return true;
}

void StatIconDisplay::Destroy()
{
    if (sInstance[0])
    {
        delete sInstance[0];
        sInstance[0] = 0;
    }
}

StatIconDisplay* StatIconDisplay::sInstance[1];
