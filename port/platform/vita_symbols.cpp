
#include <windows.h>
#include <dinput.h>
#include <stdio.h>
#include <stdlib.h>

extern "C" void Stage4Log(const char* fmt, ...);

static void Stage4SymbolAbort(const char* what)
{
    Stage4Log("SYMBOL-ABORT %s was called on the no-render path", what);
    abort();
}

extern "C" unsigned int _newlib_heap_size_user = 280 * 1024 * 1024;

extern "C" void* _pthread_stack_default_user = 0;

extern "C" {

void __register_frame_info(const void*, void*) {}
void __deregister_frame_info(const void*) {}
const void* __gnu_Unwind_Find_exidx(void*, int* count)
{
    if (count)
    {
        *count = 0;
    }
    return 0;
}
void __libc_fini(void) {}

void _ITM_registerTMCloneTable(void*, size_t) {}
void _ITM_deregisterTMCloneTable(void*) {}
void _ITM_addUserCommitAction(void*, int, void*) {}
void _ITM_memcpyRnWt(void* dst, const void* src, size_t n)
{

    unsigned char* d = (unsigned char*)dst;
    const unsigned char* s = (const unsigned char*)src;
    if (d < s)
    {
        while (n--)
        {
            *d++ = *s++;
        }
    }
    else
    {
        d += n;
        s += n;
        while (n--)
        {
            *--d = *--s;
        }
    }
}
void _ITM_memcpyRtWn(void* dst, const void* src, size_t n)
{
    _ITM_memcpyRnWt(dst, src, n);
}
unsigned char _ITM_RU1(void* p) { return *(unsigned char*)p; }
unsigned int _ITM_RU4(void* p) { return *(unsigned int*)p; }

void _ZGTtdlPv(void*)
{
    Stage4SymbolAbort("_ZGTtdlPv");
}
void* _ZGTtnaj(unsigned int)
{
    Stage4SymbolAbort("_ZGTtnaj");
    return 0;
}

void Stage4XLengthError(const char* msg)
{
    Stage4Log("SYMBOL-ABORT std::_Xlength_error(\"%s\")", msg ? msg : "");
    abort();
}

void __cxa_pure_virtual(void)
{
    Stage4SymbolAbort("__cxa_pure_virtual");
}

}

namespace std
{
void _Xlength_error(const char* msg)
{
    Stage4XLengthError(msg);
}
}

extern "C" const DIDATAFORMAT c_dfDIKeyboard = {
    sizeof(DIDATAFORMAT), sizeof(DIOBJECTDATAFORMAT), 0, 0, 0, 0};
extern "C" const DIDATAFORMAT c_dfDIMouse2 = {
    sizeof(DIDATAFORMAT), sizeof(DIOBJECTDATAFORMAT), 0, 0, 0, 0};
extern "C" const DIDATAFORMAT c_dfDIJoystick2 = {
    sizeof(DIDATAFORMAT), sizeof(DIOBJECTDATAFORMAT), 0, 0, 0, 0};
