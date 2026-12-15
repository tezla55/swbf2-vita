
struct CtfFlagState
{
    std::string attachBone = "bone_ribcage";
    std::string name;
    std::string lower;
    int team = 0;
    Vector3 startPos;
    Vector4 startRot;
    size_t placedIdx = SIZE_MAX;
    size_t droppedModel = MODEL_LOAD_FAILED;
    size_t carriedModel = MODEL_LOAD_FAILED;
    float  boundRadius = 1.0f;
    Vector3 boundCenter = Vector3(0.0f, 0.0f, 0.0f);
    Vector3 carriedOffset = Vector3(0.0f, 1.5f, -0.5f);
    float  lifeSpan = 15.0f;
    bool   hasHome = false;
    std::string homeRegion;
    bool   allowTeamPickup = false;
    bool   allowAiPickup = true;
    Vector3 freePos;
    void*  carrier = nullptr;
    void*  lastCarrier = nullptr;
    bool   moved = false;
    float  lifeTimer = FLT_MAX;
    float  carriedTimer = FLT_MAX;
    bool   collOff = false;
    int    groundSettled = 0;
    bool   geomLogged = false;
    bool   scriptPlaced = false;
    bool   assetsResolved = false;
    std::string classGeometry;
};

enum CtfGameplayType { CTF_GP_NONE = 0, CTF_GP_CAMPAIGN = 1, CTF_GP_1FLAG = 2, CTF_GP_2FLAG = 3 };
static std::vector<CtfFlagState> g_ctfFlags;
static int g_ctfLastResetFlag = -1;
static float g_ctfLastResetClock = 0.0f;
static std::string g_ctfLastResetWhy;
struct CtfCreateReq { std::string cls, name; Vector3 pos; float yaw = 0.0f; };
static std::vector<CtfCreateReq> g_ctfCreateQueue;
static std::unordered_map<std::string, CtfFlagState> g_ctfFlagProto;
static void CtfDrainCreateQueue();
static void CtfAddFlagCloth(const std::string& lvlPath, const std::string& modelName,
                            std::vector<ModelData>& uniqueModels, size_t modelIdx, const char* which);
static void CtfDropCreatedFlags(size_t placedSize)
{
    g_ctfCreateQueue.clear();
    for (size_t i = g_ctfFlags.size(); i-- > 0;)
        if (g_ctfFlags[i].placedIdx >= placedSize) g_ctfFlags.erase(g_ctfFlags.begin() + (long)i);
}
static CtfGameplayType g_ctfGameplayType = CTF_GP_NONE;
static bool g_ctfOld = false;
static bool g_spacePickOld = false;
static int  g_ctfDbg = 0;

static bool CtfCarrierToken(const char* tok)
{
    char b[256] = {};
    if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); }
    return strstr(b, tok) != nullptr;
}
static bool CtfCarrierJetOldToken()   { static int r = -1; if (r < 0) r = CtfCarrierToken("carjumpold") ? 1 : 0;   return r == 1; }
static bool CtfCarrierCloakOldToken() { static int r = -1; if (r < 0) r = CtfCarrierToken("carcloakold") ? 1 : 0; return r == 1; }
static bool CtfCarrierBoostOldToken() { static int r = -1; if (r < 0) r = CtfCarrierToken("carboostold") ? 1 : 0; return r == 1; }

static bool CtfPlayerCarriesFlag()
{
    if (g_playerSoldierForScripts == nullptr) return false;
    for (const CtfFlagState& f : g_ctfFlags) if (f.carrier == g_playerSoldierForScripts) return true;
    return false;
}
static bool CtfAiUnitCarriesFlag(int unitIndex)
{
    if (unitIndex < 0) return false;
    const void* h = AIUnitHandle((size_t)unitIndex);
    for (const CtfFlagState& f : g_ctfFlags) if (f.carrier == h) return true;
    return false;
}

static std::vector<int> g_onFlagPickUpRefs, g_onFlagDropRefs, g_onFlagResetRefs;

static void CtfFlagsReset()
{
    g_ctfFlags.clear();
    g_ctfGameplayType = CTF_GP_NONE;
    g_onFlagPickUpRefs.clear(); g_onFlagDropRefs.clear(); g_onFlagResetRefs.clear();
    g_ctfOld = false;
}

static bool CtfCharState(void* h, Vector3& pos, int& team, bool& alive, bool& inVehicle)
{
    if (h == nullptr) return false;
    if (g_playerSoldierState != nullptr && h == g_playerSoldierForScripts)
    {
        pos = g_playerSoldierState->position; team = g_playerTeamForScripts;
        alive = g_playerAliveForAI && !g_playerSoldierState->dying && g_playerSoldierState->health > 0.0f;
        inVehicle = g_playerVehicle >= 0;
        if (g_playerVehicle >= 0 && (size_t)g_playerVehicle < g_vehicles.size())
        {
            const VehicleState& v = g_vehicles[(size_t)g_playerVehicle];
            if (v.placedIndex < g_placedForScripts->size()) pos = (*g_placedForScripts)[v.placedIndex].position;
        }
        return true;
    }
    size_t idx = 0;
    if (IsAIUnitHandle(h, idx) && idx < g_aiUnits.size())
    {
        const AIUnitState& u = g_aiUnits[idx];
        if (u.placedIndex >= g_placedForScripts->size()) return false;
        pos = (*g_placedForScripts)[u.placedIndex].position; team = u.homeTeam;
        alive = u.life == AI_LIFE_ALIVE;
        inVehicle = u.vehicle >= 0;
        if (u.vehicle >= 0 && (size_t)u.vehicle < g_vehicles.size())
        {
            const VehicleState& v = g_vehicles[(size_t)u.vehicle];
            if (v.placedIndex < g_placedForScripts->size()) pos = (*g_placedForScripts)[v.placedIndex].position;
        }
        return true;
    }
    return false;
}

static const VehicleState* CtfVehicleOfHandle(void* h)
{
    if (h == nullptr) return nullptr;
    if (h == g_playerSoldierForScripts)
        return (g_playerVehicle >= 0 && (size_t)g_playerVehicle < g_vehicles.size()) ? &g_vehicles[(size_t)g_playerVehicle] : nullptr;
    size_t idx = 0;
    if (IsAIUnitHandle(h, idx) && idx < g_aiUnits.size())
    {
        const AIUnitState& u = g_aiUnits[idx];
        return (u.vehicle >= 0 && (size_t)u.vehicle < g_vehicles.size()) ? &g_vehicles[(size_t)u.vehicle] : nullptr;
    }
    return nullptr;
}

static bool CtfIsSpaceMap() { return g_landingRegionsExist; }

static bool CtfSpacePickOld()
{
    static int s_read = -1;
    if (s_read < 0)
    {
        s_read = 1; char b[1024] = {};
        if (FILE* fp = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, fp); b[n] = 0; fclose(fp); }
        if (strstr(b, "spacepickold") != nullptr) g_spacePickOld = true;
    }
    return g_spacePickOld;
}

struct CtfVehClock { int inVeh = 0; float changed = -1000.0f; };
static std::map<void*, CtfVehClock> g_ctfVehClock;
static float g_ctfClock = 0.0f;
static void CtfNoteVehicleState(void* h, bool inVeh)
{
    if (h == nullptr) return;
    auto it = g_ctfVehClock.find(h);
    if (it == g_ctfVehClock.end()) { CtfVehClock c; c.inVeh = inVeh ? 1 : 0; c.changed = -1000.0f; g_ctfVehClock[h] = c; return; }
    if (it->second.inVeh != (inVeh ? 1 : 0)) { it->second.inVeh = inVeh ? 1 : 0; it->second.changed = g_ctfClock; }
}

static bool CtfRemoteSeat(void* h)
{
    const VehicleState* v = CtfVehicleOfHandle(h);
    if (v == nullptr) return false;
    auto dit = g_vehicleClassDefs.find(v->cls);
    return dit != g_vehicleClassDefs.end() && dit->second.isRemoteTerminal;
}

static bool CtfCanInteract(void* h)
{
    Vector3 p; int t = 0; bool alive = false, inVeh = false;
    if (!CtfCharState(h, p, t, alive, inVeh)) return false;
    if (!alive) return false;
    if (CtfRemoteSeat(h)) return false;
    if (CtfSpacePickOld()) return !inVeh;
    auto it = g_ctfVehClock.find(h);
    if (it != g_ctfVehClock.end() && g_ctfClock - it->second.changed <= 0.3f) return false;
    return true;
}

CtfFlagState* CtfFlagByName(const char* name)
{
    if (name == nullptr) return nullptr;
    std::string l = name;
    for (char& c : l) c = (char)tolower((unsigned char)c);
    for (CtfFlagState& f : g_ctfFlags) if (f.lower == l) return &f;
    return nullptr;
}

static int CtfFlagScriptIndex(const CtfFlagState& f)
{
    auto it = g_scriptEntitiesByName.find(f.lower);
    if (it == g_scriptEntitiesByName.end()) return 0;
    return it->second + 1;
}

static bool CtfPointInRegion(const DeathRegionInfo& r, const Vector3& p)
{
    const Vector4 inv(-r.rot.m_X, -r.rot.m_Y, -r.rot.m_Z, r.rot.m_W);
    const Vector3 loc = QuatRotateVector(inv, Vector3(p.m_X - r.pos.m_X, p.m_Y - r.pos.m_Y, p.m_Z - r.pos.m_Z));
    if (r.type == "sphere") return loc.m_X * loc.m_X + loc.m_Y * loc.m_Y + loc.m_Z * loc.m_Z <= r.size.m_X * r.size.m_X;
    if (r.type == "cylinder")
    {
        if (fabsf(loc.m_Y) > r.size.m_Y) return false;
        return loc.m_X * loc.m_X + loc.m_Z * loc.m_Z <= r.size.m_X * r.size.m_X;
    }
    return fabsf(loc.m_X) <= r.size.m_X && fabsf(loc.m_Y) <= r.size.m_Y && fabsf(loc.m_Z) <= r.size.m_Z;
}

static int CtfRegionIndex(const char* name)
{
    if (name == nullptr) return -1;
    std::string l = name;
    for (char& c : l) c = (char)tolower((unsigned char)c);
    auto it = g_scriptRegionsByName.find(l);
    return (it == g_scriptRegionsByName.end()) ? -1 : it->second;
}

static bool CtfCharInRegion(void* h, int regionIdx)
{
    if (regionIdx < 0 || (size_t)regionIdx >= g_scriptRegions.size()) return false;
    Vector3 p; int t = 0; bool alive = false, inVeh = false;
    if (!CtfCharState(h, p, t, alive, inVeh) || !alive) return false;
    return CtfPointInRegion(g_scriptRegions[(size_t)regionIdx], p);
}

static bool CtfRestBoneWorld(const ModelData& md, const std::string& bone, Vector3& pos, Vector4& rot){
    int idx = -1;
    for (size_t i = 0; i < md.bindBones.Size(); ++i) if (strcasecmp(md.bindBones[i].m_BoneName.Buffer(), bone.c_str()) == 0) { idx = (int)i; break; }
    if (idx < 0) return false;
    std::vector<int> chain;
    for (int g = 0, j = idx; j >= 0 && g < 64; ++g)
    {
        chain.push_back(j);
        const char* par = md.bindBones[(size_t)j].m_Parent.Buffer();
        int pj = -1;
        if (par != nullptr && par[0]) for (size_t k = 0; k < md.bindBones.Size(); ++k) if (strcasecmp(md.bindBones[k].m_BoneName.Buffer(), par) == 0) { pj = (int)k; break; }
        j = pj;
    }
    pos = Vector3(0.0f, 0.0f, 0.0f); rot = Vector4(0.0f, 0.0f, 0.0f, 1.0f);
    for (size_t c = chain.size(); c-- > 0;)
    {
        const Bone& b = md.bindBones[(size_t)chain[c]];
        const Vector3 o = QuatRotateVector(rot, b.m_Position);
        pos = Vector3(pos.m_X + o.m_X, pos.m_Y + o.m_Y, pos.m_Z + o.m_Z);
        rot = QuatMultiply(rot, b.m_Rotation);
    }
    return true;
}
static bool CtfLiveBoneWorld(const ModelData& md, const std::string& bone, Vector3& pos, Vector4& rot)
{
    if (bone.empty()) return false;
    const uint32_t crc = CRC::CalcLowerCRC(bone.c_str());
    for (const ModelData::WantBone& wb : md.wantBones)
        if (wb.crc == crc)
        {
            if (!wb.valid) return false;
            pos = wb.xf.position; rot = wb.xf.rotation;
            return true;
        }
    ModelData::WantBone wb; wb.crc = crc; md.wantBones.push_back(wb);
    return false;
}
static const TerrainData* g_ctfTerrain = nullptr;
static void CtfBindTerrain(const TerrainData& td) { g_ctfTerrain = &td; }

static bool CtfSolidSurfaceAt(const ModelData& md, const PlacedInstance& pi, float wx, float wz,
                              float belowY, float belowMin, float& outY)
{
    if (md.solidTris.empty()) return false;
    const Vector4 invRot(-pi.rotation.m_X, -pi.rotation.m_Y, -pi.rotation.m_Z, pi.rotation.m_W);
    const Vector3 lp = QuatRotateVector(invRot, Vector3(wx - pi.position.m_X, 0.0f, wz - pi.position.m_Z));
    bool found = false;
    for (const CollisionFloorTri& tri : md.solidTris)
    {
        const float v0x = tri.localC.m_X - tri.localA.m_X, v0z = tri.localC.m_Z - tri.localA.m_Z;
        const float v1x = tri.localB.m_X - tri.localA.m_X, v1z = tri.localB.m_Z - tri.localA.m_Z;
        const float v2x = lp.m_X - tri.localA.m_X, v2z = lp.m_Z - tri.localA.m_Z;
        const float dot00 = v0x * v0x + v0z * v0z;
        const float dot01 = v0x * v1x + v0z * v1z;
        const float dot02 = v0x * v2x + v0z * v2z;
        const float dot11 = v1x * v1x + v1z * v1z;
        const float dot12 = v1x * v2x + v1z * v2z;
        const float denom = dot00 * dot11 - dot01 * dot01;
        if (fabsf(denom) < 0.00001f) continue;
        const float invDenom = 1.0f / denom;
        const float u = (dot11 * dot02 - dot01 * dot12) * invDenom;
        const float v = (dot00 * dot12 - dot01 * dot02) * invDenom;
        if (u < -0.001f || v < -0.001f || (u + v) > 1.001f) continue;
        const float ly = tri.localA.m_Y + u * (tri.localC.m_Y - tri.localA.m_Y) + v * (tri.localB.m_Y - tri.localA.m_Y);
        const float wy = pi.position.m_Y + ly;
        if (wy > belowY || wy < belowMin) continue;
        if (!found || wy > outY) { outY = wy; found = true; }
    }
    return found;
}

static bool CtfSolidSurfaceInColumn(float x, float z, float belowY, float belowMin, size_t selfIndex, float& outY)
{
    if (g_uniqueModelsForAnim == nullptr || g_placedForScripts == nullptr) return false;
    bool found = false; float best = 0.0f;
    for (size_t i = 0; i < g_placedForScripts->size(); ++i)
    {
        if (i == selfIndex) continue;
        const PlacedInstance& p = (*g_placedForScripts)[i];
        if (p.modelIndex >= g_uniqueModelsForAnim->size()) continue;
        const ModelData& md = (*g_uniqueModelsForAnim)[p.modelIndex];
        if (md.solidTris.empty()) continue;
        const Vector3 rc = QuatRotateVector(p.rotation, md.boundCenter);
        const float dx = p.position.m_X + rc.m_X - x, dz = p.position.m_Z + rc.m_Z - z;
        const float reach = md.boundRadius + 2.0f;
        if (dx * dx + dz * dz > reach * reach) continue;
        float y = 0.0f;
        if (CtfSolidSurfaceAt(md, p, x, z, belowY, belowMin, y) && (!found || y > best)) { best = y; found = true; }
    }
    if (found) outY = best;
    return found;
}

static bool CtfSolidRestOld()
{
    static int s_old = -1;
    if (s_old < 0)
    {
        char b[512] = {};
        if (FILE* fp = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, fp); b[n] = 0; fclose(fp); }
        s_old = strstr(b, "solidrestold") ? 1 : 0;
    }
    return s_old == 1;
}

