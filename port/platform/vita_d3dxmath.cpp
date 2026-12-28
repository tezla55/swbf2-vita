
#include <windows.h>
#include <d3dx9math.h>
#include <math.h>
#include <string.h>
#include <arm_neon.h>

extern "C" { int g_r0CpuOld = 0; int g_r0CpuVerify = 0; void R0SetCpuOld(int v) { g_r0CpuOld = v; } void R0SetCpuVerify(int v) { g_r0CpuVerify = v; }
             unsigned g_r0VfN = 0, g_r0VfBad = 0, g_r0VfTiny = 0, g_r0VfPair = 0, g_r0VfPairBad = 0; }

extern "C" {

D3DXVECTOR3* WINAPI D3DXVec3Normalize(D3DXVECTOR3* pout, const D3DXVECTOR3* pv)
{
    float f = pv->x * pv->x + pv->y * pv->y + pv->z * pv->z;
    if (f > 0.0f)
    {
        f = 1.0f / sqrtf(f);
        pout->x = pv->x * f;
        pout->y = pv->y * f;
        pout->z = pv->z * f;
    }
    else
    {
        pout->x = pout->y = pout->z = 0.0f;
    }
    return pout;
}

D3DXVECTOR4* WINAPI D3DXVec4Transform(D3DXVECTOR4* pout, const D3DXVECTOR4* pv, const D3DXMATRIX* pm)
{
    float x = pv->x, y = pv->y, z = pv->z, w = pv->w;
    pout->x = pm->m[0][0] * x + pm->m[1][0] * y + pm->m[2][0] * z + pm->m[3][0] * w;
    pout->y = pm->m[0][1] * x + pm->m[1][1] * y + pm->m[2][1] * z + pm->m[3][1] * w;
    pout->z = pm->m[0][2] * x + pm->m[1][2] * y + pm->m[2][2] * z + pm->m[3][2] * w;
    pout->w = pm->m[0][3] * x + pm->m[1][3] * y + pm->m[2][3] * z + pm->m[3][3] * w;
    return pout;
}

D3DXVECTOR3* WINAPI D3DXVec3TransformCoord(D3DXVECTOR3* pout, const D3DXVECTOR3* pv, const D3DXMATRIX* pm)
{
    float x = pv->x, y = pv->y, z = pv->z;
    float ox = pm->m[0][0] * x + pm->m[1][0] * y + pm->m[2][0] * z + pm->m[3][0];
    float oy = pm->m[0][1] * x + pm->m[1][1] * y + pm->m[2][1] * z + pm->m[3][1];
    float oz = pm->m[0][2] * x + pm->m[1][2] * y + pm->m[2][2] * z + pm->m[3][2];
    float ow = pm->m[0][3] * x + pm->m[1][3] * y + pm->m[2][3] * z + pm->m[3][3];
    if (ow != 0.0f && ow != 1.0f)
    {
        float inv = 1.0f / ow;
        ox *= inv; oy *= inv; oz *= inv;
    }
    pout->x = ox; pout->y = oy; pout->z = oz;
    return pout;
}

D3DXVECTOR3* WINAPI D3DXVec3TransformNormal(D3DXVECTOR3* pout, const D3DXVECTOR3* pv, const D3DXMATRIX* pm)
{
    float x = pv->x, y = pv->y, z = pv->z;
    pout->x = pm->m[0][0] * x + pm->m[1][0] * y + pm->m[2][0] * z;
    pout->y = pm->m[0][1] * x + pm->m[1][1] * y + pm->m[2][1] * z;
    pout->z = pm->m[0][2] * x + pm->m[1][2] * y + pm->m[2][2] * z;
    return pout;
}

D3DXQUATERNION* WINAPI D3DXQuaternionNormalize(D3DXQUATERNION* pout, const D3DXQUATERNION* pq)
{
    float f = pq->x * pq->x + pq->y * pq->y + pq->z * pq->z + pq->w * pq->w;
    if (f > 0.0f)
    {
        f = 1.0f / sqrtf(f);
        pout->x = pq->x * f;
        pout->y = pq->y * f;
        pout->z = pq->z * f;
        pout->w = pq->w * f;
    }
    else
    {
        pout->x = pout->y = pout->z = pout->w = 0.0f;
    }
    return pout;
}

D3DXMATRIX* WINAPI D3DXMatrixMultiply(D3DXMATRIX* pout, const D3DXMATRIX* pm1, const D3DXMATRIX* pm2)
{

    if (!g_r0CpuOld)
    {
        const float* a = &pm1->m[0][0]; const float* b = &pm2->m[0][0]; float* o = &pout->m[0][0];
        const float32x4_t b0 = vld1q_f32(b), b1 = vld1q_f32(b + 4), b2 = vld1q_f32(b + 8), b3 = vld1q_f32(b + 12);
        const float32x4_t a0 = vld1q_f32(a), a1 = vld1q_f32(a + 4), a2 = vld1q_f32(a + 8), a3 = vld1q_f32(a + 12);
#define R0ROW(v) vmlaq_lane_f32(vmlaq_lane_f32(vmlaq_lane_f32(vmulq_lane_f32(b0, vget_low_f32(v), 0), b1, vget_low_f32(v), 1), b2, vget_high_f32(v), 0), b3, vget_high_f32(v), 1)
        vst1q_f32(o, R0ROW(a0)); vst1q_f32(o + 4, R0ROW(a1)); vst1q_f32(o + 8, R0ROW(a2)); vst1q_f32(o + 12, R0ROW(a3));
#undef R0ROW
        if (__builtin_expect(g_r0CpuVerify, 0) && pout != pm1 && pout != pm2)
        {
            ++g_r0VfN;
            for (int i = 0; i < 4; ++i)
                for (int j = 0; j < 4; ++j)
                {
                    const float w = pm1->m[i][0] * pm2->m[0][j] + pm1->m[i][1] * pm2->m[1][j] +
                                    pm1->m[i][2] * pm2->m[2][j] + pm1->m[i][3] * pm2->m[3][j];
                    if (memcmp(&w, &pout->m[i][j], 4)) { if (fabsf(w - pout->m[i][j]) < 1e-37f) ++g_r0VfTiny; else ++g_r0VfBad; }
                }
        }
        return pout;
    }
    D3DXMATRIX r;
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 4; ++j)
            r.m[i][j] = pm1->m[i][0] * pm2->m[0][j] + pm1->m[i][1] * pm2->m[1][j] +
                        pm1->m[i][2] * pm2->m[2][j] + pm1->m[i][3] * pm2->m[3][j];
    *pout = r;
    return pout;
}

