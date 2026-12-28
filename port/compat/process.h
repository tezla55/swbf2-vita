
#ifndef STAGE4_PROCESS_H
#define STAGE4_PROCESS_H
#include <stdint.h>
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef unsigned int uintptr_t32;
unsigned long _beginthreadex(void* security, unsigned stack, unsigned (*fn)(void*),
                             void* arg, unsigned flags, unsigned* tid);
void _endthreadex(unsigned ret);
uintptr_t _beginthread(void (*start)(void*), unsigned stack, void* arg);
void _endthread(void);
#ifdef __cplusplus
}
#endif
#endif
