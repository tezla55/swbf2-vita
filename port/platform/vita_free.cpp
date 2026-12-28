
#include <windows.h>
#include <stdlib.h>
#include <sys/reent.h>

extern "C" void Stage4Log(const char* fmt, ...);
extern "C" void* __real__free_r(struct _reent*, void*);

extern char* gArenaStart;
extern char* gArenaEnd;

static int s_freeArena = 0;

static bool IsArena(void* p, int* pOff)
{
    unsigned int b = (unsigned int)p;
    unsigned int a0 = (unsigned int)gArenaStart;
    unsigned int a1 = (unsigned int)gArenaEnd;
    if (p && a0 && b > a0 && b < a1)
    {
        if (pOff)
        {
            *pOff = (int)(b - a0);
        }
        return true;
    }
    if (pOff)
    {
        *pOff = -1;
    }
    return false;
}

extern "C" void __wrap__free_r(struct _reent* reent, void* p)
{
    __real__free_r(reent, p);
}

extern "C" void free(void* p)
{
    if (IsArena(p, 0))
    {
        ++s_freeArena;
        return;
    }
    _free_r(_REENT, p);
}
