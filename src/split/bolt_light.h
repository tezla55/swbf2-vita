#pragma once

struct FogCloudParticle { float x = 0, z = 0, ang = 0, age = 0; bool live = false; };

inline const RenderPass PASS_FOG_CLOUD =
    { false, true, false, true, false, true, true,
      GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, 1.0f, 1.0f, 1.0f, 1.0f, GL_MODELVIEW };

int CollectTracerLights(float out[][8], int maxN);
void UpdateBoltHums();

void ImmColor(float r, float g, float b, float a);
void ImmBegin();
void ImmTex(float u, float v);
void ImmVert(float x, float y, float z);
void ImmEnd();

void DrawBeamQuad(const Vector3& a, const Vector3& b, const Vector3& camPos, GLuint texId, float r, float g, float bl, float width, float glow = 1.0f);
void DrawTowCable(const TowCableState& g_towCable, const Vector3& camPos);
void DrawBeamFlare(const Vector3& at, const Vector3& camPos, GLuint texId, float r, float g, float bl, float size);
void DrawLaserBoltQuad(const Vector3& segStart, const Vector3& segEnd, const Vector3& boltDir,
    const Vector3& camPos, GLuint texId, float r, float g, float b, bool endOnGlow = false,
    float laserLen = REAL_LASER_LENGTH, float laserWid = REAL_LASER_WIDTH, float alphaK = 1.0f);
void DrawShieldBubble(const Vector3& centre, float radius, float fill);
void DrawFogCloud(float dt, const Vector3& camPos, const float view[16], const TerrainData& td);
void DrawWater(const Vector3& camPos, const float view[16], bool fogOn, bool farPass = false);
void DrawGodrays(const Vector3& camPos, const float view[16]);
void DrawPrecipitation(float dt, const Vector3& camPos, const float view[16],
                       const std::vector<ModelData>& uniqueModels, const std::vector<PlacedInstance>& placed,
                       const TerrainData& terrainData);

void RecordMipTexture();
void SetPs2TextureFilter(bool ps2);
void ApplyTerrainTextureFilter(const TerrainData& td, bool pc);
extern std::vector<GLuint> g_mipTextures;
extern float g_mipTexAniso;
extern bool  g_ps2TexFilter;
extern bool  g_terrainWrap;
extern bool  g_waterRipples;
extern std::vector<FogCloudParticle> g_fogParts;
