#ifndef SWBF2_GRAPHICS_PC_PCDYNAMICSPRITE_H
#define SWBF2_GRAPHICS_PC_PCDYNAMICSPRITE_H

#include "RedEngineFL/Application/Renderable.h"

class pcDynamicSprite : public Renderable
{
public:

    class ClearViewportsCallback : public Renderable
    {
    public:

        ClearViewportsCallback(pcDynamicSprite* pOwner)
            : Renderable(2), m_pOwner(pOwner)
        {
        }

        virtual ~ClearViewportsCallback()
        {
            Deactivate();
        }

        virtual void Render(int value);

        pcDynamicSprite* m_pOwner;
    };

    pcDynamicSprite();
    virtual ~pcDynamicSprite();

    virtual void Activate(int value);

    virtual void Deactivate();

    virtual void Render(int value);

    void ClearViewports();

    static void Init();

    static pcDynamicSprite s_Instance;

    int m_iNumViewports;
    int m_iNumViewportsX;

    float m_fViewportWidth;
    float m_fViewportHeight;

    int m_iNumTempBufferSprites;
    bool m_bViewportsLocked;

    ClearViewportsCallback m_ClearViewportsCallback;
};

  #endif