static float CtfPointTriDistance(const Vector3& p, const Vector3& a, const Vector3& b, const Vector3& c)
{
    const Vector3 ab(b.m_X - a.m_X, b.m_Y - a.m_Y, b.m_Z - a.m_Z);
    const Vector3 ac(c.m_X - a.m_X, c.m_Y - a.m_Y, c.m_Z - a.m_Z);
    const Vector3 ap(p.m_X - a.m_X, p.m_Y - a.m_Y, p.m_Z - a.m_Z);
    const float d1 = ab.m_X * ap.m_X + ab.m_Y * ap.m_Y + ab.m_Z * ap.m_Z;
    const float d2 = ac.m_X * ap.m_X + ac.m_Y * ap.m_Y + ac.m_Z * ap.m_Z;
    if (d1 <= 0.0f && d2 <= 0.0f) return sqrtf(ap.m_X * ap.m_X + ap.m_Y * ap.m_Y + ap.m_Z * ap.m_Z);
    const Vector3 bp(p.m_X - b.m_X, p.m_Y - b.m_Y, p.m_Z - b.m_Z);
    const float d3 = ab.m_X * bp.m_X + ab.m_Y * bp.m_Y + ab.m_Z * bp.m_Z;
    const float d4 = ac.m_X * bp.m_X + ac.m_Y * bp.m_Y + ac.m_Z * bp.m_Z;
    if (d3 >= 0.0f && d4 <= d3) return sqrtf(bp.m_X * bp.m_X + bp.m_Y * bp.m_Y + bp.m_Z * bp.m_Z);
    const float vc = d1 * d4 - d3 * d2;
    if (vc <= 0.0f && d1 >= 0.0f && d3 <= 0.0f)
    {
        const float v = d1 / (d1 - d3);
        const Vector3 q(a.m_X + ab.m_X * v, a.m_Y + ab.m_Y * v, a.m_Z + ab.m_Z * v);
        const Vector3 pq(p.m_X - q.m_X, p.m_Y - q.m_Y, p.m_Z - q.m_Z);
        return sqrtf(pq.m_X * pq.m_X + pq.m_Y * pq.m_Y + pq.m_Z * pq.m_Z);
    }
    const Vector3 cp(p.m_X - c.m_X, p.m_Y - c.m_Y, p.m_Z - c.m_Z);
    const float d5 = ab.m_X * cp.m_X + ab.m_Y * cp.m_Y + ab.m_Z * cp.m_Z;
    const float d6 = ac.m_X * cp.m_X + ac.m_Y * cp.m_Y + ac.m_Z * cp.m_Z;
    if (d6 >= 0.0f && d5 <= d6) return sqrtf(cp.m_X * cp.m_X + cp.m_Y * cp.m_Y + cp.m_Z * cp.m_Z);
    const float vb = d5 * d2 - d1 * d6;
    if (vb <= 0.0f && d2 >= 0.0f && d6 <= 0.0f)
    {
        const float w = d2 / (d2 - d6);
        const Vector3 q(a.m_X + ac.m_X * w, a.m_Y + ac.m_Y * w, a.m_Z + ac.m_Z * w);
        const Vector3 pq(p.m_X - q.m_X, p.m_Y - q.m_Y, p.m_Z - q.m_Z);
        return sqrtf(pq.m_X * pq.m_X + pq.m_Y * pq.m_Y + pq.m_Z * pq.m_Z);
    }
    const float va = d3 * d6 - d5 * d4;
    if (va <= 0.0f && (d4 - d3) >= 0.0f && (d5 - d6) >= 0.0f)
    {
        const float w = (d4 - d3) / ((d4 - d3) + (d5 - d6));
        const Vector3 q(b.m_X + (c.m_X - b.m_X) * w, b.m_Y + (c.m_Y - b.m_Y) * w, b.m_Z + (c.m_Z - b.m_Z) * w);
        const Vector3 pq(p.m_X - q.m_X, p.m_Y - q.m_Y, p.m_Z - q.m_Z);
        return sqrtf(pq.m_X * pq.m_X + pq.m_Y * pq.m_Y + pq.m_Z * pq.m_Z);
    }
    const float denom = 1.0f / (va + vb + vc);
    const float v = vb * denom, w = vc * denom;
    const Vector3 q(a.m_X + ab.m_X * v + ac.m_X * w, a.m_Y + ab.m_Y * v + ac.m_Y * w,
                    a.m_Z + ab.m_Z * v + ac.m_Z * w);
    const Vector3 pq(p.m_X - q.m_X, p.m_Y - q.m_Y, p.m_Z - q.m_Z);
    return sqrtf(pq.m_X * pq.m_X + pq.m_Y * pq.m_Y + pq.m_Z * pq.m_Z);
}

static float CtfSolidClearance(const Vector3& origin, const Vector4& rot, const CtfFlagState& f)
{
    if (g_uniqueModelsForAnim == nullptr || g_placedForScripts == nullptr) return f.boundRadius;
    const Vector3 c = QuatRotateVector(rot, f.boundCenter);
    const Vector3 world(origin.m_X + c.m_X, origin.m_Y + c.m_Y, origin.m_Z + c.m_Z);
    float best = 1.0e9f;
    for (size_t i = 0; i < g_placedForScripts->size(); ++i)
    {
        if (i == f.placedIdx) continue;
        const PlacedInstance& p = (*g_placedForScripts)[i];
        if (p.modelIndex >= g_uniqueModelsForAnim->size()) continue;
        const ModelData& md = (*g_uniqueModelsForAnim)[p.modelIndex];
        if (md.solidTris.empty()) continue;
        const Vector3 rc = QuatRotateVector(p.rotation, md.boundCenter);
        const float dx = p.position.m_X + rc.m_X - world.m_X, dz = p.position.m_Z + rc.m_Z - world.m_Z;
        const float reach = md.boundRadius + f.boundRadius + 2.0f;
        if (dx * dx + dz * dz > reach * reach) continue;
        const Vector4 invRot(-p.rotation.m_X, -p.rotation.m_Y, -p.rotation.m_Z, p.rotation.m_W);
        const Vector3 lp = QuatRotateVector(invRot, Vector3(world.m_X - p.position.m_X, world.m_Y - p.position.m_Y,
                                                            world.m_Z - p.position.m_Z));
        for (const CollisionFloorTri& tri : md.solidTris)
        {
            const float d = CtfPointTriDistance(lp, tri.localA, tri.localB, tri.localC);
            if (d < best) best = d;
        }
    }
    return best;
}

static bool CtfFlagRestOnFloor(const CtfFlagState& f, const Vector3& at, float& outOriginY)
{
    if (g_ctfDbg && g_uniqueModelsForAnim != nullptr && g_placedForScripts != nullptr)
    {
        for (size_t pi = 0; pi < g_placedForScripts->size(); ++pi)
        {
            const PlacedInstance& p = (*g_placedForScripts)[pi];
            if (p.modelIndex >= g_uniqueModelsForAnim->size()) continue;
            const ModelData& md = (*g_uniqueModelsForAnim)[p.modelIndex];
            if (md.solidTris.empty()) continue;
            const Vector3 rc = QuatRotateVector(p.rotation, md.boundCenter);
            const float dx = p.position.m_X + rc.m_X - at.m_X, dz = p.position.m_Z + rc.m_Z - at.m_Z;
            const float reach = md.boundRadius + 2.0f;
            if (dx * dx + dz * dz > reach * reach) continue;
            float fy = 0.0f, sy = 0.0f;
            const bool fHit = GetModelFloorHeightAt(md, p, at.m_X, at.m_Y, at.m_Z, fy,
                                                    at.m_Y + 1.78f, at.m_Y - 8.0f);
            const bool sHit = CtfSolidSurfaceAt(md, p, at.m_X, at.m_Z, at.m_Y + 1.78f, at.m_Y - 8.0f, sy);
            if (sHit && g_ctfDbg)
            {
                const Vector4 invRot(-p.rotation.m_X, -p.rotation.m_Y, -p.rotation.m_Z, p.rotation.m_W);
                const Vector3 lp = QuatRotateVector(invRot, Vector3(at.m_X - p.position.m_X, 0.0f, at.m_Z - p.position.m_Z));
                int shown = 0;
                for (const CollisionFloorTri& tri : md.solidTris)
                {
                    const float v0x = tri.localC.m_X - tri.localA.m_X, v0z = tri.localC.m_Z - tri.localA.m_Z;
                    const float v1x = tri.localB.m_X - tri.localA.m_X, v1z = tri.localB.m_Z - tri.localA.m_Z;
                    const float v2x = lp.m_X - tri.localA.m_X, v2z = lp.m_Z - tri.localA.m_Z;
                    const float dot00 = v0x * v0x + v0z * v0z, dot01 = v0x * v1x + v0z * v1z, dot02 = v0x * v2x + v0z * v2z;
                    const float dot11 = v1x * v1x + v1z * v1z, dot12 = v1x * v2x + v1z * v2z;
                    const float denom = dot00 * dot11 - dot01 * dot01;
                    if (fabsf(denom) < 0.00001f) continue;
                    const float invDenom = 1.0f / denom;
                    const float u = (dot11 * dot02 - dot01 * dot12) * invDenom;
                    const float v = (dot00 * dot12 - dot01 * dot02) * invDenom;
                    if (u < -0.001f || v < -0.001f || (u + v) > 1.001f) continue;
                    const float ly = tri.localA.m_Y + u * (tri.localC.m_Y - tri.localA.m_Y) + v * (tri.localB.m_Y - tri.localA.m_Y);
                    const float e1x = tri.localB.m_X - tri.localA.m_X, e1y = tri.localB.m_Y - tri.localA.m_Y, e1z = tri.localB.m_Z - tri.localA.m_Z;
                    const float e2x = tri.localC.m_X - tri.localA.m_X, e2y = tri.localC.m_Y - tri.localA.m_Y, e2z = tri.localC.m_Z - tri.localA.m_Z;
                    const float nx = e1y * e2z - e1z * e2y, ny = e1z * e2x - e1x * e2z, nz = e1x * e2y - e1y * e2x;
                    const float nl = sqrtf(nx * nx + ny * ny + nz * nz);
                    checkpointf("FLAGDROP COLUMN \"%s\":   \"%s\" surface y %.2f (world %.2f) ny %.3f |ny| %.3f",
                                f.name.c_str(), md.debugName.c_str(), ly, p.position.m_Y + ly,
                                nl > 1e-6f ? ny / nl : 0.0f, nl > 1e-6f ? fabsf(ny) / nl : 0.0f);
                    if (++shown >= 8) break;
                }
            }            checkpointf("FLAGDROP SCAN \"%s\": model \"%s\" (placed y %.2f, %u floor / %u solid tri) floor %s, solid %s",
                        f.name.c_str(), md.debugName.c_str(), p.position.m_Y,
                        (unsigned)md.floorTris.size(), (unsigned)md.solidTris.size(),
                        fHit ? "hit" : "none", sHit ? "hit" : "none");
            char fb[96] = "", sb[96] = "";
            if (fHit) snprintf(fb, sizeof(fb), "%.2f", fy);
            if (sHit) snprintf(sb, sizeof(sb), "%.2f", sy);
            checkpointf("FLAGDROP SCAN \"%s\":   \"%s\": floor Y %s, solid Y %s (query at y %.2f)",
                        f.name.c_str(), md.debugName.c_str(), fHit ? fb : "-", sHit ? sb : "-", at.m_Y);
            {
                const Vector4 invRot(-p.rotation.m_X, -p.rotation.m_Y, -p.rotation.m_Z, p.rotation.m_W);
                const Vector3 lp = QuatRotateVector(invRot, Vector3(at.m_X - p.position.m_X, 0.0f, at.m_Z - p.position.m_Z));
                const int32_t cx = (int32_t)floorf(lp.m_X / SEGMENT_GRID_CELL), cz = (int32_t)floorf(lp.m_Z / SEGMENT_GRID_CELL);
                auto git = md.floorGrid.find(PackGridCell(cx, cz));
                int cover = 0;
                for (const CollisionFloorTri& tri : md.floorTris)
                {
                    const float v0x = tri.localC.m_X - tri.localA.m_X, v0z = tri.localC.m_Z - tri.localA.m_Z;
                    const float v1x = tri.localB.m_X - tri.localA.m_X, v1z = tri.localB.m_Z - tri.localA.m_Z;
                    const float v2x = lp.m_X - tri.localA.m_X, v2z = lp.m_Z - tri.localA.m_Z;
                    const float dot00 = v0x * v0x + v0z * v0z, dot01 = v0x * v1x + v0z * v1z, dot02 = v0x * v2x + v0z * v2z;
                    const float dot11 = v1x * v1x + v1z * v1z, dot12 = v1x * v2x + v1z * v2z;
                    const float denom = dot00 * dot11 - dot01 * dot01;
                    if (fabsf(denom) < 0.00001f) continue;
                    const float invDenom = 1.0f / denom;
                    const float u = (dot11 * dot02 - dot01 * dot12) * invDenom;
                    const float v = (dot00 * dot12 - dot01 * dot02) * invDenom;
                    if (u < -0.001f || v < -0.001f || (u + v) > 1.001f) continue;
                    ++cover;
                }
                checkpointf("FLAGDROP SCAN \"%s\":   \"%s\": floor cell (%d,%d) %s (%u tri), grid cells %u, floorTris %u, covering floor tris %d",
                            f.name.c_str(), md.debugName.c_str(), (int)cx, (int)cz,
                            git == md.floorGrid.end() ? "MISSING" : "present",
                            git == md.floorGrid.end() ? 0u : (unsigned)git->second.size(),
                            (unsigned)md.floorGrid.size(), (unsigned)md.floorTris.size(), cover);
            }
        }
    }
    if (g_ctfTerrain == nullptr || g_uniqueModelsForAnim == nullptr || g_placedForScripts == nullptr) return false;
    const bool solidOld = CtfSolidRestOld();
    const float FALL_DOWN = 8.0f;
    const float sphereTop = at.m_Y + f.boundRadius - f.boundCenter.m_Y;
    uint32_t hint = 0;
    float probe = at.m_Y;
    for (int i = 0; i < 4; ++i, probe -= 6.0f)
    {
        const float top = sphereTop - (at.m_Y - probe);
        float gy = 0.0f; Vector3 gn(0.0f, 1.0f, 0.0f);
        bool found = GetCombinedGroundHeightAt(*g_ctfTerrain, *g_uniqueModelsForAnim, *g_placedForScripts,
                                               at.m_X, top - 1.78f, at.m_Z, hint, gy, gn, f.placedIdx,
                                               false, false, nullptr);
        const char* kind = found ? "floor" : "-";
        float sy = 0.0f;
        if (!solidOld && CtfSolidSurfaceInColumn(at.m_X, at.m_Z, top, top - 1.78f - FALL_DOWN, f.placedIdx, sy)
            && (!found || sy > gy))
        {
            gy = sy; found = true; kind = "solid";
        }
        if (!found) continue;
        outOriginY = gy + f.boundRadius - f.boundCenter.m_Y;
        if (g_ctfDbg) checkpointf("FLAGDROP probe \"%s\": %s %.2f under (%.1f,%.1f) at probe y %.2f -> origin y %.2f",
                                  f.name.c_str(), kind, gy, at.m_X, at.m_Z, probe, outOriginY);
        return true;
    }
    if (g_ctfDbg) checkpointf("FLAGDROP probe \"%s\": no floor under (%.1f,%.1f) from y %.2f down 24 m (terrain %s)",
                              f.name.c_str(), at.m_X, at.m_Z, at.m_Y, g_ctfTerrain == nullptr ? "NULL" : "bound");
    return false;
}

static bool CtfFlagDropOld()
{
    static int s_old = -1;
    if (s_old < 0)
    {
        char b[512] = {};
        if (FILE* fp = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, fp); b[n] = 0; fclose(fp); }
        s_old = strstr(b, "flagdropold") ? 1 : 0;
    }
    return s_old == 1;
}

static bool CtfScriptRestOld()
{
    static int s_old = -1;
    if (s_old < 0)
    {
        char b[512] = {};
        if (FILE* fp = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, fp); b[n] = 0; fclose(fp); }
        s_old = strstr(b, "scriptrestold") ? 1 : 0;
    }
    return s_old == 1;
}

static bool CtfFlagInLandingZone(const Vector3& p)
{
    for (const LandingRegionInfo& lr : g_landingRegions)
        if (RegionIntersectionFactor(lr, p, 0.01f) > 0.0f) return true;
    return false;
}

static void CtfLogClearance(CtfFlagState& f, const Vector3& pos, const Vector4& rot);

static void CtfPlaceFlag(CtfFlagState& f, const Vector3& posIn, const Vector4& rot, size_t model)
{
    if (f.placedIdx == SIZE_MAX || g_placedForScripts == nullptr) return;
    std::vector<PlacedInstance>& pl = const_cast<std::vector<PlacedInstance>&>(*g_placedForScripts);
    if (f.placedIdx >= pl.size()) return;
    Vector3 pos = posIn;
    static int s_fsOld = -1;
    if (s_fsOld < 0)
    {
        char ab[512] = {};
        if (FILE* af = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t an = fread(ab, 1, sizeof(ab) - 1, af); ab[an] = 0; fclose(af); }
        s_fsOld = strstr(ab, "flagsinkold") ? 1 : 0;
    }
    const bool fdOld = CtfFlagDropOld() || (f.scriptPlaced && !CtfScriptRestOld());
    const bool freeDropped = (f.carrier == nullptr && model == f.droppedModel && f.boundRadius > 0.0f);
    const bool floatsInSpace = CtfIsSpaceMap() && !CtfFlagInLandingZone(pos);
    if (freeDropped)
    {
        float restY = 0.0f;
        if (!floatsInSpace && !fdOld && CtfFlagRestOnFloor(f, pos, restY))
        {
            pos.m_Y = restY;
            if (f.groundSettled != 1)
                checkpointf("FLAGDROP flag \"%s\": rests at y %.2f (authored %.2f), pickup sphere centre y %.2f (radius %.2f, floor %.2f)",
                            f.name.c_str(), restY, f.startPos.m_Y, restY + f.boundCenter.m_Y, f.boundRadius,
                            restY - f.boundRadius + f.boundCenter.m_Y);
            f.groundSettled = 1;
            if (g_ctfDbg) checkpointf("FLAGDROP \"%s\": given y %.2f -> resting origin y %.2f (floor %.2f, sphere bottom on it)",
                                      f.name.c_str(), posIn.m_Y, restY, restY - f.boundRadius + f.boundCenter.m_Y);
        }
        else
        {
            f.groundSettled = (fdOld || g_ctfTerrain != nullptr) ? 2 : 0;
            if (!s_fsOld) pos.m_Y += f.boundRadius - f.boundCenter.m_Y;
        }
        f.freePos = pos;
    }
    pl[f.placedIdx].position = pos;
    pl[f.placedIdx].rotation = rot;
    if (model != MODEL_LOAD_FAILED) pl[f.placedIdx].modelIndex = model;
    if (freeDropped && f.groundSettled != 0) CtfLogClearance(f, pos, rot);
}

