
#pragma once
struct R0PartMask
{
    unsigned gen;
    unsigned w, h;
    unsigned char cls[2][3][512];
};
static const unsigned char kR0PartCls[16] = { 0, 1, 2, 3, 4, 6, 8, 12, 16, 24, 32, 48, 64, 96, 128, 255 };
