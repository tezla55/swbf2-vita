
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
    bool   assetsResolved = false;
    std::string classGeometry;
};

enum CtfGameplayType { CTF_GP_NONE = 0, CTF_GP_CAMPAIGN = 1, CTF_GP_1FLAG = 2, CTF_GP_2FLAG = 3 };
static std::vector<CtfFlagState> g_ctfFlags;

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
        return true;
    }
    return false;
}

static bool CtfCanInteract(void* h)
{
    Vector3 p; int t = 0; bool alive = false, inVeh = false;
    if (!CtfCharState(h, p, t, alive, inVeh)) return false;
    return alive && !inVeh;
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

static bool CtfRestBoneWorld(const ModelData& md, const std::string& bone, Vector3& pos, Vector4& rot)
{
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
static void CtfPlaceFlag(CtfFlagState& f, const Vector3& pos, const Vector4& rot, size_t model)
{
    if (f.placedIdx == SIZE_MAX || g_placedForScripts == nullptr) return;
    std::vector<PlacedInstance>& pl = const_cast<std::vector<PlacedInstance>&>(*g_placedForScripts);
    if (f.placedIdx >= pl.size()) return;
    pl[f.placedIdx].position = pos;

    static int s_fsOld = -1;
    if (s_fsOld < 0) { char ab[512] = {}; if (FILE* af = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t an = fread(ab, 1, sizeof(ab) - 1, af); ab[an] = 0; fclose(af); } s_fsOld = strstr(ab, "flagsinkold") ? 1 : 0; }
    if (!s_fsOld && f.carrier == nullptr && model == f.droppedModel && f.boundRadius > 0.0f) pl[f.placedIdx].position.m_Y += f.boundRadius - f.boundCenter.m_Y;
    pl[f.placedIdx].rotation = rot;
    if (model != MODEL_LOAD_FAILED) pl[f.placedIdx].modelIndex = model;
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
    if (g_missionLuaState != nullptr) CtfFireFlagEvent(g_onFlagResetRefs, "OnFlagReset", 1, (void*)(uintptr_t)(CtfFlagScriptIndex(f)), nullptr);
    checkpointf("CTF flag \"%s\" RESET to its stand (%.1f,%.1f,%.1f), %s", f.name.c_str(),
                f.startPos.m_X, f.startPos.m_Y, f.startPos.m_Z, why);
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
    checkpointf("CTF flag \"%s\" DROPPED at (%.1f,%.1f,%.1f) by his carrier (%s), returns in %.1f s",
                f.name.c_str(), dropPos.m_X, dropPos.m_Y, dropPos.m_Z, why, f.lifeTimer + 1.0f);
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
    if (inVehicle) return false;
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
    const float dx = pos.m_X - c.m_X, dz = pos.m_Z - c.m_Z, dy = cy - c.m_Y;
    if (dx * dx + dz * dz + dy * dy > reach * reach) return false;
    return CtfPickUp(f, who, pos, team, inVehicle);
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
            if (bm != g_classBodyModel.end() && bm->second < g_uniqueModelsForAnim->size() && CtfRestBoneWorld((*g_uniqueModelsForAnim)[bm->second], f.attachBone, bp, br))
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
        if (f.carrier == nullptr && g_playerSoldierState != nullptr && g_playerAliveForAI)
            CtfTryTouch(f, g_playerSoldierForScripts, g_playerSoldierState->position, g_playerTeamForScripts, g_playerVehicle >= 0);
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
                "class AllowTeamPickup %d, AllowAIPickup %d, class GeometryName \"%s\"",
                f.name.c_str(), className.c_str(), f.team, f.startPos.m_X, f.startPos.m_Y, f.startPos.m_Z,
                f.lifeSpan, f.carriedOffset.m_X, f.carriedOffset.m_Y, f.carriedOffset.m_Z,
                (int)f.allowTeamPickup, (int)f.allowAiPickup, f.classGeometry.c_str());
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
            f.name = r.name; f.lower = lower;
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

static float g_ctfRigClock = 0.0f;
static int   g_ctfRigLeg = 0;
static std::vector<Vector3> g_ctfRigPath;
static size_t g_ctfRigWp = 0;
static int   g_ctfRigOn = -1;
static int   g_ctfRigStandShot = 0;
static int   g_ctfRigRuns = 0;

static void CtfRigTick(PlayerSoldierState& soldier, float deltaSec,
                       const TerrainData& terrainData, const std::vector<ModelData>& uniqueModels)
{    if (g_ctfRigOn < 0)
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
        if (g_ctfRigStandShot == 2) { g_autoWalk = false; soldier.position.m_X = enemy->startPos.m_X + 4.0f; soldier.position.m_Z = enemy->startPos.m_Z + 4.0f; soldier.yaw = atan2f(4.0f, 4.0f) + 0.35f; soldier.pitch = -0.15f; g_ctfRigLeg = 5; }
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