static void CtfLogClearance(CtfFlagState& f, const Vector3& pos, const Vector4& rot)
{
    if (f.geomLogged) return;
    f.geomLogged = true;
    const float d = CtfSolidClearance(pos, rot, f);
    const float centreY = pos.m_Y + f.boundCenter.m_Y;
    float firstY = 0.0f, sy = 0.0f;
    bool haveFirst = false;
    if (g_ctfTerrain != nullptr && g_uniqueModelsForAnim != nullptr && g_placedForScripts != nullptr)
    {
        const float top = f.startPos.m_Y + f.boundRadius - f.boundCenter.m_Y;
        uint32_t hint = 0; Vector3 gn(0.0f, 1.0f, 0.0f);
        if (GetCombinedGroundHeightAt(*g_ctfTerrain, *g_uniqueModelsForAnim, *g_placedForScripts,
                                      f.startPos.m_X, top - 1.78f, f.startPos.m_Z, hint, firstY, gn,
                                      f.placedIdx, false, false, nullptr))
        { if (firstY > top) firstY = top; haveFirst = true; }
        if (CtfSolidSurfaceInColumn(f.startPos.m_X, f.startPos.m_Z, top, top - 1.78f - 8.0f, f.placedIdx, sy)
            && (!haveFirst || sy > firstY))
        { firstY = sy; haveFirst = true; }
    }
    const float bottom = centreY - f.boundRadius;
    const bool buried = haveFirst && bottom < firstY - 0.05f;
    checkpointf("FLAGDROP geom \"%s\": authored y %.2f, first surface under it %s, rests centre y %.2f / bottom %.2f, clearance %.2f m (radius %.2f) -> %s",
                f.name.c_str(), f.startPos.m_Y, haveFirst ? "known" : "NONE", centreY, bottom, d, f.boundRadius,
                buried ? "BELOW ITS FIRST SURFACE" : "clear");
    if (buried) checkpointf("FLAGDROP geom \"%s\":   bottom %.2f is %.2f m under the first surface %.2f (inside geometry)",
                            f.name.c_str(), bottom, firstY - bottom, firstY);
    if (g_ctfTerrain != nullptr && g_uniqueModelsForAnim != nullptr && g_placedForScripts != nullptr)
    {
        const float reach = f.boundRadius + 0.4f;
        float bestD = 1.0e9f, bestF = 0.0f, bestH = 0.0f;
        for (int k = 0; k < 8; ++k)
        {
            static const float cs[8][2] = {{1,0},{0,1},{-1,0},{0,-1},{0.71f,0.71f},{0.71f,-0.71f},{-0.71f,0.71f},{-0.71f,-0.71f}};
            for (int ri = 0; ri < 9; ++ri)
            {
                const float rr = 0.5f + 0.4f * (float)ri;
                uint32_t hint2 = 0; Vector3 gn2(0.0f, 1.0f, 0.0f); float gy2 = 0.0f;
                if (!GetCombinedGroundHeightAt(*g_ctfTerrain, *g_uniqueModelsForAnim, *g_placedForScripts,
                                               pos.m_X + cs[k][0] * rr, centreY + 1.0f, pos.m_Z + cs[k][1] * rr,
                                               hint2, gy2, gn2, f.placedIdx, false, false, nullptr)) continue;
                if (fabsf(gy2 - centreY) > 2.5f) continue;
                const float cy2 = fmaxf(gy2 + 0.4f, fminf(gy2 + 1.4f, centreY));
                const float dy2 = centreY - cy2;
                const float d2 = sqrtf(rr * rr + dy2 * dy2);
                if (d2 < bestD) { bestD = d2; bestF = gy2; bestH = rr; }
            }
        }
        if (bestD < 1.0e8f)
            checkpointf("FLAGDROP reach \"%s\": nearest standing floor %.2f m away (floor y %.2f, pickup distance %.2f of reach %.2f) -> %s",
                        f.name.c_str(), bestH, bestF, bestD, reach, bestD <= reach ? "reachable" : "OUT OF REACH");
        else
            checkpointf("FLAGDROP reach \"%s\": no standing floor within 3.7 m of the item -> OUT OF REACH", f.name.c_str());
    }
}

static void CtfSettleGround(CtfFlagState& f)
{
    if (CtfFlagDropOld()) { f.groundSettled = 2; return; }
    if (f.scriptPlaced && !CtfScriptRestOld()) { f.groundSettled = 2; return; }
    if (f.placedIdx == SIZE_MAX || g_placedForScripts == nullptr) return;
    std::vector<PlacedInstance>& pl = const_cast<std::vector<PlacedInstance>&>(*g_placedForScripts);
    if (f.placedIdx >= pl.size()) return;
    if (CtfIsSpaceMap() && !CtfFlagInLandingZone(f.freePos)) { f.groundSettled = 2; return; }
    float restY = 0.0f;
    if (!CtfFlagRestOnFloor(f, f.freePos, restY)) { f.groundSettled = 2; return; }
    f.freePos.m_Y = restY;
    f.groundSettled = 1;
    pl[f.placedIdx].position.m_Y = restY;
    checkpointf("FLAGDROP flag \"%s\": rests at y %.2f (authored %.2f), pickup sphere centre y %.2f (radius %.2f, floor %.2f)",
                f.name.c_str(), restY, f.startPos.m_Y, restY + f.boundCenter.m_Y, f.boundRadius,
                restY - f.boundRadius + f.boundCenter.m_Y);
    CtfLogClearance(f, Vector3(f.freePos.m_X, restY, f.freePos.m_Z), f.startRot);
}

static void CtfFireFlagEvent(std::vector<int>& refs, const char* fnName, int argc, void* a1, void* a2)
{
    if (g_missionLuaState == nullptr || refs.empty()) return;
    lua_State* L = g_missionLuaState;
    for (int ref : refs)
    {
        lua_rawgeti(L, LUA_REGISTRYINDEX, ref);
        if (!lua_isfunction(L, -1)) { lua_pop(L, 1); continue; }
        for (int i = 0; i < argc; ++i)
        {
            if (i == 0) lua_pushlightuserdata(L, a1);
            else PushCharacter(L, a2);
        }
        if (lua_pcall(L, argc, 0, 0) != 0)
        {
            const char* err = lua_isstring(L, -1) ? lua_tostring(L, -1) : "(no error message)";
            checkpointf("CTF %s callback error: %s", fnName, err);
            lua_pop(L, 1);
        }
    }
}

void CtfKillFlagObject(CtfFlagState& f)
{
    if (f.hasHome || g_ctfOld) { CtfResetFlag(f, "KillObject from the CTF objective"); return; }
    f.carrier = nullptr; f.lastCarrier = nullptr; f.lifeTimer = FLT_MAX; f.carriedTimer = FLT_MAX;
    f.team = -1; f.freePos = Vector3(0.0f, -100000.0f, 0.0f);
    if (g_placedForScripts != nullptr && f.placedIdx < g_placedForScripts->size())
    {
        std::vector<PlacedInstance>& pl = const_cast<std::vector<PlacedInstance>&>(*g_placedForScripts);
        pl[f.placedIdx].modelIndex = MODEL_LOAD_FAILED;
        pl[f.placedIdx].position = f.freePos;
    }
    checkpointf("CTF flag \"%s\" KILLED (no home region - FlagItem::Kill)", f.name.c_str());
}
void CtfResetFlag(CtfFlagState& f, const char* why)
{
    f.carrier = nullptr; f.lastCarrier = nullptr;
    f.moved = false; f.lifeTimer = FLT_MAX; f.carriedTimer = FLT_MAX;
    f.freePos = f.startPos;
    CtfPlaceFlag(f, f.startPos, f.startRot, f.droppedModel);
    if (!g_ctfFlags.empty() && &f >= g_ctfFlags.data() && &f < g_ctfFlags.data() + g_ctfFlags.size())
    {
        g_ctfLastResetFlag = (int)(&f - g_ctfFlags.data());
        g_ctfLastResetClock = g_ctfClock;
        g_ctfLastResetWhy = why ? why : "";
    }
    if (g_missionLuaState != nullptr) CtfFireFlagEvent(g_onFlagResetRefs, "OnFlagReset", 1, (void*)(uintptr_t)(CtfFlagScriptIndex(f)), nullptr);
    checkpointf("CTF flag \"%s\" RESET to its stand (%.1f,%.1f,%.1f) - rests at y %.1f (authored %.1f), %s", f.name.c_str(),
                f.startPos.m_X, f.startPos.m_Y, f.startPos.m_Z, f.freePos.m_Y, f.startPos.m_Y, why);
}

static void CtfDropFlag(CtfFlagState& f, const Vector3& carrierPos, const char* why)
{
    void* who = f.carrier;
    const Vector3 dropPos(carrierPos.m_X, carrierPos.m_Y + 1.0f, carrierPos.m_Z);
    f.lastCarrier = who; f.carrier = nullptr; f.moved = true;
    f.lifeTimer = f.hasHome ? f.lifeSpan : 60.0f;
    f.carriedTimer = FLT_MAX;
    f.freePos = dropPos;
    CtfPlaceFlag(f, dropPos, f.startRot, f.droppedModel);
    CtfFireFlagEvent(g_onFlagDropRefs, "OnFlagDrop", 2, (void*)(uintptr_t)(CtfFlagScriptIndex(f)), who);
    checkpointf("CTF flag \"%s\" DROPPED at (%.1f,%.1f,%.1f) by his carrier (%s), returns in %.1f s, rests at y %.1f",
                f.name.c_str(), dropPos.m_X, dropPos.m_Y, dropPos.m_Z, why, f.lifeTimer + 1.0f, f.freePos.m_Y);
}

static bool CtfSomeoneCarries(void* h, const CtfFlagState* except)
{
    for (const CtfFlagState& o : g_ctfFlags) if (&o != except && o.carrier == h) return true;
    return false;
}

static bool CtfPickUp(CtfFlagState& f, void* who, const Vector3& pos, int team, bool inVehicle)
{
    if (g_ctfGameplayType == CTF_GP_NONE && !g_ctfOld) {   }
    if (!f.allowAiPickup && who != g_playerSoldierForScripts) return false;
    if (CtfSomeoneCarries(who, &f)) return false;
    if (CtfRemoteSeat(who)) return false;
    if (inVehicle && (!CtfIsSpaceMap() || CtfSpacePickOld())) return false;
    f.carrier = who; f.moved = true; f.lifeTimer = FLT_MAX;
    CtfPlaceFlag(f, pos, f.startRot, f.carriedModel);
    if (g_ctfGameplayType == CTF_GP_1FLAG) f.carriedTimer = 180.0f;
    if (!f.allowTeamPickup) {   }
    CtfFireFlagEvent(g_onFlagPickUpRefs, "OnFlagPickUp", 2, (void*)(uintptr_t)(CtfFlagScriptIndex(f)), who);
    checkpointf("CTF flag \"%s\" (team %d) PICKED UP by team %d at (%.1f,%.1f,%.1f)", f.name.c_str(), f.team, team,
                pos.m_X, pos.m_Y, pos.m_Z);
    return true;
}

Vector3 CtfFlagSphereCentre(const CtfFlagState& f)
{
    const Vector3 c = QuatRotateVector(f.startRot, f.boundCenter);
    return Vector3(f.freePos.m_X + c.m_X, f.freePos.m_Y + c.m_Y, f.freePos.m_Z + c.m_Z);
}

static bool CtfTryTouch(CtfFlagState& f, void* who, const Vector3& pos, int team, bool inVehicle)
{
    if (f.carrier != nullptr) return false;
    const int diff = (team ^ f.team) & 0xf;
    if (diff == 0 && !(f.allowTeamPickup && f.moved)) return false;
    const float reach = f.boundRadius + PLAYER_COLLISION_RADIUS;
    const Vector3 c = CtfFlagSphereCentre(f);
    static int s_old = -1;
    if (s_old < 0) { s_old = 0; char b[512] = {}; if (FILE* fp = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, fp); b[n] = 0; fclose(fp); if (strstr(b, "ctftouchold")) s_old = 1; } }
    float cy = pos.m_Y;
    if (s_old == 0) cy = fmaxf(pos.m_Y + PLAYER_COLLISION_RADIUS, fminf(pos.m_Y + 1.8f - PLAYER_COLLISION_RADIUS, c.m_Y));
    static int s_2d = -1;
    if (s_2d < 0) { s_2d = 0; char b[512] = {}; if (FILE* fp = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, fp); b[n] = 0; fclose(fp); if (strstr(b, "flag2d")) s_2d = 1; } }
    const float dx = pos.m_X - c.m_X, dz = pos.m_Z - c.m_Z, dy = cy - c.m_Y;
    if (s_2d == 1) { if (dx * dx + dz * dz > reach * reach) return false; }
    else if (dx * dx + dz * dz + dy * dy > reach * reach) return false;
    return CtfPickUp(f, who, pos, team, inVehicle);
}

static bool CtfTryVehicleTouch(CtfFlagState& f, const VehicleState& v, const Vector3& flagC,
                               const std::vector<PlacedInstance>& placed,
                               const std::vector<ModelData>& models)
{
    if (f.carrier != nullptr || !v.alive || v.isTurret || v.pilot == -1) return false;
    if (v.placedIndex >= placed.size()) return false;
    const int diff = (v.team ^ f.team) & 0xf;
    if (diff == 0 && !(f.allowTeamPickup && f.moved)) return false;
    Vector3 c; float r = 0.0f;
    VehicleExitSphere(v, placed, models, c, r);
    if (r <= 0.0f) return false;
    const float dx = c.m_X - flagC.m_X, dy = c.m_Y - flagC.m_Y, dz = c.m_Z - flagC.m_Z;
    const float reach = f.boundRadius + r;
    if (dx * dx + dy * dy + dz * dz > reach * reach) return false;
    void* who = (v.pilot == -2) ? g_playerSoldierForScripts : AIUnitHandle((size_t)v.pilot);
    return CtfPickUp(f, who, c, v.team, true);
}

static bool CtfFlagFlyLeg(VehicleState& fv, PlacedInstance& hp, const Vector3& target, float speed, int attempt)
{
    static const float kAz[8] = { 0.0f, 45.0f, 90.0f, 135.0f, 180.0f, 225.0f, 270.0f, 315.0f };
    static const float kEl[3] = { 0.0f, 20.0f, -20.0f };
    const float kLeg = 160.0f;
    if (g_uniqueModelsForAnim == nullptr || g_placedForScripts == nullptr) return false;
    for (int ei = 0; ei < 3; ++ei)
        for (int a0 = 0; a0 < 8; ++a0)
        {
            const int ai = (a0 + (attempt % 8) * 3) % 8;
            const float az = kAz[ai] * 0.01745329f, el = kEl[ei] * 0.01745329f;
            const Vector3 dir(cosf(el) * cosf(az), sinf(el), cosf(el) * sinf(az));
            const Vector3 a(target.m_X + dir.m_X * kLeg, target.m_Y + dir.m_Y * kLeg, target.m_Z + dir.m_Z * kLeg);
            float hd = 0.0f; Vector3 hpnt;
            if (FireRayHitTest(a, Vector3(-dir.m_X, -dir.m_Y, -dir.m_Z), kLeg, *g_uniqueModelsForAnim, *g_placedForScripts,
                               hd, hpnt, fv.placedIndex, true, nullptr, false, false, false, true))
                continue;
            hp.position = a;
            fv.flyF = Vector3(-dir.m_X, -dir.m_Y, -dir.m_Z);
            fv.flyU = Vector3(0, 1, 0);
            { Vector3 r = Vec3Cross(fv.flyU, fv.flyF); const float rl = sqrtf(r.m_X * r.m_X + r.m_Y * r.m_Y + r.m_Z * r.m_Z);
              if (rl > 1e-3f) fv.flyR = V3Norm(r); }
            hp.rotation = QuatFromRows(fv.flyR, fv.flyU, fv.flyF);
            fv.flyState = 2; fv.flyFrac = 1.0f; fv.flyBasisOk = true; fv.flying = true; fv.landing = false;
            fv.flySpeed = speed; fv.flyCmdSpeed = speed;
            fv.flyVel = Vector3(fv.flyF.m_X * speed, fv.flyF.m_Y * speed, fv.flyF.m_Z * speed);
            return true;
        }
    return false;
}

