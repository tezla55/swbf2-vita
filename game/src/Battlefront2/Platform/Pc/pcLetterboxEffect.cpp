#include "pcLetterboxEffect.h"
#include "PebbleFL/Common/PblMath.h"

void LetterboxEffectRenderable::Render(int)
{
}

static LetterboxEffectRenderable* s_pRenderable;

void LetterboxEffect::Init()
{
    s_pRenderable = new LetterboxEffectRenderable;
}
