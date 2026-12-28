#include "LightFlash.h"

#include "PebbleFL/Common/PblVector.h"

MemoryPool LightFlash::sMemoryPool("LightFlash", sizeof(LightFlash));

extern const void* g_r0FlashVt;
static inline RedColorValue ToColorValue(const RedColor& c)
{
    RedColorValue v;
    v.r = c.r * (1.0f / 255.0f);
    v.g = c.g * (1.0f / 255.0f);
    v.b = c.b * (1.0f / 255.0f);
    v.a = c.a * (1.0f / 255.0f);
    return v;
}

LightFlash::LightFlash(const PblSphere& sphere, const RedColor& color, float fLifeTime)
    : RedOmniLight(sphere.GetCenter(), sphere.GetRadius(), ToColorValue(color))
{
    m_color0.b = color.b;
    m_color0.g = color.g;
    m_color0.r = color.r;
    m_color0.a = color.a;
    m_fLifeTime = fLifeTime;
    m_fTimer = 0.0f;
    Activate();
    ActivateThread(0, PER_FRAME);
    g_r0FlashVt = *(const void* const*)(const RedOmniLight*)this;
}

LightFlash::~LightFlash()
{
    Deactivate();
    DeactivateThread();
}

bool LightFlash::Update(float fDeltaTime)
{
    m_fTimer += fDeltaTime;
    if (m_fTimer >= m_fLifeTime)
    {
        SetColor(ToColorValue(RedColor::BLACK));
        return false;
    }

    float t = m_fTimer / m_fLifeTime;
    RedColor color;
    color.b = (unsigned char)(int)(RedColor::BLACK.b * t + m_color0.b * (1.0f - t) + 0.5f);
    color.g = (unsigned char)(int)(m_color0.g * (1.0f - t) + RedColor::BLACK.g * t + 0.5f);
    color.r = (unsigned char)(int)(m_color0.r * (1.0f - t) + RedColor::BLACK.r * t + 0.5f);
    color.a = (unsigned char)(int)(m_color0.a * (1.0f - t) + RedColor::BLACK.a * t + 0.5f);
    SetColor(ToColorValue(color));
    return true;
}
