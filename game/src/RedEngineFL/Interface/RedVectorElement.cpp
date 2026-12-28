#include "RedVectorElement.h"

unsigned int RedVectorElement::s_uiNumPoints;

bool RedVectorElement::s_bPointsInUse;

RedVectorElement::Point RedVectorElement::s_aPoints[1024];

void RedVectorElement::DrawLine(float fX, float fY)
{
    DrawLine(fX, fY, m_curPoint.color);
}

void RedVectorElement::DrawLine(float fX, float fY, RedColor color)
{
    if (!m_curPoint.color.a && !color.a)
    {
        return;
    }

    if (m_curPoint.x != fX || m_curPoint.y != fY)
    {
        m_curPoint.x = fX;
        m_curPoint.y = fY;
        m_curPoint.color = color;
        _AddPoint(m_curPoint, true);
    }
}

void RedVectorElement::MovePen(float fX, float fY)
{
    m_curPoint.x = fX;
    m_curPoint.y = fY;
    _AddPoint(m_curPoint, false);
}

RedVectorElement::Point* RedVectorElement::_AddPoint()
{
    return &s_aPoints[s_uiNumPoints++];
}

void RedVectorElement::_Begin()
{
    s_bPointsInUse = true;
    s_uiNumPoints = 0;
}

void RedVectorElement::_End()
{
    s_bPointsInUse = false;
}

unsigned int RedVectorElement::_GetNumPoints()
{
    return s_uiNumPoints;
}

const RedVectorElement::Point* RedVectorElement::_GetPoints()
{
    return s_aPoints;
}
