#include "FL_TTY.h"
#include "RedEngineFL/Memory/RedMemory.h"

struct _ttychar
{
    char Char;
    unsigned int Color;
};

static _ttychar* ttymap;

static unsigned int textcolor;

static unsigned int ttywidth;

static unsigned int ttyheight;

void TTYInit(unsigned int aWidth, unsigned int aHeight)
{
    ttywidth = aWidth;
    ttyheight = aHeight;
    textcolor = -1;
    ttymap = (_ttychar*)RedAllocFromHeap(__RedCurrHeap, ttywidth * ttyheight * sizeof(_ttychar), 0);

    for (unsigned int i = 0; i < ttyheight; ++i)
    {
        ttymap[i * ttywidth].Char = '\n';
    }
}