static void CtfFlagFlyRig(float deltaSec)
{
    static int s_on = -1;
    if (s_on < 0)
    {
        s_on = 0; char b[1024] = {};
        if (FILE* fp = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, fp); b[n] = 0; fclose(fp); }
        if (strstr(b, "flagfly") != nullptr) s_on = 1;
    }
    if (!s_on || g_placedForScripts == nullptr || g_playerSoldierState == nullptr) return;
    if (g_ctfFlags.empty() || g_ctfGameplayType == CTF_GP_NONE || UiIsActive()) return;
    std::vector<PlacedInstance>& pl = const_cast<std::vector<PlacedInstance>&>(*g_placedForScripts);
    static float s_t = 0.0f, s_logT = 0.0f, s_wait = 0.0f, s_speed = 90.0f;
    static float s_legTrip = 0.0f;
    static int s_phase = 0, s_veh = -1, s_cap[2] = { -1, -1 }, s_capCur = 0, s_score0 = -1, s_attempt = 0;
    static Vector3 s_legDir, s_legStart;
    static bool s_needLeg = true, s_picked = false, s_capDone = false;
    s_t += deltaSec;
    if (s_phase == 0)
    {
        if (s_t < 2.0f) return;
        CtfFlagState& f = g_ctfFlags[0];
        const std::string home = LowerStr(f.homeRegion);
        std::vector<int> caps;
        for (size_t i = 0; i < g_scriptRegions.size(); ++i)
        {
            const std::string ln = LowerStr(g_scriptRegions[i].name);
            if (!home.empty() && ln == home) continue;
            if (ln.find("cap") == std::string::npos) continue;
            caps.push_back((int)i);
            if (caps.size() == 2) break;
        }
        if (caps.empty()) { checkpointf("FLAGFLY setup: no capture region in this level - nothing to fly"); s_phase = 9; return; }
        s_cap[0] = caps[0]; s_cap[1] = caps.size() > 1 ? caps[1] : -1;
        s_phase = 1;
        checkpointf("FLAGFLY setup: flag \"%s\" at (%.1f,%.1f,%.1f); capture regions \"%s\" and \"%s\"",
                    f.name.c_str(), f.startPos.m_X, f.startPos.m_Y, f.startPos.m_Z,
                    g_scriptRegions[(size_t)s_cap[0]].name.c_str(), s_cap[1] >= 0 ? g_scriptRegions[(size_t)s_cap[1]].name.c_str() : "-");
    }
    if (s_phase == 9 || s_capDone) return;
    if (s_veh < 0 || (size_t)s_veh >= g_vehicles.size()
        || !g_vehicles[(size_t)s_veh].alive || g_playerVehicle != s_veh || g_playerSoldierState->dying)
    {
        int best = -1; float bd = 1e30f;
        for (size_t vi = 0; vi < g_vehicles.size(); ++vi)
        {
            const VehicleState& v = g_vehicles[vi];
            auto dit = g_vehicleClassDefs.find(v.cls);
            if (!v.alive || dit == g_vehicleClassDefs.end() || !dit->second.IsFlyer()) continue;
            if (v.team != g_playerSoldierState->team || v.placedIndex >= pl.size()) continue;
            const float dd = fabsf(pl[v.placedIndex].position.m_X - g_playerSoldierState->position.m_X)
                           + fabsf(pl[v.placedIndex].position.m_Z - g_playerSoldierState->position.m_Z);
            if (dd < bd) { bd = dd; best = (int)vi; }
        }
        if (best < 0) { checkpointf("FLAGFLY t=%.1f: no team flyer alive to re-seat - waiting", s_t); return; }
        VehicleState& fv = g_vehicles[(size_t)best];
        if (fv.pilot >= 0 && (size_t)fv.pilot < g_aiUnits.size())
        {
            AIUnitState& oau = g_aiUnits[(size_t)fv.pilot];
            oau.vehicle = -1; oau.vehicleThinkSec = 15.0f; oau.vehPath.clear();
            if (oau.placedIndex < pl.size()) pl[oau.placedIndex].inVehicle = false;
        }
        fv.pilot = -2; fv.awake = true; fv.team = g_playerSoldierState->team;
        g_playerVehicle = best; g_playerSeat = 0; s_veh = best;
        auto dit2 = g_vehicleClassDefs.find(fv.cls);
        s_speed = (dit2 != g_vehicleClassDefs.end()) ? fmaxf(60.0f, dit2->second.walkMaxSpeed) : 90.0f;
        g_playerSoldierState->dying = false;
        if (g_playerSoldierState->health <= 0.0f) RestorePlayerHealth(*g_playerSoldierState);
        s_needLeg = true; s_legTrip = 0.0f;
        checkpointf("FLAGFLY t=%.1f: seated in #%d \"%s\" (team %d)", s_t, best, fv.cls.c_str(), fv.team);
    }
    VehicleState& fv = g_vehicles[(size_t)s_veh];
    if (fv.placedIndex >= pl.size()) return;
    PlacedInstance& hp = pl[fv.placedIndex];
    CtfFlagState& f = g_ctfFlags[0];
    if (f.carrier == g_playerSoldierForScripts && !s_picked)
    {
        s_picked = true; s_phase = 2; s_needLeg = true; s_legTrip = 0.0f; s_wait = 0.0f; s_attempt = 0;
        s_score0 = (g_teams.size() > (size_t)g_playerSoldierState->team) ? g_teams[(size_t)g_playerSoldierState->team].score : 0;
        checkpointf("FLAGFLY t=%.1f: PICKED UP \"%s\" in \"%s\": the carrier is the player in the HULL (%.1f,%.1f,%.1f), team score %d",
                    s_t, f.name.c_str(), fv.cls.c_str(), hp.position.m_X, hp.position.m_Y, hp.position.m_Z, s_score0);
    }
    const Vector3 target = (s_phase == 1) ? CtfFlagSphereCentre(f)
        : ((s_capCur == 0 || s_cap[1] < 0) ? g_scriptRegions[(size_t)s_cap[0]].pos : g_scriptRegions[(size_t)s_cap[1]].pos);
    if (s_needLeg)
    {
        if (!CtfFlagFlyLeg(fv, hp, target, s_speed, s_attempt))
        { checkpointf("FLAGFLY t=%.1f: NO clear approach line to %s - the rig stops here", s_t, s_phase == 1 ? "the flag" : "the capture point"); s_phase = 9; return; }
        s_legDir = fv.flyF; s_legStart = hp.position; s_legTrip = 0.0f; s_needLeg = false;
        checkpointf("FLAGFLY t=%.1f: new leg to %s from (%.1f,%.1f,%.1f) (approach %d)", s_t,
                    s_phase == 1 ? "the flag" : (s_capCur == 0 || s_cap[1] < 0 ? g_scriptRegions[(size_t)s_cap[0]].name.c_str()
                                                                            : g_scriptRegions[(size_t)s_cap[1]].name.c_str()),
                    hp.position.m_X, hp.position.m_Y, hp.position.m_Z, s_attempt);
    }
    if (s_legTrip < 160.0f)
    {
        const float step = s_speed * deltaSec;
        s_legTrip = fminf(s_legTrip + step, 160.0f);
        hp.position = Vector3(s_legStart.m_X + s_legDir.m_X * s_legTrip, s_legStart.m_Y + s_legDir.m_Y * s_legTrip,
                              s_legStart.m_Z + s_legDir.m_Z * s_legTrip);
        fv.flying = true; fv.flyState = 2; fv.flySpeed = s_speed; fv.flyCmdSpeed = s_speed;
        fv.flyVel = Vector3(s_legDir.m_X * s_speed, s_legDir.m_Y * s_speed, s_legDir.m_Z * s_speed);
        g_playerSoldierState->position = hp.position;
        s_wait = 0.0f;
    }
    if (s_phase >= 2 && f.carrier == nullptr && s_picked && !s_capDone)
    {
        const int score = (g_teams.size() > (size_t)g_playerSoldierState->team) ? g_teams[(size_t)g_playerSoldierState->team].score : 0;
        if (score > s_score0)
        {
            s_capDone = true;
            checkpointf("FLAGFLY t=%.1f: CAPTURED - team score %d -> %d and the flag is back on its stand", s_t, s_score0, score);
            return;
        }
        checkpointf("FLAGFLY t=%.1f: the flag came back with no score (dropped/reset) - retrying the flag", s_t);
        s_phase = 1; s_picked = false; s_needLeg = true; s_legTrip = 0.0f; s_wait = 0.0f; s_attempt = 0;
    }
    if (s_legTrip >= 160.0f)
    {
        s_wait += deltaSec;
        if (s_phase == 1)
        {
            if (s_wait > 2.0f) { s_wait = 0.0f; s_needLeg = true; ++s_attempt; }
        }
        else if (s_wait > 3.0f)
        {
            if (s_capCur == 0 && s_cap[1] >= 0)
            {
                s_capCur = 1; s_wait = 0.0f; s_needLeg = true; s_attempt = 0;
                checkpointf("FLAGFLY t=%.1f: reached \"%s\" with no capture - flying to \"%s\" next", s_t,
                            g_scriptRegions[(size_t)s_cap[0]].name.c_str(), g_scriptRegions[(size_t)s_cap[1]].name.c_str());
            }
            else if (s_wait > 6.0f)
            {
                checkpointf("FLAGFLY t=%.1f: neither capture point paid with this carrier - stopping (the shipped Lua's own team check)", s_t);
                s_phase = 9;
            }
        }
    }
    s_logT += deltaSec;
    if (s_logT >= 0.5f)
    {
        s_logT = 0.0f;
        const int score = (g_teams.size() > (size_t)g_playerSoldierState->team) ? g_teams[(size_t)g_playerSoldierState->team].score : 0;
        const float dx = target.m_X - hp.position.m_X, dy = target.m_Y - hp.position.m_Y, dz = target.m_Z - hp.position.m_Z;
        checkpointf("FLAGFLY t=%.1f: %s, hull (%.1f,%.1f,%.1f), %.1f m to go, carrier %s, score %d",
                    s_t, s_phase == 1 ? "to the flag" : "to the capture point",
                    hp.position.m_X, hp.position.m_Y, hp.position.m_Z, sqrtf(dx * dx + dy * dy + dz * dz),
                    f.carrier == nullptr ? "none" : (f.carrier == g_playerSoldierForScripts ? "the player" : "an AI"), score);
    }
}

static void CtfResolveAssets()
{
    if (g_uniqueModelsForAnim == nullptr || g_placedForScripts == nullptr) return;
    if (g_ctfGameplayType == CTF_GP_NONE) return;
    std::vector<PlacedInstance>& pl = const_cast<std::vector<PlacedInstance>&>(*g_placedForScripts);
    for (CtfFlagState& f : g_ctfFlags)
    {
        if (f.assetsResolved) continue;
        auto ip = g_instanceProps.find(f.lower);
        if (ip == g_instanceProps.end()) continue;
        auto pick = [&](const char* key) -> std::string {
            auto it = ip->second.find(key);
            return (it == ip->second.end()) ? std::string() : it->second.value;
        };
        std::string dropped = pick("GeometryName"), carried = pick("CarriedGeometryName");
        const std::string home = pick("HomeRegion");
        if (!home.empty()) { f.homeRegion = home; f.hasHome = true; }
        std::string at = pick("AllowTeamPickup"); if (!at.empty()) f.allowTeamPickup = atoi(at.c_str()) != 0;
        std::string ai = pick("AllowAIPickup");   if (!ai.empty()) f.allowAiPickup = atoi(ai.c_str()) != 0;
        auto loadModel = [&](const std::string& name) -> size_t {
            if (name.empty()) return MODEL_LOAD_FAILED;
            std::string n = name;
            if (n.size() > 4 && strcasecmp(n.c_str() + n.size() - 4, ".msh") == 0) n.resize(n.size() - 4);
            return LoadExternalModel(INGAME_LVL_PATH, n.c_str(), *g_uniqueModelsForAnim);
        };
        auto keep = [](size_t& dst, size_t m) { if (m != MODEL_LOAD_FAILED) dst = m; };
        if (!dropped.empty()) keep(f.droppedModel, loadModel(dropped));
        else if (!f.classGeometry.empty() && f.droppedModel == MODEL_LOAD_FAILED) { dropped = f.classGeometry; f.droppedModel = loadModel(dropped); }
        if (!carried.empty()) keep(f.carriedModel, loadModel(carried));
        if (f.droppedModel != MODEL_LOAD_FAILED && f.droppedModel < g_uniqueModelsForAnim->size())
        {
            f.boundRadius = (*g_uniqueModelsForAnim)[f.droppedModel].boundRadius;
            f.boundCenter = (*g_uniqueModelsForAnim)[f.droppedModel].boundCenter;
            if (f.placedIdx < pl.size()) pl[f.placedIdx].modelIndex = f.droppedModel;
        }
        if (f.droppedModel != MODEL_LOAD_FAILED && f.droppedModel < g_uniqueModelsForAnim->size())
            CtfAddFlagCloth(INGAME_LVL_PATH, (*g_uniqueModelsForAnim)[f.droppedModel].debugName, *g_uniqueModelsForAnim, f.droppedModel, "dropped");
        if (f.carriedModel != MODEL_LOAD_FAILED && f.carriedModel < g_uniqueModelsForAnim->size())
            CtfAddFlagCloth(INGAME_LVL_PATH, (*g_uniqueModelsForAnim)[f.carriedModel].debugName, *g_uniqueModelsForAnim, f.carriedModel, "carried");
        f.assetsResolved = true;
        if (f.carrier == nullptr) CtfPlaceFlag(f, f.lifeTimer < FLT_MAX ? f.freePos : f.startPos, f.startRot, f.droppedModel);
        checkpointf("CTF flag \"%s\": GeometryName \"%s\" -> %s (bound radius %.2f m, centre %.2f/%.2f/%.2f), CarriedGeometryName \"%s\" -> %s, "
                    "HomeRegion \"%s\", AllowTeamPickup %d, AllowAIPickup %d",
                    f.name.c_str(), dropped.c_str(), f.droppedModel == MODEL_LOAD_FAILED ? "MISSING" : "loaded",
                    f.boundRadius, f.boundCenter.m_X, f.boundCenter.m_Y, f.boundCenter.m_Z,
                    carried.c_str(), f.carriedModel == MODEL_LOAD_FAILED ? "MISSING" : "loaded",
                    f.homeRegion.c_str(), (int)f.allowTeamPickup, (int)f.allowAiPickup);
    }
}

static void UpdateCtfFlags(float deltaSec)
{
    CtfDrainCreateQueue();
    if (g_ctfFlags.empty()) return;
    {
        static int s_read = -1;
        if (s_read < 0)
        {
            s_read = 0; char b[256] = {};
            if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); }
            if (strstr(b, "ctfold")) { g_ctfOld = true; s_read = 1; }
            else s_read = 1;
        }
        if (g_ctfOld) return;
    }
    if (g_ctfGameplayType == CTF_GP_NONE) return;
    CtfResolveAssets();
    if (g_placedForScripts == nullptr) return;
    g_ctfClock += deltaSec;
    if (g_playerSoldierState != nullptr) CtfNoteVehicleState(g_playerSoldierForScripts, g_playerVehicle >= 0);
    for (size_t i = 0; i < g_aiUnits.size(); ++i) CtfNoteVehicleState(AIUnitHandle(i), g_aiUnits[i].vehicle >= 0);
    CtfFlagFlyRig(deltaSec);
    for (CtfFlagState& f : g_ctfFlags)
        if (f.placedIdx != SIZE_MAX && !f.collOff)
        {
            f.collOff = true;
            g_rscWorld.SetObjectCollision((int32_t)f.placedIdx, false);
        }

    for (CtfFlagState& f : g_ctfFlags)
    {
        if (f.carrier == nullptr) continue;
        Vector3 cp; int cteam = 0; bool alive = false, inVeh = false;
        if (!CtfCharState(f.carrier, cp, cteam, alive, inVeh) || !alive)
        {
            CtfDropFlag(f, cp, !alive ? "the carrier died" : "the carrier left the world");
            continue;
        }
        float yaw = 0.0f;
        if (f.carrier == g_playerSoldierForScripts && g_playerSoldierState != nullptr) yaw = g_playerSoldierState->bodyYaw;
        else { size_t ai = 0; if (IsAIUnitHandle(f.carrier, ai) && ai < g_aiUnits.size()) yaw = g_aiUnits[ai].lastBodyYaw; }
        const float ox = -(f.carriedOffset.m_X * cosf(yaw) + f.carriedOffset.m_Z * sinf(yaw));
        const float oz = -(-f.carriedOffset.m_X * sinf(yaw) + f.carriedOffset.m_Z * cosf(yaw));
        bool boned = false;
        static int s_fbOld = -1;
        if (s_fbOld < 0) { char ab[512] = {}; if (FILE* af = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t an = fread(ab, 1, sizeof(ab) - 1, af); ab[an] = 0; fclose(af); } s_fbOld = strstr(ab, "flagboneold") ? 1 : 0; }
        if (!s_fbOld && g_uniqueModelsForAnim != nullptr)
        {
            std::string cls;
            if (f.carrier == g_playerSoldierForScripts) cls = g_playerLoadoutClass;
            else { size_t ai = 0; if (IsAIUnitHandle(f.carrier, ai) && ai < g_aiUnits.size() && g_aiUnits[ai].placedIndex < g_placedForScripts->size()) cls = (*g_placedForScripts)[g_aiUnits[ai].placedIndex].unitClass; }
            auto bm = g_classBodyModel.find(cls);
            Vector3 bp; Vector4 br;
            const bool restOnly = SaberTokenRead("restbone");
            bool found = false;
            if (bm != g_classBodyModel.end() && bm->second < g_uniqueModelsForAnim->size())
                found = !restOnly ? CtfLiveBoneWorld((*g_uniqueModelsForAnim)[bm->second], f.attachBone, bp, br)
                                  : CtfRestBoneWorld((*g_uniqueModelsForAnim)[bm->second], f.attachBone, bp, br);
            if (!found && bm != g_classBodyModel.end() && bm->second < g_uniqueModelsForAnim->size())
                found = CtfRestBoneWorld((*g_uniqueModelsForAnim)[bm->second], f.attachBone, bp, br);
            if (found)
            {
                const Vector4 body = ModelQuatFromFacingYaw(yaw);
                const Vector3 o = QuatRotateVector(body, bp);
                CtfPlaceFlag(f, Vector3(cp.m_X + o.m_X, cp.m_Y + o.m_Y, cp.m_Z + o.m_Z), QuatMultiply(body, br), f.carriedModel);
                boned = true;
            }
        }
        if (!boned)
        CtfPlaceFlag(f, Vector3(cp.m_X + ox, cp.m_Y + f.carriedOffset.m_Y, cp.m_Z + oz),
                     ModelQuatFromFacingYaw(yaw), f.carriedModel);
        if (f.carrier == g_playerSoldierForScripts && f.team == 0 && !f.hasHome && ProofShotsOn())
        { static int s_hf = 0; if (++s_hf == 12 && g_shotRequest.empty()) g_shotRequest = "item_carried"; }
        if (g_ctfDbg)
        {
            const Vector3 fwd = GetForward(yaw, 0.0f);
            checkpointf("CTFFLAGMODEL carried \"%s\": offset (%.2f,%.2f) is %.2f m %s the carrier (yaw %.2f)",
                        f.name.c_str(), ox, oz, fabsf(ox * fwd.m_X + oz * fwd.m_Z),
                        (ox * fwd.m_X + oz * fwd.m_Z) < 0.0f ? "behind" : "in FRONT of", yaw);
            static float s_atT = 0.0f;
            static uint32_t s_atN = 0;
            s_atT += deltaSec; ++s_atN;
            if (s_atT >= 1.0f || s_atN <= 3)
            {
                s_atT = 0.0f;
                const Vector3 fwd2 = GetForward(yaw, 0.0f);
                const Vector3 rgt = GetRight(yaw);
                Vector3 itemPos = f.freePos;
                if (f.placedIdx != SIZE_MAX && g_placedForScripts != nullptr && f.placedIdx < g_placedForScripts->size())
                    itemPos = (*g_placedForScripts)[f.placedIdx].position;
                const float dx = itemPos.m_X - cp.m_X, dz = itemPos.m_Z - cp.m_Z;
                const std::string cls = (f.carrier == g_playerSoldierForScripts) ? g_playerLoadoutClass
                    : (([&]() -> std::string { size_t ai = 0; if (IsAIUnitHandle(f.carrier, ai) && ai < g_aiUnits.size()
                        && g_aiUnits[ai].placedIndex < g_placedForScripts->size()) return (*g_placedForScripts)[g_aiUnits[ai].placedIndex].unitClass;
                        return std::string(); })());
                checkpointf("ATTACH item \"%s\" bone \"%s\" path=%s carrier \"%s\" | item (%.2f,%.2f,%.2f) carrier (%.2f,%.2f,%.2f) | dheight %+.2f m back %+.2f m right %+.2f m",
                            f.name.c_str(), f.attachBone.c_str(), boned ? "bone" : "offset", cls.c_str(),
                            itemPos.m_X, itemPos.m_Y, itemPos.m_Z, cp.m_X, cp.m_Y, cp.m_Z,
                            itemPos.m_Y - cp.m_Y,
                            -(dx * fwd2.m_X + dz * fwd2.m_Z), dx * rgt.m_X + dz * rgt.m_Z);
            }
        }
        if (g_ctfGameplayType == CTF_GP_1FLAG && f.carriedTimer < FLT_MAX)
        {
            f.carriedTimer -= deltaSec;
            if (f.carriedTimer <= 0.0f) { f.carriedTimer = FLT_MAX; CtfResetFlag(f, "carried too long (180 s, 1-flag)"); }
        }
    }

    for (CtfFlagState& f : g_ctfFlags)
    {
        if (f.carrier != nullptr) continue;
        if (!f.groundSettled && f.boundRadius > 0.0f) CtfSettleGround(f);
        if (f.lifeTimer < FLT_MAX)
        {
            f.lifeTimer -= deltaSec;
            if (f.lifeTimer <= -1.0f) { CtfResetFlag(f, "its life timer ran out"); continue; }
        }
        if (f.moved && f.lifeTimer > f.lifeSpan - 0.5f) continue;
        for (size_t i = 0; i < g_aiUnits.size() && f.carrier == nullptr; ++i)
        {
            const AIUnitState& u = g_aiUnits[i];
            if (u.life != AI_LIFE_ALIVE) continue;
            void* h = AIUnitHandle(i);
            Vector3 p; int t = 0; bool alive = false, inVeh = false;
            if (!CtfCharState(h, p, t, alive, inVeh) || !alive) continue;
            CtfTryTouch(f, h, p, t, inVeh);
        }
        if (f.carrier == nullptr && g_playerSoldierState != nullptr && g_playerAliveForAI && g_playerVehicle < 0)
            CtfTryTouch(f, g_playerSoldierForScripts, g_playerSoldierState->position, g_playerTeamForScripts, false);
        if (f.carrier == nullptr && CtfIsSpaceMap() && !CtfSpacePickOld() && g_uniqueModelsForAnim != nullptr)
        {
            const Vector3 fc = CtfFlagSphereCentre(f);
            for (size_t vi = 0; vi < g_vehicles.size() && f.carrier == nullptr; ++vi)
            {
                const VehicleState& v = g_vehicles[vi];
                if (!v.alive || v.isTurret || v.pilot == -1 || v.placedIndex >= g_placedForScripts->size()) continue;
                CtfTryVehicleTouch(f, v, fc, *g_placedForScripts, *g_uniqueModelsForAnim);
            }
        }
    }

}

