#include "EventManager_Timer.h"
#include "Controllable.h"

namespace EventManager
{
namespace ControllableEvent
{
extern Event<Controllable, int> mWeaponChange;
extern Event<Controllable, int> mTeamChange;
extern Event<Controllable, int> mPlayerChange;
extern Event<Controllable, TargetInfo> mTargetChange;
void Cleanup();
}
}

namespace EventManager
{
namespace ControllableEvent
{
extern Event<Controllable, int> mWeaponChange;
}
}
namespace EventManager
{
namespace ControllableEvent
{
extern Event<Controllable, int> mTeamChange;
}
}
namespace EventManager
{
namespace ControllableEvent
{
extern Event<Controllable, int> mPlayerChange;
}
}
namespace EventManager
{
namespace ControllableEvent
{
extern Event<Controllable, TargetInfo> mTargetChange;
}
}

namespace EventManager
{

template bool Event<Controllable, int>::Callback::operator()(Controllable&, int&);
template bool Event<Controllable, TargetInfo>::Callback::operator()(Controllable&, TargetInfo&);

}

namespace EventManager
{

void ControllableEvent::Cleanup()
{
    mWeaponChange.Cleanup();
    mTeamChange.Cleanup();
    mPlayerChange.Cleanup();
    mTargetChange.Cleanup();
}
}

namespace EventManager
{
namespace ControllableEvent
{

Event<Controllable, int> mWeaponChange("WeaponChange");

Event<Controllable, int> mTeamChange("TeamChange");

Event<Controllable, int> mPlayerChange("PlayerChange");

Event<Controllable, TargetInfo> mTargetChange("TargetChange");

}
}
