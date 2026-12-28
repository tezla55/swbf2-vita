#include "RedShadingState.h"

#include "RedEngineFL/Memory/RedMemoryPool.h"

class RedModel
{
public:
    RedShadingState* CreateShadingState(unsigned int uiMaterialNameHash) const;

    RedShadingState* CreateDefaultShadingState(unsigned int uiRenderTypeHash) const;
};

MemoryPool RedShadingPose::Entry::sMemoryPool("RedShadingPose::Entry", sizeof(RedShadingPose::Entry));

MemoryPool RedShadingState::sMemoryPool("RedShadingState", sizeof(RedShadingState));

inline void* RedShadingPose::Entry::operator new(unsigned int uiSize)
{
    return sMemoryPool.Allocate(uiSize);
}

inline void RedShadingPose::Entry::operator delete(void* pBlock)
{
    sMemoryPool.Free(pBlock);
}

RedColor& RedShadingState::AddColorParam(unsigned int uiHash)
{
    m_aValues[m_uiNumValues].type = TYPE_COLOR;
    m_ParamHash.Store(uiHash, &m_aValues[m_uiNumValues]);
    return *(RedColor*)&m_aValues[m_uiNumValues++].value;
}

int& RedShadingState::AddIntParam(unsigned int uiHash)
{
    m_aValues[m_uiNumValues].type = TYPE_INT;
    m_ParamHash.Store(uiHash, &m_aValues[m_uiNumValues]);
    return *(int*)&m_aValues[m_uiNumValues++].value;
}

RedTextureTransform& RedShadingState::AddTextureTransformParam(unsigned int uiHash)
{
    m_aValues[m_uiNumValues].type = TYPE_TEXTURETRANSFORM;
    m_ParamHash.Store(uiHash, &m_aValues[m_uiNumValues]);
    m_uiNumValues += 4;
    return *(RedTextureTransform*)&m_aValues[m_uiNumValues - 4].value;
}

void RedShadingPose::BindToModel(const RedModel* pModel)
{
    Reset();
    m_pModel = (RedModel*)pModel;
}

RedShadingState* RedShadingPose::CreateDefaultShadingState(unsigned int uiRenderTypeHash)
{
    RedShadingState* pState = FindDefault(uiRenderTypeHash);
    if (pState)
    {
        return pState;
    }

    pState = m_pModel->CreateDefaultShadingState(uiRenderTypeHash);
    if (!pState)
    {
        return 0;
    }

    Entry* pEntry = new Entry;
    pEntry->uiMaterialNameHash = 0;
    pEntry->pState = pState;
    pEntry->pNext = m_pFirstEntry;
    m_pFirstEntry = pEntry;
    return pEntry->pState;
}

RedShadingState* RedShadingPose::CreateShadingState(unsigned int uiMaterialNameHash)
{
    RedShadingState* pState = Find(uiMaterialNameHash);
    if (pState)
    {
        return pState;
    }

    pState = m_pModel->CreateShadingState(uiMaterialNameHash);
    if (!pState)
    {
        return 0;
    }

    Entry* pEntry = new Entry;
    pEntry->uiMaterialNameHash = uiMaterialNameHash;
    pEntry->pState = pState;
    pEntry->pNext = 0;
    if (m_pFirstEntry)
    {
        Entry* pLast = m_pFirstEntry;
        while (pLast->pNext)
        {
            pLast = pLast->pNext;
        }
        pLast->pNext = pEntry;
    }
    else
    {
        pEntry->pNext = 0;
        m_pFirstEntry = pEntry;
    }
    return pEntry->pState;
}

RedShadingState* RedShadingPose::Find(unsigned int uiMaterialNameHash)
{
    if (!uiMaterialNameHash)
    {
        return 0;
    }
    for (Entry* pEntry = m_pFirstEntry; pEntry; pEntry = pEntry->pNext)
    {
        if (pEntry->uiMaterialNameHash == uiMaterialNameHash)
        {
            return pEntry->pState;
        }
    }
    return 0;
}

RedShadingState* RedShadingPose::FindDefault(unsigned int uiRenderTypeHash)
{
    for (Entry* pEntry = m_pFirstEntry; pEntry && pEntry->uiMaterialNameHash == 0;
         pEntry = pEntry->pNext)
    {
        if (pEntry->pState->m_uiRenderTypeHash == uiRenderTypeHash)
        {
            return pEntry->pState;
        }
    }
    return 0;
}

RedColor& RedShadingState::GetColorParam(unsigned int uiHash)
{
    return *(RedColor*)&m_ParamHash.Find(uiHash)->value;
}

int& RedShadingState::GetIntParam(unsigned int uiHash)
{
    return *(int*)&m_ParamHash.Find(uiHash)->value;
}

RedTextureTransform& RedShadingState::GetTextureTransformParam(unsigned int uiHash)
{
    return *(RedTextureTransform*)&m_ParamHash.Find(uiHash)->value;
}

void RedShadingPose::Reset()
{
    while (m_pFirstEntry)
    {
        Entry* pNext = m_pFirstEntry->pNext;
        RedShadingState* pState = m_pFirstEntry->pState;

        pState->Release();
        delete m_pFirstEntry;
        m_pFirstEntry = pNext;
    }
}
