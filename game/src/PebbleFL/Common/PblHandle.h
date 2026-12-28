#pragma once

class PblHandled
{
public:

    PblHandled();

    virtual ~PblHandled() { mHandleId = 0; }

    unsigned int GetHandleId() const
    {
        return mHandleId;
    }

    static unsigned int SetNextHandleId(unsigned int uId);

private:
    unsigned int mHandleId;
};

template <class TYPE>
class PblHandle
{
public:

    TYPE& operator()() const { return *GetObjectA(); }

    TYPE* mObject;
    unsigned int mSavedHandleId;

    PblHandle(TYPE* pObject) : mObject(pObject), mSavedHandleId(pObject ? pObject->GetHandleId() : 0) {}

    PblHandle() : mObject(0), mSavedHandleId(0) {}

    ~PblHandle() {}

    unsigned int GetHandleId() const { return mSavedHandleId; }

    bool operator==(TYPE* pObject) const
    {
        return pObject == GetObjectA();
    }

    TYPE* operator->() const { return GetObjectA(); }

    operator TYPE*() const { return GetObjectA(); }

    bool operator!=(TYPE* pObject) const { return pObject != GetObjectA(); }

    void operator=(const PblHandle& other)
    {
        mObject = other.mObject;
        mSavedHandleId = other.mSavedHandleId;
    }

    void operator=(TYPE* pObject)
    {
        mObject = pObject;
        mSavedHandleId = pObject ? pObject->GetHandleId() : 0;
    }

private:

    TYPE* GetObjectA() const
    {
        if (mObject)
        {
            if (mObject->GetHandleId() == mSavedHandleId)
            {
                return mObject;
            }
            PblHandle* pThis = const_cast<PblHandle*>(this);
            pThis->mObject = 0;
            pThis->mSavedHandleId = 0;
        }
        return 0;
    }
};
