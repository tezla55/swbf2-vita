#include "RedInputEventHandler.h"

PblList<RedInputEventHandler> RedInputEventHandler::m_handlerList;

RedInputEventHandler::RedInputEventHandler()
{
}

RedInputEventHandler::~RedInputEventHandler()
{
    RemoveEventHandler(this);
}

void RedInputEventHandler::AddEventHandler(RedInputEventHandler* pHandler)
{
    if (pHandler->m_node._pList)
    {
        pHandler->m_node._pList->Remove(&pHandler->m_node);
    }

    m_handlerList.AddLast(&pHandler->m_node, pHandler);
}

void RedInputEventHandler::RemoveEventHandler(RedInputEventHandler* pHandler)
{
    if (pHandler->m_node._pList)
    {
        m_handlerList.Remove(&pHandler->m_node);
    }
}

void RedInputEventHandler::PostKeyboardEvent(RedInputEventType eType, RedKeyboard* pKeyboard,
                                             unsigned char ucKey, unsigned char ucAscii,
                                             unsigned short usFlags)
{
    for (PblList<RedInputEventHandler>::Itor it = m_handlerList.Begin(); it != m_handlerList.End();
         ++it)
    {
        it->KeyboardEvent(eType, pKeyboard, ucKey, ucAscii, usFlags);
    }
}