static int Lua_GetFlagCarrier(lua_State* L)
{
    const char* name = lua_isstring(L, 1) ? lua_tostring(L, 1) : nullptr;
    CtfFlagState* f = CtfFlagByName(name);
    if (f == nullptr || f->carrier == nullptr) { lua_pushnil(L); return 1; }
    PushCharacter(L, f->carrier);
    return 1;
}
static int Lua_AddFlagCapturePoints(lua_State* L)
{
    (void)L;
    checkpointf("CTF AddFlagCapturePoints: player-stats page is not modelled (the team point comes from AddTeamPoints)");
    return 0;
}
static int Lua_SetFlagGameplayType(lua_State* L)
{
    const char* t = lua_isstring(L, 1) ? lua_tostring(L, 1) : "";
    std::string s = t ? t : "";
    for (char& c : s) c = (char)tolower((unsigned char)c);
    if (s == "1flag") g_ctfGameplayType = CTF_GP_1FLAG;
    else if (s == "2flag") g_ctfGameplayType = CTF_GP_2FLAG;
    else if (s == "campaign") g_ctfGameplayType = CTF_GP_CAMPAIGN;
    else g_ctfGameplayType = CTF_GP_NONE;
    checkpointf("CTF SetFlagGameplayType(\"%s\") -> %d", s.c_str(), (int)g_ctfGameplayType);
    return 0;
}
static int Lua_CanCharacterInteractWithFlag(lua_State* L)
{
    void* h = ReadCharacter(L, 1);
    lua_pushboolean(L, h != nullptr && CtfCanInteract(h) ? 1 : 0);
    return 1;
}
static int Lua_GetRegionName(lua_State* L)
{
    int idx = -1;
    if (lua_type(L, 1) == LUA_TLIGHTUSERDATA) idx = (int)(uintptr_t)lua_touserdata(L, 1) - 1;
    else if (lua_isstring(L, 1)) idx = CtfRegionIndex(lua_tostring(L, 1));
    if (idx < 0 || (size_t)idx >= g_scriptRegions.size()) { lua_pushnil(L); return 1; }
    lua_pushstring(L, g_scriptRegions[(size_t)idx].name.c_str());
    return 1;
}
static int Lua_OnFlagEventRef(lua_State* L, std::vector<int>& into)
{
    if (!lua_isfunction(L, 1)) return 0;
    lua_pushvalue(L, 1);
    const int ref = luaL_ref(L, LUA_REGISTRYINDEX);
    into.push_back(ref);
    lua_pushnumber(L, (lua_Number)ref);
    return 1;
}
static int Lua_OnFlagPickUp(lua_State* L) { return Lua_OnFlagEventRef(L, g_onFlagPickUpRefs); }
static int Lua_OnFlagDrop(lua_State* L) { return Lua_OnFlagEventRef(L, g_onFlagDropRefs); }
static int Lua_OnFlagReset(lua_State* L) { return Lua_OnFlagEventRef(L, g_onFlagResetRefs); }
static int Lua_ReleaseFlagEventRef(lua_State* L, std::vector<int>& from)
{
    if (!lua_isnumber(L, 1)) return 0;
    const int ref = (int)lua_tonumber(L, 1);
    for (size_t i = 0; i < from.size(); ++i)
        if (from[i] == ref) { luaL_unref(L, LUA_REGISTRYINDEX, ref); from.erase(from.begin() + (long)i); break; }
    return 0;
}
static int Lua_ReleaseFlagPickUp(lua_State* L) { return Lua_ReleaseFlagEventRef(L, g_onFlagPickUpRefs); }
static int Lua_ReleaseFlagDrop(lua_State* L) { return Lua_ReleaseFlagEventRef(L, g_onFlagDropRefs); }
static int Lua_ReleaseFlagReset(lua_State* L) { return Lua_ReleaseFlagEventRef(L, g_onFlagResetRefs); }
static int Lua_CreateEntity(lua_State* L);

static void InstallCtfFlagAPI(lua_State* L)
{
    lua_register(L, "GetFlagCarrier", Lua_GetFlagCarrier);
    lua_register(L, "AddFlagCapturePoints", Lua_AddFlagCapturePoints);
    lua_register(L, "SetFlagGameplayType", Lua_SetFlagGameplayType);
    lua_register(L, "CanCharacterInteractWithFlag", Lua_CanCharacterInteractWithFlag);
    lua_register(L, "GetRegionName", Lua_GetRegionName);
    lua_register(L, "OnFlagPickUp", Lua_OnFlagPickUp);
    lua_register(L, "OnFlagDrop", Lua_OnFlagDrop);
    lua_register(L, "OnFlagReset", Lua_OnFlagReset);
    lua_register(L, "ReleaseFlagPickUp", Lua_ReleaseFlagPickUp);
    lua_register(L, "ReleaseFlagDrop", Lua_ReleaseFlagDrop);
    lua_register(L, "ReleaseFlagReset", Lua_ReleaseFlagReset);
    lua_register(L, "CreateEntity", Lua_CreateEntity);
    g_ctfCreateQueue.clear();
    checkpointf("CTF1: flag API installed (GetFlagCarrier, CanCharacterInteractWithFlag, GetRegionName, "
                "OnFlagPickUp/Drop/Reset; regions are CAMP1's ActiveRegion layer)");
}

static bool CtfFlagClothOld()
{
    static int s = -1;
    if (s < 0)
    {
        s = 0; char b[256] = {};
        if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); }
        if (strstr(b, "flagclothold")) s = 1;
    }
    return s == 1;
}

static bool CtfReadClothChunkBody(FILE* f, long bodyPos, long bodyEnd,
                                  std::vector<Vector3>& pos, std::vector<Vector2>& uv,
                                  std::vector<uint16_t>& idx, std::string& tex, float xf[12])
{
    bool haveData = false, haveXf = false;
    long p = bodyPos;
    while (p + 8 <= bodyEnd)
    {
        uint8_t ch[8];
        if (fseek(f, p, SEEK_SET) != 0 || fread(ch, 1, 8, f) != 8) break;
        uint32_t sz = 0; memcpy(&sz, ch + 4, 4);
        const long cs = p + 8, ce = cs + (long)sz;
        if (memcmp(ch, "XFRM", 4) == 0 && sz >= 48)
        {
            for (int i = 0; i < 12; ++i) if (fread(&xf[i], 4, 1, f) != 1) return false;
            haveXf = true;
        }
        else if (memcmp(ch, "DATA", 4) == 0 && ce > cs)
        {
            fseek(f, cs, SEEK_SET);
            char tb[128] = {}; int ti = 0; int c = 0;
            while (ti < (int)sizeof(tb) - 1 && fread(&c, 1, 1, f) == 1 && c != 0) tb[ti++] = (char)c;
            tb[ti] = 0;
            if (ti == 0) return false;
            tex = tb; for (char& cc : tex) cc = (char)tolower((unsigned char)cc);
            uint32_t n = 0;
            if (fread(&n, 4, 1, f) != 1 || n < 3 || n > 4096) return false;
            pos.resize(n); uv.resize(n);
            for (uint32_t i = 0; i < n; ++i)
            {
                float v[3];
                if (fread(v, 4, 3, f) != 3) return false;
                pos[i] = Vector3(v[0], v[1], v[2]);
            }
            for (uint32_t i = 0; i < n; ++i)
            {
                float v[2];
                if (fread(v, 4, 2, f) != 2) return false;
                uv[i] = Vector2(v[0], v[1]);
            }
            uint32_t nf = 0, hasBones = 0;
            if (fread(&nf, 4, 1, f) != 1 || fread(&hasBones, 4, 1, f) != 1) return false;
            if (hasBones)
                for (uint32_t i = 0; i < nf && i < 4096; ++i)
                { int cc2 = 0; while (fread(&cc2, 1, 1, f) == 1 && cc2 != 0) {} }
            uint32_t nt = 0;
            if (fread(&nt, 4, 1, f) != 1 || nt < 1 || nt > 16384) return false;
            idx.resize((size_t)nt * 3);
            for (uint32_t i = 0; i < nt; ++i)
            {
                uint32_t t[3];
                if (fread(t, 4, 3, f) != 3) return false;
                if (t[0] >= n || t[1] >= n || t[2] >= n) return false;
                idx[(size_t)i * 3 + 0] = (uint16_t)t[0];
                idx[(size_t)i * 3 + 1] = (uint16_t)t[1];
                idx[(size_t)i * 3 + 2] = (uint16_t)t[2];
            }
            haveData = true;
        }
        p = cs + ((sz + 3) & ~3u);
    }
    return haveData && haveXf;
}

static bool CtfReadClothForModel(const std::string& lvlPath, const std::string& modelName,
                                 std::vector<Vector3>& pos, std::vector<Vector2>& uv,
                                 std::vector<uint16_t>& idx, std::string& tex)
{
    FILE* f = fopen(lvlPath.c_str(), "rb");
    if (f == nullptr) { checkpointf("CTFFLAGMODEL: fopen failed for \"%s\"", lvlPath.c_str()); return false; }
    bool ok = false;
    uint8_t root[8];
    if (fread(root, 1, 8, f) == 8)
    {
        uint32_t rootSize = 0; memcpy(&rootSize, root + 4, 4);
        const long rootEnd = 8 + (long)rootSize;
        long p = 8;
        while (p + 8 <= rootEnd && !ok)
        {
            uint8_t ch[8];
            if (fseek(f, p, SEEK_SET) != 0 || fread(ch, 1, 8, f) != 8) break;
            uint32_t sz = 0; memcpy(&sz, ch + 4, 4);
            const long cs = p + 8, ce = cs + (long)sz;
            if (memcmp(ch, "CLTH", 4) == 0 && sz > 48)
            {
                std::string name;
                uint8_t nh[8];
                if (fread(nh, 1, 8, f) == 8 && memcmp(nh, "INFO", 4) == 0)
                {
                    uint32_t ns = 0; memcpy(&ns, nh + 4, 4);
                    char nb[128] = {};
                    if (ns < sizeof(nb) && fread(nb, 1, ns, f) == ns) { nb[ns] = 0; name = nb; }
                }
                if (!name.empty() && strcasecmp(name.c_str(), modelName.c_str()) == 0)
                {
                    float xf[12] = { 1,0,0, 0,1,0, 0,0,1, 0,0,0 };
                    if (CtfReadClothChunkBody(f, cs, ce, pos, uv, idx, tex, xf))
                    {
                        for (Vector3& v : pos)
                            v = Vector3(xf[0] * v.m_X + xf[3] * v.m_Y + xf[6] * v.m_Z + xf[9],
                                        xf[1] * v.m_X + xf[4] * v.m_Y + xf[7] * v.m_Z + xf[10],
                                        xf[2] * v.m_X + xf[5] * v.m_Y + xf[8] * v.m_Z + xf[11]);
                        ok = true;
                    }
                }
            }
            p = cs + ((sz + 3) & ~3u);
        }
    }
    fclose(f);
    return ok;
}

static void CtfAddFlagCloth(const std::string& lvlPath, const std::string& modelName,
                            std::vector<ModelData>& uniqueModels, size_t modelIdx, const char* which)
{
    if (CtfFlagClothOld() || modelIdx >= uniqueModels.size()) return;
    ModelData& md = uniqueModels[modelIdx];
    static std::vector<std::string> s_done;
    const std::string key = lvlPath + "|" + modelName;
    for (const std::string& k : s_done) if (k == key) return;
    std::vector<Vector3> cp; std::vector<Vector2> cuv; std::vector<uint16_t> cidx; std::string tex;
    if (!CtfReadClothForModel(lvlPath, modelName, cp, cuv, cidx, tex)) { checkpointf("CTFFLAGMODEL %s \"%s\": read failed (%s)", which, modelName.c_str(), lvlPath.c_str()); return; }
    if (cp.size() < 3 || cidx.size() < 3 || cp.size() * 2 > 65535) return;
    const SegmentData* donor = nullptr;
    for (const SegmentData& sd : md.segments) if (sd.texName == tex) { donor = &sd; break; }
    if (donor == nullptr)
    {
        checkpointf("CTFFLAGMODEL %s \"%s\": cloth texture \"%s\" is not on the mesh - cloth skipped", which, modelName.c_str(), tex.c_str());
        return;
    }
    const size_t n = cp.size(), nt = cidx.size() / 3;
    std::vector<Vector3> cn(n, Vector3(0.0f, 0.0f, 0.0f));
    for (size_t t = 0; t < nt; ++t)
    {
        const Vector3& p0 = cp[cidx[t * 3 + 0]];
        const Vector3 e1(cp[cidx[t * 3 + 1]].m_X - p0.m_X, cp[cidx[t * 3 + 1]].m_Y - p0.m_Y, cp[cidx[t * 3 + 1]].m_Z - p0.m_Z);
        const Vector3 e2(cp[cidx[t * 3 + 2]].m_X - p0.m_X, cp[cidx[t * 3 + 2]].m_Y - p0.m_Y, cp[cidx[t * 3 + 2]].m_Z - p0.m_Z);
        const Vector3 cr(e1.m_Y * e2.m_Z - e1.m_Z * e2.m_Y, e1.m_Z * e2.m_X - e1.m_X * e2.m_Z, e1.m_X * e2.m_Y - e1.m_Y * e2.m_X);
        for (int k = 0; k < 3; ++k)
        {
            Vector3& a = cn[cidx[t * 3 + k]];
            a = Vector3(a.m_X + cr.m_X, a.m_Y + cr.m_Y, a.m_Z + cr.m_Z);
        }
    }
    for (Vector3& a : cn)
    {
        const float l = sqrtf(a.m_X * a.m_X + a.m_Y * a.m_Y + a.m_Z * a.m_Z);
        a = (l > 1e-6f) ? Vector3(a.m_X / l, a.m_Y / l, a.m_Z / l) : Vector3(0.0f, 0.0f, 1.0f);
    }
    SegmentData sd;
    sd.vCount = (uint32_t)(n * 2); sd.uvCount = sd.vCount; sd.iCount = (uint32_t)(nt * 6);
    sd.glMode = GL_TRIANGLES;
    sd.verts = new Vector3[sd.vCount];
    sd.normals = new Vector3[sd.vCount];
    sd.uvs = new Vector2[sd.vCount];
    sd.indices = new uint16_t[sd.iCount];
    for (size_t i = 0; i < n; ++i)
    {
        sd.verts[i] = cp[i];            sd.normals[i] = cn[i];            sd.uvs[i] = cuv[i];
        sd.verts[i + n] = cp[i];        sd.normals[i + n] = Vector3(-cn[i].m_X, -cn[i].m_Y, -cn[i].m_Z); sd.uvs[i + n] = cuv[i];
    }
    for (size_t t = 0; t < nt; ++t)
    {
        sd.indices[t * 3 + 0] = cidx[t * 3 + 0];
        sd.indices[t * 3 + 1] = cidx[t * 3 + 1];
        sd.indices[t * 3 + 2] = cidx[t * 3 + 2];
        sd.indices[nt * 3 + t * 3 + 0] = (uint16_t)(cidx[t * 3 + 2] + n);
        sd.indices[nt * 3 + t * 3 + 1] = (uint16_t)(cidx[t * 3 + 1] + n);
        sd.indices[nt * 3 + t * 3 + 2] = (uint16_t)(cidx[t * 3 + 0] + n);
    }
    sd.texName = tex;
    sd.tw = donor->tw; sd.th = donor->th; sd.pixels = donor->pixels;
    sd.dxtLevels = donor->dxtLevels; sd.dxtFormat = donor->dxtFormat;
    md.segments.push_back(sd);
    s_done.push_back(key);
    checkpointf("CTFFLAGMODEL %s \"%s\": cloth drawn - %u particles, %u triangles, texture \"%s\", authored rest pose, "
                "double-sided (T1d ClothData::_Read / EntityCloth::ComputeNormals / PlatformRender)", which,
                modelName.c_str(), (unsigned)n, (unsigned)nt, tex.c_str());
}

