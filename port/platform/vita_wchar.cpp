
#include <windows.h>
#include <wchar.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <ctype.h>

#undef _wcsicmp

extern "C" {

size_t wcslen(const wchar_t* s)
{
    size_t n = 0;
    while (s && s[n]) ++n;
    return n;
}

wchar_t* wcscpy(wchar_t* d, const wchar_t* s)
{
    size_t i = 0;
    while (s[i]) { d[i] = s[i]; ++i; }
    d[i] = 0;
    return d;
}

wchar_t* wcsncpy(wchar_t* d, const wchar_t* s, size_t n)
{
    size_t i = 0;
    while (i < n && s[i]) { d[i] = s[i]; ++i; }
    while (i < n) d[i++] = 0;
    return d;
}

int wcscmp(const wchar_t* a, const wchar_t* b)
{
    while (*a && *a == *b) { ++a; ++b; }
    return (int)(unsigned short)*a - (int)(unsigned short)*b;
}

int wcsncmp(const wchar_t* a, const wchar_t* b, size_t n)
{
    for (size_t i = 0; i < n; ++i)
    {
        if (a[i] != b[i] || !a[i])
            return (int)(unsigned short)a[i] - (int)(unsigned short)b[i];
    }
    return 0;
}

int wcscasecmp(const wchar_t* a, const wchar_t* b)
{
    while (*a && tolower((int)(unsigned short)*a) == tolower((int)(unsigned short)*b)) { ++a; ++b; }
    return tolower((int)(unsigned short)*a) - tolower((int)(unsigned short)*b);
}

wchar_t* wcscat(wchar_t* d, const wchar_t* s)
{
    wchar_t* p = d + wcslen(d);
    wcscpy(p, s);
    return d;
}

wchar_t* wcschr(const wchar_t* s, wchar_t c)
{
    for (; *s; ++s)
        if (*s == c)
            return (wchar_t*)s;
    return c ? 0 : (wchar_t*)s;
}

wchar_t* _wcsupr(wchar_t* s){
    for (wchar_t* p = s; p && *p; ++p)
        *p = (wchar_t)toupper((int)(unsigned short)*p);
    return s;
}

int _wcsicmp(const wchar_t* a, const wchar_t* b) { return wcscasecmp(a, b); }wchar_t* _wcsdup(const wchar_t* s)
{
    size_t n = wcslen(s) + 1;
    wchar_t* p = (wchar_t*)malloc(n * sizeof(wchar_t));
    if (p) memcpy(p, s, n * sizeof(wchar_t));
    return p;
}

static void WideToAscii(const wchar_t* in, char* out, size_t n)
{
    size_t i = 0;
    for (; in && in[i] && i + 1 < n; ++i)
        out[i] = (in[i] < 256) ? (char)in[i] : '?';
    out[i] = 0;
}
static void AsciiToWide(const char* in, wchar_t* out, size_t n)
{
    size_t i = 0;
    for (; in && in[i] && i + 1 < n; ++i)
        out[i] = (wchar_t)(unsigned char)in[i];
    out[i] = 0;
}

size_t wcstombs(char* dst, const wchar_t* src, size_t n)
{
    size_t i = 0;
    for (; src && src[i] && i < n; ++i)
        dst[i] = (src[i] < 256) ? (char)src[i] : '?';
    return i;
}

size_t mbstowcs(wchar_t* dst, const char* src, size_t n)
{
    size_t i = 0;
    for (; src && src[i] && i < n; ++i)
        dst[i] = (wchar_t)(unsigned char)src[i];
    return i;
}

wchar_t* _wfullpath(wchar_t* abs, const wchar_t* rel, size_t)
{
    if (abs) wcscpy(abs, rel ? rel : L"");
    return abs;
}

}
