#include "RedColor.h"

#include "RedMaterial.h"

#pragma init_seg(lib)

__attribute__((init_priority(101))) RedColor RedColor::WHITE = { 0xff, 0xff, 0xff, 0xff };

__attribute__((init_priority(101))) RedColor RedColor::LTGREY = { 0xc0, 0xc0, 0xc0, 0xff };

__attribute__((init_priority(101))) RedColor RedColor::MDGREY = { 0x80, 0x80, 0x80, 0xff };

__attribute__((init_priority(101))) RedColor RedColor::DKGREY = { 0x40, 0x40, 0x40, 0xff };

__attribute__((init_priority(101))) RedColor RedColor::BLACK = { 0x00, 0x00, 0x00, 0xff };

__attribute__((init_priority(101))) RedColor RedColor::RED = { 0xdf, 0x20, 0x20, 0xff };

__attribute__((init_priority(101))) RedColor RedColor::GREEN = { 0x20, 0xdf, 0x20, 0xff };

__attribute__((init_priority(101))) RedColor RedColor::BLUE = { 0x20, 0x20, 0xdf, 0xff };

__attribute__((init_priority(101))) RedColor RedColor::CYAN = { 0x20, 0xdf, 0xdf, 0xff };

__attribute__((init_priority(101))) RedColor RedColor::MAGENTA = { 0xdf, 0x20, 0xdf, 0xff };

__attribute__((init_priority(101))) RedColor RedColor::YELLOW = { 0xdf, 0xdf, 0x20, 0xff };

__attribute__((init_priority(101))) RedColorValue RedColorValue::WHITE(1.0f, 1.0f, 1.0f, 1.0f);

__attribute__((init_priority(101))) RedColorValue RedColorValue::BLACK(0.0f, 0.0f, 0.0f, 1.0f);
