#include <string.h>

#include "pcRedIndexBuffer.h"

#include "RedEngineFL/Memory/engineAlloc.h"

extern "C" { extern int g_r0BufHint, g_r0CpuVerify; extern unsigned g_r0BufWalk, g_r0BufMade, g_r0BufBad; }
static unsigned s_epoch = 1;
static struct { unsigned count, epoch; PblList<pcRedIndexBuffer>::Node* at; } s_hint[64];
static pcRedIndexBuffer* s_used[1024]; static int s_usedN = 0; static bool s_usedAll = true;
static inline void MarkUsed(pcRedIndexBuffer* p)
{
    if (s_usedN < 1024) s_used[s_usedN++] = p; else s_usedAll = true;
}
static void ForgetHints() { ++s_epoch; s_usedAll = true; s_usedN = 0; }

pcRedIndexBuffer::pcRedIndexBuffer(unsigned int uiNumIndices, bool bStatic,
                                   bool bShared)
{
    unsigned int uiSize = uiNumIndices * 2;

    memset(&m_desc, 0, sizeof(m_desc));
    m_desc.Size = uiSize;
    m_desc.Format = D3DFMT_INDEX16;
    m_desc.Pool = bStatic ? D3DPOOL_MANAGED : D3DPOOL_DEFAULT;
    m_desc.Type = D3DRTYPE_INDEXBUFFER;
    if (bStatic)
    {
        m_desc.Usage = D3DUSAGE_WRITEONLY;
    }
    else
    {
        m_desc.Usage = D3DUSAGE_WRITEONLY | D3DUSAGE_DYNAMIC;
    }

    m_appendPos = 0;
    m_maxIndices = uiNumIndices;
    m_static = bStatic;
    m_shared = bShared;
    m_locked = 0;
    m_flush = false;
    m_numIndicesReserved = 0;
    m_buffer = 0;

    RedRenderer::pcGetDevice()->CreateIndexBuffer(uiSize, m_desc.Usage,
                                                  m_desc.Format, m_desc.Pool,
                                                  &m_buffer, 0);
}

pcRedIndexBuffer::~pcRedIndexBuffer()
{
    ForgetHints();

    Unlock();
    if (m_buffer)
    {
        m_buffer->Release();
        m_buffer = 0;
    }
}

void pcRedIndexBuffer::Unlock()
{
    if (m_locked != 0 && m_buffer)
    {
        m_buffer->Unlock();
        --m_locked;
    }
}

PblList<pcRedIndexBuffer> pcRedIndexBuffer::s_staticIndexBufferList;

PblList<pcRedIndexBuffer> pcRedIndexBuffer::s_dynamicIndexBufferList;

template <>
void PblList<pcRedIndexBuffer>::Clear()
{
    while (_iCount > 0)
    {
        Node* pNode = _head._pNext;
        Remove(pNode);
    }
}

pcRedIndexBuffer* pcRedIndexBuffer::Create(unsigned int uiNumIndices,
                                           bool bStatic, bool bShared)
{
    PblList<pcRedIndexBuffer>& rList =
        bStatic ? s_staticIndexBufferList : s_dynamicIndexBufferList;

    const bool bHint = g_r0BufHint && !bStatic && uiNumIndices;
    const unsigned int uiSlot = (uiNumIndices * 0x9E3779B1u) >> 26;
    PblList<pcRedIndexBuffer>::Itor it = rList.Begin();
    if (bHint && s_hint[uiSlot].epoch == s_epoch && s_hint[uiSlot].count == uiNumIndices)
    {
        it = s_hint[uiSlot].at;
        if (g_r0CpuVerify)
        {
            PblList<pcRedIndexBuffer>::Itor a = rList.Begin(), b = it;
            while ((pcRedIndexBuffer*)a && !(a->m_shared && a->m_numIndicesReserved + uiNumIndices <= a->m_maxIndices)) ++a;
            while ((pcRedIndexBuffer*)b && !(b->m_shared && b->m_numIndicesReserved + uiNumIndices <= b->m_maxIndices)) ++b;
            if (a.GetNode() != b.GetNode()) ++g_r0BufBad;
        }
    }
    for (; (pcRedIndexBuffer*)it != (pcRedIndexBuffer*)rList.End(); ++it)
    {
        ++g_r0BufWalk;
        if (it->m_shared && it->m_numIndicesReserved + uiNumIndices <= it->m_maxIndices)
        {
            if (bHint)
            {
                s_hint[uiSlot].count = uiNumIndices;
                s_hint[uiSlot].epoch = s_epoch;
                s_hint[uiSlot].at = it.GetNode();
            }
            if (!bStatic && !it->m_numIndicesReserved) MarkUsed(it);
            it->m_numIndicesReserved += uiNumIndices;
            it->AddRef();
            return it;
        }
    }

    ++g_r0BufMade;
    if (bHint)
    {
        s_hint[uiSlot].count = uiNumIndices;
        s_hint[uiSlot].epoch = s_epoch;
        s_hint[uiSlot].at = it.GetNode();
    }
    unsigned int uiCount = uiNumIndices;
    if (bStatic && bShared && uiNumIndices < 0x800)
    {
        uiCount = 0x800;
    }

    pcRedIndexBuffer* pBuffer = new pcRedIndexBuffer(uiCount, bStatic, bShared);
    pBuffer->m_numIndicesReserved = uiNumIndices;
    if (!bStatic) MarkUsed(pBuffer);
    rList.AddFirst(&pBuffer->m_listNode, pBuffer);
    pBuffer->AddRef();
    return pBuffer;
}

