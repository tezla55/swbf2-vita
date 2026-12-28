#include <string.h>

#include "pcRedVertexBuffer.h"

#include "RedEngineFL/Memory/engineAlloc.h"

extern "C" { int g_r0BufHint = 1; unsigned g_r0BufWalk = 0, g_r0BufMade = 0, g_r0BufBad = 0; extern int g_r0CpuVerify; }
static unsigned s_epoch = 1;
static struct { const void* list; unsigned bytes, epoch; PblList<pcRedVertexBuffer>::Node* at; } s_hint[64];
static pcRedVertexBuffer* s_used[1024]; static int s_usedN = 0; static bool s_usedAll = true;
static inline void MarkUsed(pcRedVertexBuffer* p)
{
    if (s_usedN < 1024) s_used[s_usedN++] = p; else s_usedAll = true;
}
static void ForgetHints() { ++s_epoch; s_usedAll = true; s_usedN = 0; }

pcRedVertexBuffer::pcRedVertexBuffer(unsigned int uiMaxVertices,
                                     unsigned int uiVertexSize,
                                     bool bStatic, bool bShared)
{

    m_static = bStatic;
    m_maxVertices = uiMaxVertices;
    m_vertexSize = uiVertexSize;
    m_shared = bShared;
    m_numBytesUsed = 0;
    m_appendPos = 0;
    m_locked = 0;
    m_flush = false;

    memset(&m_desc, 0, sizeof(m_desc));
    m_desc.Format = D3DFMT_VERTEXDATA;
    m_desc.Size = uiMaxVertices * uiVertexSize;
    m_desc.Type = D3DRTYPE_VERTEXBUFFER;
    m_desc.Pool = bStatic ? D3DPOOL_MANAGED : D3DPOOL_DEFAULT;
    m_desc.FVF = 0;
    if (bStatic)
    {
        m_desc.Usage = D3DUSAGE_WRITEONLY;
    }
    else
    {
        m_desc.Usage = D3DUSAGE_WRITEONLY | D3DUSAGE_DYNAMIC;
    }

    RedRenderer::pcGetDevice()->CreateVertexBuffer(m_desc.Size, m_desc.Usage,
                                                   m_desc.FVF, m_desc.Pool,
                                                   &m_buffer, 0);
}

pcRedVertexBuffer::~pcRedVertexBuffer()
{
    ForgetHints();

    Unlock();
    if (m_buffer)
    {
        m_buffer->Release();
        m_buffer = 0;
    }
}

PblList<pcRedVertexBuffer> s_nonSharedVertexBufferList;

PblHashTable<PblList<pcRedVertexBuffer>, 1024> sStaticVertexBufferHashTable;

PblHashTable<PblList<pcRedVertexBuffer>, 1024> sDynamicVertexBufferHashTable;

template <>
void PblList<pcRedVertexBuffer>::Clear()
{
    while (_iCount > 0)
    {
        Node* pNode = _head._pNext;
        Remove(pNode);
    }
}

void pcRedVertexBuffer::Cleanup()
{
    RedRenderer::pcUnregisterResetFunction(&pcRedVertexBuffer::Reset);

    while (s_nonSharedVertexBufferList.GetCount())
    {
        PblList<pcRedVertexBuffer>::Node* pNode = s_nonSharedVertexBufferList.GetFirst();
        pcRedVertexBuffer* pBuffer = pNode->_pObject;
        s_nonSharedVertexBufferList.Remove(pNode);
        unsigned short usRefCount = pBuffer->Release();
        while (usRefCount)
        {
            usRefCount = pBuffer->Release();
        }
    }

    for (PblHashTable<PblList<pcRedVertexBuffer>, 1024>::Itor it = sDynamicVertexBufferHashTable.Begin();
         (PblList<pcRedVertexBuffer>*)it != (PblList<pcRedVertexBuffer>*)sDynamicVertexBufferHashTable.End(); ++it)
    {
        PblList<pcRedVertexBuffer>* pList = it;
        while (pList->GetCount())
        {
            PblList<pcRedVertexBuffer>::Node* pNode = pList->GetFirst();
            pcRedVertexBuffer* pBuffer = pNode->_pObject;
            pList->Remove(pNode);
            unsigned short usRefCount = pBuffer->Release();
            while (usRefCount)
            {
                usRefCount = pBuffer->Release();
            }
        }
        delete pList;
    }

    for (PblHashTable<PblList<pcRedVertexBuffer>, 1024>::Itor it = sStaticVertexBufferHashTable.Begin();
         (PblList<pcRedVertexBuffer>*)it != (PblList<pcRedVertexBuffer>*)sStaticVertexBufferHashTable.End(); ++it)
    {
        PblList<pcRedVertexBuffer>* pList = it;
        while (pList->GetCount())
        {
            PblList<pcRedVertexBuffer>::Node* pNode = pList->GetFirst();
            pcRedVertexBuffer* pBuffer = pNode->_pObject;
            pList->Remove(pNode);
            unsigned short usRefCount = pBuffer->Release();
            while (usRefCount)
            {
                usRefCount = pBuffer->Release();
            }
        }
        delete pList;
    }

    sDynamicVertexBufferHashTable.Clear();

    sStaticVertexBufferHashTable.Clear();
}

