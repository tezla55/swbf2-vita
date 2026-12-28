#pragma once

template <class TYPE>
class PblList
{
public:
    class Node
    {
    public:

        Node() : _pList(0), _pNext(0), _pPrev(0), _pObject(0) {}

        bool IsInList() const { return _pList != 0; }

        PblList<TYPE>* GetList() { return _pList; }

        PblList<TYPE>* _pList;
        Node* _pNext;
        Node* _pPrev;
        TYPE* _pObject;
    };

    class Itor
    {
    public:

        Itor() : _pNode(0) {}

        Itor(const Itor& itor) : _pNode(itor._pNode) {}

        Itor(const PblList<TYPE>& list) { _pNode = list._head._pNext; }

        Itor(const PblList<TYPE>* pList) { _pNode = pList->_head._pNext; }

        Itor(Node* pNode) : _pNode(pNode) {}

        const Itor& operator=(Node* pNode)
        {
            _pNode = pNode;
            return *this;
        }

        operator TYPE*() const { return _pNode->_pObject; }

        TYPE& operator*() const { return *_pNode->_pObject; }

        TYPE* operator->() const { return _pNode->_pObject; }

        Itor& operator++() { _pNode = _pNode->_pNext; return *this; }

        Itor& operator--() { _pNode = _pNode->_pPrev; return *this; }
        Node* GetNode() { return _pNode; }

        Node* _pNode;
    };

    PblList()
    {
        _head._pList = this;
        Node* pNode = &_head;
        _head._pPrev = pNode;
        _head._pNext = pNode;
        _head._pObject = 0;
        _iCount = 0;
    }

    int GetCount() const { return _iCount; }

    Node* GetFirst() const { return _head._pNext; }

    Itor Begin() const { return Itor(GetFirst()); }

    Node* GetLast() const { return _head._pPrev; }

    Itor End() const { return Itor(const_cast<Node*>(&_head)); }

    void AddBefore(Node* pAt, Node* pNode, TYPE* pObject)
    {
        ++_iCount;
        pNode->_pObject = pObject;
        pNode->_pList = this;
        pNode->_pNext = pAt;
        pNode->_pPrev = pAt->_pPrev;
        pNode->_pNext->_pPrev = pNode;
        pNode->_pPrev->_pNext = pNode;
    }

    void AddLast(Node* pNode, TYPE* pObject) { AddBefore(&_head, pNode, pObject); }

    void Add(Node* pNode, TYPE* pObject) { AddBefore(&_head, pNode, pObject); }

    void AddFirst(Node* pNode, TYPE* pObject)
    {
        AddBefore(_head._pNext, pNode, pObject);
    }

    void AddAfter(Node* pAt, Node* pNode, TYPE* pObject)
    {
        AddBefore(pAt->_pNext, pNode, pObject);
    }

    void Remove(Node* pNode)
    {
        --_iCount;
        pNode->_pList = 0;
        pNode->_pObject = 0;
        pNode->_pNext->_pPrev = pNode->_pPrev;
        pNode->_pPrev->_pNext = pNode->_pNext;
    }

    void Clear()
    {
        while (_iCount > 0)
        {
            Remove(_head._pNext);
        }
    }

    Node _head;
    int _iCount;
};
