#include "HUDObjectiveList.h"
#include "HUDElementMap.h"
#include "HUDEvent.h"
#include "HUDGameEvents.h"
#include "PebbleFL/Common/PblList.h"

extern bool netIsOneWorld;

namespace ObjectiveManager
{

PblList<HUD::ObjectiveList> gHostObjectiveLists;

PblList<HUD::ObjectiveList> gClientObjectiveLists;

PblList<HUD::ObjectiveList>* gObjectiveLists;

unsigned int GetCurrentPopupText()
{
    if (gObjectiveLists && gObjectiveLists->GetCount() > 0)
    {
        return gObjectiveLists->GetFirst()->_pObject->GetCurrentPopupText();
    }
    return 0;
}

void CleanList(PblList<HUD::ObjectiveList>& list)
{
    while (list.GetCount() > 0)
    {
        PblList<HUD::ObjectiveList>::Node* pNode = list.GetFirst();
        if (pNode->_pObject)
        {
            delete pNode->_pObject;
        }
        list.Remove(pNode);
    }
}

void Init()
{
    CleanList(gClientObjectiveLists);
    CleanList(gHostObjectiveLists);
    gObjectiveLists = &gHostObjectiveLists;
}

void CreateClient()
{
    if (!netIsOneWorld)
    {
        CleanList(gClientObjectiveLists);
    }
}

void EnterClient()
{
    if (!netIsOneWorld)
    {
        gObjectiveLists = &gClientObjectiveLists;
    }
}

void LeaveClient()
{
    if (!netIsOneWorld)
    {
        gObjectiveLists = &gHostObjectiveLists;
    }
}

}

namespace ObjectiveManager
{

void DestroyAll()
{
    CleanList(gClientObjectiveLists);
    CleanList(gHostObjectiveLists);
}
}

namespace ObjectiveManager
{

void AddObjectiveList(HUD::ObjectiveList* pList)
{
    PblList<HUD::ObjectiveList>* pLists = ObjectiveManager::gObjectiveLists;
    if (!pLists)
    {
        return;
    }

    for (PblList<HUD::ObjectiveList>::Itor it = pLists->Begin(); it != pLists->End(); ++it)
    {
        if (it->_viewportId == pList->_viewportId)
        {
            return;
        }
    }

    ObjectiveManager::gObjectiveLists->Add(new PblList<HUD::ObjectiveList>::Node, pList);
}

}

namespace ObjectiveManager
{

void AddObjective(unsigned int uiTextHashID, unsigned int uiPopupTextID, int iTeam)
{
    if (!ObjectiveManager::gObjectiveLists)
    {
        return;
    }
    for (PblList<HUD::ObjectiveList>::Itor it = ObjectiveManager::gObjectiveLists->Begin();
         it != ObjectiveManager::gObjectiveLists->End(); ++it)
    {
        it->AddObjective(uiTextHashID, uiPopupTextID, iTeam);
    }
}

void SetObjectiveState(unsigned int uiTextHashID, int iState)
{
    HUD::Objective::ObjectiveState state = (HUD::Objective::ObjectiveState)iState;
    for (PblList<HUD::ObjectiveList>::Itor it = ObjectiveManager::gObjectiveLists->Begin();
         it != ObjectiveManager::gObjectiveLists->End(); ++it)
    {
        HUD::ObjectiveList* pList = it;
        if (state == HUD::Objective::ACTIVE && pList->GetState(uiTextHashID) != state)
        {
            HUD::ElementMap* pMap = HUD::ElementMap::FindByPlayerIndex(pList->GetViewport());
            if (pMap && pMap->GetMode() == HUD::ElementMap::mode_Small)
            {
                HUD::Event event(HUD::GameEvents::gPlayerEvents[pList->GetViewport()].objectivesUpdated, true);
                event.SendDelayed(0.25f);
                HUD::Event eventOff(HUD::GameEvents::gPlayerEvents[it->GetViewport()].objectivesUpdatedDisable, true);
                eventOff.SendDelayed(6.0f);
            }
        }
        it->SetState(uiTextHashID, state);
    }
}

HUD::ObjectiveList* GetObjectiveList()
{
    PblList<HUD::ObjectiveList>* list = ObjectiveManager::gObjectiveLists;
    return list && list->GetCount() > 0 ? list->GetFirst()->_pObject : 0;
}

}