D3DXMATRIX* WINAPI D3DXMatrixInverse(D3DXMATRIX* pout, FLOAT* pdeterminant, const D3DXMATRIX* pm)
{
    const float* a = &pm->m[0][0];
    float det = a[0] * (a[5] * (a[10] * a[15] - a[11] * a[14]) - a[6] * (a[9] * a[15] - a[11] * a[13]) +
                        a[7] * (a[9] * a[14] - a[10] * a[13])) -
                a[1] * (a[4] * (a[10] * a[15] - a[11] * a[14]) - a[6] * (a[8] * a[15] - a[11] * a[12]) +
                        a[7] * (a[8] * a[14] - a[10] * a[12])) +
                a[2] * (a[4] * (a[9] * a[15] - a[11] * a[13]) - a[5] * (a[8] * a[15] - a[11] * a[12]) +
                        a[7] * (a[8] * a[13] - a[9] * a[12])) -
                a[3] * (a[4] * (a[9] * a[14] - a[10] * a[13]) - a[5] * (a[8] * a[14] - a[10] * a[12]) +
                        a[6] * (a[8] * a[13] - a[9] * a[12]));
    if (pdeterminant)
        *pdeterminant = det;
    if (det == 0.0f)
        return 0;
    det = 1.0f / det;
    D3DXMATRIX r;
    float* o = &r.m[0][0];
    o[0] = (a[5] * (a[10] * a[15] - a[11] * a[14]) - a[6] * (a[9] * a[15] - a[11] * a[13]) + a[7] * (a[9] * a[14] - a[10] * a[13])) * det;
    o[1] = (a[1] * (a[11] * a[14] - a[10] * a[15]) + a[2] * (a[9] * a[15] - a[11] * a[13]) + a[3] * (a[10] * a[13] - a[9] * a[14])) * det;
    o[2] = (a[1] * (a[6] * a[15] - a[7] * a[14]) + a[2] * (a[7] * a[13] - a[5] * a[15]) + a[3] * (a[5] * a[14] - a[6] * a[13])) * det;
    o[3] = (a[1] * (a[7] * a[10] - a[6] * a[11]) + a[2] * (a[5] * a[11] - a[7] * a[9]) + a[3] * (a[6] * a[9] - a[5] * a[10])) * det;
    o[4] = (a[4] * (a[11] * a[14] - a[10] * a[15]) + a[6] * (a[8] * a[15] - a[11] * a[12]) + a[7] * (a[10] * a[12] - a[8] * a[14])) * det;
    o[5] = (a[0] * (a[10] * a[15] - a[11] * a[14]) + a[2] * (a[11] * a[12] - a[8] * a[15]) + a[3] * (a[8] * a[14] - a[10] * a[12])) * det;
    o[6] = (a[0] * (a[7] * a[14] - a[6] * a[15]) + a[2] * (a[4] * a[15] - a[7] * a[12]) + a[3] * (a[6] * a[12] - a[4] * a[14])) * det;
    o[7] = (a[0] * (a[6] * a[11] - a[7] * a[10]) + a[2] * (a[7] * a[8] - a[4] * a[11]) + a[3] * (a[4] * a[10] - a[6] * a[8])) * det;
    o[8] = (a[4] * (a[9] * a[15] - a[11] * a[13]) + a[5] * (a[11] * a[12] - a[8] * a[15]) + a[7] * (a[8] * a[13] - a[9] * a[12])) * det;
    o[9] = (a[0] * (a[11] * a[13] - a[9] * a[15]) + a[1] * (a[8] * a[15] - a[11] * a[12]) + a[3] * (a[9] * a[12] - a[8] * a[13])) * det;
    o[10] = (a[0] * (a[5] * a[15] - a[7] * a[13]) + a[1] * (a[7] * a[12] - a[4] * a[15]) + a[3] * (a[4] * a[13] - a[5] * a[12])) * det;
    o[11] = (a[0] * (a[7] * a[9] - a[5] * a[11]) + a[1] * (a[4] * a[11] - a[7] * a[8]) + a[3] * (a[5] * a[8] - a[4] * a[9])) * det;
    o[12] = (a[4] * (a[10] * a[13] - a[9] * a[14]) + a[5] * (a[8] * a[14] - a[10] * a[12]) + a[6] * (a[9] * a[12] - a[8] * a[13])) * det;
    o[13] = (a[0] * (a[9] * a[14] - a[10] * a[13]) + a[1] * (a[10] * a[12] - a[8] * a[14]) + a[2] * (a[8] * a[13] - a[9] * a[12])) * det;
    o[14] = (a[0] * (a[6] * a[13] - a[5] * a[14]) + a[1] * (a[4] * a[14] - a[6] * a[12]) + a[2] * (a[5] * a[12] - a[4] * a[13])) * det;
    o[15] = (a[0] * (a[5] * a[10] - a[6] * a[9]) + a[1] * (a[6] * a[8] - a[4] * a[10]) + a[2] * (a[4] * a[9] - a[5] * a[8])) * det;
    *pout = r;
    return pout;
}

