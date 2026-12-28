#pragma once

namespace util
{

template <class TYPE>
const TYPE& Max_(const TYPE& a, const TYPE& b)
{
    return a >= b ? a : b;
}

template <class TYPE>
const TYPE& Min_(const TYPE& a, const TYPE& b)
{
    return a <= b ? a : b;
}

class Int_
{
public:
    static int ilog(int iValue);
};

inline int Int_::ilog(int iValue)
{
    int iBits = 0;
    if (iValue != 0)
    {
        for (int iRest = iValue; iRest > 0; iRest >>= 1)
        {
            iBits++;
        }

        if ((1 << (iBits - 1)) > iValue)
        {
            iBits++;
        }
    }
    return iBits;
}

}