pcRedVertexBuffer* pcRedVertexBuffer::Create(unsigned int uiNumVertices,
                                             unsigned int uiVertexSize,
                                             bool bStatic, bool bShared)
{
    if (!bShared)
    {
        pcRedVertexBuffer* pBuffer =
            new pcRedVertexBuffer(uiNumVertices, uiVertexSize, bStatic, true);
        pBuffer->m_numBytesUsed = uiNumVertices * uiVertexSize;
        if (!bStatic) MarkUsed(pBuffer);
        s_nonSharedVertexBufferList.AddFirst(&pBuffer->m_listNode, pBuffer);
        pBuffer->AddRef();
        return pBuffer;
    }

    PblList<pcRedVertexBuffer>* pList =
        bStatic ? sStaticVertexBufferHashTable.Find(uiVertexSize) : sDynamicVertexBufferHashTable.Find(uiVertexSize);

    if (pList)
    {
        const unsigned int uiBytes = uiNumVertices * uiVertexSize;
        const bool bHint = g_r0BufHint && !bStatic && uiBytes;
        const unsigned int uiSlot = (uiBytes * 0x9E3779B1u) >> 26;
        PblList<pcRedVertexBuffer>::Itor it = pList->Begin();
        if (bHint && s_hint[uiSlot].epoch == s_epoch && s_hint[uiSlot].list == pList && s_hint[uiSlot].bytes == uiBytes)
        {
            it = s_hint[uiSlot].at;
            if (g_r0CpuVerify)
            {
                PblList<pcRedVertexBuffer>::Itor a = pList->Begin(), b = it;
                while ((pcRedVertexBuffer*)a && !(a->m_shared && a->m_numBytesUsed + uiBytes <= a->m_desc.Size)) ++a;
                while ((pcRedVertexBuffer*)b && !(b->m_shared && b->m_numBytesUsed + uiBytes <= b->m_desc.Size)) ++b;
                if (a.GetNode() != b.GetNode()) ++g_r0BufBad;
            }
        }
        for (; (pcRedVertexBuffer*)it != (pcRedVertexBuffer*)pList->End(); ++it)
        {
            ++g_r0BufWalk;
            if (it->m_shared && it->m_numBytesUsed + uiBytes <= it->m_desc.Size)
            {
                if (bHint)
                {
                    s_hint[uiSlot].list = pList;
                    s_hint[uiSlot].bytes = uiBytes;
                    s_hint[uiSlot].epoch = s_epoch;
                    s_hint[uiSlot].at = it.GetNode();
                }
                if (!bStatic && !it->m_numBytesUsed) MarkUsed(it);
                it->m_numBytesUsed += uiBytes;
                it->AddRef();
                return it;
            }
        }

        ++g_r0BufMade;
        if (bHint)
        {
            s_hint[uiSlot].list = pList;
            s_hint[uiSlot].bytes = uiBytes;
            s_hint[uiSlot].epoch = s_epoch;
            s_hint[uiSlot].at = it.GetNode();
        }
        unsigned int uiCount = uiNumVertices;
        if (bStatic && uiBytes < 0x8000)
        {
            uiCount = 0x8000 / uiVertexSize;
        }

        pcRedVertexBuffer* pBuffer =
            new pcRedVertexBuffer(uiCount, uiVertexSize, bStatic, bShared);
        pBuffer->m_numBytesUsed = uiBytes;
        if (!bStatic) MarkUsed(pBuffer);
        pList->AddFirst(&pBuffer->m_listNode, pBuffer);
        pBuffer->AddRef();
        return pBuffer;
    }

    unsigned int uiCount = uiNumVertices;
    if (bStatic && uiNumVertices * uiVertexSize < 0x8000)
    {
        uiCount = 0x8000 / uiVertexSize;
    }

    pcRedVertexBuffer* pBuffer =
        new pcRedVertexBuffer(uiCount, uiVertexSize, bStatic, bShared);
    pBuffer->m_numBytesUsed = uiNumVertices * uiVertexSize;
    if (!bStatic) MarkUsed(pBuffer);

    PblList<pcRedVertexBuffer>* pNewList = new PblList<pcRedVertexBuffer>;
    pNewList->AddFirst(&pBuffer->m_listNode, pBuffer);

    if (bStatic)
    {
        sStaticVertexBufferHashTable.Store(uiVertexSize, pNewList);
    }
    else
    {
        sDynamicVertexBufferHashTable.Store(uiVertexSize, pNewList);
    }

    pBuffer->AddRef();
    return pBuffer;
}

void pcRedVertexBuffer::Init()
{
    ForgetHints();
    sDynamicVertexBufferHashTable.Clear();

    sStaticVertexBufferHashTable.Clear();

    s_nonSharedVertexBufferList.Clear();

    RedRenderer::pcRegisterResetFunction(&pcRedVertexBuffer::Reset);
}

