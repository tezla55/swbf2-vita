#include "HUDEventQueue.h"
#include "GameLoop.h"

namespace HUD
{

DelayedEvent gEventList[32];

void RemoveAllEvents()
{
    for (int i = 0; i < 32; i++)
    {
        gEventList[i].activationTime = -1.0f;
    }
}

void EventQueue::Create()
{
    RemoveAllEvents();
    sEventQueue.ActivateThread(0, PER_FRAME);
}

EventQueue::~EventQueue()
{
    RemoveAllEvents();
}

bool EventQueue::Update(float)
{
    for (int i = 0; i < 32; i++)
    {
        DelayedEvent& kEvent = gEventList[i];
        if (kEvent.activationTime > 0.0f
            && GameLoop::GetMissionTime() > kEvent.activationTime)
        {
            kEvent.e.Send();
            kEvent.activationTime = -1.0f;
        }
    }
    return true;
}

}

void HUD::EventQueue::Destroy()
{
    RemoveAllEvents();
    sEventQueue.DeactivateThread();
}

HUD::EventQueue::EventQueue()
{
    RemoveAllEvents();
}

HUD::EventQueue HUD::EventQueue::sEventQueue;