static void CtfRegisterFlagCore(const std::string& instName, const Vector3& pos, const Vector4& rot, int team,
                                const std::string& className, Level* lvl,
                                std::vector<ModelData>& uniqueModels,
                                std::unordered_map<std::string, size_t>& modelNameToIndex,
                                std::vector<PlacedInstance>& placed);
static void CtfRegisterFlagInstance(const Instance& inst, const std::string& className, Level* lvl,
                                    std::vector<ModelData>& uniqueModels,
                                    std::unordered_map<std::string, size_t>& modelNameToIndex,
                                    std::vector<PlacedInstance>& placed)
{
    int team = 0;
    {
        String tv;
        if (inst.GetProperty(String("Team"), tv) && tv.Length() > 0) team = atoi(tv.Buffer());
    }
    CtfRegisterFlagCore(inst.GetName().Length() > 0 ? std::string(inst.GetName().Buffer()) : className,
                        inst.GetPosition(), inst.GetRotation(), team, className, lvl, uniqueModels, modelNameToIndex, placed);
}
static void CtfRegisterFlagCore(const std::string& instName, const Vector3& pos, const Vector4& rot, int team,
                                const std::string& className, Level* lvl,
                                std::vector<ModelData>& uniqueModels,
                                std::unordered_map<std::string, size_t>& modelNameToIndex,
                                std::vector<PlacedInstance>& placed)
{
    CtfFlagState f;
    f.name = instName;    f.lower = f.name;
    for (char& c : f.lower) c = (char)tolower((unsigned char)c);
    f.startPos = pos;
    f.startRot = rot;
    f.team = team;
    std::string v;
    if (GetPropertyValueInherited(lvl, className.c_str(), "LifeSpan", v)) f.lifeSpan = (float)atof(v.c_str());
    if (GetPropertyValueInherited(lvl, className.c_str(), "CarriedOffset", v))
    { float x = 0, y = 0, z = 0; if (sscanf(v.c_str(), "%f %f %f", &x, &y, &z) == 3) f.carriedOffset = Vector3(x, y, z); }
    if (GetPropertyValueInherited(lvl, className.c_str(), "AllowTeamPickup", v)) f.allowTeamPickup = atoi(v.c_str()) != 0;
    if (GetPropertyValueInherited(lvl, className.c_str(), "AllowAIPickup", v)) f.allowAiPickup = atoi(v.c_str()) != 0;
    if (GetPropertyValueInherited(lvl, className.c_str(), "GeometryName", v)) f.classGeometry = v;

    std::string dropped, carried;
    auto ip = g_instanceProps.find(f.lower);
    if (ip != g_instanceProps.end())
    {
        auto g = ip->second.find("GeometryName");
        if (g != ip->second.end()) dropped = g->second.value;
        auto c = ip->second.find("CarriedGeometryName");
        if (c != ip->second.end()) carried = c->second.value;
        auto h = ip->second.find("HomeRegion");
        if (h != ip->second.end()) { f.homeRegion = h->second.value; f.hasHome = true; }
        auto at = ip->second.find("AllowTeamPickup");
        if (at != ip->second.end()) f.allowTeamPickup = atoi(at->second.value.c_str()) != 0;
        auto ai = ip->second.find("AllowAIPickup");
        if (ai != ip->second.end()) f.allowAiPickup = atoi(ai->second.value.c_str()) != 0;
    }
    if (dropped.empty()) dropped = className;
    auto loadModel = [&](const std::string& name) -> size_t
    {
        const size_t before = uniqueModels.size();
        const size_t r = [&]() -> size_t {
        if (name.empty()) return MODEL_LOAD_FAILED;
        std::string n = name;
        if (n.size() > 4 && strcasecmp(n.c_str() + n.size() - 4, ".msh") == 0) n.resize(n.size() - 4);
        auto it = modelNameToIndex.find(n);
        if (it != modelNameToIndex.end()) return it->second;
        size_t idx = MODEL_LOAD_FAILED;
        if (const Model* m = (lvl != nullptr) ? lvl->GetModel(String(n.c_str())) : nullptr)
        {
            ModelData md; BuildModelData(*m, md);
            if (!md.segments.empty()) { idx = uniqueModels.size(); uniqueModels.push_back(md); }
        }
        else
            idx = LoadExternalModel(INGAME_LVL_PATH, n.c_str(), uniqueModels);
        if (idx != MODEL_LOAD_FAILED) modelNameToIndex[n] = idx;
        return idx;
        }();
        if (g_modelTexturesUploaded) for (size_t k = before; k < uniqueModels.size(); ++k) UploadModelTexturesLate(uniqueModels[k]);
        return r;
    };
    f.droppedModel = loadModel(dropped);
    if (carried.empty() && GetPropertyValueInherited(lvl, className.c_str(), "CarriedGeometryName", v)) carried = v;
    if (GetPropertyValueInherited(lvl, className.c_str(), "SoldierAttachBone", v) && !v.empty()) f.attachBone = v;
    f.carriedModel = loadModel(carried);
    if (f.carriedModel != MODEL_LOAD_FAILED && f.droppedModel != MODEL_LOAD_FAILED)
    {
        f.boundRadius = uniqueModels[f.droppedModel].boundRadius;
        f.boundCenter = uniqueModels[f.droppedModel].boundCenter;
    }

    PlacedInstance pi;
    pi.modelIndex = f.droppedModel;
    pi.position = f.startPos;
    pi.rotation = f.startRot;
    pi.instName = f.name;
    pi.team = f.team > 0 ? f.team : -1;
    pi.worldClass = className;
    f.placedIdx = placed.size();
    placed.push_back(pi);
    f.freePos = f.startPos;
    g_scriptObjectTeam[f.lower] = f.team;
    g_ctfFlags.push_back(f);
    checkpointf("CTF flag \"%s\" (%s) team %d at (%.1f,%.1f,%.1f): geometry deferred to the mission script "
                "(ScriptPostLoad sets GeometryName/CarriedGeometryName), LifeSpan %.1f, CarriedOffset %.1f/%.1f/%.1f, "
                "class AllowTeamPickup %d, AllowAIPickup %d, class GeometryName \"%s\", attach bone \"%s\"",
                f.name.c_str(), className.c_str(), f.team, f.startPos.m_X, f.startPos.m_Y, f.startPos.m_Z,
                f.lifeSpan, f.carriedOffset.m_X, f.carriedOffset.m_Y, f.carriedOffset.m_Z,
                (int)f.allowTeamPickup, (int)f.allowAiPickup, f.classGeometry.c_str(), f.attachBone.c_str());
    if (g_ctfDbg && f.carriedModel != MODEL_LOAD_FAILED && f.carriedModel < uniqueModels.size())
    {
        const ModelData& cmd = uniqueModels[f.carriedModel];
        checkpointf("ATTACH carried \"%s\" model \"%s\": %u segment(s)", f.name.c_str(), cmd.debugName.c_str(), (unsigned)cmd.segments.size());
        {
            unsigned withVbo = 0;
            for (const SegmentData& s : cmd.segments) if (s.interleavedVbo != 0 && s.indexVbo != 0) ++withVbo;
            checkpointf("ATTACH carried draw path: %u of %u segment(s) have a VBO pair -> %s",
                        withVbo, (unsigned)cmd.segments.size(), withVbo ? "world program (same as every load-time model)" : "FIXED-FUNCTION client-pointer fallback");
        }
        for (size_t si = 0; si < cmd.segments.size(); ++si)
        {
            const SegmentData& sd = cmd.segments[si];
            checkpointf("ATTACH   seg %u: tex \"%s\" texId %u %ux%u | glow %d transparent %d hardedged %d doubleSided %d | "
                        "verts %u uvs %u colours %u dxt %d | normals %d skin %d gpuSkin %d baked %u",
                        (unsigned)si, sd.texName.c_str(), (unsigned)sd.texId, (unsigned)sd.tw, (unsigned)sd.th,
                        (int)sd.glow, (int)sd.transparent, (int)sd.hardedged, (int)sd.doubleSided,
                        (unsigned)sd.vCount, (unsigned)sd.uvCount, (unsigned)cmd.segments[si].hudColors.size(), (int)sd.dxtFormat,
                        (int)(sd.normals != nullptr), (int)(sd.vertexBoneIndices != nullptr), (int)cmd.gpuSkin, (unsigned)sd.bakedColors.size());
        }
    }
}

static void CtfCacheFlagClasses(Level* lvl, std::vector<ModelData>& uniqueModels,
                                std::unordered_map<std::string, size_t>& modelNameToIndex)
{
    g_ctfFlagProto.clear();
    if (lvl == nullptr) return;
    const List<EntityClass>& classes = lvl->GetEntityClasses();
    for (size_t i = 0; i < classes.Size(); ++i)
    {
        const std::string cls = classes[i].GetTypeName().Buffer();
        if (ClassLabelOf(lvl, cls.c_str()) != "flag") continue;
        std::string lc = cls; for (char& c : lc) c = (char)tolower((unsigned char)c);
        if (g_ctfFlagProto.count(lc)) continue;
        std::vector<PlacedInstance> scratch;
        CtfRegisterFlagCore(cls, Vector3(0.0f, 0.0f, 0.0f), Vector4(0.0f, 0.0f, 0.0f, 1.0f), 0, cls, lvl, uniqueModels, modelNameToIndex, scratch);
        CtfFlagState proto = g_ctfFlags.back();
        g_ctfFlags.pop_back();
        g_scriptObjectTeam.erase(proto.lower);
        std::string geo = proto.classGeometry;
        if (geo.size() > 4 && strcasecmp(geo.c_str() + geo.size() - 4, ".msh") == 0) geo.resize(geo.size() - 4);
        if (!geo.empty())
        {
            auto it = modelNameToIndex.find(geo);
            if (it != modelNameToIndex.end()) proto.droppedModel = it->second;
            else if (const Model* m = lvl->GetModel(String(geo.c_str())))
            {
                ModelData md; BuildModelData(*m, md);
                if (!md.segments.empty()) { proto.droppedModel = uniqueModels.size(); modelNameToIndex[geo] = proto.droppedModel; uniqueModels.push_back(md); }
            }
            else proto.droppedModel = LoadExternalModel(INGAME_LVL_PATH, geo.c_str(), uniqueModels);
        }
        if (proto.droppedModel != MODEL_LOAD_FAILED && proto.droppedModel < uniqueModels.size())
        {
            proto.boundRadius = uniqueModels[proto.droppedModel].boundRadius;
            proto.boundCenter = uniqueModels[proto.droppedModel].boundCenter;
        }
        proto.assetsResolved = false;
        g_ctfFlagProto.emplace(lc, proto);
        checkpointf("CREATEENT flag class \"%s\" cached: dropped %s, carried %s", cls.c_str(),
                    proto.droppedModel == MODEL_LOAD_FAILED ? "MISSING" : "ok", proto.carriedModel == MODEL_LOAD_FAILED ? "MISSING" : "ok");
    }
}

static int Lua_CreateEntity(lua_State* L)
{
    const char* cls = lua_isstring(L, 1) ? lua_tostring(L, 1) : nullptr;
    CtfCreateReq r;
    if (cls == nullptr || !CampReadPathPoint(L, 2, r.pos, r.yaw))
    {
        checkpointf("CREATEENT CreateEntity(%s): no class or no path point - nil", cls ? cls : "?");
        lua_pushnil(L); return 1;
    }
    r.cls = cls;
    r.name = lua_isstring(L, 3) ? lua_tostring(L, 3) : cls;
    std::string label;
    {
        std::string lc = cls; for (char& c : lc) c = (char)tolower((unsigned char)c);
        if (g_ctfFlagProto.count(lc)) label = "flag";
        else { Level* in = nullptr; if (GetEntityClassAnyLevel(nullptr, cls, in) != nullptr && in != nullptr) label = ClassLabelOf(in, cls); }
    }
    if (label != "flag")
    {
        checkpointf("CREATEENT CreateEntity(\"%s\", \"%s\"): class label \"%s\" is not built by the port - nil",
                    cls, r.name.c_str(), label.c_str());
        lua_pushnil(L); return 1;
    }
    std::string lower = r.name; for (char& c : lower) c = (char)tolower((unsigned char)c);
    int ent = -1;
    auto it = g_scriptEntitiesByName.find(lower);
    if (it != g_scriptEntitiesByName.end()) ent = it->second;
    else
    {
        ScriptEntityInfo sei; sei.name = r.name; sei.className = cls; sei.position = r.pos; sei.rotation = ModelQuatFromFacingYaw(r.yaw);
        ent = (int)g_scriptEntities.size();
        g_scriptEntitiesByName.emplace(lower, ent);
        g_scriptEntities.push_back(sei);
    }
    g_ctfCreateQueue.push_back(r);
    checkpointf("CREATEENT CreateEntity(\"%s\", (%.1f, %.1f, %.1f), \"%s\"): flag item queued", cls, r.pos.m_X, r.pos.m_Y, r.pos.m_Z, r.name.c_str());
    lua_pushlightuserdata(L, (void*)(uintptr_t)((size_t)ent + 1));
    return 1;
}
static void CtfDrainCreateQueue()
{
    if (g_ctfCreateQueue.empty() || g_placedForScripts == nullptr || g_uniqueModelsForAnim == nullptr) return;
    std::vector<PlacedInstance>& pl = const_cast<std::vector<PlacedInstance>&>(*g_placedForScripts);
    static std::unordered_map<std::string, size_t> s_models;
    for (const CtfCreateReq& r : g_ctfCreateQueue)
    {
        std::string lower = r.name; for (char& c : lower) c = (char)tolower((unsigned char)c);
        bool exists = false;
        for (const CtfFlagState& f : g_ctfFlags) if (f.lower == lower) { exists = true; break; }
        if (exists) { checkpointf("CREATEENT \"%s\": a flag of that name already exists - kept", r.name.c_str()); continue; }
        std::string lc = r.cls; for (char& c : lc) c = (char)tolower((unsigned char)c);
        auto pr = g_ctfFlagProto.find(lc);
        if (pr != g_ctfFlagProto.end())
        {
            CtfFlagState f = pr->second;
            f.name = r.name; f.lower = lower; f.scriptPlaced = true;
            f.startPos = r.pos; f.startRot = ModelQuatFromFacingYaw(r.yaw); f.freePos = r.pos;
            PlacedInstance pi;
            pi.modelIndex = f.droppedModel; pi.position = f.startPos; pi.rotation = f.startRot;
            pi.instName = f.name; pi.team = -1; pi.worldClass = r.cls;
            f.placedIdx = pl.size();
            pl.push_back(pi);
            g_scriptObjectTeam[f.lower] = 0;
            g_ctfFlags.push_back(f);
        }
        else
        {
            Level* inLvl = nullptr;
            GetEntityClassAnyLevel(nullptr, r.cls.c_str(), inLvl);
            CtfRegisterFlagCore(r.name, r.pos, ModelQuatFromFacingYaw(r.yaw), 0, r.cls, inLvl, *g_uniqueModelsForAnim, s_models, pl);
        }
        CtfFlagState& f = g_ctfFlags.back();
        f.scriptPlaced = true;
        { auto ls = g_campClassLifeSpan.find(lc); if (ls != g_campClassLifeSpan.end()) f.lifeSpan = ls->second; }
        if (f.droppedModel == MODEL_LOAD_FAILED && !f.classGeometry.empty())
        {
            std::string n = f.classGeometry;
            if (n.size() > 4 && strcasecmp(n.c_str() + n.size() - 4, ".msh") == 0) n.resize(n.size() - 4);
            f.droppedModel = LoadExternalModel(INGAME_LVL_PATH, n.c_str(), *g_uniqueModelsForAnim);
            if (f.placedIdx < pl.size()) pl[f.placedIdx].modelIndex = f.droppedModel;
        }
        checkpointf("CREATEENT built flag \"%s\" (%s): dropped model %s, carried model %s",
                    r.name.c_str(), r.cls.c_str(), f.droppedModel == MODEL_LOAD_FAILED ? "MISSING" : "ok",
                    f.carriedModel == MODEL_LOAD_FAILED ? "MISSING" : "ok");
    }
    g_ctfCreateQueue.clear();
}

