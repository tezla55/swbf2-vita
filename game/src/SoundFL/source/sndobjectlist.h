#pragma once

#include "PebbleFL/Common/PblListSingle.h"
#include "sndfreelist.h"

namespace Snd
{

class ObjectList : public PblListSingle
{
public:

    class Node
    {
    public:

        static FreeList smFreeList;

        static FreeList& GetFreeList() { return smFreeList; }

        static void* operator new(unsigned int uiSize)
        {
            return GetFreeList().Alloc();
        }

        Node(void* pObject) : mObject(pObject) {}

        Node(PblListSingle& rList, void* pObject) : mObject(pObject)
        {
            rList.Add(&mNode);
        }

        static void operator delete(void* p)
        {
            GetFreeList().Free(p);
        }

        void* GetObjectA() const { return mObject; }

        PblListSingle::Node mNode;
        void* mObject;
    };

    class Itor : public PblListSingle::Itor
    {
    public:
        Itor() {}
        Itor(Node* pNode) : PblListSingle::Itor(&pNode->mNode) {}
        Itor(const ObjectList* pList) : PblListSingle::Itor(pList) {}
        Itor(const ObjectList& rList) : PblListSingle::Itor(rList) {}

        Node* GetNode()
        {
            return reinterpret_cast<Node*>(PblListSingle::Itor::GetNode());
        }
        void* GetObjectA(const ObjectList* pList)
        {
            if (PblListSingle::Itor::GetNode() != pList->GetTerminator())
            {
                return GetNode()->GetObjectA();
            }
            return 0;
        }
    };

    void Remove(void* pObject);

    Node* FindByObject(void* pObject);

    void Add(void* pObject)
    {
        new Node(*this, pObject);
    }

    void AddBefore(Node* pBefore, void* pObject)
    {
        Node* pNode = new Node(pObject);
        PblListSingle::Node* pPrev = &pBefore->mNode;
        while (pPrev->mNext != &pBefore->mNode)
        {
            pPrev = pPrev->mNext;
        }
        pNode->mNode.mNext = pPrev->mNext;
        pPrev->mNext = &pNode->mNode;
    }

    ObjectList() {}

    ~ObjectList()
    {
        for (;;)
        {
            Node* const pNode = (Node*)mHead.mNext;

            if (pNode == (Node*)&mHead)
            {
                break;
            }

            if (pNode == 0)
            {
                continue;
            }

            if (pNode->mNode.mNext != 0)
            {
                pNode->mNode.Remove();
            }

            Node::smFreeList.Free(pNode);
        }

    }

    Node* GetFirst() const
    {
        return (Node*)PblListSingle::GetFirst()->GetObjectA(this, offsetof(Node, mNode));
    }
    Node* FindByIndex(unsigned int uiIndex) const
    {
        Itor itor(GetFirst());
        for (unsigned int i = 0; i < uiIndex; ++i)
        {
            ++itor;
        }
        return (Node*)itor.GetNode()->mNode.GetObjectA(this, offsetof(Node, mNode));
    }
    unsigned int GetCount() const;
};

}
