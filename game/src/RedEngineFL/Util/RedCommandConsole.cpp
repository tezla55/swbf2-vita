#include <ctype.h>
#include "PebbleFL/Common/PblMath.h"
#include <stdlib.h>
#include <string.h>

#include "RedCommandConsole.h"
#include "RedConsole.h"

#include "PebbleFL/Common/PblHashTable.h"
#include "PebbleFL/Common/PblUnicode.h"

RedCommandConsole::Group* RedCommandConsole::sRootNode;

void RedCommandConsole::Group::List::Add(Group* pGroup)
{
    const char* pcName = pGroup->mName;
    Node* pAt;
    for (pAt = _head._pNext; pAt->_pObject; pAt = pAt->_pNext)
    {
        int iOrder = _stricmp(pcName, pAt->_pObject->mName);
        if (iOrder == 0)
        {
            return;
        }
        if (iOrder < 0)
        {
            break;
        }
    }
    AddBefore(pAt, &pGroup->_Node, pGroup);
}

RedCommandConsole::Group* RedCommandConsole::Group::List::Find(unsigned int uiID)
{
    for (Node* pNode = _head._pNext; pNode->_pObject; pNode = pNode->_pNext)
    {
        if (pNode->_pObject->mID == uiID)
        {
            return pNode->_pObject;
        }
    }
    return 0;
}

RedCommandConsole::Group* RedCommandConsole::Group::List::Find(char const* pcName)
{
    return Find(PblHash(pcName));
}

RedCommandConsole::Group::Group()
    : mID(0),
      mParent(0)
{
    mName[0] = 0;
}

RedCommandConsole::Group::Group(char const* pcName, Group* pParent)
{
    strlcpy(mName, pcName, sizeof(mName));

    mName[sizeof(mName) - 1] = 0;
    mID = PblHash(mName);
    if (pParent)
    {
        pParent->mChildList.Add(this);
        mParent = pParent;
    }
    else
    {
        mParent = 0;
    }
}

RedCommandConsole::Group* RedCommandConsole::_AddGroup(char const* pcPath, bool bLeafIsCommand)
{
    char acName[32];

    if (!sRootNode)
    {
        sRootNode = new Group;
    }

    if (!*pcPath || isspace(*pcPath))
    {
        return !bLeafIsCommand ? sRootNode : 0;
    }

    Group* pGroup = sRootNode;
    char* pcOut = acName;

    while (*pcPath == '.')
    {
        ++pcPath;
    }

    while (*pcPath && !isspace(*pcPath))
    {
        if (*pcPath == '.')
        {
            *pcOut = 0;
            Group* pChild = pGroup->mChildList.Find(acName);
            if (pChild)
            {
                pGroup = pChild;
            }
            else
            {
                pGroup = new Group(acName, pGroup);
            }

            pcOut = acName;
            acName[0] = 0;
            do
            {
                ++pcPath;
            } while (*pcPath == '.');
        }
        else
        {

            if (pcOut == acName + sizeof(acName) - 1)
            {
                return 0;
            }
            *pcOut++ = *pcPath++;
        }
    }

    *pcOut = 0;
    if (!bLeafIsCommand && acName[0])
    {
        Group* pChild = pGroup ? pGroup->mChildList.Find(acName) : 0;
        pGroup = pChild ? pChild : new Group(acName, pGroup);
    }
    return pGroup;
}

