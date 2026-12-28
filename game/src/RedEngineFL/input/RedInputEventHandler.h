#pragma once

#include <stddef.h>

#include "PebbleFL/Common/PblList.h"

class RedJoystick;
class RedKeyboard;
class RedMouse;

enum RedInputEventType
{
    KEYDOWN = 0,
    KEYUP = 1,
    KEYCHAR = 2,
    JOYSTICKMOVE = 3,
    JOYSTICKBUTTON = 4,
    MOUSEBUTTONDOWN = 5,
    MOUSEBUTTONUP = 6,
    MOUSEBUTTONDBLCLK = 7,
    MOUSEBUTTONDBLCLKUP = 8,
    MOUSEMOVE = 9,
    MOUSEAXIS = 10
};

class RedInputEventHandler
{
public:

    RedInputEventHandler();

    virtual ~RedInputEventHandler();

    virtual void ButtonEvent(unsigned int, float) {}

    virtual void KeyboardEvent(RedInputEventType, RedKeyboard*, unsigned char,
unsigned char, unsigned short)
{
}

    virtual void JoystickEvent(RedInputEventType, RedJoystick*) {}

    virtual void MouseEvent(RedInputEventType, RedMouse*) {}

    static void AddEventHandler(RedInputEventHandler* pHandler);

    static void RemoveEventHandler(RedInputEventHandler* pHandler);

    static void PostKeyboardEvent(RedInputEventType eType, RedKeyboard* pKeyboard,
                                  unsigned char ucKey, unsigned char ucAscii,
                                  unsigned short usFlags);

    PblList<RedInputEventHandler>::Node m_node;

    static PblList<RedInputEventHandler> m_handlerList;
};