static int g_ctfAuditMode = -1;
static std::string g_ctfAuditCapA, g_ctfAuditCapB, g_ctfAuditFlagName;

struct CtfAuditRun
{
    float t = 0.0f;
    int phase = 0;
    int stage = 0;
    int team = 0;
    int flagIdx = -1;
    int capIdx = -1;
    int captures = 0;
    int limit = 5;
    int score0 = 0;
    void* actor = nullptr;
    size_t actorAi = SIZE_MAX;
    Vector3 spawnPos = Vector3(0.0f, 0.0f, 0.0f);
    bool haveSpawn = false;
    float phaseUntil = 0.0f;
    float tEvent = 0.0f;
    float tDrop = 0.0f;
    bool topped = false;
    bool done = false;
};
static CtfAuditRun g_ctfAuditRun;
enum { CTF_AUD_WAIT = 0, CTF_AUD_TOFLAG, CTF_AUD_OUT, CTF_AUD_TOREGION, CTF_AUD_DROPPREP, CTF_AUD_DROPWAIT,
       CTF_AUD_HOLD, CTF_AUD_TIME, CTF_AUD_WIN };

static std::string CtfAuditToken(const char* buf, const char* key)
{
    const char* p = strstr(buf, key);
    if (p == nullptr) return std::string();
    p += strlen(key);
    std::string s;
    while (*p != 0 && *p != ' ' && *p != '\n' && *p != '\r' && *p != '\t') s.push_back(*p++);
    return s;
}
static void CtfAuditReadTokens()
{
    g_ctfAuditMode = 0;
    char b[2048] = {};
    if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); }
    const std::string arm = CtfAuditToken(b, "ctfaudit=");
    if (arm == "team1") g_ctfAuditMode = 1;
    else if (arm == "team2") g_ctfAuditMode = 2;
    else if (arm == "timers") g_ctfAuditMode = 3;
    else if (arm == "time") g_ctfAuditMode = 4;
    g_ctfAuditCapA = CtfAuditToken(b, "ctfcap1=");
    g_ctfAuditCapB = CtfAuditToken(b, "ctfcap2=");
    g_ctfAuditFlagName = CtfAuditToken(b, "ctfflag=");
}

static void CtfAuditSetPos(PlayerSoldierState& soldier, void* actor, size_t ai, const Vector3& p)
{
    if (actor == g_playerSoldierForScripts) { soldier.position = p; ResetSoldierTransientState(soldier); return; }
    if (g_placedForScripts == nullptr || ai >= g_aiUnits.size()) return;
    const size_t pi = g_aiUnits[ai].placedIndex;
    if (pi >= g_placedForScripts->size()) return;
    std::vector<PlacedInstance>& pl = const_cast<std::vector<PlacedInstance>&>(*g_placedForScripts);
    pl[pi].position = p;
}
static void* CtfAuditPickActor(PlayerSoldierState& soldier, int team, size_t& aiOut)
{
    if (g_playerTeamForScripts == team && g_playerSoldierState != nullptr && !soldier.dying && soldier.health > 0.0f)
    { aiOut = SIZE_MAX; return g_playerSoldierForScripts; }
    for (size_t i = 0; i < g_aiUnits.size(); ++i)
    {
        const AIUnitState& u = g_aiUnits[i];
        if (u.life != AI_LIFE_ALIVE || u.vehicle >= 0 || u.homeTeam != team) continue;
        if (g_placedForScripts == nullptr || u.placedIndex >= g_placedForScripts->size()) continue;
        aiOut = i;
        return AIUnitHandle(i);
    }
    return nullptr;
}
static void* CtfAuditEnsureActor(PlayerSoldierState& soldier, int team, size_t& aiOut)
{
    Vector3 p; int t = 0; bool alive = false, iv = false;
    if (g_ctfAuditRun.actor != nullptr && CtfCharState(g_ctfAuditRun.actor, p, t, alive, iv) && alive && t == team)
        return g_ctfAuditRun.actor;
    g_ctfAuditRun.actor = CtfAuditPickActor(soldier, team, aiOut);
    if (g_ctfAuditRun.actor != nullptr)
        checkpointf("CTFAUDIT t=%.1f: carrying for team %d is %s", g_ctfAuditRun.t, team,
                    g_ctfAuditRun.actor == g_playerSoldierForScripts ? "the player" : "an AI unit");
    return g_ctfAuditRun.actor;
}
static void CtfAuditTopUp(PlayerSoldierState& soldier)
{
    if (g_ctfAuditRun.actor != g_playerSoldierForScripts) return;
    if (soldier.health < PlayerMaxHealthFor(soldier.isDroideka) * 0.9f)
    {
        RestorePlayerHealth(soldier);
        if (!g_ctfAuditRun.topped) { g_ctfAuditRun.topped = true; checkpointf("CTFAUDIT: player health topped up (a rig choice, logged)"); }
    }
}

static void CtfAuditTick(PlayerSoldierState& soldier, float deltaSec)
{
    if (g_ctfAuditMode < 0) CtfAuditReadTokens();
    if (g_ctfAuditMode <= 0) return;
    CtfAuditRun& r = g_ctfAuditRun;
    if (r.done || g_placedForScripts == nullptr || g_ctfFlags.empty()) return;
    r.t += deltaSec;
    if (r.phase == CTF_AUD_WAIT)
    {
        if (r.t < 8.0f || UiSpawnFlowActive() || g_ctfGameplayType == CTF_GP_NONE) return;
        if (!r.haveSpawn && !soldier.dying && g_playerAliveForAI) { r.spawnPos = soldier.position; r.haveSpawn = true; }
        bool resolved = false;
        for (const CtfFlagState& f : g_ctfFlags) if (f.assetsResolved) resolved = true;
        if (!resolved) return;
        r.team = (g_ctfAuditMode == 2) ? 2 : 1;
        r.limit = CtfOptionCaptureLimit();
        CtfFlagState* atk = nullptr;
        if (g_ctfGameplayType == CTF_GP_1FLAG)
        {
            for (CtfFlagState& f : g_ctfFlags)
                if (f.team == 0 && (g_ctfAuditFlagName.empty() || f.lower == LowerStr(g_ctfAuditFlagName))) { atk = &f; break; }
            if (atk == nullptr) for (CtfFlagState& f : g_ctfFlags) if (f.hasHome) { atk = &f; break; }
        }
        else
        {
            for (CtfFlagState& f : g_ctfFlags) if (f.team != 0 && f.team != r.team) { atk = &f; break; }
        }
        if (atk == nullptr)
        {
            checkpointf("CTFAUDIT: no attack flag for team %d among %d flag(s) - cannot run", r.team, (int)g_ctfFlags.size());
            r.done = true; return;
        }
        r.flagIdx = (int)(atk - g_ctfFlags.data());
        std::string capName = (r.team == 2) ? g_ctfAuditCapB : g_ctfAuditCapA;
        if (g_ctfGameplayType == CTF_GP_2FLAG)
        {
            for (const CtfFlagState& f : g_ctfFlags)
                if (&f != atk && f.team == r.team && f.hasHome) { capName = f.homeRegion; break; }
        }
        r.capIdx = CtfRegionIndex(capName.c_str());
        r.score0 = (r.team < (int)g_teams.size()) ? g_teams[(size_t)r.team].score : 0;
        const char* armName = g_ctfAuditMode == 1 ? "team1" : g_ctfAuditMode == 2 ? "team2" : g_ctfAuditMode == 3 ? "timers" : "time";
        checkpointf("CTFAUDIT %s: team %d, attack flag \"%s\" (team %d), capture region \"%s\" (index %d), limit %d, score %d/%d",
                    armName, r.team, atk->name.c_str(), atk->team, capName.c_str(), r.capIdx, r.limit,
                    g_teams[1].score, g_teams[2].score);
        if (r.capIdx >= 0)
        {
            const DeathRegionInfo& reg = g_scriptRegions[(size_t)r.capIdx];
            checkpointf("CTFAUDIT %s: region shape %s size %.2f/%.2f/%.2f at (%.1f,%.1f,%.1f), flag stand (%.1f,%.1f,%.1f)",
                        armName, reg.type.c_str(), reg.size.m_X, reg.size.m_Y, reg.size.m_Z,
                        reg.pos.m_X, reg.pos.m_Y, reg.pos.m_Z, atk->startPos.m_X, atk->startPos.m_Y, atk->startPos.m_Z);
        }
        if (r.capIdx < 0)
        {
            checkpointf("CTFAUDIT %s: the shipped script's capture region \"%s\" does not exist in this level - the rule cannot be driven",
                        armName, capName.c_str());
            r.done = true; return;
        }
        r.phase = CTF_AUD_TOFLAG;
        return;
    }

    CtfFlagState& f = g_ctfFlags[(size_t)r.flagIdx];
    if (r.phase == CTF_AUD_TOFLAG)
    {
        if (f.carrier != nullptr && f.carrier != r.actor)
        {
            Vector3 p; int t = 0; bool alive = false, iv = false;
            if (CtfCharState(f.carrier, p, t, alive, iv) && alive && t == r.team)
            {
                size_t ai = SIZE_MAX;
                if (f.carrier == g_playerSoldierForScripts) ai = SIZE_MAX;
                else if (!IsAIUnitHandle(f.carrier, ai)) ai = SIZE_MAX;
                r.actor = f.carrier; r.actorAi = ai;
                checkpointf("CTFAUDIT t=%.1f: adopting team %d's own carrier of \"%s\"", r.t, r.team, f.name.c_str());
            }
            else return;
        }
        if (f.carrier != nullptr && f.carrier == r.actor)
        {
            r.tEvent = r.t;
            if (r.stage == 2)
            {
                checkpointf("CTFAUDIT t=%.1f: CARRY TIMER - \"%s\" picked up again, holding it past the 180 s carry clock", r.t, f.name.c_str());
                r.phase = CTF_AUD_HOLD;
                return;
            }
            if (g_ctfAuditMode == 3)
            {
                checkpointf("CTFAUDIT t=%.1f: DROP TIMER - \"%s\" picked up by team %d, carrying it to a clear point to drop it", r.t, f.name.c_str(), r.team);
                r.phase = CTF_AUD_DROPPREP;
                r.phaseUntil = r.t + 0.2f;
                return;
            }
            if (CtfCharInRegion(r.actor, r.capIdx))
            {
                checkpointf("CTFAUDIT t=%.1f: \"%s\" picked up inside region \"%s\" - stepping just outside so OnEnterRegion can fire",
                            r.t, f.name.c_str(), g_scriptRegions[(size_t)r.capIdx].name.c_str());
                r.phase = CTF_AUD_OUT;
                r.phaseUntil = r.t + 0.4f;
                return;
            }
            checkpointf("CTFAUDIT t=%.1f: \"%s\" is carried by team %d - carrying it into region \"%s\"",
                        r.t, f.name.c_str(), r.team, g_scriptRegions[(size_t)r.capIdx].name.c_str());
            r.phase = CTF_AUD_TOREGION;
            return;
        }
        if (CtfAuditEnsureActor(soldier, r.team, r.actorAi) == nullptr) return;
        CtfAuditTopUp(soldier);
        const Vector3 c = CtfFlagSphereCentre(f);
        CtfAuditSetPos(soldier, r.actor, r.actorAi, Vector3(c.m_X, c.m_Y - 0.6f, c.m_Z));
        return;
    }
    if (r.phase == CTF_AUD_OUT || r.phase == CTF_AUD_TOREGION)
    {
        const DeathRegionInfo& reg = g_scriptRegions[(size_t)r.capIdx];
        const int score = (r.team < (int)g_teams.size()) ? g_teams[(size_t)r.team].score : 0;
        if (r.phase == CTF_AUD_TOREGION && score > r.score0)
        {
            ++r.captures; r.score0 = score;
            checkpointf("CTFAUDIT t=%.1f: CAPTURE %d of %d for team %d - score %d/%d, \"%s\" %s",
                        r.t, r.captures, r.limit, r.team, g_teams[1].score, g_teams[2].score, f.name.c_str(),
                        f.carrier == nullptr ? "back at its stand" : "still carried");
            if (g_ctfAuditMode == 4)
            {
                checkpointf("CTFAUDIT time: one real capture for team %d at t=%.1f - waiting for the shell's match clock (%d min)",
                            r.team, r.t, CtfOptionClockMinutes());
                r.phase = CTF_AUD_TIME;
                r.phaseUntil = r.t;
            }
            else if (score >= r.limit)
            {
                checkpointf("CTFAUDIT t=%.1f: team %d reached the limit %d - the shipped OnTeamPointsChange should complete the objective",
                            r.t, r.team, r.limit);
                r.phase = CTF_AUD_WIN;
                r.tEvent = r.t;
            }
            else r.phase = CTF_AUD_TOFLAG;
            return;
        }
        if (f.carrier != r.actor)
        {
            checkpointf("CTFAUDIT t=%.1f: lost \"%s\" mid-carry (%s) - going back for it", r.t, f.name.c_str(),
                        f.carrier == nullptr ? "free" : "another carrier");
            r.phase = CTF_AUD_TOFLAG;
            return;
        }
        CtfAuditTopUp(soldier);
        if (r.phase == CTF_AUD_OUT)
        {
            const float d = 2.0f * (reg.size.m_X > 2.0f ? reg.size.m_X : 2.0f) + 3.0f;
            CtfAuditSetPos(soldier, r.actor, r.actorAi, Vector3(reg.pos.m_X + d, f.startPos.m_Y + 0.2f, reg.pos.m_Z));
            if (r.t >= r.phaseUntil) r.phase = CTF_AUD_TOREGION;
            return;
        }
        CtfAuditSetPos(soldier, r.actor, r.actorAi, Vector3(reg.pos.m_X, reg.pos.m_Y + 0.2f, reg.pos.m_Z));
        if (g_missionOver)
        {
            checkpointf("CTFAUDIT t=%.1f: the match ended before team %d reached the limit (score %d/%d) - not this arm's rule",
                        r.t, r.team, g_teams[1].score, g_teams[2].score);
            r.done = true;
        }
        return;
    }
    if (r.phase == CTF_AUD_DROPPREP)
    {
        if (f.carrier != r.actor) { r.phase = CTF_AUD_TOFLAG; return; }
        CtfAuditSetPos(soldier, r.actor, r.actorAi,
                       Vector3(f.startPos.m_X + 120.0f, f.startPos.m_Y + 40.0f, f.startPos.m_Z + 120.0f));
        if (r.t >= r.phaseUntil)
        {
            Vector3 p; int t = 0; bool alive = false, iv = false;
            CtfCharState(r.actor, p, t, alive, iv);
            checkpointf("CTFAUDIT t=%.1f: DROP TIMER - dropping \"%s\" at (%.1f,%.1f,%.1f), clear of both bases", r.t, f.name.c_str(), p.m_X, p.m_Y, p.m_Z);
            CtfDropFlag(f, p, "CTFAUDIT drop timer");
            r.tDrop = r.t;
            r.phase = CTF_AUD_DROPWAIT;
        }
        return;
    }
    if (r.phase == CTF_AUD_DROPWAIT)
    {
        if (r.haveSpawn)
            CtfAuditSetPos(soldier, r.actor, r.actorAi, Vector3(r.spawnPos.m_X, r.spawnPos.m_Y + 0.2f, r.spawnPos.m_Z));
        else if (r.capIdx >= 0 && (size_t)r.capIdx < g_scriptRegions.size())
        {
            const DeathRegionInfo& reg = g_scriptRegions[(size_t)r.capIdx];
            CtfAuditSetPos(soldier, r.actor, r.actorAi, Vector3(reg.pos.m_X, reg.pos.m_Y + 0.2f, reg.pos.m_Z));
        }
        if (g_ctfLastResetFlag == r.flagIdx && g_ctfLastResetClock >= r.tDrop && g_ctfLastResetWhy.find("life timer") != std::string::npos)
        {
            checkpointf("CTFAUDIT t=%.1f: RETURN - \"%s\" reset to its stand %.1f s after the drop (class LifeSpan %.1f s + EntityItem's 1 s)",
                        r.t, f.name.c_str(), r.t - r.tDrop, f.lifeSpan);
            if (g_ctfGameplayType == CTF_GP_1FLAG) { r.phase = CTF_AUD_TOFLAG; r.stage = 2; }
            else r.done = true;
            return;
        }
        if (f.carrier == nullptr && !f.moved)
        {
            checkpointf("CTFAUDIT t=%.1f: RETURN - \"%s\" reset to its stand %.1f s after the drop (class LifeSpan %.1f s + EntityItem's 1 s)",
                        r.t, f.name.c_str(), r.t - r.tDrop, f.lifeSpan);
            if (g_ctfGameplayType == CTF_GP_1FLAG) { r.phase = CTF_AUD_TOFLAG; r.stage = 2; }
            else r.done = true;
            return;
        }
        if (r.t - r.tDrop > f.lifeSpan + 8.0f)
        {
            checkpointf("CTFAUDIT t=%.1f: NO RETURN %.1f s after the drop (lifeSpan %.1f) - FAIL", r.t, r.t - r.tDrop, f.lifeSpan);
            r.done = true;
        }
        return;
    }
    if (r.phase == CTF_AUD_HOLD)
    {
        if (g_ctfLastResetFlag == r.flagIdx && g_ctfLastResetClock >= r.tEvent - 1.0f &&
            g_ctfLastResetWhy.find("carried too long") != std::string::npos)
        {
            checkpointf("CTFAUDIT t=%.1f: CARRY TIMER - \"%s\" reset %.1f s after the pickup (retail mCarriedTimer 180 s)",
                        r.t, f.name.c_str(), r.t - r.tEvent);
            r.done = true;
            return;
        }
        if (f.carrier == r.actor)
        {
            CtfAuditTopUp(soldier);
            CtfAuditSetPos(soldier, r.actor, r.actorAi,
                           Vector3(f.startPos.m_X, f.startPos.m_Y + 40.0f, f.startPos.m_Z));
            if (r.t - r.tEvent > 205.0f)
            {
                checkpointf("CTFAUDIT t=%.1f: NO CARRY RESET after %.1f s (retail mCarriedTimer 180 s) - FAIL", r.t, r.t - r.tEvent);
                r.done = true;
            }
            return;
        }
        if (f.carrier == nullptr && !f.moved)
        {
            checkpointf("CTFAUDIT t=%.1f: CARRY TIMER - \"%s\" reset %.1f s after the pickup (retail mCarriedTimer 180 s)",
                        r.t, f.name.c_str(), r.t - r.tEvent);
            r.done = true;
            return;
        }
        if (f.carrier == nullptr && f.moved)
        {
            checkpointf("CTFAUDIT t=%.1f: the carrier lost \"%s\" (died/dropped) %.1f s into the carry clock - picking it up again",
                        r.t, f.name.c_str(), r.t - r.tEvent);
            r.stage = 2;
            r.phase = CTF_AUD_TOFLAG;
            return;
        }
        return;
    }
    if (r.phase == CTF_AUD_TIME)
    {
        if (r.t - r.phaseUntil >= 30.0f)
        {
            r.phaseUntil = r.t;
            checkpointf("CTFAUDIT time t=%.1f: score %d/%d, match still running (clock %d min)", r.t, g_teams[1].score, g_teams[2].score, CtfOptionClockMinutes());
        }
        if (g_missionOver)
        {
            checkpointf("CTFAUDIT t=%.1f: CLOCK END - MissionVictory team %d at %.1f s, score %d/%d",
                        r.t, g_missionWinningTeam, r.t, g_teams[1].score, g_teams[2].score);
            r.done = true;
        }
        return;
    }
    if (r.phase == CTF_AUD_WIN)
    {
        if (g_missionOver)
        {
            checkpointf("CTFAUDIT t=%.1f: WIN - MissionVictory team %d at %.1f s, score %d/%d",
                        r.t, g_missionWinningTeam, r.t, g_teams[1].score, g_teams[2].score);
            r.done = true;
        }
        else if (r.t - r.tEvent > 10.0f)
        {
            checkpointf("CTFAUDIT t=%.1f: NO VICTORY 10 s after the limit - FAIL", r.t);
            r.done = true;
        }
        return;
    }
}

