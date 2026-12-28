#include "pcVideoEffect.h"

void VideoEffectRenderable::Render(int)
{
}

static VideoEffectRenderable* s_pRenderable;

void VideoEffect::Init()
{
    s_pRenderable = new VideoEffectRenderable;
}
