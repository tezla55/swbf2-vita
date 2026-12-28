#include "Agent.h"
#include "PebbleFL/Common/PblHashTable.h"

PblHash Agent::rttiHashAgent("Agent");
const char Agent::rttiNameAgent[] = "Agent";

bool Agent::Update(float dt, bool b)
{
    FSMUpdate(dt, b);
    bool bFinished = (mCurState == 100);
    return bFinished;
}