D3DXMATRIX* WINAPI D3DXMatrixRotationX(D3DXMATRIX* pout, FLOAT angle)
{
    float s = sinf(angle), c = cosf(angle);
    D3DXMatrixIdentity(pout);
    pout->m[1][1] = c; pout->m[1][2] = s;
    pout->m[2][1] = -s; pout->m[2][2] = c;
    return pout;
}

D3DXMATRIX* WINAPI D3DXMatrixRotationY(D3DXMATRIX* pout, FLOAT angle)
{
    float s = sinf(angle), c = cosf(angle);
    D3DXMatrixIdentity(pout);
    pout->m[0][0] = c; pout->m[0][2] = -s;
    pout->m[2][0] = s; pout->m[2][2] = c;
    return pout;
}

D3DXMATRIX* WINAPI D3DXMatrixRotationZ(D3DXMATRIX* pout, FLOAT angle)
{
    float s = sinf(angle), c = cosf(angle);
    D3DXMatrixIdentity(pout);
    pout->m[0][0] = c; pout->m[0][1] = s;
    pout->m[1][0] = -s; pout->m[1][1] = c;
    return pout;
}

D3DXMATRIX* WINAPI D3DXMatrixRotationAxis(D3DXMATRIX* pout, const D3DXVECTOR3* pv, FLOAT angle)
{
    D3DXVECTOR3 n;
    D3DXVec3Normalize(&n, pv);
    float s = sinf(angle), c = cosf(angle), t = 1.0f - c;
    float x = n.x, y = n.y, z = n.z;
    pout->m[0][0] = t * x * x + c;
    pout->m[0][1] = t * x * y + s * z;
    pout->m[0][2] = t * x * z - s * y;
    pout->m[0][3] = 0.0f;
    pout->m[1][0] = t * x * y - s * z;
    pout->m[1][1] = t * y * y + c;
    pout->m[1][2] = t * y * z + s * x;
    pout->m[1][3] = 0.0f;
    pout->m[2][0] = t * x * z + s * y;
    pout->m[2][1] = t * y * z - s * x;
    pout->m[2][2] = t * z * z + c;
    pout->m[2][3] = 0.0f;
    pout->m[3][0] = pout->m[3][1] = pout->m[3][2] = 0.0f;
    pout->m[3][3] = 1.0f;
    return pout;
}

