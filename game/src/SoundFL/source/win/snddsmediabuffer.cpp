#include <windows.h>
#include <mediaobj.h>

#include "snddsmediabuffer.h"

namespace Snd
{

unsigned long __stdcall DSMediaBuffer::AddRef()
{
    return InterlockedIncrement(&mRef);
}

unsigned long DSMediaBuffer::GetRefCount() const
{
    return (unsigned long)mRef;
}

long __stdcall DSMediaBuffer::QueryInterface(const _GUID& riid, void** ppvObject)
{
    if (ppvObject == NULL)
    {
        return E_POINTER;
    }

    if (riid == IID_IMediaBuffer || riid == IID_IUnknown)
    {
        *ppvObject = this;
        AddRef();
        return S_OK;
    }

    *ppvObject = NULL;
    return E_NOINTERFACE;
}

unsigned long __stdcall DSMediaBuffer::Release()
{
    const long lRef = InterlockedDecrement(&mRef);
    if (lRef == 0)
    {
        if (mDynamic)
        {
            delete this;
        }
        else
        {
            mData = 0;
            mMaxLength = 0;
            mLength = 0;
        }
    }
    return lRef;
}

void DSMediaBuffer::SetBuffer(void* const pData, long lLength, long lMaxLength)
{
    mData = (unsigned char*)pData;
    mLength = (unsigned long)lLength;
    mMaxLength = (unsigned long)lMaxLength;
}

}

namespace Snd
{

DSMediaBuffer::DSMediaBuffer()
    : mLength(0),
      mMaxLength(0),
      mRef(0),
      mData(NULL),
      mDynamic(false)
{

}
}

namespace Snd
{

long DSMediaBuffer::Create(unsigned char* pData, long lMaxLength, const _GUID& riid,
                           void** ppvObject, DSMediaBuffer* const pBuffer)
{
    DSMediaBuffer* pMediaBuffer = pBuffer;
    if (pMediaBuffer == NULL)
    {
        pMediaBuffer = new DSMediaBuffer(pData, lMaxLength);
        if (pMediaBuffer != NULL)
        {
            pMediaBuffer->mDynamic = true;
        }
        else
        {
            return E_OUTOFMEMORY;
        }
    }

    pMediaBuffer->SetBuffer(pData, 0, lMaxLength);
    return pMediaBuffer->QueryInterface(riid, ppvObject);
}
}

namespace Snd
{

DSMediaBuffer::~DSMediaBuffer()
{

}
}

namespace Snd
{

}

namespace Snd
{

long __stdcall DSMediaBuffer::GetBufferAndLength(unsigned char** ppBuffer, unsigned long* pulLength)
{
    if (!ppBuffer || !pulLength)
    {
        return E_POINTER;
    }
    *ppBuffer = mData;
    *pulLength = mLength;
    return S_OK;
}
}

namespace Snd
{

unsigned int DSMediaBuffer::GetLength() const
{
    const DSMediaBuffer* pBuffer = (const DSMediaBuffer*)this;
    return pBuffer->mLength;
}
}

namespace Snd
{

long __stdcall DSMediaBuffer::GetMaxLength(unsigned long* pulMaxLength)
{
    if (!pulMaxLength)
    {
        return E_POINTER;
    }
    *pulMaxLength = mMaxLength;
    return S_OK;
}
}

namespace Snd
{

long __stdcall DSMediaBuffer::SetLength(unsigned long ulLength)
{
    if (ulLength > mMaxLength)
    {
        return E_INVALIDARG;
    }
    mLength = ulLength;
    return S_OK;
}
}

namespace Snd
{

DSMediaBuffer::DSMediaBuffer(unsigned char* pData, unsigned long ulMaxLength)
    : mLength(0),
      mMaxLength(ulMaxLength),
      mRef(0),
      mData(pData),
      mDynamic(false)
{
}
}
