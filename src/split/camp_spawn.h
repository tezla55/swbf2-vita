#pragma once
struct CampPathPoint { uint32_t magic; Vector3 pos; float yaw; };
static const uint32_t CAMP_PATHPOINT_MAGIC = 0x50544850u;
static int Lua_GetTeamSize(lua_State* L)
{
    const int team = lua_isnumber(L, 1) ? (int)lua_tonumber(L, 1) : -1;
    int n = (g_playerTeamForScripts == team) ? 1 : 0;
    for (const AIUnitState& au : g_aiUnits) if (au.homeTeam == team) ++n;
    lua_pushnumber(L, (lua_Number)n);
    return 1;
}
static int Lua_GetPathPoint(lua_State* L)
{
    if (!lua_isstring(L, 1)) { lua_pushnil(L); return 1; }
    const std::string name = LowerStr(lua_tostring(L, 1));
    const int idx = lua_isnumber(L, 2) ? (int)lua_tonumber(L, 2) : 0;
    auto it = g_spawnPaths.find(name);
    if (it == g_spawnPaths.end() || it->second.empty())
    {
        checkpointf("CAMPSPAWN GetPathPoint(\"%s\", %d): no such path - nil", name.c_str(), idx);
        lua_pushnil(L); return 1;
    }
    const SpawnPathNode& n = it->second[(size_t)std::max(0, std::min(idx, (int)it->second.size() - 1))];
    checkpointf("CAMPSPAWN GetPathPoint(\"%s\", %d): %u node(s), using (%.1f,%.1f,%.1f)",
                name.c_str(), idx, (unsigned)it->second.size(), n.position.m_X, n.position.m_Y, n.position.m_Z);
    CampPathPoint* p = (CampPathPoint*)lua_newuserdata(L, sizeof(CampPathPoint));
    p->magic = CAMP_PATHPOINT_MAGIC; p->pos = n.position; p->yaw = n.yaw;
    return 1;
}
static bool CampReadPathPoint(lua_State* L, int i, Vector3& pos, float& yaw)
{
    if (lua_type(L, i) != LUA_TUSERDATA) return false;
    const CampPathPoint* p = (const CampPathPoint*)lua_touserdata(L, i);
    if (p == nullptr || p->magic != CAMP_PATHPOINT_MAGIC) return false;
    pos = p->pos; yaw = p->yaw; return true;
}
static int Lua_SpawnCharacter(lua_State* L)
{
    const int idx = lua_isnumber(L, 1) ? (int)lua_tonumber(L, 1) : -1;
    Vector3 pos; float yaw = 0.0f;
    if (idx < 1 || (size_t)(idx - 1) >= g_aiUnits.size() || !CampReadPathPoint(L, 2, pos, yaw) || g_placedForScripts == nullptr)
    {
        checkpointf("CAMPSPAWN SpawnCharacter(%d): not an AI character or no path point - ignored", idx);
        return 0;
    }
    const size_t ai = (size_t)(idx - 1);
    std::vector<PlacedInstance>& placed = const_cast<std::vector<PlacedInstance>&>(*g_placedForScripts);
    AIUnitState& au = g_aiUnits[ai];
    if (au.placedIndex >= placed.size()) return 0;
    if (au.life != AI_LIFE_ALIVE) RespawnAIUnit(ai, placed,  true);
    PlacedInstance& pi = placed[au.placedIndex];
    pi.position = pos; pi.rotation = ModelQuatFromFacingYaw(yaw);
    au.localPathValid = false; au.rwActive = false;
    checkpointf("CAMPSPAWN SpawnCharacter(%d) \"%s\" team %d at (%.1f, %.1f, %.1f)", idx, pi.unitClass.c_str(), au.homeTeam, pos.m_X, pos.m_Y, pos.m_Z);
    return 0;
}