void pcRedIndexBuffer::Init()
{
    ForgetHints();
    s_staticIndexBufferList.Clear();
    s_dynamicIndexBufferList.Clear();

    RedRenderer::pcRegisterResetFunction(&pcRedIndexBuffer::Reset);
}

void pcRedIndexBuffer::Cleanup()
{
    RedRenderer::pcUnregisterResetFunction(&pcRedIndexBuffer::Reset);

    while (s_dynamicIndexBufferList.GetCount())
    {
        PblList<pcRedIndexBuffer>::Node* pNode = s_dynamicIndexBufferList.GetFirst();
        pcRedIndexBuffer* pBuffer = pNode->_pObject;
        s_dynamicIndexBufferList.Remove(pNode);
        unsigned short usRefCount = pBuffer->Release();
        while (usRefCount > 0)
        {
            usRefCount = pBuffer->Release();
        }
    }

    while (s_staticIndexBufferList.GetCount())
    {
        PblList<pcRedIndexBuffer>::Node* pNode = s_staticIndexBufferList.GetFirst();
        pcRedIndexBuffer* pBuffer = pNode->_pObject;
        s_staticIndexBufferList.Remove(pNode);
        unsigned short usRefCount = pBuffer->Release();
        while (usRefCount > 0)
        {
            usRefCount = pBuffer->Release();
        }
    }

    s_dynamicIndexBufferList.Clear();
    s_staticIndexBufferList.Clear();
}

void pcRedIndexBuffer::Flush()
{
    m_flush = true;
    m_numIndicesReserved = 0;
}

void pcRedIndexBuffer::FlushAllDynamicIndexBuffers()
{
    ++s_epoch;
    const int iUsed = s_usedN;
    s_usedN = 0;
    if (g_r0BufHint && !s_usedAll)
    {
        for (int i = 0; i < iUsed; ++i) s_used[i]->Flush();
        return;
    }
    s_usedAll = false;
    for (PblList<pcRedIndexBuffer>::Itor it = s_dynamicIndexBufferList.Begin();
         (pcRedIndexBuffer*)it != (pcRedIndexBuffer*)s_dynamicIndexBufferList.End(); ++it)
    {
        it->Flush();
    }
}

void pcRedIndexBuffer::Reset(ResetFlagsT eFlags)
{
    ForgetHints();
    if (eFlags & RESETFLAGS_FREE_RESOURCES)
    {
        for (PblList<pcRedIndexBuffer>::Itor it = s_dynamicIndexBufferList.Begin();
             (pcRedIndexBuffer*)it != (pcRedIndexBuffer*)s_dynamicIndexBufferList.End(); ++it)
        {
            it->m_buffer->Release();
        }
    }

    if (eFlags & RESETFLAGS_CREATE_RESOURCES)
    {
        for (PblList<pcRedIndexBuffer>::Itor it = s_dynamicIndexBufferList.Begin();
             (pcRedIndexBuffer*)it != (pcRedIndexBuffer*)s_dynamicIndexBufferList.End(); ++it)
        {
            RedRenderer::pcGetDevice()->CreateIndexBuffer(
                2 * it->m_maxIndices, it->m_desc.Usage, it->m_desc.Format,
                it->m_desc.Pool, &it->m_buffer, 0);
            it->m_appendPos = 0;
            it->m_numIndicesReserved = 0;
        }
    }
}

unsigned short* pcRedIndexBuffer::Lock(unsigned int uiNumIndices, unsigned int& ruiStartIndex)
{
    void* pData = 0;

    if (m_buffer)
    {
        DWORD dwFlags;
        if (!m_static)
        {
            dwFlags = D3DLOCK_NOOVERWRITE;
            if (m_flush) MarkUsed(this);
            if (m_flush || m_appendPos + uiNumIndices > m_maxIndices)
            {
                m_flush = false;
                dwFlags = D3DLOCK_DISCARD;
                m_appendPos = 0;
            }
        }
        else
        {
            dwFlags = D3DLOCK_NOSYSLOCK;
        }

        if (m_buffer->Lock(m_appendPos * sizeof(unsigned short),
                           uiNumIndices * sizeof(unsigned short), &pData, dwFlags) == D3D_OK)
        {
            ++m_locked;
            ruiStartIndex = m_appendPos;
            m_appendPos += uiNumIndices;
        }
        return (unsigned short*)pData;
    }
    return 0;
}
