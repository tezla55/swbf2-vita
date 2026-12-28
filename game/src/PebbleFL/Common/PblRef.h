#ifndef SWBF2_SUPPORT_PBLREF_H
#define SWBF2_SUPPORT_PBLREF_H

class PblRef
{
public:

    PblRef() : mValidFlag(1), mAliveFlag(1), mRefCount(1)
    {
    }

    virtual void Kill();

    virtual ~PblRef()
    {
        mValidFlag = 0;
        mAliveFlag = 0;
    }

    unsigned short AddRef() const
    {
        ++mRefCount;
        return mRefCount;
    }

    unsigned short Release() const
    {
        --mRefCount;
        if (mRefCount == 0)
        {
            delete this;
            return 0;
        }
        return mRefCount;
    }

    bool IsAlive() const
    {
        return mAliveFlag;
    }

    unsigned short mValidFlag : 1;
    unsigned short mAliveFlag : 1;
    mutable unsigned short mRefCount : 14;
};

 #endif
