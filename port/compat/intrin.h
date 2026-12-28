
#ifndef STAGE4_INTRIN_H
#define STAGE4_INTRIN_H
#ifdef __cplusplus
extern "C" {
#endif
static inline void __cpuid(int out[4], int fn)
{
    (void)fn;
    out[0] = out[1] = out[2] = out[3] = 0;
}
static inline unsigned long long __rdtsc(void) { return 0; }
#ifdef __cplusplus
}
#endif
#endif
