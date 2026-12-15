#pragma once
#include <memory>

struct BoneWorldTransform
{
    Vector3 position;
    Vector4 rotation;
};

struct ShadowCasterSet
{
    struct Part { std::vector<float> verts; std::vector<uint16_t> tris; GLuint vbo = 0, ibo = 0; uint32_t indexCount = 0; };
    std::vector<Part> parts;
    bool uploaded = false;
};

struct SegmentData
{
    Vector3* verts = nullptr;
    Vector2* uvs = nullptr;
    uint16_t* indices = nullptr;
    uint32_t vCount = 0;
    uint32_t uvCount = 0;
    uint32_t iCount = 0;
    GLenum glMode = GL_TRIANGLES;
    const uint8_t* pixels = nullptr;
    std::shared_ptr<std::vector<std::vector<uint8_t>>> dxtLevels;
    GLenum dxtFormat = 0;
    uint16_t tw = 0, th = 0;
    GLuint texId = 0;

    Vector3* localVerts = nullptr;
    uint8_t* vertexBoneIndices = nullptr;

    Vector3* normals = nullptr;
    Vector3* localNormals = nullptr;

    bool doubleSided = false;
    bool hardedged = false;
    bool transparent = false;
    bool glow = false;
    bool scrolling = false;
    bool skyCover = false;
    float spec[4] = { 0, 0, 0, 0 };
    bool glossmap = false;
    std::string tag;
    std::string rigidBone;
    std::string texName;
    std::vector<uint8_t> hudColors;
    std::vector<uint8_t> bakedColors;
    GLuint bakedColorVbo = 0;
    float uvOffU = 0.0f, uvOffV = 0.0f;
    float scrollU = 0.0f, scrollV = 0.0f;

    std::vector<Vector2> ownedUVs;

    GLuint interleavedVbo = 0;
    GLuint indexVbo = 0;
    GLuint skinVbo = 0;
    GLuint skinIbo = 0;
};

#include <memory>

struct ModelCellGrid
{
    struct Span { const uint32_t* b = nullptr; const uint32_t* e = nullptr; const uint32_t* begin() const { return b; } const uint32_t* end() const { return e; } size_t size() const { return (size_t)(e - b); } bool empty() const { return b == e; } };
    struct Found { bool ok = false; Span second; const Found* operator->() const { return this; } bool operator==(const Found& o) const { return ok == o.ok; } bool operator!=(const Found& o) const { return ok != o.ok; } };
    void Add(int64_t key, uint32_t id) { pend.push_back({ key, id }); }
    Found find(int64_t key) const
    {
        Freeze();
        Found f; size_t c;
        if (!dense.empty() && !g_cellGridBinary)
        {
            const int32_t ix = (int32_t)(key >> 32) - dx0, iz = (int32_t)(uint32_t)key - dz0;
            if (ix < 0 || iz < 0 || ix >= dnx || iz >= dnz) return f;
            const uint32_t v = dense[(size_t)iz * (size_t)dnx + (size_t)ix];
            if (v == 0) return f;
            c = (size_t)(v - 1);
        }
        else
        {
            const auto it = std::lower_bound(keys.begin(), keys.end(), key);
            if (it == keys.end() || *it != key) return f;
            c = (size_t)(it - keys.begin());
        }
        f.ok = true; f.second.b = ids.data() + off[c]; f.second.e = ids.data() + off[c + 1];
        return f;
    }
    Found end() const { return Found(); }
    bool empty() const { return pend.empty() && keys.empty(); }
    size_t size() const { Freeze(); return keys.size(); }
    void Freeze() const
    {
        if (pend.empty()) return;
        std::vector<std::pair<int64_t, uint32_t>> all; all.reserve(ids.size() + pend.size());
        for (size_t c = 0; c < keys.size(); ++c) for (uint32_t k = off[c]; k < off[c + 1]; ++k) all.push_back({ keys[c], ids[k] });
        all.insert(all.end(), pend.begin(), pend.end()); std::vector<std::pair<int64_t, uint32_t>>().swap(pend);
        std::stable_sort(all.begin(), all.end(), [](const std::pair<int64_t, uint32_t>& a, const std::pair<int64_t, uint32_t>& b) { return a.first < b.first; });
        keys.clear(); off.clear(); ids.clear(); ids.reserve(all.size());
        for (size_t i = 0; i < all.size(); ++i)
        {
            if (keys.empty() || keys.back() != all[i].first) { keys.push_back(all[i].first); off.push_back((uint32_t)i); }
            ids.push_back(all[i].second);
        }
        off.push_back((uint32_t)ids.size());
        dense.clear(); dnx = dnz = 0;
        if (!keys.empty())
        {
            int32_t x0 = INT32_MAX, x1 = INT32_MIN, z0 = INT32_MAX, z1 = INT32_MIN;
            for (int64_t k : keys) { const int32_t cx = (int32_t)(k >> 32), cz = (int32_t)(uint32_t)k; if (cx < x0) x0 = cx; if (cx > x1) x1 = cx; if (cz < z0) z0 = cz; if (cz > z1) z1 = cz; }
            const int64_t nx = (int64_t)x1 - x0 + 1, nz = (int64_t)z1 - z0 + 1;
            if (nx * nz <= (int64_t)keys.size() * 4 || nx * nz <= 1024)
            {
                dx0 = x0; dz0 = z0; dnx = (int32_t)nx; dnz = (int32_t)nz; dense.assign((size_t)(nx * nz), 0u);
                for (size_t c = 0; c < keys.size(); ++c)
                    dense[(size_t)((int32_t)(uint32_t)keys[c] - z0) * (size_t)nx + (size_t)((int32_t)(keys[c] >> 32) - x0)] = (uint32_t)c + 1;
            }
        }
    }
    static inline bool g_cellGridBinary = false;
private:
    mutable std::vector<uint32_t> dense; mutable int32_t dx0 = 0, dz0 = 0, dnx = 0, dnz = 0;
    mutable std::vector<std::pair<int64_t, uint32_t>> pend;
    mutable std::vector<int64_t> keys; mutable std::vector<uint32_t> off, ids;
};

struct CollisionCircle
{
    Vector3 localCenter;
    float radius = 0.0f;
    float localMinY = 0.0f, localMaxY = 0.0f;
    bool navOnly = false;
};

struct CollisionSegment
{
    Vector3 localA, localB;
    Vector3 localC;
    float localMinY = 0.0f, localMaxY = 0.0f;
    bool isTri = false;
};

struct CollisionFloorTri
{
    Vector3 localA, localB, localC;
};

struct ModelData
{
    std::vector<SegmentData> segments;
    std::shared_ptr<ShadowCasterSet> shadow;

    std::string debugName;
    float rootScale = 1.0f;
    int headBoneIdx = -2;
    float headY = -1.0f;

    std::vector<CollisionCircle> collisionCircles;

    std::vector<CollisionSegment> collisionSegments;

    ModelCellGrid segmentGrid;

    BoneWorldTransform hpWeapons;
    bool hpWeaponsValid = false;
    BoneWorldTransform lHand;
    bool lHandValid = false;
    int extraBoneIdx = -2;
    struct WantBone { uint32_t crc = 0; int idx = -2; BoneWorldTransform xf; bool valid = false; };
    mutable std::vector<WantBone> wantBones;

    Vector3 hpFire;
    bool hpFireValid = false;
    std::vector<std::pair<std::string, Vector3>> hardpoints;
    std::vector<Vector4> hardpointRot;
    std::vector<std::pair<std::string, Vector3>> nodes;

    std::vector<CollisionFloorTri> floorTris;
    ModelCellGrid floorGrid;

    std::vector<CollisionFloorTri> solidTris;
    struct SolidBox { Vector3 top[4], bot[4]; };
    std::vector<SolidBox> solidBoxes;
    ModelCellGrid solidGrid;
    mutable const void* aimCtrData = nullptr; mutable size_t aimCtrCount = 0; mutable LibSWBF2::Types::Vector3 aimCtr;
    mutable float solidYLo = 0.0f, solidYHi = -1.0f;

    std::vector<int> boneParentIdx;
    std::vector<uint16_t> boneOrder;
    int attachBoneIdx = -1;
    std::vector<CRCChecksum> boneCRCs;
    List<Bone> poseScratch;
    bool boneCacheBuilt = false;
    std::vector<uint8_t> upperMask, lowerMask, fullMask;
    bool boneMasksBuilt = false;
    List<Bone> upperPoseScratch;
    bool isNearBlendSlot = false;
    bool animLoopsFlag = true;
    float animLocalClock = 0.0f;
    size_t textureShareBase = (size_t)-1;
    uint16_t lastSkinnedFrame = 0xFFFF;
    float lastSkinnedSec = -1.0f;

    bool isAnimated = false;
    bool gpuSkin = false;
    bool gpuSkinChecked = false;
    std::vector<float> bonePalette;
    List<Bone> bindBones;
    List<Bone> rigidBones;
    const AnimationBank* animBank = nullptr;
    CRCChecksum animCRC = 0;
    uint32_t animFrameCount = 0;

    size_t lowdModelIndex = (size_t)-1;
    float lodSwitchDist = 120.0f;

    Vector3 boundCenter = Vector3(0.0f, 0.0f, 0.0f);
    float boundRadius = 0.0f;
    float boundMinY = 0.0f;
    float boundHalfY = 0.0f;
    float boundHalfZ = 0.0f;
    float boundHalfX = 0.0f;
    float collHalfX = 0.0f, collHalfZ = 0.0f;
    float collOffX = 0.0f, collOffZ = 0.0f;
    float collHalfY = 0.0f, collOffY = 0.0f;
    bool  collValid = false;
};

