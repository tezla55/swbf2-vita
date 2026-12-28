#pragma once

#include <stddef.h>

#include "RedInterfaceElement.h"

class pcInterfaceShader;

class RedVectorElement : public RedInterfaceElement
{
public:

    enum VectorStyleT
    {
        VECTOR_STYLE_NORMAL = 0,
        VECTOR_STYLE_SHADOW = 1
    };

    struct Point
    {

        Point();

        float x;
        float y;
        float z;
        RedColor color;
    };

    RedVectorElement();

    virtual ~RedVectorElement();

    virtual void SetBlendMode(BlendModeT eBlendMode);

    virtual BlendModeT GetBlendMode() const;

    virtual void Cleanup();

    void Clear();

protected:

    virtual void RenderUsingContext(const PblMatrix& mContext, const RedColor& color);

public:

    void Begin();

    void End();

    void Init();

    void DrawLine(float fX, float fY);

    void DrawLine(float fX, float fY, RedColor color);

    void MovePen(float fX, float fY);

private:

    static Point* _AddPoint(const Point& point, bool bConnected);

    static Point* _AddPoint();

    static void _Begin();

    static void _End();

    static unsigned int _GetNumPoints();

    static const Point* _GetPoints();

public:

    static unsigned int s_uiNumPoints;
    static bool s_bPointsInUse;
    static Point s_aPoints[1024];

    BlendModeT m_eBlendMode;
    VectorStyleT m_eStyle;
    Point m_curPoint;
    unsigned int m_uiNumVertices;
    Point* m_pVertices;
    pcInterfaceShader* m_pInterfaceShader;
};
