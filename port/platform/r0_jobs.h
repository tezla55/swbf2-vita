
#ifndef R0_JOBS_H
#define R0_JOBS_H
#define R0WARM_MAX 4096
struct R0WarmList { volatile unsigned n; unsigned pad[7]; unsigned a[R0WARM_MAX]; };
extern "C" { extern R0WarmList* g_r0WarmCur; extern unsigned g_r0WarmSeen[256]; void R0WarmBegin(int iList); }

static inline void R0WarmPut(const void* p, unsigned uLines)
{
    R0WarmList* const l = g_r0WarmCur;
    const unsigned n = l->n;
    if (__builtin_expect(n >= R0WARM_MAX, 0)) return;
    const unsigned v = ((unsigned)p & ~31u) | (uLines - 1);
    unsigned& s = g_r0WarmSeen[(v >> 5 ^ v >> 13) & 255];
    if (s == v) return;
    s = v; l->a[n] = v; l->n = n + 1;
}
#endif