struct PlacedInstance
{
    size_t modelIndex;
    Vector3 position;
    Vector4 rotation;
    float keepFrac = 1.0f;
    bool corpse = false;
    float flashEnd = -1.0f; Vector3 flashDir = Vector3(0.0f, 0.0f, 1.0f);

    int team = -1;

    float cullRadius = 0.0f;

    bool isSoldier = false;

    bool isActiveOrdnance = false;

    int cpIndex = -1;
    int stationIndex = -1;

    bool isDroideka = false;
    std::string animCharacterType;
    int doorIndex = -1;
    std::string instName;
    std::string worldClass;
    bool vehiclePassable = false;
    bool soldierPassable = false;
    std::string unitClass;
    bool isVehicle = false;
    bool inVehicle = false;
    bool riderVisible = false;
    bool menuLocked = false;
    bool riderExposed = false;
    int shieldWeaponIdx = -1;
    int weaponIndex = -1;
};

struct TerrainData
{
    bool valid = false;
    Vector3* verts = nullptr;
    Vector2* uvs = nullptr;
    uint32_t* indices = nullptr;
    uint32_t vCount = 0, uvCount = 0, iCount = 0;
    const uint8_t* pixels = nullptr;
    uint16_t tw = 0, th = 0;
    GLuint texId = 0;

    int32_t triGridX0 = 0, triGridZ0 = 0, triGridW = 0, triGridH = 0;
    std::vector<uint32_t> triGridStart;
    std::vector<uint32_t> triGridTris;

    struct Patch { uint32_t first = 0, count = 0; float minX, minY, minZ, maxX, maxY, maxZ;
        uint8_t runs = 0; uint8_t runLayer[6] = {}; uint32_t runFirst[6] = {}; uint32_t runCount[6] = {}; };
    std::vector<Patch> patches;

    static const int MAX_BLEND_LAYERS = 5;
    int numBlendLayers = 0;
    std::vector<float> blendWeights;
    const uint8_t* layerPixels[MAX_BLEND_LAYERS] = {};
    uint16_t layerTw[MAX_BLEND_LAYERS] = {};
    uint16_t layerTh[MAX_BLEND_LAYERS] = {};
    GLuint layerTexId[MAX_BLEND_LAYERS] = {};
    std::string detailName;
    float detailScale = 0.0f;
    GLuint detailTexId = 0;
    float layerScale[MAX_BLEND_LAYERS] = {};
    float layerOffU[MAX_BLEND_LAYERS] = {};
    float layerOffV[MAX_BLEND_LAYERS] = {};
    int layerAxis[MAX_BLEND_LAYERS] = {};
    bool layerUVValid[MAX_BLEND_LAYERS] = {};
    float uvOriginU = 0.0f, uvOriginV = 0.0f;
    float layerInv[MAX_BLEND_LAYERS] = {};

    Vector3* normals = nullptr;
    uint32_t nCount = 0;
    std::vector<Vector3> smoothNormals;

    GLuint vertVbo = 0, uvVbo = 0, normalVbo = 0, blendVbo = 0, indexVbo = 0;
    std::vector<uint8_t> bakedColors;
    GLuint colorVbo = 0;
};

static const char* const kAnimPostureName[AP_POSTURE_COUNT] =
    { "stand", "crouch", "prone", "standalert", "crouchalert", "pronealert" };

struct ResolvedAnim
{
    CRCChecksum crc = 0;
    const AnimationBank* bank = nullptr;
    AnimScope scope = AS_FULL;
    bool loop = false;
    float blendTime = 0.15f;
    uint32_t frames = 0;
    bool valid = false;
};

struct LayeredAnim
{
    ResolvedAnim base;
    ResolvedAnim upper;
    bool hasUpper = false;
    bool valid = false;
};

struct MeleeAttack
{
    float t0 = 0.0f, t1 = 0.0f;
    bool fromAnim = false;
    float length = 1.0f, width = 1.0f, damage = 0.0f, push = 0.0f;
    bool lengthFromEdge = true, widthFromEdge = true;
    int edge = -1;
};

struct MeleeState
{
    std::string name, anim;
    bool restart = false;
    float duration = 0.0f;
    bool durationFromAnim = false;
    std::vector<MeleeAttack> attacks;
    bool swingSound = false;
    int next = -1;
    int onFire = -1;
    float fireBreak = -1.0f, fireStart = 0.0f, fireEndFromEnd = 0.0f;
};

struct MeleeCombo
{
    std::vector<MeleeState> states;
    int start = -1;
};

struct MeleeEdge
{
    std::string firePoint;
    std::string bone;
    std::string modelName;
    std::string attachBone;
    size_t modelIndex = SIZE_MAX;
    Vector3 offPos = Vector3(0.0f, 0.0f, 0.0f);
    Vector3 offDir = Vector3(0.0f, 0.0f, 1.0f);
    std::string texture, glowTexture;
    float length = 1.0f, width = 0.08f;
    int trail[4] = { 0, 0, 0, 0 };
    bool used = false;
};

