#include "Battlefront2Lod.h"
#include "RedEngineFL/Graphics/RedModel.h"
#include "RedEngineFL/Graphics/PC/pcRedSegment.h"
#include "RedEngineFL/Graphics/PC/pcRedShader.h"

unsigned g_r0FolTagged = 0;
static bool R0ModelHardEdge(const RedModel* m)
{
    for (int i = 0; i < m->_iNumSegments; ++i)
    {
        const pcShaderSegment* s = dynamic_cast<const pcShaderSegment*>(m->_apSegments[i]);
        if (s && s->m_pShader && s->m_pShader->GetZPrepassState() == 1) return true;
    }
    return false;
}

OrdnanceLodData::OrdnanceLodData()
{
    mMaxDist = 1000.0f;
    _LodClass = -1;
    _LodBitmask = 4;
    _LodCost[0] = -1;
    _LodCost[1] = -1;
    _LodCost[2] = 10;
    _LodCost[3] = 0;
    mLowRezFlags = 1;
}

NoLodData::NoLodData()
{
    _LodClass = -1;
    _LodBitmask = 0;
    _LodCost[0] = -1;
    _LodCost[1] = -1;
    _LodCost[2] = -1;
    _LodCost[3] = -1;
    mLowRezFlags = 0;
}

SoldierLodData::SoldierLodData(const RedModel* pModel, const RedModel* pLowResModel)
{
    _LodClass = 2;
    _LodCost[0] = 2000;
    _LodCost[1] = -1;
    if (pLowResModel)
    {
        _LodCost[2] = 2000;
        _LodCost[3] = 2000;
        mLowRezFlags = 1;
        _LodBitmask = 5;
    }
    else
    {
        _LodCost[2] = 1;
        _LodCost[3] = 0;
        mLowRezFlags = 0;
        _LodBitmask = 1;
    }
}

OrdnanceLodData ordnanceloddata;

NoLodData noloddata;

ModelLodData::ModelLodData(int, const RedModel* pLod0, const RedModel* pLod1, const RedModel* pLod2,
                           const RedModel* pLod3)
{
    _LodClass = 1;
    _LodBitmask = 0;
    _LodCost[0] = 0;
    _LodCost[1] = 0;
    _LodCost[2] = 0;
    _LodCost[3] = 0;
    mLowRezFlags = 0;
    if (pLod0)
    {
        _LodCost[0] = pLod0->_uiNumStripVtx;
        _LodBitmask |= 1;
        if (pLod0->HasTransparentSegment())
        {
            mLowRezFlags |= 4;
        }
    }
    if (pLod1)
    {
        _LodCost[1] = pLod1->_uiNumStripVtx;
        _LodBitmask |= 2;
        if (pLod1->HasTransparentSegment())
        {
            mLowRezFlags |= 4;
        }
    }
    if (pLod2)
    {
        _LodCost[2] = pLod2->_uiNumStripVtx;
        _LodBitmask |= 4;
        if (pLod2->HasTransparentSegment())
        {
            mLowRezFlags |= 4;
        }
    }
    if (pLod3)
    {
        _LodCost[3] = pLod3->_uiNumStripVtx;
        _LodBitmask |= 8;
        mLowRezFlags |= 3;
        if (pLod3->HasTransparentSegment())
        {
            mLowRezFlags |= 4;
        }
    }
    if (pLod0 && pLod3 && R0ModelHardEdge(pLod0))
    {
        mLowRezFlags |= 0x10; ++g_r0FolTagged;
    }
}

SmallEffectLodData::SmallEffectLodData()
{
    _LodClass = 3;
    _LodBitmask = 1;
    _LodCost[0] = 1;
    _LodCost[1] = 1;
    _LodCost[2] = 1;
    _LodCost[3] = 0;
    mLowRezFlags = 0;
    mMaxDist = 50.0f;
}

MediumEffectLodData::MediumEffectLodData()
{
    _LodClass = 3;
    _LodBitmask = 1;
    _LodCost[0] = 1;
    _LodCost[1] = 1;
    _LodCost[2] = 1;
    _LodCost[3] = 0;
    mLowRezFlags = 0;
    mMaxDist = 150.0f;
}

LargeEffectLodData::LargeEffectLodData()
{
    _LodClass = 3;
    _LodBitmask = 1;
    _LodCost[0] = 1;
    _LodCost[1] = 1;
    _LodCost[2] = 1;
    _LodCost[3] = 0;
    mLowRezFlags = 1;
    mMaxDist = 500.0f;
}

SmallEffectLodData smallEffectLodData;

MediumEffectLodData mediumEffectLodData;

LargeEffectLodData largeEffectLodData;
