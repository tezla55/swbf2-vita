#pragma once

inline PblVector3::PblVector3(const D3DXVECTOR3* pVector)
    : D3DXVECTOR3(*pVector)
{
}

inline const PblVector3 RotateY(const PblVector3& vVector, float fAngle)
{
    float fCa, fSa;
    PblMath::SinCos(&fSa, &fCa, fAngle);
    PblVector3 Temp;
    Temp.x = vVector.x * fCa - vVector.z * fSa;
    Temp.y = vVector.y;
    Temp.z = vVector.z * fCa + vVector.x * fSa;
    return Temp;
}

inline void PblVector3::Set(float fX, float fY, float fZ)
{
    x = fX;
    y = fY;
    z = fZ;
}

inline void PblVector3::SetX(float fVal)
{
    x = fVal;
}

inline void PblVector3::SetY(float fVal)
{
    y = fVal;
}

inline void PblVector3::SetZ(float fVal)
{
    z = fVal;
}

inline void PblVector3::Reset()
{
    x = y = z = 0.0f;
}

inline const PblVector3 operator+(const PblVector3& lhs, const PblVector3& rhs)
{
    PblVector3 Temp;
    D3DXVec3Add(&Temp, &lhs, &rhs);
    return Temp;
}

inline const PblVector3 operator-(const PblVector3& lhs, const PblVector3& rhs)
{
    PblVector3 Temp;
    D3DXVec3Subtract(&Temp, &lhs, &rhs);
    return Temp;
}

inline const PblVector3 operator*(const PblVector3& lhs, float rhs)
{
    PblVector3 Temp;
    D3DXVec3Scale(&Temp, &lhs, rhs);
    return Temp;
}

inline const PblVector3 operator/(const PblVector3& lhs, float rhs)
{
    return lhs * (1.0f / rhs);
}

inline float DotProduct(const PblVector3& vVector1, const PblVector3& vVector2)
{
    return D3DXVec3Dot(&vVector1, &vVector2);
}

inline PblVector4::operator const PblVector3&() const
{
    return *reinterpret_cast<const PblVector3*>(this);
}

inline const float Length(const PblVector3& vVector)
{
    return D3DXVec3Length(&vVector);
}

inline const float SquaredLength(const PblVector3& vVector)
{
    return D3DXVec3LengthSq(&vVector);
}

inline const PblVector3& PblVector3::operator+=(const PblVector3& rhs)
{
    D3DXVec3Add(this, this, &rhs);
    return *this;
}

inline const PblVector3 PblVector3::operator-() const
{
    return PblVector3(-x, -y, -z);
}

inline const PblVector3& PblVector3::operator-=(const PblVector3& rhs)
{
    D3DXVec3Subtract(this, this, &rhs);
    return *this;
}

inline const PblVector3 CrossProduct(const PblVector3& lhs, const PblVector3& rhs)
{
    PblVector3 Temp;
    D3DXVec3Cross(&Temp, &lhs, &rhs);
    return Temp;
}

inline const PblVector3& PblVector3::operator*=(float rhs)
{
    D3DXVec3Scale(this, this, rhs);
    return *this;
}

inline const PblVector3& PblVector3::operator/=(float rhs)
{
    D3DXVec3Scale(this, this, 1.0f / rhs);
    return *this;
}

inline const PblVector3 Normalize(const PblVector3& vVector)
{
    PblVector3 Temp;
    D3DXVec3Normalize(&Temp, &vVector);
    return Temp;
}

inline void PblVector3::AddX(float value)
{
    x += value;
}

inline void PblVector3::AddZ(float value)
{
    z += value;
}

inline void PblVector3::AddY(float value)
{
    y += value;
}

inline void PblVector3::MulX(float value)
{
    x *= value;
}

inline void PblVector3::MulZ(float value)
{
    z *= value;
}

inline void PblVector3::MulY(float value)
{
    y *= value;
}

inline const float LengthXZ(const PblVector3& vector)
{
    return PblMath::Sqrt(vector.x * vector.x + vector.z * vector.z);
}

inline const float SquaredLengthXZ(const PblVector3& vector)
{
    return vector.x * vector.x + vector.z * vector.z;
}

inline float& PblVector3::operator[](int i)
{
    return (&x)[i];
}

inline float PblVector3::operator[](int i) const
{
    return (&x)[i];
}

inline float& PblVector3::operator()(int i)
{
    return (&x)[i];
}

inline float PblVector3::operator()(int i) const
{
    return (&x)[i];
}

inline const PblVector3 operator*(float lhs, const PblVector3& rhs)
{
    return rhs * lhs;
}

inline const PblVector3 operator*(const PblVector3& lhs, const PblVector3& rhs)
{
    PblVector3 Temp;
    Temp.x = lhs.x * rhs.x;
    Temp.y = lhs.y * rhs.y;
    Temp.z = lhs.z * rhs.z;
    return Temp;
}

inline PblVector4::PblVector4(float fValue)
    : D3DXVECTOR4(fValue, fValue, fValue, fValue)
{
}
