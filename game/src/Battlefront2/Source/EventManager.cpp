#include "EventManager.h"
#include "Battlefront2/Source/EventManager.h"

#include "EventManager_CommandPost.h"
#include "EventManager_Object.h"
#include "EventManager_LuaUser.h"

namespace EventManager
{
namespace CommandPostEvent
{
void Cleanup();
}
namespace ControllableEvent
{
void Cleanup();
}
namespace FlagEvent
{
void Cleanup();
}
namespace ObjectEvent
{
void Cleanup();
}
namespace CharacterEvent
{
void Cleanup();
}
namespace RegionEvent
{
void Cleanup();
}
namespace TeamEvent
{
void Cleanup();
}
namespace TimerEvent
{
void Cleanup();
}
}

namespace EventManager
{
namespace CommandPostEvent
{
void Init();
}
namespace FlagEvent
{
void Init();
}
namespace CharacterEvent
{
void Init();
}
namespace RegionEvent
{
void Init();
}
namespace LuaUserEvent
{
void Init();
}
namespace ObjectEvent
{
void Init();
}
namespace TeamEvent
{
void Init();
}

namespace TimerEvent
{
void Init();
}
}

namespace EventManager
{

char noContext;

void Init()
{
    CommandPostEvent::Init();
    FlagEvent::Init();
    LuaUserEvent::Init();
    ObjectEvent::Init();
    CharacterEvent::Init();
    RegionEvent::Init();
    TeamEvent::Init();
    TimerEvent::Init();
}

void Node::AttachToParent(Node* pParent)
{
    mParent = pParent;
    mSibling = pParent->mChild;
    pParent->mChild = this;
    AddRef();
}

void Node::DetachFromParent()
{
    if (!mParent)
    {
        return;
    }

    if (mParent->mChild == this)
    {
        mParent->mChild = mSibling;
    }
    else
    {
        for (Node* pNode = mParent->mChild; pNode; pNode = pNode->mSibling)
        {
            if (pNode->mSibling == this)
            {
                pNode->mSibling = mSibling;
                break;
            }
        }
    }

    mParent = 0;
    Release();
}

}

namespace EventManager
{

void Cleanup()
{
    CommandPostEvent::Cleanup();
    ControllableEvent::Cleanup();
    FlagEvent::Cleanup();
    ObjectEvent::Cleanup();
    CharacterEvent::Cleanup();
    RegionEvent::Cleanup();
    TeamEvent::Cleanup();
    TimerEvent::Cleanup();
}
}

namespace EventManager
{

}

namespace EventManager
{

}

namespace EventManager
{

}

void EventManager::Node::Clear()
{
    while (mChild)
    {
        mChild->DetachFromParent();
    }
}
