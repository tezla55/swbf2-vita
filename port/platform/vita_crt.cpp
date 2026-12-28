
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <time.h>
#include <unistd.h>
#include <sys/stat.h>

extern "C" {

char* _strupr(char* s)
{
    for (char* p = s; p && *p; ++p) *p = (char)toupper((unsigned char)*p);
    return s;
}

char* strlwr(char* s)
{
    for (char* p = s; p && *p; ++p) *p = (char)tolower((unsigned char)*p);
    return s;
}

wchar_t* _wcslwr(wchar_t* s)
{
    for (wchar_t* p = s; p && *p; ++p) *p = (wchar_t)tolower((int)(unsigned short)*p);
    return s;
}

char* _fullpath(char* abs, const char* rel, size_t n)
{
    if (!abs || n == 0) return abs;
    snprintf(abs, n, "%s", rel ? rel : "");
    return abs;
}

char* _makepath(char* path, const char* drv, const char* dir, const char* name, const char* ext)
{

    if (!R0AddonFix())
    {
        path[0] = 0;
        if (drv) strcat(path, drv);
        if (dir) strcat(path, dir);
        if (name) strcat(path, name);
        if (ext) strcat(path, ext);
        return path;
    }
    path[0] = 0;
    if (drv) strcat(path, drv);
    if (dir && dir[0])
    {
        strcat(path, dir);
        const size_t n = strlen(path);
        if (path[n - 1] != '\\' && path[n - 1] != '/') strcat(path, "\\");
    }
    if (name) strcat(path, name);
    if (ext && ext[0])
    {
        if (ext[0] != '.') strcat(path, ".");
        strcat(path, ext);
    }
    return path;
}

void _splitpath(const char* path, char* drv, char* dir, char* name, char* ext)
{
    (void)path;
    if (drv) drv[0] = 0;
    if (dir) dir[0] = 0;
    if (name) name[0] = 0;
    if (ext) ext[0] = 0;
}

int _mkdir(const char* path)
{
    return mkdir(path, 0777);
}

int _filelength(int fd)
{
    off_t cur = lseek(fd, 0, SEEK_CUR);
    off_t end = lseek(fd, 0, SEEK_END);
    lseek(fd, cur, SEEK_SET);
    return (int)end;
}

char* _strdate(char* buf)
{
    time_t t = time(0);
    struct tm tmv;
    localtime_r(&t, &tmv);
    snprintf(buf, 9, "%02d/%02d/%02d", tmv.tm_mon + 1, tmv.tm_mday, (tmv.tm_year + 1900) % 100);
    return buf;
}

char* _strtime(char* buf)
{
    time_t t = time(0);
    struct tm tmv;
    localtime_r(&t, &tmv);
    snprintf(buf, 9, "%02d:%02d:%02d", tmv.tm_hour, tmv.tm_min, tmv.tm_sec);
    return buf;
}

unsigned long _beginthreadex(void* security, unsigned stack, unsigned (*fn)(void*), void* arg,
                             unsigned flags, unsigned* tid)
{
    DWORD id = 0;
    HANDLE h = CreateThread((LPSECURITY_ATTRIBUTES)security, stack, (LPTHREAD_START_ROUTINE)fn, arg,
                            flags, &id);
    if (tid) *tid = id;
    return (unsigned long)(uintptr_t)h;
}
void _endthreadex(unsigned code) { (void)code; }
uintptr_t _beginthread(void (*start)(void*), unsigned stack, void* arg)
{
    DWORD id = 0;
    HANDLE h = CreateThread(0, stack, (LPTHREAD_START_ROUTINE)start, arg, 0, &id);
    return (uintptr_t)h;
}
void _endthread(void) {}

void _wassert(const wchar_t* msg, const wchar_t* file, unsigned line)
{
    (void)file;
    (void)line;
    abort();
}

}