static float g_ctfRigClock = 0.0f;
static int   g_ctfRigLeg = 0;
static std::vector<Vector3> g_ctfRigPath;
static size_t g_ctfRigWp = 0;
static int   g_ctfRigOn = -1;
static int   g_ctfRigStandShot = 0;
static int   g_ctfRigRuns = 0;

static void CtfRigTick(PlayerSoldierState& soldier, float deltaSec,
                       const TerrainData& terrainData, const std::vector<ModelData>& uniqueModels)
{    CtfBindTerrain(terrainData);
    CtfAuditTick(soldier, deltaSec);
    if (g_ctfRigOn < 0)
    {
        g_ctfRigOn = 0;
        char b[256] = {};
        if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); }
        if (strstr(b, "ctfrig")) g_ctfRigOn = 1;
        if (strstr(b, "ctfcarrier")) g_ctfRigOn = 1;
        if (strstr(b, "ctfdbg")) g_ctfDbg = 1;
        if (strstr(b, "ctfrigstand")) g_ctfRigStandShot = 1;
        if (strstr(b, "flagview")) g_ctfRigStandShot = 2;
    }
    {
        static int s_campRig = -1; static float s_cd = 0.0f;
        if (s_campRig < 0) { s_campRig = 0; char b[256] = {}; if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); if (strstr(b, "camprig")) s_campRig = 1; } }
        if (s_campRig == 1 && !soldier.dying && !UiSpawnFlowActive() && g_playerVehicle < 0 && (s_cd -= deltaSec) <= 0.0f)
        {
            for (CtfFlagState& f : g_ctfFlags)
            {
                if (f.team != 0 || f.hasHome) continue;
                if (f.carrier == nullptr)
                {
                    soldier.position = Vector3(f.freePos.m_X + 0.3f, f.freePos.m_Y + 0.1f, f.freePos.m_Z);
                    ResetSoldierTransientState(soldier);
                    checkpointf("CAMPRIG player put at item \"%s\" (%.1f,%.1f,%.1f)", f.name.c_str(), f.freePos.m_X, f.freePos.m_Y, f.freePos.m_Z);
                }
                else if (f.carrier == g_playerSoldierForScripts)
                    for (const CampMarker& m : g_campMarkers)
                        if (m.kind == 1 && m.regionIndex >= 0 && (size_t)m.regionIndex < g_scriptRegions.size())
                        {
                            const Vector3 rp = g_scriptRegions[(size_t)m.regionIndex].pos;
                            soldier.position = Vector3(rp.m_X, rp.m_Y + 0.2f, rp.m_Z);
                            ResetSoldierTransientState(soldier);
                            checkpointf("CAMPRIG carrier put in marked region \"%s\"", g_scriptRegions[(size_t)m.regionIndex].name.c_str());
                            break;
                        }
                s_cd = 3.0f;
                break;
            }
        }
    }
    if (!g_ctfRigOn || g_ctfFlags.empty()) return;
    if (g_ctfRigLeg >= 2 && soldier.health < PlayerMaxHealthFor(soldier.isDroideka) * 0.9f)
    {
        static uint32_t s_topUps = 0;
        RestorePlayerHealth(soldier);
        if (s_topUps++ < 3) checkpointf("CTFRIG: player health topped up to %.0f (a rig choice, logged)", soldier.health);
    }
    g_ctfRigClock += deltaSec;
    const float t = g_ctfRigClock;
    CtfFlagState* enemy = nullptr;
    for (CtfFlagState& f : g_ctfFlags) if (f.team != 0 && f.team != g_playerTeamForScripts) { enemy = &f; break; }
    if (enemy == nullptr && g_ctfRigStandShot == 2)
        for (CtfFlagState& f : g_ctfFlags) if (f.team == 0 && f.hasHome) { enemy = &f; break; }
    if (enemy == nullptr) return;
    std::string captureRegion;
    for (CtfFlagState& f : g_ctfFlags) if (&f != enemy && f.hasHome) { captureRegion = f.homeRegion; break; }
    const int capIdx = CtfRegionIndex(captureRegion.c_str());

    {
        static int s_score0 = -1;
        const int s1 = (g_teams.size() > 1) ? g_teams[1].score : 0;
        const int s2 = (g_teams.size() > 2) ? g_teams[2].score : 0;
        if (s_score0 < 0) s_score0 = s1 + s2;
        if (s1 + s2 > s_score0)
        {
            checkpointf("CTFRIG t=%.1f: CAPTURE - team scores %d/%d, flag \"%s\" %s",
                        t, s1, s2, enemy->name.c_str(),
                        enemy->carrier == nullptr ? "back at its stand" : "still carried");
            s_score0 = s1 + s2;
            g_ctfRigLeg = 4;
            g_autoWalk = false;
            return;
        }
    }
    if (g_ctfRigLeg == 4) return;
    if (g_ctfRigLeg == 5)
    {
        static float s_fv = 0.0f; s_fv += deltaSec;
        soldier.yaw = atan2f(4.0f, 4.0f) + 0.35f;
        if (s_fv > 2.0f && s_fv < 2.2f && g_shotRequest.empty()) g_shotRequest = "flag_stand";
        return;
    }
    if (g_ctfRigLeg == 0 && t >= (g_ctfRigStandShot ? 13.5f : 8.0f) && !UiSpawnFlowActive() && !soldier.dying)
    {
        float gy = enemy->startPos.m_Y; Vector3 gn(0.0f, 1.0f, 0.0f); uint32_t hint = 0;
        GetCombinedGroundHeightAt(terrainData, uniqueModels, *g_placedForScripts,
                                  enemy->startPos.m_X + 6.0f, enemy->startPos.m_Y + 2.0f, enemy->startPos.m_Z,
                                  hint, gy, gn);
        soldier.position = Vector3(enemy->startPos.m_X + 6.0f, gy + 0.05f, enemy->startPos.m_Z);
        ResetSoldierTransientState(soldier);
        g_autoWalk = true; g_autoWalkX = enemy->startPos.m_X; g_autoWalkZ = enemy->startPos.m_Z;
        g_ctfRigLeg = 1;
        if (g_ctfRigStandShot == 2)
        {
            g_autoWalk = false;
            const float flagFloor = enemy->freePos.m_Y - (enemy->boundRadius - enemy->boundCenter.m_Y);
            const float offs[3] = { 4.0f, 2.5f, 1.8f };
            float use = 4.0f, useGy = gy;
            for (int oi = 0; oi < 3; ++oi)
            {
                float og = 0.0f; Vector3 ogn(0.0f, 1.0f, 0.0f); uint32_t ohint = 0;
                const bool ok = GetCombinedGroundHeightAt(terrainData, uniqueModels, *g_placedForScripts,
                                                          enemy->startPos.m_X + offs[oi], enemy->startPos.m_Y + 2.0f,
                                                          enemy->startPos.m_Z + offs[oi], ohint, og, ogn);
                if (ok && fabsf(og - flagFloor) <= 0.5f) { use = offs[oi]; useGy = og; break; }
            }
            soldier.position = Vector3(enemy->startPos.m_X + use, useGy + 0.05f, enemy->startPos.m_Z + use);
            soldier.yaw = atan2f(use, use) + 0.55f; soldier.pitch = -0.15f; g_ctfRigLeg = 5;
            checkpointf("FLAGVIEW: shot from %.1f m diagonal at (%.1f,%.1f,%.1f), ground %.2f (flag rests %.2f, sphere bottom %.2f)",
                        use * 1.41421356f, soldier.position.m_X, soldier.position.m_Y, soldier.position.m_Z,
                        useGy, enemy->freePos.m_Y, flagFloor);
        }
        checkpointf("CTFRIG t=%.1f: player team %d placed 6 m from enemy flag \"%s\" (team %d) at (%.1f,%.1f,%.1f), floor %.2f - walking in",
                    t, g_playerTeamForScripts, enemy->name.c_str(), enemy->team,
                    soldier.position.m_X, soldier.position.m_Y, soldier.position.m_Z, gy);
    }
    else if (g_ctfRigLeg == 1 && enemy->carrier != nullptr)
    {
        g_ctfRigPath.clear();
        std::vector<uint16_t> hubs;
        const Vector3& dest = g_scriptRegions[(size_t)capIdx].pos;
        if (RetailNavPlan(soldier.position, dest, hubs))
            for (uint16_t h : hubs) if ((size_t)h < g_navHubs.size()) g_ctfRigPath.push_back(g_navHubs[(size_t)h].position);
        g_ctfRigPath.push_back(dest);
        g_ctfRigWp = 0;
        g_autoWalk = true;
        g_autoWalkX = g_ctfRigPath[0].m_X;
        g_autoWalkZ = g_ctfRigPath[0].m_Z;
        g_ctfRigLeg = 2;
        checkpointf("CTFRIG t=%.1f: flag \"%s\" carried by the player - %u waypoint(s) to capture region \"%s\" (%.1f,%.1f,%.1f)",
                    t, enemy->name.c_str(), (unsigned)g_ctfRigPath.size(), captureRegion.c_str(),
                    dest.m_X, dest.m_Y, dest.m_Z);
    }
    else if (g_ctfRigLeg >= 2)
    {
        if (enemy->carrier != g_playerSoldierForScripts)
        {
            if (g_ctfRigRuns >= 3) { g_ctfRigLeg = 4; g_autoWalk = false;
                checkpointf("CTFRIG t=%.1f: giving up after %d run(s) - the flag is free", t, g_ctfRigRuns);
                return; }
            checkpointf("CTFRIG t=%.1f: the flag is no longer carried by the player (%s) - restarting the run",
                        t, enemy->carrier ? "someone else" : "free");
            ++g_ctfRigRuns;
            g_ctfRigLeg = 0; g_ctfRigClock = 0.0f; g_autoWalk = false;
            return;
        }
    }
    if (g_ctfRigLeg == 2)
    {
        static float s_last2 = -100.0f;
        static Vector3 s_prevPos(0, 0, 0); static float s_progressClock = 0.0f;
        static int s_side = 0; static float s_sideUntil = -1.0f; static Vector3 s_sideTarget;
        if (g_ctfRigWp < g_ctfRigPath.size())
        {
            const Vector3& wp = g_ctfRigPath[g_ctfRigWp];
            const float dx = wp.m_X - soldier.position.m_X, dz = wp.m_Z - soldier.position.m_Z;
            if (dx * dx + dz * dz < 1.5f * 1.5f) { ++g_ctfRigWp; s_sideUntil = -1.0f; }
            s_progressClock += deltaSec;
            if (s_progressClock >= 1.0f)
            {
                if (s_sideUntil >= 0.0f && t > s_sideUntil) s_sideUntil = -1.0f;
                const float mdx = soldier.position.m_X - s_prevPos.m_X, mdz = soldier.position.m_Z - s_prevPos.m_Z;
                if (g_ctfDbg)
                    checkpointf("CTFRIG dbg t=%.1f moved %.2f m in 1 s (sideUntil %.1f), autoWalk %d target (%.1f,%.1f), vf %.2f vs %.2f grounded %d",
                                t, sqrtf(mdx * mdx + mdz * mdz), s_sideUntil, (int)g_autoWalk, g_autoWalkX, g_autoWalkZ,
                                soldier.velForward, soldier.velStrafe, (int)soldier.grounded);
                if (t > 1.0f && mdx * mdx + mdz * mdz < 0.09f && s_sideUntil < 0.0f)
                {
                    static const float kSide[4][2] = { { 8.0f, 0.0f }, { 0.0f, 8.0f }, { -8.0f, 0.0f }, { 0.0f, -8.0f } };
                    s_side = (s_side + 1) & 3;
                    s_sideTarget = Vector3(soldier.position.m_X + kSide[s_side][0], soldier.position.m_Y, soldier.position.m_Z + kSide[s_side][1]);
                    s_sideUntil = t + 1.5f;
                    checkpointf("CTFRIG t=%.1f: blocked at (%.1f,%.1f,%.1f) heading for waypoint %u - side-step to (%.1f,%.1f)",
                                t, soldier.position.m_X, soldier.position.m_Y, soldier.position.m_Z, (unsigned)g_ctfRigWp,
                                s_sideTarget.m_X, s_sideTarget.m_Z);
                }
                s_prevPos = soldier.position; s_progressClock = 0.0f;
            }
            const Vector3& goal = (s_sideUntil > t) ? s_sideTarget : wp;
            g_autoWalk = true;
            g_autoWalkX = goal.m_X;
            g_autoWalkZ = goal.m_Z;
        }
        else g_autoWalk = false;
        if (t - s_last2 >= 5.0f)
        {
            s_last2 = t;
            const float dx = g_autoWalkX - soldier.position.m_X, dz = g_autoWalkZ - soldier.position.m_Z;
            checkpointf("CTFRIG t=%.1f: carrying \"%s\" at (%.1f,%.1f,%.1f), waypoint %u/%u %.1f m ahead, alive %d vehicle %d",
                        t, enemy->name.c_str(), soldier.position.m_X, soldier.position.m_Y, soldier.position.m_Z,
                        (unsigned)g_ctfRigWp, (unsigned)g_ctfRigPath.size(), sqrtf(dx * dx + dz * dz),
                        (int)g_playerAliveForAI, g_playerVehicle);
        }
        if (CtfCharInRegion(g_playerSoldierForScripts, capIdx))
        {
            g_autoWalk = false;
            g_ctfRigLeg = 3;
            int s1 = (g_teams.size() > 1) ? g_teams[1].score : 0, s2 = (g_teams.size() > 2) ? g_teams[2].score : 0;
            checkpointf("CTFRIG t=%.1f: the player is INSIDE the capture region \"%s\" carrying \"%s\" - team scores %d/%d",
                        t, captureRegion.c_str(), enemy->name.c_str(), s1, s2);
        }
    }
    else if (g_ctfRigLeg == 3 && t > 0.0f)
    {
        static float s_last = -100.0f;
        static int s_score0 = -1;
        const int s1 = (g_teams.size() > 1) ? g_teams[1].score : 0;
        const int s2 = (g_teams.size() > 2) ? g_teams[2].score : 0;
        if (s_score0 < 0) s_score0 = s1 + s2;
        if (s1 + s2 > s_score0)
        {
            checkpointf("CTFRIG t=%.1f: CAPTURE - team scores %d/%d (was %d), the flag \"%s\" is back at its stand %s",
                        t, s1, s2, s_score0, enemy->name.c_str(),
                        enemy->carrier == nullptr ? "(free)" : "(still carried)");
            s_score0 = s1 + s2;
        }
        if (t - s_last >= 10.0f)
        {
            s_last = t;
            checkpointf("CTFRIG t=%.1f: scores %d/%d, flag \"%s\" carried by %s, player at (%.1f,%.1f,%.1f)",
                        t, s1, s2, enemy->name.c_str(), enemy->carrier ? "the player" : "nobody",
                        soldier.position.m_X, soldier.position.m_Y, soldier.position.m_Z);
        }
    }
}

static bool CtfHudFlagMode() { return g_ctfGameplayType == CTF_GP_1FLAG || g_ctfGameplayType == CTF_GP_2FLAG; }
