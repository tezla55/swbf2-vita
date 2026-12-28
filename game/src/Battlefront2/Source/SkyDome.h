#pragma once

#include <stddef.h>

#include "RedEngineFL/Application/Renderable.h"
#include "RedEngineFL/Graphics/RedColor.h"
#include "PebbleFL/Common/PblHandle.h"
#include "PebbleFL/Common/PblVector.h"
#include "Thread.h"

class PblConfig;
class pcRedPrimitive;
class pcRedShader;
class RedModel;
class ParticleEmitterObject;
class SkyStars;

class SkyFogRenderable : public Renderable
{
public:

    SkyFogRenderable()
        : Renderable(5), m_pPrimitive(0), m_pShader(0)
    {
    }

    virtual ~SkyFogRenderable();

    virtual void Render(int value);

    void Init();

    void Cleanup();

    pcRedPrimitive* m_pPrimitive;
    pcRedShader* m_pShader;
};

class SkyDome : public Renderable, public Thread
{
public:

    enum DomeDetailModelType
    {
        TRACK_CAMERA = 0,
        STATIC_HEIGHT = 1
    };

    struct EffectData
    {

        ~EffectData() {}

        unsigned int hardPoint;
        unsigned int effectHash;
        PblHandle<ParticleEmitterObject> effect;
        float timer;
        float fRestartTimeMin;
        float fRestartTimeMax;
        PblVector3 pos;
    };

    struct DomeModel
    {

        DomeModel();

        ~DomeModel() {}

        RedModel* mModel;
        float mOffset;
        float mMovementScale;
        DomeDetailModelType mType;
        bool mReflectionFlag;
        float mRotationSpeed;
        PblVector3 mRotationAxis;
        EffectData mEffectData[20];
        int mNumEffectData;
    };

    SkyDome();

    virtual ~SkyDome();

    virtual void Render(int value);

    virtual bool Update(float fDeltaTime);

    static void Create();

    static void Destroy();

    void Read(PblConfig& config);

    static SkyDome* sInstance;

private:

    void Init();

    void Cleanup();

public:
    RedColor mReflectionColor;
    int mNumDomeModels;
    DomeModel mDomeModels[10];
    float mDomeHeight;
    unsigned int mTerrainTextureHash;
    float mTerrainMaxDist;
    int mTerrainPatchResolution;
    float mTerrainTextureScale;
    unsigned int mTerrainDetailTextureHash;
    float mTerrainDetailTextureScale;
    bool mForceHiDetail;
    RedColor m_colorSkyDome;

    void SetSkyDomeColor(const RedColor& color) { m_colorSkyDome = color; }
    SkyStars* m_pStars;
};