static std::unordered_map<std::string, float> g_campClassMaxHealth;
static std::unordered_map<std::string, float> g_campClassLifeSpan;
static void CampSetAIUnitClass(size_t ai, const std::string& clsIn, std::vector<PlacedInstance>& placed)
{
    if (ai >= g_aiUnits.size()) return;
    AIUnitState& au = g_aiUnits[ai];
    if (au.placedIndex >= placed.size()) return;
    std::string cls = clsIn; for (char& c : cls) c = (char)tolower((unsigned char)c);
    auto bit = g_classBodyModel.find(cls);
    if (bit == g_classBodyModel.end())
    {
        checkpointf("CAMPCLASS unit %u -> \"%s\": no body loaded for that class - kept \"%s\"", (unsigned)ai, cls.c_str(), placed[au.placedIndex].unitClass.c_str());
        return;
    }
    PlacedInstance& pi = placed[au.placedIndex];
    pi.unitClass = cls;
    pi.modelIndex = bit->second;
    pi.isDroideka = (cls == "cis_inf_droideka");
    pi.animCharacterType = AnimCharacterTypeForClass(cls);
    auto wIt = g_unitClassWeapon.find(cls);
    pi.weaponIndex = (wIt != g_unitClassWeapon.end()) ? wIt->second : -1;
    pi.shieldWeaponIdx = -1;
    auto lit = g_unitClassLoadout.find(cls);
    if (lit != g_unitClassLoadout.end())
        for (int wIdx : lit->second.slotWeapon)
            if (wIdx >= 0 && (size_t)wIdx < g_weaponTable.size() && g_weaponTable[(size_t)wIdx].isShieldWeapon) { pi.shieldWeaponIdx = wIdx; break; }
    const float classHp = (lit != g_unitClassLoadout.end() && lit->second.classMaxHealth > 0.0f) ? lit->second.classMaxHealth : g_soldierMaxHealth;
    au.maxHealth = pi.isDroideka ? REAL_DROIDEKA_MAX_HEALTH : classHp;
    { auto ov = g_campClassMaxHealth.find(cls); if (ov != g_campClassMaxHealth.end()) au.maxHealth = ov->second; }
    checkpointf("CAMPCLASS unit %u is now \"%s\" (body %u, weapon %d, %.0f hp)", (unsigned)ai, cls.c_str(), (unsigned)pi.modelIndex, pi.weaponIndex, au.maxHealth);
}
static int Lua_SelectCharacterClass(lua_State* L)
{
    const int idx = lua_isnumber(L, 1) ? (int)lua_tonumber(L, 1) : -1;
    if (idx < 1 || (size_t)(idx - 1) >= g_aiUnits.size() || g_placedForScripts == nullptr)
    {
        checkpointf("CAMPCLASS SelectCharacterClass(%d): not an AI character - ignored", idx);
        return 0;
    }
    AIUnitState& au = g_aiUnits[(size_t)(idx - 1)];
    std::string cls;
    if (lua_type(L, 2) == LUA_TNUMBER)
    {
        const int ci = (int)lua_tonumber(L, 2);
        if (au.homeTeam >= 0 && (size_t)au.homeTeam < g_teams.size() && ci >= 0 && (size_t)ci < g_teams[(size_t)au.homeTeam].unitClasses.size())
            cls = g_teams[(size_t)au.homeTeam].unitClasses[(size_t)ci];
    }
    else if (lua_isstring(L, 2)) cls = lua_tostring(L, 2);
    if (cls.empty()) { checkpointf("CAMPCLASS SelectCharacterClass(%d): no such class - ignored", idx); return 0; }
    std::vector<PlacedInstance>& placed = const_cast<std::vector<PlacedInstance>&>(*g_placedForScripts);
    CampSetAIUnitClass((size_t)(idx - 1), cls, placed);
    return 0;
}
static int Lua_BatchChangeTeams(lua_State* L)
{
    const int from = lua_isnumber(L, 1) ? (int)lua_tonumber(L, 1) : -1;
    const int to = lua_isnumber(L, 2) ? (int)lua_tonumber(L, 2) : -1;
    const int want = lua_isnumber(L, 3) ? (int)lua_tonumber(L, 3) : 0;
    if (from < 0 || to < 0 || want <= 0 || g_placedForScripts == nullptr) return 0;
    std::vector<PlacedInstance>& placed = const_cast<std::vector<PlacedInstance>&>(*g_placedForScripts);
    int moved = 0;
    for (size_t i = 0; i < g_aiUnits.size() && moved < want; ++i)
    {
        AIUnitState& au = g_aiUnits[i];
        if (au.homeTeam != from) continue;
        au.homeTeam = to;
        if (au.placedIndex < placed.size() && placed[au.placedIndex].team == from) placed[au.placedIndex].team = to;
        ++moved;
    }
    checkpointf("CAMPCLASS BatchChangeTeams(%d -> %d, %d): %d member(s) moved", from, to, want, moved);
    return 0;
}
static bool g_campTeamIgnoreVehicles[16] = {};
static int Lua_ForceAIOutOfVehicles(lua_State* L)
{
    const int team = lua_isnumber(L, 1) ? (int)lua_tonumber(L, 1) : -1;
    if (team < 0 || team >= 16 || g_placedForScripts == nullptr) return 0;
    const bool on = lua_toboolean(L, 2) != 0;
    g_campTeamIgnoreVehicles[team] = on;
    std::vector<PlacedInstance>& placed = const_cast<std::vector<PlacedInstance>&>(*g_placedForScripts);
    int out = 0;
    for (size_t i = 0; i < g_aiUnits.size(); ++i)
    {
        AIUnitState& au = g_aiUnits[i];
        if (au.homeTeam != team) continue;
        au.vehicleThinkSec = on ? 1.0e9f : 0.0f;
        if (!on || au.vehicle < 0 || (size_t)au.vehicle >= g_vehicles.size() || au.placedIndex >= placed.size()) continue;
        VehicleState& v = g_vehicles[(size_t)au.vehicle];
        if (v.pilot == (int)i) v.pilot = -1;
        for (int g = 0; g < MAX_GUN_SEATS; ++g) if (v.gunner[g] == (int)i) v.gunner[g] = -1;
        if (v.placedIndex < placed.size())
        {
            auto dit = g_vehicleClassDefs.find(v.cls);
            const float r = (dit != g_vehicleClassDefs.end()) ? dit->second.hullRadius : 2.0f;
            const Vector3 vb = placed[v.placedIndex].position, rg = GetRight(v.yaw);
            placed[au.placedIndex].position = Vector3(vb.m_X - rg.m_X * (r + 1.2f), vb.m_Y, vb.m_Z - rg.m_Z * (r + 1.2f));
        }
        au.vehicle = -1; au.vehicleSeat = 0;
        PlacedInstance& pi = placed[au.placedIndex];
        pi.inVehicle = false; pi.riderVisible = false; pi.riderExposed = false;
        ++out;
    }
    checkpointf("CAMPCLASS ForceAIOutOfVehicles(%d, %d): %d unit(s) got out", team, (int)on, out);
    return 0;
}
static int Lua_SetClassProperty(lua_State* L)
{
    if (!lua_isstring(L, 1) || !lua_isstring(L, 2)) return 0;
    std::string cls = lua_tostring(L, 1); for (char& c : cls) c = (char)tolower((unsigned char)c);
    const std::string prop = lua_tostring(L, 2);
    const std::string val = (lua_type(L, 3) == LUA_TBOOLEAN) ? (lua_toboolean(L, 3) ? "1" : "0") : (lua_isstring(L, 3) ? lua_tostring(L, 3) : "");
    const float f = (float)atof(val.c_str());
    bool used = false;
    if (strcasecmp(prop.c_str(), "MaxHealth") == 0 && f > 0.0f)
    {
        g_campClassMaxHealth[cls] = f; used = true;
        auto lit = g_unitClassLoadout.find(cls);
        if (lit != g_unitClassLoadout.end()) lit->second.classMaxHealth = f;
        if (g_placedForScripts != nullptr)
            for (AIUnitState& au : g_aiUnits)
                if (au.placedIndex < g_placedForScripts->size() && (*g_placedForScripts)[au.placedIndex].unitClass == cls)
                { au.maxHealth = f; used = true; }
    }
    else if (strcasecmp(prop.c_str(), "LifeSpan") == 0)
    {
        g_campClassLifeSpan[cls] = f; used = true;
    }
    checkpointf("CAMPCLASS SetClassProperty(\"%s\", \"%s\", \"%s\")%s", cls.c_str(), prop.c_str(), val.c_str(),
                used ? "" : " - not a value the port reads (kept as the class's)");
    return 0;
}
static void CampApplyClassOverrides()
{
    for (const auto& kv : g_campClassMaxHealth)
    {
        auto lit = g_unitClassLoadout.find(kv.first);
        if (lit != g_unitClassLoadout.end()) { lit->second.classMaxHealth = kv.second; checkpointf("CAMPCLASS \"%s\" MaxHealth %.0f (SetClassProperty)", kv.first.c_str(), kv.second); }
    }
}
static void CampInstallClassNatives(lua_State* L)
{
    for (bool& b : g_campTeamIgnoreVehicles) b = false;
    g_campClassLifeSpan.clear(); g_campClassMaxHealth.clear();
    lua_register(L, "SelectCharacterClass", Lua_SelectCharacterClass);
    lua_register(L, "BatchChangeTeams", Lua_BatchChangeTeams);
    lua_register(L, "ForceAIOutOfVehicles", Lua_ForceAIOutOfVehicles);
    lua_register(L, "SetClassProperty", Lua_SetClassProperty);
}
