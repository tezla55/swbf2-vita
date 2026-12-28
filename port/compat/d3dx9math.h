#pragma once

#include_next <d3dx9math.h>
#include <string.h>

#ifndef STAGE4_D3DXMATRIXA16
#define STAGE4_D3DXMATRIXA16
typedef struct _D3DXMATRIXA16 : public D3DXMATRIX
{
    _D3DXMATRIXA16() {}
    _D3DXMATRIXA16(const FLOAT* pf) { memcpy(m, pf, sizeof(m)); }
    _D3DXMATRIXA16(const D3DXMATRIX& o) { memcpy(m, o.m, sizeof(m)); }
    _D3DXMATRIXA16(FLOAT _11, FLOAT _12, FLOAT _13, FLOAT _14,
                   FLOAT _21, FLOAT _22, FLOAT _23, FLOAT _24,
                   FLOAT _31, FLOAT _32, FLOAT _33, FLOAT _34,
                   FLOAT _41, FLOAT _42, FLOAT _43, FLOAT _44)
    {
        m[0][0] = _11; m[0][1] = _12; m[0][2] = _13; m[0][3] = _14;
        m[1][0] = _21; m[1][1] = _22; m[1][2] = _23; m[1][3] = _24;
        m[2][0] = _31; m[2][1] = _32; m[2][2] = _33; m[2][3] = _34;
        m[3][0] = _41; m[3][1] = _42; m[3][2] = _43; m[3][3] = _44;
    }
} D3DXMATRIXA16;
#endif

#ifndef _countof
#define _countof(a) (sizeof(a) / sizeof((a)[0]))
#endif
#ifndef __max
#define __max(a,b) (((a) > (b)) ? (a) : (b))
#endif
#ifndef __min
#define __min(a,b) (((a) < (b)) ? (a) : (b))
#endif