void* pcRedVertexBuffer::Lock(unsigned int uiNumVertices,
                              unsigned int& ruiStartVertex)
{
    void* pData = 0;

    if (m_buffer)
    {
        DWORD dwFlags;
        if (!m_static)
        {
            dwFlags = D3DLOCK_NOOVERWRITE;
            if (m_flush) MarkUsed(this);
            if (m_flush || m_appendPos + uiNumVertices > m_maxVertices)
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

        if (m_buffer->Lock(m_appendPos * m_vertexSize,
                           m_vertexSize * uiNumVertices, &pData, dwFlags) == D3D_OK)
        {
            ++m_locked;
            ruiStartVertex = m_appendPos;
            m_appendPos += uiNumVertices;
        }

        return pData;
    }

    return 0;
}

void pcRedVertexBuffer::Unlock()
{
    if (m_locked != 0 && m_buffer)
    {
        m_buffer->Unlock();
        --m_locked;
    }
}

void pcRedVertexBuffer::Flush()
{
    m_flush = true;
    m_numBytesUsed = 0;
}

void pcRedVertexBuffer::FlushAllDynamicVertexBuffers()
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
    for (PblHashTable<PblList<pcRedVertexBuffer>, 1024>::Itor it = sDynamicVertexBufferHashTable.Begin();
         (PblList<pcRedVertexBuffer>*)it != (PblList<pcRedVertexBuffer>*)sDynamicVertexBufferHashTable.End(); ++it)
    {
        for (PblList<pcRedVertexBuffer>::Itor li = (*it).Begin();
             (pcRedVertexBuffer*)li != (pcRedVertexBuffer*)(*it).End(); ++li)
        {
            li->Flush();
        }
    }

    for (PblList<pcRedVertexBuffer>::Itor li = s_nonSharedVertexBufferList.Begin();
         (pcRedVertexBuffer*)li != (pcRedVertexBuffer*)s_nonSharedVertexBufferList.End(); ++li)
    {
        if (!li->m_static)
        {
            li->Flush();
        }
    }
}

void pcRedVertexBuffer::Reset(ResetFlagsT eFlags)
{
    ForgetHints();
    if (eFlags & RESETFLAGS_FREE_RESOURCES)
    {
        for (PblHashTable<PblList<pcRedVertexBuffer>, 1024>::Itor it = sDynamicVertexBufferHashTable.Begin();
             (PblList<pcRedVertexBuffer>*)it != (PblList<pcRedVertexBuffer>*)sDynamicVertexBufferHashTable.End(); ++it)
        {
            PblList<pcRedVertexBuffer>* pList = it;
            for (PblList<pcRedVertexBuffer>::Itor li = pList->Begin();
                 (pcRedVertexBuffer*)li != (pcRedVertexBuffer*)pList->End(); ++li)
            {
                li->m_buffer->Release();
                li->m_appendPos = 0;
                li->m_numBytesUsed = 0;
            }
        }

        for (PblList<pcRedVertexBuffer>::Itor li = s_nonSharedVertexBufferList.Begin();
             (pcRedVertexBuffer*)li != (pcRedVertexBuffer*)s_nonSharedVertexBufferList.End(); ++li)
        {
            if (!li->m_static)
            {
                li->m_buffer->Release();
                li->m_appendPos = 0;
                li->m_numBytesUsed = 0;
            }
        }
    }

    if (eFlags & RESETFLAGS_CREATE_RESOURCES)
    {
        for (PblHashTable<PblList<pcRedVertexBuffer>, 1024>::Itor it = sDynamicVertexBufferHashTable.Begin();
             (PblList<pcRedVertexBuffer>*)it != (PblList<pcRedVertexBuffer>*)sDynamicVertexBufferHashTable.End(); ++it)
        {
            PblList<pcRedVertexBuffer>* pList = it;
            for (PblList<pcRedVertexBuffer>::Itor li = pList->Begin();
                 (pcRedVertexBuffer*)li != (pcRedVertexBuffer*)pList->End(); ++li)
            {
                RedRenderer::pcGetDevice()->CreateVertexBuffer(
                    li->m_desc.Size, li->m_desc.Usage, li->m_desc.FVF, li->m_desc.Pool,
                    &li->m_buffer, 0);
                li->m_appendPos = 0;
                li->m_numBytesUsed = 0;
            }
        }

        for (PblList<pcRedVertexBuffer>::Itor li = s_nonSharedVertexBufferList.Begin();
             (pcRedVertexBuffer*)li != (pcRedVertexBuffer*)s_nonSharedVertexBufferList.End(); ++li)
        {
            if (!li->m_static)
            {
                RedRenderer::pcGetDevice()->CreateVertexBuffer(
                    li->m_desc.Size, li->m_desc.Usage, li->m_desc.FVF, li->m_desc.Pool,
                    &li->m_buffer, 0);
                li->m_appendPos = 0;
                li->m_numBytesUsed = 0;
            }
        }
    }
}
