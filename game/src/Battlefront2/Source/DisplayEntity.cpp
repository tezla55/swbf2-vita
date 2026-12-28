#include "DisplayEntity.h"

void EntityElement::SetScale(float fScale)
{
    mScale = fScale;
}

void EntityElement::SetSelected(bool bSelected)
{
    (void)bSelected;
}

EntityElement::EntityElement()
{
    mScale = 1.0f;
    mRotation = PblQuaternion(1.0f, 0.0f, 0.0f, 0.0f);
    mTranslation = PblVector3(0.0f, 0.0f, 0.0f);
    mModel = 0;
}

EntityElement::~EntityElement()
{
}

void EntityElement::RenderUsingContext(const PblMatrix&, const RedColor&)
{
}
