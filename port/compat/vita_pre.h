
#ifndef STAGE4_VITA_PRE_H
#define STAGE4_VITA_PRE_H

#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <strings.h>
#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include <math.h>
#include <float.h>
#include <time.h>
#include <stdarg.h>
#include <wchar.h>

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

#ifdef __cplusplus
extern "C" {
#endif

#define _stricmp strcasecmp
#define _strnicmp strncasecmp
#define _wcsicmp wcscasecmp
#define _snprintf snprintf
#define _vsnprintf vsnprintf
#define _strdup strdup
#define _strlwr strlwr
#define _atoi64(nptr) strtoll((nptr), 0, 10)
#define _time64(t) time((time_t*)(t))
#define _localtime64(t) localtime((const time_t*)(t))
#define _iob __sF

#ifndef __int64
#define __int64 long long
#endif
#ifndef _int64
#define _int64 long long
#endif

void _exit(int status);

static inline unsigned int _rotl(unsigned int v, int s) { s &= 31; return (v << s) | (v >> ((32 - s) & 31)); }
static inline unsigned int _rotr(unsigned int v, int s) { s &= 31; return (v >> s) | (v << ((32 - s) & 31)); }

char* _strupr(char* s);
wchar_t* _wcsupr(wchar_t* s);
char* _fullpath(char* abs, const char* rel, size_t n);
char* _makepath(char* path, const char* drv, const char* dir, const char* name, const char* ext);
void  _splitpath(const char* path, char* drv, char* dir, char* name, char* ext);
int   _mkdir(const char* path);
char* _strdate(char* buf);
char* _strtime(char* buf);

int  R0AddonFix(void);
void R0SetAddonFix(int on);

int  R0FileLog(void);
void R0SetFileLog(int on);

#ifndef _MAX_PATH
#define _MAX_PATH 260
#endif
#ifndef _MAX_FNAME
#define _MAX_FNAME 256
#endif
#ifndef _MAX_EXT
#define _MAX_EXT 256
#endif
#ifndef _MAX_DRIVE
#define _MAX_DRIVE 3
#endif
#ifndef _MAX_DIR
#define _MAX_DIR 256
#endif
struct _wfinddata_t
{
    unsigned int attrib;
    long time_create;
    long time_access;
    long time_write;
    long size;
    wchar_t name[260];
};
FILE* _wfopen(const wchar_t* name, const wchar_t* mode);
int _wremove(const wchar_t* name);
int _wmkdir(const wchar_t* name);
wchar_t* _wfullpath(wchar_t* abs, const wchar_t* rel, size_t n);
wchar_t* _wmakepath(wchar_t* path, const wchar_t* drv, const wchar_t* dir, const wchar_t* name,
                    const wchar_t* ext);
void _wsplitpath(const wchar_t* path, wchar_t* drv, wchar_t* dir, wchar_t* name, wchar_t* ext);
wchar_t* _wcsdup(const wchar_t* s);
wchar_t* _wcslwr(wchar_t* s);
long _wfindfirst(const wchar_t* spec, struct _wfinddata_t* data);
int _wfindnext(long handle, struct _wfinddata_t* data);

#ifndef DIK_PREVTRACK
#define DIK_PREVTRACK 0x90
#endif

#ifdef __cplusplus
}
#endif

#endif