RedCommandConsole::Command* RedCommandConsole::_AddCommand(char const* pcPath)
{
    char acName[32];

    if (!pcPath || !*pcPath)
    {
        return 0;
    }

    Group* pGroup = _AddGroup(pcPath, true);
    if (!pGroup)
    {
        return 0;
    }

    char const* pcName = 0;
    char const* pcEnd = pcPath;
    while (*pcEnd && !isspace(*pcEnd))
    {
        if (*pcEnd == '.')
        {
            pcName = pcEnd;
        }
        ++pcEnd;
    }
    if (pcName)
    {
        ++pcName;
    }
    else
    {
        pcName = pcPath;
    }

    if (!*pcName || isspace(*pcName))
    {
        return 0;
    }

    if (*pcEnd || pcEnd - pcName > (int)sizeof(acName) - 1)
    {
        strlcpy(acName, pcName, sizeof(acName));
        pcName = acName;
    }

    PblList<Command>::Itor itor(pGroup->mCommandList);
    while (itor)
    {
        int iOrder = _stricmp(pcName, itor->mName);
        if (iOrder == 0)
        {
            return 0;
        }
        if (iOrder < 0)
        {
            break;
        }
        ++itor;
    }

    Command* pCommand = new Command;
    strlcpy(pCommand->mName, pcName, sizeof(pCommand->mName));
    pCommand->mID = PblHash(pCommand->mName);
    pGroup->mCommandList.AddBefore(itor.GetNode(), pCommand, pCommand);
    return pCommand;
}

int RedCommandConsole::AddVariable(char const* pcName, MultiVar const& var)
{
    Command* pCommand = _AddCommand(pcName);
    if (!pCommand)
    {
        return 0;
    }
    pCommand->mVar = var;
    return 1;
}

int RedCommandConsole::AddCommand(char const* pcName,
                                  int (__cdecl* pFunc)(RedConsole*, unsigned int, char const*))
{
    Command* pCommand = _AddCommand(pcName);
    if (!pCommand)
    {
        return 0;
    }
    pCommand->mVar = MultiVar(pFunc);
    return 1;
}

void MultiVar::Set(char const* pcValue)
{
    switch (m_uiVarType)
    {
    case VAR_TYPE_STRING:
        strlcpy(m_pVar_STRING, pcValue, m_uiVarLength);
        break;
    case VAR_TYPE_BOOL:
        *m_pVar_BOOL = atoi(pcValue) != 0;
        break;
    case VAR_TYPE_CHAR:
        *m_pVar_CHAR = (char)atoi(pcValue);
        break;
    case VAR_TYPE_INT16:
        *m_pVar_INT16 = (short)atoi(pcValue);
        break;
    case VAR_TYPE_INT32:
        *m_pVar_INT32 = atoi(pcValue);
        break;
    case VAR_TYPE_INT64:
        *m_pVar_INT64 = _atoi64(pcValue);
        break;
    case VAR_TYPE_FLOAT32:
        *m_pVar_FLOAT32 = (float)atof(pcValue);
        break;
    case VAR_TYPE_FLOAT64:
        *m_pVar_FLOAT64 = atof(pcValue);
        break;
    }
}

void MultiVar::Run(RedConsole* pConsole, char const* pcName, unsigned int uiID, char const* pcArgs)
{
    if (!m_pVar)
    {
        return;
    }

    if (m_uiVarType == VAR_TYPE_CONSOLE_FUNCTION)
    {
        while (isspace(*pcArgs))
        {
            ++pcArgs;
        }
        m_pVar_CONSOLE_FUNCTION(pConsole, uiID, *pcArgs ? pcArgs : 0);
        return;
    }

    while (isspace(*pcArgs))
    {
        ++pcArgs;
    }

    if (!*pcArgs)
    {
        switch (m_uiVarType)
        {
        case VAR_TYPE_STRING:
            pConsole->PrintfMsg("%s = %s\n", pcName, m_pVar_STRING);
            break;
        case VAR_TYPE_BOOL:
            *m_pVar_BOOL = !*m_pVar_BOOL;
            pConsole->PrintfMsg("%s = %i\n", pcName, *m_pVar_BOOL);
            break;
        case VAR_TYPE_CHAR:
            pConsole->PrintfMsg("%s = %c\n", pcName, *m_pVar_CHAR);
            break;
        case VAR_TYPE_INT16:
            pConsole->PrintfMsg("%s = %i\n", pcName, *m_pVar_INT16);
            break;
        case VAR_TYPE_INT32:
            pConsole->PrintfMsg("%s = %i\n", pcName, *m_pVar_INT32);
            break;
        case VAR_TYPE_INT64:
            pConsole->PrintfMsg("%s = %i\n", pcName, *m_pVar_INT64);
            break;
        case VAR_TYPE_FLOAT32:
            pConsole->PrintfMsg("%s = %f\n", pcName, *m_pVar_FLOAT32);
            break;
        case VAR_TYPE_FLOAT64:
            pConsole->PrintfMsg("%s = %f\n", pcName, *m_pVar_FLOAT64);
            break;
        default:
            pConsole->PrintfMsg("Unknown VarType: %d\n", m_uiVarType);
            break;
        }
    }
    else
    {
        Set(pcArgs);
    }
}