int FindExpSoundDef(const std::string& prop);
struct RealExplosion
{
    bool  valid = false;
    std::string name;
    float damage = 0.0f;
    float dmgRadiusInner = 0.0f;
    float dmgRadiusOuter = 0.0f;
    float push = 0.0f;
    float pushRadiusInner = 0.0f;
    float pushRadiusOuter = 0.0f;
    float shake = 0.0f;
    float shakeRadiusInner = 0.0f;
    float shakeRadiusOuter = 0.0f;
    float shakeLength = 0.0f;
    float personScale = 1.0f;
    float animalScale = 1.0f;
    float droidScale = 1.0f;
    float vehicleScale = 1.0f;
    float buildingScale = 1.0f;
    float shieldScale = 1.0f;
    bool  pushDeadOnly = false;
    bool  hurtOwner = true;
    std::string effect;
    float lightColor[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
    float lightRadius = 0.0f;
    float lightDuration = 0.0f;
    int soundDef = -1;
};

struct WeaponStats
{
    std::string name;
    float shotDelay = 0.2f;
    float maxRange = 64.0f;
    float yawSpread = 0.225f;
    float pitchSpread = 0.225f;
    float aiBubbleSizeMult = 1.0f;
    bool  aiBubbleCircle = false;
    float aiBubbleDistDiv = 20.0f;
    float aiBubbleClamp = 10.0f;
    float spreadPerShot = 0.0f, spreadRecover = 0.0f, spreadLimit = 0.0f, spreadThreshold = 0.0f;
    std::vector<float> patPitch, patYaw;
    int barrageMin = 3, barrageMax = 6; float barrageDelay = 2.0f;
    float standStill = 0.0f, standMove = 0.0f, crouchStill = 0.0f, crouchMove = 0.0f;
    float maxDamage = 75.0f;
    float finalDamage = 50.0f;
    float boltVelocity = 300.0f;
    float laserLength = 1.0f;
    float laserWidth = 0.1f;
    int   ordHum = 0;
    float reloadTime = 0.0f;
    float roundsPerClip = 0.0f;
    size_t modelIndex = (size_t)-1;
    std::string offhandGeometry;
    size_t offhandModelIndex = (size_t)-1;
    bool modelIsIconOnly = false;
    size_t hudIconModelIndex = (size_t)-1;
    float r = 92.0f / 255.0f, g = 136.0f / 255.0f, b = 250.0f / 255.0f;
    bool laserTexIsBlue = true;
    std::string animBank = "rifle";
    bool animBankDeclared = false;
    int shotsPerSalvo = 1;
    int   salvoCount = 1;
    float salvoDelay = 0.0f;
    float lockOnRange = 0.0f;
    float lockOnAngle = 0.0f;
    float lockOffAngle = 0.0f;
    float autoAimSize = 0.0f;
    bool  targetPerson = true;
    bool  targetDroid = true;
    bool  targetVehicle = false;
    bool  aiTargetPerson = true, aiTargetDroid = true, aiTargetVehicle = true;
    int   lockTypesMask = -97;
    float targetLockMaxDist = 100.0f, targetLockMaxDistLose = 110.0f;
    float zoomMin = 0.0f;
    float zoomMax = 0.0f;
    float zoomTurnDivisorMin = 0.0f;
    float zoomTurnDivisorMax = 0.0f;
    float zoomRate = 0.0f;
    bool  zoomFirstPerson = false;
    float initialSalvoDelay = 0.0f;
    bool  triggerSingle = false;
    float damageTransitionDelay = -1.0f;
    float damageTransitionPeriod = 0.0f;
    float ordLifeSpan = 0.0f;
    float ordCableLength = 0.0f, ordInitialCableLength = 0.0f;
    float ordGravity = 0.0f;
    float ordAcceleration = 0.0f;
    float ordMinSpeed = 0.0f;
    float ordTurnRate = 0.0f;
    float ordScaleRate = 0.0f;
    float ordMaxHealth = -1.0f;
    float ordRebound = 0.0f;
    float ordLightColor[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
    float ordLightRadius = 0.0f;
    float ordEndLightColor[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
    bool ordFadeLightColor = false;
    std::string ordTrailEffect;
    int ordCollisionSnd = -1;
    std::string ordImpactEffect;
    float ordFriction = 0.0f;
    bool  ordStickTerrain = false;
    bool  ordStickBuilding = false;
    bool  ordStickPerson = false;
    bool  ordStickVehicle = false;
    bool  ordIsThrown = false;
    std::string ordClassLabel;
    std::string weaponClassLabel;
    float shotElevate = 0.0f;
    bool  offhandWeapon = false;
    float minRange = 0.0f;
    float optimalRange = 0.0f;
    size_t ordModelIndex = (size_t)-1;
    float maxPressedTime = 0.0f;
    float chargeLevel = -1.0f;
    std::shared_ptr<struct WeaponStats> charged;
    float minStrength = 1.0f;
    float maxStrength = 1.0f;
    bool isDispenserToss = false;
    float heatPerShot = 0.0f;
    float heatRecoverRate = 0.0f;
    float heatThreshold = 0.0f;
    bool  hasNextCharge = false;
    float nextChargeLevel = 1.0f;
    float nextChargeDamage = 0.0f;
    float nextChargeVelocity = 0.0f;
    bool hasExplosion = false;
    RealExplosion explImpact;
    RealExplosion meleeExplosion;
    RealExplosion explExpire;
    RealExplosion explTrigger;
    bool  isDetonatorType = false;
    bool  isPickupType = false;
    float pickupHealth = 0.0f;
    float pickupAmmo = 0.0f;
    int   pickupSoundClip = -1;
    float pickupEnergy = 0.0f, pickupOffT = 0.0f, pickupOffMult = 1.0f, pickupDefT = 0.0f, pickupDefMult = 1.0f;
    bool  isDropItem = false;
    bool  triggerContact = false;
    float triggerRadius = 0.0f;
    bool  alwaysSticksOnContact = false;
    bool  isBuffWeapon = false;
    bool  isDebuffWeapon = false;
    float buffDebuffDuration = 0.0f;
    float buffDamageMult = 1.0f;
    bool  isShieldWeapon = false;
    float shieldMax = 0.0f;
    float shieldAddOn = 0.0f;
    float shieldAddOff = 0.0f;
    float shieldRadius = 0.0f;
    Vector3 shieldOffset;
    float debuffDamageRate = 0.0f;
    std::string buffOwnerFx;
    bool  isHealthBuff = false;
    bool  isOffenseBuff = false;
    float buffOffenseMult = 1.0f;
    float buffHealthRate = 0.0f;
    bool  buffDebuffAffectFriends = false;
    bool  buffDebuffAffectEnemies = false;
    bool  buffApplyToOwnerToo = false;
    float buffDebuffConeRadius = 0.0f;
    float buffDebuffConeAngleDeg = 0.0f;
    int   buffDebuffMaxTargets = 0;
    float explDamage = 0.0f;
    float explRadiusInner = 0.0f;
    float explRadiusOuter = 0.0f;
    float explPersonScale = 1.0f;
    float explDroidScale = 1.0f;
    float explVehicleScale = 1.0f;
    bool  ordIsBeam = false;
    bool  ordIsFatRay = false;
    float rayRadius = 0.0f;
    bool  ordIsEmitter = false;
    float emConeLen = 0.0f, emConeAngle = 0.0f, emFirstRadius = 0.0f, emMaxJump = 0.0f, emJumpDeduct = 0.0f;
    float emDamage = 0.0f, emPersonScale = 1.0f, emDroidScale = 1.0f, emPush = 0.0f, emSmolderTimer = 0.0f;
    int   emMaxTargets = 1;
    bool  emNoChain = false, emVanish = false, emAffectsFriends = false;
    std::string emLightning, emOwnerAimerFx, emSmolderFx, emExpEffect;
    int emNoTargetBolts = 1; float emNoTargetSpread = 0.0f;
    bool guidedMissile = false; std::string gmGeometry;
    float gmMinSpeed = 0.0f, gmMidSpeed = 0.0f, gmMaxSpeed = 0.0f, gmBoostSpeed = 0.0f, gmAccel = 0.0f, gmBoostAccel = 0.0f;
    float gmTurnRate = 1.0f, gmPitchRate = 1.0f, gmEnergy = 0.0f, gmBoostDrain = 0.0f, gmAutoRestore = 0.0f;
    float gmDamage = 500.0f, gmDamageBoost = 2000.0f, gmBoostExpThreshold = 0.8f, gmDeathCamPause = 1.0f;
    float gmDeathPullSpeed = 60.0f, gmDeathMinDist = 20.0f;
    Vector3 gmTrackCenter, gmTrackOffset, gmCamOffMin, gmCamOffMax, gmSafePoint = Vector3(0.0f, 1.5f, 0.0f);
    float gmThirdFov = 48.0f, gmFovFx3 = 0.0f;
    float gmMoveTx = 30.0f, gmMoveTyU = 30.0f, gmMoveTyD = 30.0f, gmMoveTz = 30.0f;
    RealExplosion gmExpCritical, gmExpDestruct;
    int   secPeriod = 0;
    float secMaxDamage = 0.0f, secRange = 0.0f;
    float secPersonScale = 1.0f, secDroidScale = 1.0f, secVehicleScale = 1.0f, secBuildingScale = 1.0f;
    std::string secImpactEffect;
    std::string secExpEffect, secExpSound;
    bool secExpSoundIsFire = false;
    bool secIsFatRay = false;
    bool secTracer = false; float secLaserLen = 0.0f, secLaserWidth = 0.0f, secR = 1.0f, secG = 1.0f, secB = 1.0f, secTracerVel = 0.0f; bool secTexBlue = false;
    float secRayRadius = 0.0f, secVel = 0.0f;
    float secMinDamage = 10.0f, secDamageDeduction = 5.0f;
    std::string secTrail;
    bool ordHidden = false;
    float flashRadius = -1.0f, flashLength = 0.1f; uint8_t flashColor[4] = { 255, 255, 50, 255 };
    float fadeOutTime = 0.0f, secFadeOutTime = 0.0f; int secTracerPeriod = 1;
    std::string hiddenExpEffect, hiddenExpSound;
    bool hiddenExpSoundIsFire = false;
    float beamWidth = 0.4f, beamLife = 0.75f;
    float lockTime = 0.0f;
    float ordVehicleScale = 1.0f;
    float ordBonusAmplification = 0.0f;
    float ordBonusColorR = 1.0f, ordBonusColorG = 1.0f, ordBonusColorB = 1.0f, ordBonusColorA = 1.0f;
    float secBonusColorR = 1.0f, secBonusColorG = 1.0f, secBonusColorB = 1.0f, secBonusColorA = 1.0f;
    float ordBuildingScale = 1.0f;
    float ordShieldScale = 1.0f;
    float explBuildingScale = 1.0f;
    bool  isRepairType = false;
    bool  isInvisibility = false;
    float invInitDrain = 0.0f, invDrain = 0.0f, invMin = 0.3f, invMax = 1.0f, invSpdMin = 9.5f, invSpdMax = 6.5f;
    float energyCost = 0.0f;
    float invInc = 0.6f, invDec = 0.9f, invFlickAmp = 0.0f, invFlickMin = 5.0f, invFlickMax = 10.0f;
    int   invTrigger = 1;
    float invPersist = 0.0f;
    float repairBuildingHealth = 0.0f, repairBuildingRebuild = 0.0f, repairVehicleHealth = 0.0f;
    float repairAddHealth[8] = { 0, 0, 0, 0, 0, 0, 0, 0 };
    float repairAddAmmo[8]   = { 0, 0, 0, 0, 0, 0, 0, 0 };
    int   targetSides = 1;
    float explPush = 0.0f;
    float explPushRadius = 0.0f;

    int fireSoundClip = -1;
    int reloadSoundClip = -1;
    bool isMelee = false;
    std::string meleeHitSound;
    MeleeCombo combo;
    float saberLength = 0.0f, saberWidth = 0.0f; std::string saberTexture;
    std::vector<MeleeEdge> saberEdges;
    combo::Combo jedi;
    float meleePersonScale = 1.0f;
    float meleeVehicleScale = 1.0f;
    float meleeBuildingScale = 1.0f;
    bool isAreaEffect = false;
    std::string aeType;
    float aeRange = 0.0f, aeRadius = 0.0f, aeHeight = 0.0f, aeDamage = 0.0f, aeStrength = 0.0f;
    bool  aeHold = false;
    float aeEnergyRate = 0.0f;
    float aeFalloff = 1.0f;
    int   aeMaxTargets = 1;
    std::string aeAnim;
};

enum AIUnitLifeState
{
    AI_LIFE_ALIVE = 0,
    AI_LIFE_DYING,
    AI_LIFE_RESPAWNING,
};

struct AimBubble
{
    float scale = 0.0f;
    float budget = 0.0f;
    float size = 0.0f;
    float ux = 0.0f, uy = 1.0f, uz = 0.0f;
    float ax = 1.0f, ay = 0.0f, az = 0.0f;
    Vector3 prev = Vector3(0.0f, 0.0f, 0.0f);
    bool havePrev = false;
    float speed = 0.0f;
    float vmax = -1.0f;
    bool wasRolling = false, wasSprinting = false, wasJetting = false, wasAirborne = false;
    bool wasTrick = false;
    Vector3 prevVel = Vector3(0.0f, 0.0f, 0.0f); bool haveVel = false;
};

struct AiTrigger { int state = 0, n = 0, fired = 0; float lastEnd = 0.0f, rearm = 0.0f; };

struct AiThreatRec
{
    size_t ai = (size_t)-1;
    bool isPlayer = false;
    int status = 0;
    float lastStatusT = -1.0e9f;
    float lastSeenT = -1.0e9f;
    Vector3 lastSeenPos;
};

enum AiGoalType
{
    AI_GOAL_NONE = 0,
    AI_GOAL_CONQUEST = 1,
    AI_GOAL_DESTROY = 2,
    AI_GOAL_DEFEND = 3,
    AI_GOAL_DEATHMATCH = 4,
    AI_GOAL_CTFOFFENSE = 5,
    AI_GOAL_CTFDEFENSE = 6,
    AI_GOAL_FOLLOW = 7
};

struct AIUnitState
{
    AIUnitLifeState life = AI_LIFE_ALIVE;
    uint32_t tracerShots = 0;
    size_t placedIndex;
    uint32_t terrainHint = 0;

    float footstepDistAccum = 0.0f;
    bool footstepNextIsLeft = true;

    float oobTimer = -1.0f;

    int dmgRegionLog = 0;

    bool  follower = false;
    int   followState = 3;
    float followTX = 0.0f, followTZ = 0.0f;
    float followRepick = 0.0f;
    float autoFollowSec = 0.0f;
    float followAwaySec = 0.0f;

    float health = 0.0f;
    float maxHealth = 0.0f;
    float defenseBuffTimer = 0.0f;
    float defenseBuffMult = 1.0f;
    float offenseBuffTimer = 0.0f, offenseBuffMult = 1.0f;
    float poisonTimer = 0.0f;
    float poisonRate = 0.0f;
    float regenTimer = 0.0f, regenRate = 0.0f;
    bool thrown = false;
    int   thrownPhase = 0;
    float thrownTimer = 0.0f;
    bool  thrownFront = true;
    int   thrownDir = 0;
    bool  thrownSliding = false;

    float fireCooldown = 0.0f;
    int ammoInClip = -1;
    float weaponHeat = 0.0f;
    bool  overheated = false;
    float grenadeCooldown = 0.0f;
    float throwPoseTimer = 0.0f;
    int   grenadeReserve = -1;
    float reloadTimer = 0.0f;
    float reloadAnimClock = 0.0f;

    float combatThinkTimer = 0.0f;
    bool haveCachedTarget = false;
    bool cachedTargetIsPlayer = false;
    size_t cachedTargetAiIdx = (size_t)-1;
    bool cachedTargetIsObject = false;
    size_t cachedTargetObjPlaced = SIZE_MAX;
    Vector3 cachedTargetPos;
    AiThreatRec threats[6];

    int cachedTargetCpIndex = -1;
    int flyPostCp = -1;
    int ctfGoalHandle = -1;
    int aiGoalHandle = -1;
    bool aiGoalPick = false;
    int mgKind = 0;
    int mgGoalHandle = -1;
    size_t mgPlaced = SIZE_MAX;
    int mgDestr = -1;
    float mgX = 0.0f, mgZ = 0.0f, mgLastX = 0.0f, mgLastZ = 0.0f;
    int mgState = 2;
    float mgThink = 0.0f;
    bool mgArrived = false;
    size_t mgAttackPlaced = SIZE_MAX;
    int agentKind = 0, agentCur = 0, agentNext = 0;
    float agentThink = 0.0f, agentEnterT = 0.0f;
    int agentPost = -1;
    int agentVeh = -1;
    int agentCombatMode = 0;
    float agentTargetX = 0.0f, agentTargetZ = 0.0f;
    int agentHitBy = -2;
    float agentHitT = -1.0e9f;
    float agentHitX = 0.0f, agentHitZ = 0.0f;
    bool agentHold = false;
    bool agentOrderDue = false;
    float agentLastEventT = -1.0e9f;
    int agentLastNoise = -1;
    int ctfState = 1;
    float ctfThinkSec = 0.0f;
    bool ctfDefendAtFlag = false;
    float targetReevalTimer = 0.0f;
    bool targetIsDefend = false;
    float cpSpotX = 0.0f, cpSpotZ = 0.0f;
    int cpSpotFails = 0;
    bool jumpLeg = false;
    float meleeJumpAt = -1.0f; int meleeJumpTgt = -9; bool meleeJumpLeg = false;
    bool meleeJumpInBlock = false;
    int meleeSpellTgt = -9;
    bool aiDeflect = false; float aiDeflectAt = 0.0f;
    bool heroFlee = false; float heroFleeT = 0.0f;
    uint32_t jumpArcKey = 0xffffffffu;
    float jumpArcUntil = 0.0f;
    int hubFails = 0;
    int badHub[3] = { -1, -1, -1 };
    int   rnHub = -1;
    float rnX = 0.0f, rnZ = 0.0f;
    float rnPrevX = 0.0f, rnPrevZ = 0.0f;
    bool  rnHavePrev = false;
    int8_t sideStep = 0;
    std::vector<float> rnLeg; uint32_t rnLegIdx = 0;
    std::vector<float> goalLeg; uint32_t goalLegIdx = 0;
    int goalLegKey = -1;
    Vector3 rnAnchor = Vector3(0.0f, 0.0f, 0.0f); float rnAnchorSec = 0.0f;
    float rnBestD2 = 1e30f, rnBestSec = 0.0f;
    float rnSweepSec = 0.0f;
    uint32_t rnStuck = 0, rnBlocked = 0;
    float pcWalk = 0.0f;
    Vector3 pcPrev = Vector3(0.0f, 0.0f, 0.0f); bool pcPrevValid = false;
    uint16_t pcReplans = 0;
    bool pcTrace = false;
    Vector3 fallTrack[8]; uint32_t fallTrackN = 0; float fallTrackSec = 0.0f;
    uint32_t fallBoxHits = 0, fallBoxDown = 0;
    float badHubSec = 0.0f;
    bool rwActive = false; float rwOX = 0, rwOZ = 0, rwTX = 0, rwTZ = 0, rwRepick = 0, rwSec = 0;
    int coverPhase = 1; float coverTimer = 0.0f; bool coverCrouch = false;
    int hintKind = 0; bool hintAt = false; float hintStandSec = 0, hintBestD = 1e9f, hintStall = 0;
    int styleN = -1, cmMode = 0; bool cmHave = false; float cmTX = 0, cmTZ = 0, cmPause = 0, cmThink = 0, cmBestD = 1e9f, cmStall = 0;
    float openRadius = 0.0f, openRadiusT = -1e30f;
    int   cmSerpDir = 0; bool cmSerpAhead = true, cmSerpSeen = false; float cmSerpTimer = 0.0f;
    float cmFlankTimer = 0.0f, cmPatThink = 0.0f;
    int   ctrlSeed = 0;
    bool apArrived = false, apTested = false, apHave = false, apAt = false, forceRepick = false; float apSec = 0, apTX = 0, apTZ = 0, apWanderSec = 0, apBestD = 1e9f, apStall = 0;
    bool huntActive = false; float huntTX = 0, huntTZ = 0; int huntEnemy = -2;
    float huntT0 = 0.0f;
    uint32_t huntKey = 0;
    uint16_t lifeGen = 0;
    float jumpT = 0.0f, jumpDur = 1.0f, jumpVy = 3.0f;
    float jumpG = 9.81f;
    Vector3 jumpFrom, jumpTo;
    int   cpSpotFor = -1;
    float crowdTimer = 0.0f;
    struct Ability { int weaponIndex = -1; int kind = 0; int reserve = 0; float cooldown = 0.0f; };
    std::vector<Ability> abilities;
    bool abilitiesReady = false;
    int     actionKind = 0;
    int     actionWeapon = -1;
    bool    actionOverhand = true;
    bool    actionReleased = false;
    float   actionTimer = 0.0f, actionElapsed = 0.0f, actionReleaseDelay = 0.0f;
    Vector3 actionDir, actionFacePos;
    int     supportAlly = -2;
    int     vehicle = -1;
    int     vehicleSeat = 0;
    int     vehicleClaim = -1;
    float   vehicleClaimSec = 0.0f;
    float   vehicleThinkSec = 0.0f;
    float   claimBestGap = 1e9f, claimStallSec = 0.0f;
    int8_t  exitSec = -1;
    std::vector<uint16_t> vehPath;
    size_t  vehPathIdx = 0;
    int     vehPathCp = -1;
    float   vehStuckSec = 0.0f, vehReverseSec = 0.0f, vehFireThink = 0.0f;
    float   walkStopT = -1.0e9f;
    float   vehTraceSec = 0.0f;
    float   vehPostSec = 0.0f;
    float   vehNavChkSec = 0.0f;
    uint8_t vehPostWhy = 0;
    float   vehSpdSec = 0.0f;
    Vector3 vehSpdLastPos = Vector3(1e30f, 1e30f, 1e30f);
    Vector3 vehWatchPos = Vector3(0.0f, 0.0f, 0.0f); float vehWatchSec = 0.0f;
    float   vehProgressSec = 0.0f, vehProgressBest = 1e30f;
    float   vehAvoidSec = 0.0f, vehAvoidTurn = 0.0f, vehPullSec = 0.0f;
    size_t  vehLegIdx = SIZE_MAX; Vector3 vehLegFrom;
    std::vector<float> vehLegCorners; size_t vehLegCorner = 0; float vehLegAheadT = 0.0f;
    float   vehFlyPitch = 0.0f, vehFlyLogT = 0.0f;
    float   vehUnstickAt = -100.0f;
    float   vehReverseYaw0 = 0.0f;
    float   vehBailAt = -100.0f;
    int     vehStallsHere = 0;
    Vector3 vehStallPos = Vector3(0.0f, 0.0f, 0.0f);
    int     vehStallsAtPos = 0;
    int     vehHoldCp = -1;
    int     vehAvoidHub = -1;
    float   vehProbeSec = 0.0f;
    float   vehPhysAcc = 0.0f;
    float   vehCmdStrafe = 0.0f, vehCmdThrottle = 0.0f, vehCmdTurn = 0.0f, vehCmdPitch = 0.0f, vehCmdAt = -1.0e9f;
    bool    vehLeadOn = false; Vector3 vehLeadBase, vehLeadDrawn, vehStepVel; Vector4 vehLeadRot; float vehStepYawRate = 0.0f;
    float   vehProbeTurn = 0.0f, vehProbeThrottle = 1.0f;
    int     vehSlideDir = 0;
    float   vehSlideSampleT = 0.0f, vehSlideStuck = 0.0f, vehSlideClips = 0.0f, vehSlideClipsMax = 0.0f;
    bool    vehSlideSampled = false;
    Vector3 vehSlideLastPos = Vector3(0.0f, 0.0f, 0.0f);
    bool    vehHaveTarget = false;
    float   turretWaitSec = 0.0f;
    Vector3 boardFromPos = Vector3(0.0f, 0.0f, 0.0f);
    Vector3 vehTargetPos = Vector3(0.0f, 0.0f, 0.0f);
    Vector3 vehAimPos = Vector3(0.0f, 0.0f, 0.0f);
    int     vehTargetAi = -1;
    int     vehTargetVeh = -1;
    AimBubble bubble;
    rsc::Body rscBody;
    bool    rscDone = false;
    float   rscScale = -1.0f;
    uint8_t why = 0;
    bool    vehTargetIsVehicle = false;
    Vector3 vehStrafePt[3] = { Vector3(0.0f, 0.0f, 0.0f), Vector3(0.0f, 0.0f, 0.0f), Vector3(0.0f, 0.0f, 0.0f) };
    int     vehStrafeIdx = 3;
    Vector3 vehStrafeTarget = Vector3(0.0f, 0.0f, 0.0f);
    bool    vehTargetIsBuilding = false;
    int     vehTargetSys = -1;
    float   supportTimer = 0.0f;

    std::vector<uint16_t> navPath;
    size_t navPathIndex = 0;
    int navPathGoalCp = -1;
    int routeDoneGoal = -1;
    int navDirectGoal = -1;
    float dlBestD = 1e9f, dlSec = 0.0f, dlAX = 0, dlAZ = 0, dlASec = -1.0f;
    float navRepathTimer = 0.0f;
    bool navFail = false;
    float navDirChk = 0.0f;
    bool navDirBlocked = false;

    Vector3 lastPos;
    bool lastPosValid = false;

    float avoidTimer = 0.0f;
    bool avoidActive = false;
    size_t baseModelIndex = (size_t)-1;
    size_t ownModelIndex = (size_t)-1;
    List<Bone> animBlendState;
    CRCChecksum animLastCRC = 0;
    float animBlendWeight = 1.0f;
    float animOwnClock = 0.0f;
    float animPrevYaw = 0.0f; bool animPrevYawValid = false;
    float turnAnimSec = 0.0f; bool turnAnimLeft = false;
    float stillSec = 0.0f;
    float plantYaw = 0.0f; bool plantValid = false;
    float shootClock = 0.0f;
    uint32_t animLodCounter = 0xFFFFFFFFu;
    float pushVelX = 0.0f, pushVelY = 0.0f, pushVelZ = 0.0f;
    float chokeTimer = 0.0f;
    bool chokeAnim = false;
    int meleeState = -1;
    float meleeStateClock = 0.0f, meleeAnimClock = 0.0f, meleeAnimLen = 0.0f;
    int meleePrevState = -1;
    float meleePrevDur = 0.0f;
    float meleeStateLen = 0.0f;
    int meleeFireTarget = -2;
    float meleeFireAt = 0.0f;
    bool meleeFireQueued = false;
    float meleePressWaitUntil = 0.0f;
    int meleeHitN = 0; int meleeHit[16] = {};
    bool meleeBladeValid = false; Vector3 meleeBladeP, meleeBladeD;
    float poseSpeed = 0.0f;
    float wantYaw = 0.0f;
    bool  haveWantYaw = false;
    float lastBodyYaw = 0.0f, lastWantYaw = 0.0f; bool facingDiagValid = false;
    uint8_t wantSrc = 0, lastWantSrc = 0;
    float goalX = 0.0f, goalZ = 0.0f, goalD = 0.0f;
    float legYaw = 0.0f;
    float aiSpread = 0.0f;
    AiTrigger trig;
    AiTrigger vehTrig, vehTrig2;
    int   aiSpreadWeapon = -1;
    int   patIdx = 0;
    retail_ai::V3 trkDir{ 0.0f, 0.0f, -1.0f }, trkVel{ 0.0f, 0.0f, 0.0f }; bool trkValid = false;
    float velX = 0.0f, velZ = 0.0f;
    bool  movedLastFrame = false;
    bool  movedThisFrame = false;
    bool  flyer = false, airborne = false;
    float flyClock = 0.0f, flyAlt = 7.0f, flyOrbit = 0.0f, flyGoalTimer = 0.0f, flyYaw = 0.0f;
    Vector3 flyGoal, flyLook;
    bool  flyHaveTarget = false;
    int   allyCp = -1;
    float dbgTurnFactor = 1.0f;
    float paceClock = 0.0f, paceTravel = 0.0f, paceStartX = 0.0f, paceStartZ = 0.0f;
    float stillClock = 0.0f, stillX = 0.0f, stillZ = 0.0f;
    float blockPtX = 0.0f, blockPtZ = 0.0f;
    uint32_t stillLines = 0;
    uint32_t paceLines = 0;
    int droidekaLocoState = 0;
    uint8_t dekaStep = 0;
    float   dekaTurnTimer = 0.0f;
    int8_t  dekaTurnDir = 0;
    float   dekaLastYaw = 0.0f;
    bool    dekaYawValid = false;
    float droidekaLocoTimer = 0.0f;
    float droidekaRollCooldown = 0.0f;
    int   rollDiagState = 0;
    float rollDiagSec = 0.0f;
    float rollDiagDist = 0.0f;
    float rollDiagX = 0.0f, rollDiagZ = 0.0f;
    uint8_t rollDiagDone = 0;
    uint8_t rollLatchActive = 0, rollLatchLogged = 0;
    float   rollLatchSec = 0.0f;
    float   rollStillSec = 0.0f, rollStillX = 0.0f, rollStillZ = 0.0f;
    uint8_t rollStillLogged = 0;
    bool  shieldRaised = false;
    bool  shieldPoolInit = false;
    float shieldPool = 0.0f;
    float shieldEngageHold = 0.0f;
    int currentPose = 0;
    int candidatePose = 0;
    float candidateHoldSec = 0.0f;
    float deathAnimTimer = 0.0f;
    bool deathPoseLogged = false;
    int  deathTraceFrames = 0;
    float respawnTimer = 0.0f;
    int  spawnCycle = 0;
    bool spawnCycleSet = true;
    unsigned short spawnRefuseMask = 0;
    bool waveSpawn = false;
    bool scriptOnly = false;
    bool upperGroundLogged = false;
    bool upperGroundNow = false;
    float aimYaw = 0.0f; bool aimYawValid = false;
    bool  backpedal = false;
    float torsoTwist = 0.0f;
    float skinnedTwist = 0.0f;
    float barrierStopTime = 0.0f;
    Vector3 collStart;
    bool collPending = false;
    float avoidX = 0.0f, avoidZ = 0.0f;

    int hintNodeIdx = -1;
    bool  firedSinceThink = false;
    float noiseSec = 0.0f;
    float noiseX = 0.0f, noiseZ = 0.0f;
    float lookSec = 0.0f;
    int   noiseSerial = 0;
    float noiseStop = 2.0f;
    bool  hadTargetPrev = false;
    bool  targetHidden = false;
    bool  thinkRan = false;
    bool  thinkHadT = false; bool thinkPrevTP = false; size_t thinkPrevTI = (size_t)-1;
    int hintFailIdx = -1; float hintFailUntil = 0.0f;
    float hintReevalTimer = 0.0f;
    float hintHoldTime = 0.0f;
    float advanceSec = 0.0f;
    float aimSec = 0.0f;
    int   killStreak = 0;
    int   heroKillsSpawn = 0;
    int   points = 0;
    float stuckTimer = 0.0f;
    uint8_t vaVehPush = 0;
    uint32_t stuckNearRun = 0;
    float unstickTimer = 0.0f;
    float lastRefuseAge = 999.0f, lastRefuseY = 0.0f, lastRefuseFeetY = 0.0f;
    size_t lastRefusePlaced = SIZE_MAX;
    uint32_t refuseCount = 0;
    uint8_t stuckDiagLines = 0;
    float dbgSteerX = 0.0f, dbgSteerZ = 0.0f, dbgPreBarX = 0.0f, dbgPreBarZ = 0.0f;
    uint8_t dbgInsideBar = 0, dbgBarBranch = 0;
    float unstickSign = 1.0f;
    float yieldSec = 0.0f;
    std::vector<Vector3> localPath;
    size_t localPathIndex = 0;
    Vector3 localPathTarget;
    bool localPathValid = false;
    bool localPlanPending = false;
    bool planInFlight = false;
    float planRetryBlockSec = 0.0f;
    float localPlanCooldown = 0.0f;

    int homeTeam = -1;
};

struct VehicleSpring { float x = 0, y = 0, z = 0, radius = 0, length = 0; };
static const int MAX_GUN_SEATS = 8;
extern bool g_pilotExposeOldDbg;
extern bool g_vehDisableOld;
extern bool g_flyBailOldDbg;
extern bool g_bailAlwaysOldDbg;
extern bool g_aiOpenRadOldDbg;
extern bool g_aidiffDbg;
extern size_t g_playerHiltsAppended;
extern Vector3 g_padPlayerPos; extern bool g_padPlayerOnFoot;
extern bool g_landExitOldDbg;
extern bool g_flyCrashOldDbg;
extern bool g_aiEvadeOldDbg;
extern bool g_aiEvadeDbg;
extern bool g_heroFfOldDbg;
extern bool g_heroFfDbg;
extern bool g_seatInitOldDbg;
extern bool g_pilotSwapOldDbg;
extern bool g_pilotSwapDbg;
extern bool g_walkTurnOldDbg;
struct VehicleClassDef
{
    std::string name;
    std::string label;
    int   seats = 1;
    float maxHealth = 1000.0f;
    float collThreshold[3] = { 7.5f, 2.5f, 0.0f };
    float collScale[3]     = { 1.0f, 0.0f, 0.0f };
    float collInflict = 1.0f;
    bool  isTurret = false;
    bool  isRemoteTerminal = false;
    float respawnTime = 0.0f;
    std::string deadGeometry;
    std::string unbuiltGeometry;
    float setAltitude = 0.0f, gravityScale = 1.0f, liftSpring = 0.0f, liftDamp = 0.0f;
    float acceleration = 0.0f, deceleration = 0.0f, traction = 0.0f;
    float forwardSpeed = 0.0f, reverseSpeed = 0.0f, strafeSpeed = 0.0f;
    float boostSpeed = 0.0f, boostAcceleration = 0.0f;
    float turnRate = 0.0f, spinRate = 0.0f, turnFilter = 0.0f, pitchRate = 0.0f;
    bool  movingTurnOnly = false;
    std::vector<VehicleSpring> springs;
    float minSpeed = 0.0f, midSpeed = 0.0f;
    float bankAngle = 0.0f, bankFilter = 0.0f, levelFilter = 0.0f;
    float pitchFilter = 0.0f, pitchFilterDecel = 0.0f;
    float takeoffTime = 0.0f, takeoffSpeed = 0.0f, takeoffHeight = 0.0f;
    float landingTime = 0.0f, landingSpeed = 0.0f, landedHeight = 0.0f;
    float turnFilterDecel = -1.0f, pitchBuildup = -1.0f, turnBuildup = -1.0f, levelFilterLanding = -1.0f;
    float rollRate = -1.0f, momentumFilter = -1.0f, thrustPitchAngle = -1.0f;
    float energyTrickSingle = -1.0f, energyTrickDouble = -1.0f, trickRollSpeed = -1.0f, trickFlipSpeed = -1.0f;
    float trickSideRollStrafe = -1.0f;
    bool  flyerVsFlyer = true;
    bool  IsFlyer() const { return label == "flyer" || label == "commandflyer"; }
    float lifeTime = 0.0f;
    std::vector<std::string> towCableNodes;
    float walkMaxSpeed = 0.0f, walkMaxStrafeSpeed = 0.0f, walkMaxTurnSpeed = 0.0f, walkAcceleration = 0.0f;
    float walkStoppedTurn = 0.0f, walkForwardTurn = 0.0f;
    float walkStrideSpeed = 0.0f;
    float walkClipSpeed = 0.0f;
    float WalkDriveSpeed() const { return (g_walkStrideCapDbg && walkStrideSpeed > 0.1f) ? fminf(walkMaxSpeed, walkStrideSpeed) : walkMaxSpeed; }
    float driverYawMin = 0.0f, driverYawMax = 0.0f;
    bool  steerAtYawLimit = false, correctAimForSteering = false;
    float turnThreshold = 0.0f;
    float thrustAngleToStrafe = 0.0f;
    float thrustAngleToStop = 0.0f; bool reverseBackwardSteering = false;
    float firstPersonFov = 0.0f, thirdPersonFov = 0.0f;
    float fovEffect3rd = 0.0f;
    Vector3 fovFxMin = Vector3(0, 0, 0), fovFxMax = Vector3(0, 0, 0);
    float blurEffect = 0.0f, blurStart = 1.0f;
    Vector3 eyePointOffset = Vector3(0, 0, 0), trackCenter = Vector3(0, 0, 0), trackOffset = Vector3(0, 0, 0);
    float tiltValue = 0.0f;
    struct CamTension { float move[6] = {30.0f, 30.0f, 30.0f, 30.0f, 30.0f, 30.0f}; float aim = 1000.0f; };
    CamTension camTension;
    struct WeaponSection {
        float barrelLength = 0.0f;
        std::string weaponName; int weaponIdx = -1; std::vector<std::string> firePoints, aimers;
                           float yawMin = 0.0f, yawMax = 0.0f;
                           float pitchMin = 0.0f, pitchMax = 0.0f;
                           bool hasAimYaw = false, hasAimPitch = false;
                           int weaponAmmo = 0; };
    std::vector<WeaponSection> weapons;
    float timeTilReboard = 0.0f, timeRequiredToEject = 0.0f, ejectResistance = 0.0f;
    std::string explosionName, deathSound, engineSound;
    std::string hurtSound, hurtFallSound;
    std::vector<Vector3> spawnPoints;
    std::string mapTexture;
    float mapScale = 0.0f;
    std::string vehicleType;
    RealExplosion explosion;
    float energyBar = 0.0f, energyAutoRestore = 0.0f, energyBoostDrain = 0.0f; float energyOverheat = 0.0f;
    float pitchLimitMin = -10.0f, pitchLimitMax = 10.0f;
    float hullRadius = 2.0f;
    float barrierX = -1.0f, barrierZ = -1.0f, barrierOX = 0.0f, barrierOZ = 0.0f;
    float spawnOX = 0.0f, spawnOZ = 0.0f, spawnRadius = 0.0f;
    float spawnOY = 0.0f;
    bool  barrierValid = false;
    float aiCollisionRadius = 0.0f;
    float aiRadiusRow = 0.0f;
    bool  hasBarrier = false;
    uint8_t aiSizeFlag = 1;
    bool reserveOneForPlayer = true;
    bool reserveAuthored = false;
    struct GunSeat
    {
        WeaponSection weapon;
        std::string turretNode;
        std::string pilotPosition;
        std::string pilotAnimation, pilot9Pose;
        bool pilotExposed = true;
        float pitchTurnFactor = 1.0f;
        Vector3 trackCenter = Vector3(0, 0, 0), trackOffset = Vector3(0, 0, 0);
        Vector3 eyePointOffset = Vector3(0, 0, 0);
        float tilt = 0.0f;
        float thirdPersonFov = 0.0f;
        CamTension camTension = CamTension{ {50.0f, 50.0f, 50.0f, 50.0f, 50.0f, 50.0f}, 50.0f };
        float yawMin = -180.0f, yawMax = 180.0f, pitchMin = -10.0f, pitchMax = 10.0f;
        float turnRate = 1.0f, pitchRate = 0.5f;
        std::string pilotType = "vehicle";
        bool autoFire = false;
        struct Aimer { std::string node; float yawMin = -180.0f, yawMax = 180.0f, pitchMin = -90.0f, pitchMax = 90.0f; };
        std::vector<Aimer> aimers;
        bool YawLimited() const { return yawMax - yawMin < 359.0f; }
        float ClampPitchRad(float p) const;
        float RestYawRad() const { return YawLimited() ? 0.5f * (yawMin + yawMax) * 0.01745329f : 0.0f; }
        bool ShiftYaw() const { return yawMin > 0.0f && yawMin <= 180.0f && yawMax >= 180.0f && yawMax < 360.0f; }
        float ClampYawRad(float y) const
        {
            const float D = 0.01745329f, PI = 3.14159265f, TAU = 6.28318531f;
            if (!YawLimited())
            {
                while (y > PI) y -= TAU;
                while (y < -PI) y += TAU;
                return y;
            }
            const float lo = yawMin * D, hi = yawMax * D;
            if (ShiftYaw())
            {
                while (y < 0.0f) y += TAU;
                while (y >= TAU) y -= TAU;
                return fmaxf(lo, fminf(hi, y));
            }
            while (y > PI) y -= TAU;
            while (y < -PI) y += TAU;
            while (y < lo - PI) y += TAU;
            while (y > hi + PI) y -= TAU;
            return fmaxf(lo, fminf(hi, y));
        }
    };
    std::vector<GunSeat> gunSeats;
    bool HasGunner() const { return !gunSeats.empty(); }
    std::string drvPilotPosition, drvPilotAnimation;
    bool drvPilotExposed = true;
    bool drvHasPilotAnim = false;
    std::string animationName, finAnimation;
    struct Wheel { std::string tag; float velU = 0, velV = 0, omU = 0, omV = 0; };
    std::vector<Wheel> wheels;
    struct WalkClip { uint32_t frames = 0; std::vector<Vector4> rot; std::vector<Vector3> pos; };
    enum { WALK_IDLE = 0, WALK_IDLE_TO_L, WALK_L_TO_R, WALK_R_TO_L, WALK_L_TO_IDLE, WALK_R_TO_IDLE, WALK_TURN_L, WALK_TURN_R, WALK_DEATH, WALK_CLIPS };
    WalkClip walk[WALK_CLIPS];
    bool hasWalk = false;
    WalkClip flyTakeoff;
    bool hasFlyTakeoff = false;
    bool noDeathExplosions = false;
    std::vector<List<Bone>> poses;
};

struct VehicleState
{
    AiTrigger autoTrig;
    int spawn = -1;
    int team = 0;
    int homeTeam = 0;
    std::string cls;
    size_t placedIndex = SIZE_MAX;
    bool  alive = false;
    float maxHpOverride = -1.0f;
    float disableTime = 0.0f;
    float hitPoints = 0.0f;
    std::string lastHitWeapon;
    int   lastHitBy = -2;
    int   pilot = -1;
    int   gunner[MAX_GUN_SEATS];
    VehicleState() { for (int g = 0; g < MAX_GUN_SEATS; ++g) gunner[g] = (g >= 2 && g_seatInitOldDbg) ? 0 : -1; }
    float gunYaw[MAX_GUN_SEATS] = { 0.0f, 0.0f }, gunPitch[MAX_GUN_SEATS] = { 0.0f, 0.0f };
    Vector3 dumbAim[MAX_GUN_SEATS], dumbVel[MAX_GUN_SEATS]; bool dumbOn[MAX_GUN_SEATS] = {};
    float gunCooldown[MAX_GUN_SEATS] = { 0.0f, 0.0f };
    int   gunBarrel[MAX_GUN_SEATS] = { 0, 0 };
    float loopFireSec = 0.0f;
    int   loopFireClip = -1;
    float loopFireGain = 1.0f;
    float loopFirePitch = 1.0f;
    int   walkClip = 0;
    float walkDeathSec = -1.0f;
    float aimYawOff = 0.0f;
    float footMinY = 1e9f;
    Vector3 feet[6];
    int   nFeet = 0;
    float walkSole = 0.0f;
    float walkFrame = 0.0f;
    float walkRate = 0.0f;
    float walkClear = -1.0f;
    size_t poseModel = SIZE_MAX;
    List<Bone> poseBones;
    float enemyIdleSec = 0.0f;
    bool  decaying = false;
    float decayRate = 0.0f;
    float yaw = 0.0f, turnVel = 0.0f;
    float driveVelX = 0.0f, driveVelZ = 0.0f, liftVelY = 0.0f;
    float reqSpeed = 0.0f, pushGain = 0.0f;
    Vector3 wdPos; bool wdValid = false;
    float tiltPitch = 0.0f, tiltRoll = 0.0f;
    float aimPitch = 0.0f;
    float flySpeed = 0.0f, pitchVel = 0.0f;
    bool  flying = false, landing = false;
    float takeoffT = 0.0f;
    float landedH = 0.0f;
    int   flyAnimLogN = 0;
    int   flyAnimLogFrame = 0;
    float boostEnergy = 0.0f;
    bool  aiLandReq = false, aiLanded = false;
    int   aiLandPad = -1;
    Vector3 aiLandSpot = Vector3(0.0f, 0.0f, 0.0f), aiLandApproach = Vector3(0.0f, 0.0f, 0.0f);
    float emptySec = 0.0f;
    float emptyExpire = 0.0f;
    bool  walkBoostLatch = false, walkBoostExhausted = false;
    uint32_t groundHint = 0;
    bool  awake = false;
    float settleSec = 0.0f;
    float fireCooldown[2] = { 0.0f, 0.0f };
    float heat[2 + MAX_GUN_SEATS] = { 0.0f, 0.0f, 0.0f, 0.0f };
    bool  overheated[2 + MAX_GUN_SEATS] = { false, false, false, false };
    struct FireRuntime
    {
        int   pending = 0;
        float nextRoundAt = 0.0f;
        float reloadUntil = 0.0f;
        int   clipLeft = -1;
        bool  latch = false;
    };
    FireRuntime fireRt[2 + MAX_GUN_SEATS];
    int   lockTarget = -1;
    float lockTimer = 0.0f;
    int   nextBarrel[2] = { 0, 0 };
    bool  reservedForPlayer = false;
    float holdForPlayerUntil = 0.0f;
    float throttleIn = 0.0f;
    float engineOnSec = -1.0f;
    float engineOffSec = -1.0f;
    int   claimedBy = -1;
    float aiNoClaimUntil = 0.0f;
    bool  isTurret = false;
    bool  isRemoteTerminal = false;
    std::string remoteGunName;
    int   remoteGun = -1;
    bool  autoTurret = false;
    float autoLifeSec = -1.0f;
    float autoScanSec = 0.0f;
    bool  autoHasTarget = false;
    Vector3 autoTarget;
    float aiFlyerAt = 0.0f;
    float crashCooldown = 0.0f;
    float wallCrashCool = 0.0f;
    int   flyState = 0;
    bool  aiFlyRetail = false;
    float flyFrac = 0.0f;
    bool  flyBasisOk = false;
    Vector3 flyR, flyU, flyF;
    Vector3 flyVel, flyW;
    float flyCmdSpeed = 0.0f;
    float flyRollIn = 0.0f;
    float flyLevelT = 0.0f;
    float flyTiltP = 0.0f, flyTiltR = 0.0f;
    float flyFullT[2] = { 0.0f, 0.0f };
    float flyStateT = 0.0f;
    float flyTrickRem = 0.0f;
    float flyTrickArm = 0.0f;
    float flyTrickAng = 0.0f;
    float flyTrickT = 0.0f;
    float flyFlipCur = 0.0f, flyFlipTarget = 0.0f;
    float flyFlipAng = 0.0f, flyFlipT = 0.0f;
    float flyRollCur = 0.0f;
    float flyRollDelta = 0.0f;
    bool  flyTrickDbl = false;
    float flyTrickCamI = 0.0f;
    float flyTrickCamD = 0.0f;
    float flyTrickCamDI = 0.0f;
    bool  flyInFlip = false;
    float flySideX = 0.0f, flySideY = 0.0f;
    float flyStrafeX = 0.0f, flyStrafeY = 0.0f;
    float aiFreeFlyT = 0.0f;
    float aiTrickT = 0.0f;
    float aiNextTrickT = 0.0f;
    float aiEvadeTraceT = 0.0f;
    float aiTakeoffHoldT = -1.0f;
    float aiCrewWaitT = -1.0f;
    float aiCrewHitHp = -1.0f;
    bool  aiTakeoffRun = false;
    Vector3 aiTakeoffRunTo;
    Vector3 aiTakeoffRunFrom;
    float aiTakeoffRoofT = 0.0f;
    bool  aiHolding = false;
    bool  flySlide = false;
    Vector3 flySlideTo, flySlideBegin;
    float flyBarrierT = 0.0f;
    float flyLandFactor = 0.0f;
    float flyCapMax = 0.0f, flyCapMid = 0.0f, flyCapMin = 0.0f;
    size_t liveModel = SIZE_MAX, deadModel = SIZE_MAX;
    float respawnClock = 0.0f, rebuild = 0.0f;
    int   secShots = 0;
};

struct TimerState
{
    std::string name;
    float value = 0.0f;
    float rate = 1.0f;
    bool running = false;
    bool inUse = true;
    int callbackRef = LUA_NOREF;
};

struct TeamInfo
{
    std::string name;
    int unitCount = 0;
    std::vector<std::string> unitClasses;
    std::vector<int> classMin, classMax;
    bool showPoints = false;

    int reinforcementCount = -1;
    int score = 0;
    int startingReinforcementCount = -1;
    std::string heroClass;
    std::string icon;
    bool allowAiSpawn = true;
};

struct SpawnClock { float cycleDelay = 0.0f, slotDelay = 0.0f, cycleTimer = 0.0f, slotTimer = 0.0f; int cycleIndex = 0; };

struct VehicleSpawnState
{
    std::string name;
    Vector3 position; Vector4 rotation;
    std::string controlZone;
    int   cp = -2;
    int   fixedTeam = -1;
    int   vehicleForTeam[3] = { -1, -1, -1 };
    int   spawnCount = 1;
    float regionHalfX = 0.0f, regionHalfZ = 0.0f;
    float regionCenterY = 0.0f, regionHalfY = 0.0f;
    float boxHalfX[3] = { 0.0f, 0.0f, 0.0f }, boxHalfZ[3] = { 0.0f, 0.0f, 0.0f };
    float boxHalfY[3] = { 0.0f, 0.0f, 0.0f }, boxCenterY[3] = { 0.0f, 0.0f, 0.0f };
    int   active = -1;
    float respawnClock = 0.0f;
    float spawnTime = 0.0f, expireTimeEnemy = 0.0f, expireTimeField = 0.0f, decayTime = 0.0f;
    bool  spawnTrigger = false;
    int   lastOwner = -2;
};
struct CommandPostState
{
    std::string name;
    Vector3 position;

    bool hasCaptureRegion = false;
    Vector3 captureRegionPos;
    Vector4 captureRegionRot;
    Vector3 captureRegionSize;
    std::string captureRegionType;
    std::string spawnPath;
    std::string allyPath;
    int allyCount = 0;
    int hudIndex = 0;
    float captureTime = -1.0f, neutralizeTime = -1.0f;
    bool mapIcon = true, holo = true;
    uint32_t aiCanCaptureMask = 0xFFFFFFFFu;

    int team = -1;
    std::map<std::string, float> valueAtk, valueDef;
    int strategicBan = 0;
    int captureTeam = 0;
    bool captureDisputed = false;
    bool captureToNeutral = false;
    float captureTimer = 0.0f;
    int captureCount = 0;
};

struct ScriptEntityInfo
{
    std::string name;
    std::string className;
    Vector3 position;
    Vector4 rotation;
};

struct CriticalSystemState
{
    std::string name;
    std::string lower;
    std::string className;
    int team = 0;
    size_t placed = SIZE_MAX;
    bool placedSearched = false;
    Vector3 pos;
    std::vector<uint32_t> triIdx;
    Vector3 aimPos;
    float geomRadius = 0.0f;
    Vector3 colCenter;
    float colRadius = 0.0f;
    float radiusDamageSizeScale = 1.0f;
    size_t deadModel = SIZE_MAX;
    std::string deadGeometry;
    float points = 0.0f;
    int lastDamageTeam = 0;
    float sysHealth = 0.0f, sysMaxHealth = 0.0f;
    float sysShield = 0.0f, sysMaxShield = 0.0f, sysAddShield = 0.0f;
    float sysRadius = 50.0f;
    bool alive = true;
    bool showMarker = true;
    bool markerSuppressed = false;
    int linkedNext = -1;
    float lastHudHealth = -1.0f;
    float hudFlash = 0.0f;
    float hudX = -1.0f, hudY = -1.0f;
};

struct EngineGraph { int n; float x[8], y[8]; };
struct EngineLayer { const char* sample; float gain, minDist; EngineGraph speedPitch, accelGain, healthGain; };
struct EngineBoost { const char* sample; float threshold; bool positive; float gain, minDist, maxDist, rollOff; };
struct EngineCue { const char* sample; float gain, pitch, minDist, maxDist, rollOff; };
struct EngineDef
{
    const char* cls;
    int layerCount;
    EngineLayer layers[6];
    EngineCue cues[8];
    int boostCount;
    EngineBoost boosts[8];
};
struct ActiveVoice { int clipIndex = -1; float posF = 0.0f; float rate = 1.0f; float volume = 1.0f; bool active = false; int ownerId = -1; };

struct TowCableState { bool active = false; int fromVehicle = -1, toVehicle = -1; float t = 0.0f; Vector3 a, b;
                       bool miss = false; Vector3 dir;
                       Vector3 tipLocal, up = Vector3(0.0f, 1.0f, 0.0f);
                       int seat = -1; Vector3 aim = Vector3(0.0f, 0.0f, 1.0f);
                       Vector3 headVel; float life = 2.5f, gravity = 1.0f;
                       int team = -1;
                       std::vector<Vector3> wraps;
                       std::vector<int> wrapLegs;
                       float initialLen = 60.0f, cableLen = 60.0f; };

struct BlastFlash { Vector3 pos; float radius; float age; float life; float r, g, b; };

struct UnitLoadout
{
    std::vector<std::pair<int, float>> dropItems;
    bool  hasJet = false;
    bool  jetShowHud = true;
    bool  hasForceJump = false;
    float forceJumpPush = 0.0f, forceJumpEnergy = 0.0f;
    struct VoRow { std::string cue, event; std::vector<std::string> conds; };
    std::string hurtSound, deathSound;
    std::string heroSpawnCue, heroDefeatCue;
    int   voUnitType = -1;
    std::vector<VoRow> voRows;
    bool  noEnterVehicles = false;
    float jetJump = 0.0f, jetPush = 0.0f, jetAccel = 0.0f;
    float jetFuelRecharge = 0.0f, jetFuelCost = 0.0f, jetFuelInitial = 0.0f, jetFuelMin = 0.0f;
    float jetThrust = 1.0f, jetStrafe = 1.0f;
    bool  jetHover = false;
    float jetDuration = 0.0f, maxSpeed = 0.0f, classMaxHealth = 0.0f;
    float classEnergyBar = 0.0f, classEnergyRestore = 0.0f, classEnergyRestoreIdle = 0.0f;
    float classEnergyDrainSprint = 0.0f, classEnergyMinSprint = 0.0f;
    float classMaxStrafeSpeed = 0.0f, classMaxTurnSpeed = 0.0f, classJumpHeight = 0.0f;
    std::string jetEffect;
    std::string jetSndOn, jetSndOff, jetSndEngine;
    float fleeLikeAHero = 0.0f;
    std::vector<std::string> classControlSpeed;
    float collisionRootScale = 1.0f;
    float collisionScale = 1.0f;
    float blurEffect = 0.0f;
    std::vector<int>         slotWeapon;
    std::vector<std::string> slotName;
    std::vector<int>         slotAmmo;
    std::vector<int>         slotChannel;
};

struct ActiveOrdnance
{
    Vector3 pos;
    Vector3 vel;
    float gravity = 0.0f;
    float accel = 0.0f;
    float maxSpeed = 0.0f;
    int   targetVehicle = -1;
    float turnRate = 0.0f, scaleRate = 0.0f, scale = 0.0f;
    bool  lockLogged = false;
    float lifeRemaining = 0.0f;
    float flightSec = 0.0f;
    int   weaponIndex = -1;
    size_t ownerAiIndex = SIZE_MAX;
    size_t ignorePlaced = SIZE_MAX;
    int   ownerTeam = -1;
    bool  fromPlayer = false;
    float chargeStrength = 0.0f;
    float rebound = 0.0f;
    float friction = 0.0f;
    bool  stickTerrain = false, stickBuilding = false, stickPerson = false;
    bool  stickVehicle = false;
    int   stuckVehicle = -1;
    Vector3 stuckLocal;
    bool  isThrown = false;
    bool  stuck = false;
    bool  visualOnly = false;
    bool  chatterWarned = false;
    bool  fuseLit = false;
    int   bounceCount = 0;
    bool  bf2Sticky = false;
    float contactSec = 0.0f;
    float flightCap = 0.0f;
    uint32_t id = 0;
    int creditTeam = 0;
    uint32_t tracerSerial = 0;
    float health = -1.0f;
    bool pendingChainDetonate = false;
};
#include "vo_gen_types.h"

enum AIPose
{
    AIPOSE_IDLE = 0,
    AIPOSE_WALK,
    AIPOSE_RUN,
    AIPOSE_SHOOT,
    AIPOSE_CROUCH,
    AIPOSE_DEATH,
    AIPOSE_THROWN,
    AIPOSE_THROW,
    AIPOSE_HOVER,
    AIPOSE_COUNT
};

struct JetWingFrame
{
    std::string model;
    size_t modelIndex = (size_t)-1;
    float start = 0.0f;
    float life = 0.0f;
};
struct JetWingEffect
{
    std::vector<JetWingFrame> frames;
    float burst = 0.1f;
    float maxLod = 1e9f;
};

struct RenderPass
{
    bool cull, depthTest, depthWrite, blend, lighting, fog, texture2D;
    GLenum blendSrc, blendDst;
    float r, g, b, a;
    GLenum matrixMode;
    bool alphaTest = false;
};

struct SkySceneInfo
{
    bool read = false, fogRangeSet = false;
    float fogColor[3] = { 0.0f, 0.0f, 0.0f };
    float fogNear = 0.0f, fogFar = 0.0f;
    float nearScene[4] = { 0, 0, 0, 0 }; int nearSceneN = 0;
    float farScene[2] = { 0, 0 }; int farSceneN = 0;
    bool depthFade = false;
};

struct FogCloudFx
{
    bool on = false; std::string tex; GLuint texId = 0;
    float rMin = 90.0f, rMax = 120.0f, col[4] = { 1, 1, 1, 0.5f }, vel[2] = { 0, 0 }, rot = 0.0f, height = 16.0f, size = 28.0f;
    int count = 0;
};

struct PrecipFx
{
    bool on = false; std::string tex, type; GLuint texId = 0;
    float size = 0.03f, col[3] = { 1, 1, 1 }, range = 15.0f, vel = -1.0f, velRange = 0.0f, alphaMin = 0.3f, alphaMax = 0.45f, rotRange = 0.0f;
    int count = 0;
    float colA = 0xA0 / 255.0f;
    float densityRange = 0.0f;
    float streakTime = 1.0f / 30.0f;
    float camCross = 1.0f, camAxial = 1.0f;
    float rotMean = 0.0f;
    bool streaks = false;
    std::string groundFx; float groundPerSec = 10.0f, groundSpread = 20.0f;
};
struct WindFx
{
    bool on = false; float base[2] = { 0, 0 }, range = 0.0f, changeRate = 0.0f;
};

struct WaterFx
{
    bool on = false; std::string tex; GLuint texId = 0;
    float tile[2] = { 2, 2 }, vel[2] = { 0, 0 }, refr[4] = { 1, 1, 1, 1 }, refl[4] = { 1, 1, 1, 1 }, fres[2] = { 0.3f, 0.4f };
    float uvPerM[2] = { 0.125f, 0.125f };
    float info5 = 1.0f;
    float height = 0.0f; bool bob = true; bool ocean = false;
    std::vector<std::string> nrmNames, specNames; float nrmFps = 8.0f, specFps = 4.0f;
    std::vector<GLuint> nrmIds, specIds;
    float specTile[2] = { 3, 3 }, specScroll[2] = { 0, 0 };
    bool ps2 = false;
    float minD[4] = { 64, 64, 100, 64 }, maxD[4] = { 100, 100, 128, 255 }, spec[4] = { 192, 160, 192, 192 };
    float spkSpec[4] = { 200, 200, 200, 150 }, spkAmb[4] = { 50, 50, 50, 80 }, spkShift[2] = { 10, 10 };
    float patchDiv = 4.0f;
    float sheetAlphaScale = 1.0f;
    float sheetRgbScale[3] = { 1.0f, 1.0f, 1.0f };
    int wetGrid = 0; float wetCell = 0.0f, wetX0 = 0.0f, wetZ0 = 0.0f; std::vector<uint8_t> wet;
    std::vector<float> verts; GLuint vbo = 0; int nVerts = 0;
    struct Cell { float cx = 0.0f, cz = 0.0f, r = 0.0f; uint32_t first = 0, count = 0; };
    std::vector<Cell> cells;
};

struct GodrayInst { Vector3 pos; float radius = 3.0f, life0 = 3.5f, life1 = 5.0f, a0 = 0.15f, a1 = 1.0f, col[3] = { 0.8f, 0.8f, 0.7f };
                    int numRays = 1; float spread = 0.0f;
                    bool cover = true; float losLen = 40.0f; };

struct GodrayFx
{
    bool on = false; int maxOnScreen = 10, maxInWorld = 300, minRays = 3, maxRays = 6; float maxView = 80.0f, fadeView = 70.0f, maxLen = 40.0f, radiusForMax = 2.0f;
    float offsetAngle = 0.0f;
    std::string tex = "fx_godray"; GLuint texId = 0; float texScale[2] = { 1.5f, 1.5f }, texVel[3] = { 0.0f, -0.1f, 0.0f };
    std::vector<GodrayInst> insts;
};

struct PlacedDestructibleState
{
    size_t placed = SIZE_MAX;
    std::string name, lower, cls;
    int team = 0;
    float hp = 0.0f, maxHp = 0.0f;
    bool alive = true;
    size_t deadModel = SIZE_MAX;
    Vector3 colCenter;
    float colRadius = 0.0f;
};
