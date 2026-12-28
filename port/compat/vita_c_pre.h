
#ifndef STAGE4_VITA_C_PRE_H
#define STAGE4_VITA_C_PRE_H
#include <stddef.h>
#include <stdint.h>
#if !defined(__i386__) && !defined(__x86_64__)
#define __cdecl
#define __stdcall
#define __fastcall
#define __thiscall
#define __vectorcall
#endif
#ifndef __declspec
#define __declspec(x)
#endif
#ifndef __int64
#define __int64 long long
#endif

void _wassert(const wchar_t* msg, const wchar_t* file, unsigned line);
#ifndef _CRT_WIDE
#define _CRT_WIDE(s) L##s
#endif
#endif