RedCommandConsole::Command* RedCommandConsole::Group::FindCommand(unsigned int uiID)
{
    for (PblList<Command>::Node* pNode = mCommandList._head._pNext; pNode->_pObject; pNode = pNode->_pNext)
    {
        if (pNode->_pObject->mID == uiID)
        {
            return pNode->_pObject;
        }
    }
    return 0;
}

RedCommandConsole::Command* RedCommandConsole::Group::FindCommand(char const* pcName)
{
    return FindCommand(PblHash(pcName));
}

void RedCommandConsole::Command::Run(RedConsole* pConsole, char const* pcArgs)
{
    mVar.Run(pConsole, mName, mID, pcArgs);
}

int RedCommandConsole::Process(RedConsole* pConsole, char const* pcLine)
{
    Command* pCommand = _FindCommand(pcLine);
    if (!pCommand)
    {
        return 0;
    }

    const char* pcArgs = pcLine;
    while (*pcArgs && !isspace(*pcArgs))
    {
        ++pcArgs;
    }
    while (isspace(*pcArgs))
    {
        ++pcArgs;
    }
    pCommand->Run(pConsole, pcArgs);
    return 1;
}

RedCommandConsole::Command* RedCommandConsole::_FindCommand(char const* pcPath)
{
    if (!pcPath || !*pcPath)
    {
        return 0;
    }
    Group* pGroup = _FindGroup(pcPath, true);
    if (!pGroup)
    {
        return 0;
    }

    const char* pcName = 0;
    const char* pcEnd = pcPath;
    while (*pcEnd && !isspace(*pcEnd))
    {
        if (*pcEnd == '.')
        {
            pcName = pcEnd;
        }
        ++pcEnd;
    }
    if (pcName)
    {
        ++pcName;
    }
    else
    {
        pcName = pcPath;
    }
    if (!*pcName || isspace(*pcName))
    {
        return 0;
    }
    int iLen = pcEnd - pcName;
    if (iLen > 31)
    {
        return 0;
    }

    char acName[32];
    if (*pcEnd)
    {
        strlcpy(acName, pcName, Min(iLen + 1, 32));
        pcName = acName;
    }
    return pGroup->FindCommand(pcName);
}

RedCommandConsole::Group* RedCommandConsole::_FindGroup(char const* pcPath, bool bLeafIsCommand)
{
    if (!sRootNode)
    {
        return 0;
    }
    if (!*pcPath || isspace(*pcPath))
    {
        return !bLeafIsCommand ? sRootNode : 0;
    }

    Group* pGroup = sRootNode;
    char acName[32];
    char* pcOut = acName;
    while (*pcPath == '.')
    {
        ++pcPath;
    }
    while (*pcPath && !isspace(*pcPath))
    {
        if (*pcPath == '.')
        {
            *pcOut = 0;
            pGroup = pGroup->mChildList.Find(acName);
            if (!pGroup)
            {
                return 0;
            }
            pcOut = acName;
            acName[0] = 0;
            do
            {
                ++pcPath;
            } while (*pcPath == '.');
            continue;
        }
        if (pcOut == &acName[31])
        {
            return 0;
        }
        *pcOut++ = *pcPath++;
    }
    if (!bLeafIsCommand && acName[0])
    {
        *pcOut = 0;
        pGroup = pGroup->mChildList.Find(acName);
        if (!pGroup)
        {
            return 0;
        }
    }
    return pGroup;
}