D3DXMATRIX* WINAPI D3DXMatrixRotationQuaternion(D3DXMATRIX* pout, const D3DXQUATERNION* pq)
{
    float x = pq->x, y = pq->y, z = pq->z, w = pq->w;
    pout->m[0][0] = 1.0f - 2.0f * (y * y + z * z);
    pout->m[0][1] = 2.0f * (x * y + z * w);
    pout->m[0][2] = 2.0f * (x * z - y * w);
    pout->m[0][3] = 0.0f;
    pout->m[1][0] = 2.0f * (x * y - z * w);
    pout->m[1][1] = 1.0f - 2.0f * (x * x + z * z);
    pout->m[1][2] = 2.0f * (y * z + x * w);
    pout->m[1][3] = 0.0f;
    pout->m[2][0] = 2.0f * (x * z + y * w);
    pout->m[2][1] = 2.0f * (y * z - x * w);
    pout->m[2][2] = 1.0f - 2.0f * (x * x + y * y);
    pout->m[2][3] = 0.0f;
    pout->m[3][0] = pout->m[3][1] = pout->m[3][2] = 0.0f;
    pout->m[3][3] = 1.0f;
    return pout;
}

D3DXMATRIX* WINAPI D3DXMatrixScaling(D3DXMATRIX* pout, FLOAT sx, FLOAT sy, FLOAT sz)
{
    D3DXMatrixIdentity(pout);
    pout->m[0][0] = sx;
    pout->m[1][1] = sy;
    pout->m[2][2] = sz;
    return pout;
}

}
