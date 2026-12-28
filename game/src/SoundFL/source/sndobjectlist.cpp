#include "sndobjectlist.h"

namespace Snd
{

FreeList ObjectList::Node::smFreeList(8, 1, true, 16);

void ObjectList::Remove(void* pObject)
{
    delete FindByObject(pObject);
}

ObjectList::Node* ObjectList::FindByObject(void* pObject)
{
    Itor itor(*this);
    void* pStored;
    while ((pStored = itor.GetObjectA(this)) != 0)
    {
        if (pStored == pObject)
        {
            return itor.GetNode();
        }
        ++itor;
    }
    return 0;
}

}
