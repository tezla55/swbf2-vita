#pragma once

#include <stddef.h>

struct GlyphVertexT
{
    float x;
    float y;
    float z;
    float u;
    float v;
};

class RedGlyphMemoryManager
{
public:

    RedGlyphMemoryManager(unsigned int uiNumVertices);

    struct VertexBlock
    {
        GlyphVertexT Vertices[48];
        unsigned int uiNumVertices;
        VertexBlock* pNext;
    };

    class Iterator
    {
    public:

        Iterator(void* pBlock);

        Iterator(const Iterator& rOther);

        operator void*() const;

        operator bool() const;

        GlyphVertexT* operator->();

        GlyphVertexT& operator*();

        const Iterator& operator++();

        unsigned int GetBlockSize() const;

        void NextBlock();

        VertexBlock* m_pCurrentBlock;
        unsigned int m_uiCurrentVertex;
    };

    void Free(void* pBlock);

    void Free(Iterator& it);

    Iterator Alloc(unsigned int uiNumQuads);

    void TraceMemory();

private:

    VertexBlock* AllocBlock();

    void FreeBlock(VertexBlock* pBlock);

public:
    VertexBlock* m_pPool;
    VertexBlock* m_pFirstFree;
};
