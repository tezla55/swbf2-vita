#include "ChangeClassDisplay.h"

ChangeClassDisplay* ChangeClassDisplay::sInstance[1];

void ChangeClassDisplay::Create()
{
    sInstance[0] = new ChangeClassDisplay;
}

void ChangeClassDisplay::Destroy()
{
    if (sInstance[0])
    {
        delete sInstance[0];
        sInstance[0] = 0;
    }
}

ChangeClassDisplay::ChangeClassDisplay()
{
}

ChangeClassDisplay::~ChangeClassDisplay()
{
}

bool ChangeClassDisplay::Update(float fDeltaTime)
{
    return true;
}
