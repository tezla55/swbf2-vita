
static combo::Runner g_comboRun;
static std::vector<float> g_comboDurs;
static uint32_t g_comboDurKey = 0;
static std::string g_comboDurChar;
static bool ComboOldToken()
{
    static int s_read = -1;
    if (s_read < 0)
    {
        s_read = 0;
        char b[256] = {};
        if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); if (strstr(b, "comboold")) s_read = 1; }
    }
    return s_read == 1;
}
static bool EmpSlideOldToken()
{
    static int s = -1;
    if (s < 0)
    {
        s = 0;
        char b[512] = {};
        if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); }
        if (strstr(b, "empold")) s = 1;
    }
    return s == 1;
}
static bool EmpSlideDebugToken()
{
    static int s = -1;
    if (s < 0)
    {
        s = 0;
        char b[512] = {};
        if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); }
        if (strstr(b, "empslide")) s = 1;
    }
    return s == 1;
}
static const float* ComboDurations(const WeaponStats& w, const std::string& character, int& n)
{
    uint32_t key = 0;
    for (size_t i = 0; i < w.name.size(); ++i) key = key * 131u + (unsigned char)w.name[i];
    key = key * 131u + (uint32_t)w.jedi.states.size();
    if (key != g_comboDurKey || character != g_comboDurChar)
    {
        g_comboDurKey = key; g_comboDurChar = character;
        g_comboDurs.assign(w.jedi.states.size(), 0.4f);
        for (size_t i = 0; i < w.jedi.states.size(); ++i)
        {
            const combo::State& st = w.jedi.states[i];
            if (st.anim.empty()) continue;
            MeleeState ms; ms.anim = st.anim;
            const ResolvedAnim* clip = MeleeClipFor(character, w, ms);
            if (clip != nullptr && clip->frames > 0) g_comboDurs[i] = (float)clip->frames / 30.0f;
        }
    }
    n = (int)g_comboDurs.size();
    return g_comboDurs.data();
}
struct PlayerComboIn
{
    bool down[combo::B_COUNT] = {};
    unsigned posture = combo::P_STAND;
    int soldierState = 0;
    float thrust = 0.0f, thrustAngDeg = 0.0f;
    float energyNow = 0.0f, vertSpeed = 0.0f, dt = 0.0f;
    float velX = 0.0f, velZ = 0.0f;
    Vector3 pos; float bodyYaw = 0.0f; int team = 0;
};
struct PlayerComboRun
{
    int st = -1;
    float t = 0.0f, animLen = 0.0f, postureT = 0.0f;
    unsigned lastPosture = 0;
    int latched = -1; float latchAt = -1.0f;
    bool prevDown[combo::B_COUNT] = {};
    float downT[combo::B_COUNT] = {};
    int swTested = 0, swHits = 0; bool swSeen[8] = {};
    struct MeleeHitRec { std::string id; int attack = -1; int objs[8] = {}; int n = 0; };
    MeleeHitRec hitRecs[8]; int hitRecN = 0;
    bool bladeValid[4] = {}; Vector3 bladeP[4], bladeD[4]; int bladeCount = 0;
    uint32_t serial = 0;
    bool energyOverride = false; float energyRate = 0.0f, energySpend = 0.0f;
    bool lockJump = false, lockCrouch = false, lockSprint = false;
    bool lockAll = false;
    bool deflect = false; float defMin = 0.0f, defMax = 0.0f;
    std::string anim;
    Vector3 pos; float yaw = 0.0f;
    Vector3 entryPos;
    bool aligned = false; float turnFactor = 1.0f;
    bool move = false; float moveFwd = 0.0f, moveSide = 0.0f;
    bool restartPending = false;
    float clipOffset = 0.0f;
    uint32_t deflects = 0;
};
static PlayerComboRun g_pc;
struct SaberSound { const char* prop; float gain, pitch; const char* samples[5]; };
static const SaberSound kSaberSounds[] = {
    { "saber_swing", 0.8f, 1.05f, { "ltsaberswing02", "ltsaberswing03" } },
    { "saber_attack_three", 0.8f, 1.05f, { "ltsaberswingdbl01" } },
    { "saber_double", 0.8f, 1.05f, { "saber_double", "ltsaberswing01", "ltsaberswing04", "ltsaberswing06", "ltsaberswingdbl01" } },
    { "saber_triple", 0.8f, 1.05f, { "saber_triple" } },
    { "imp_weap_lightsabre_block", 0.6f, 1.15f, { "ltsaberswing03", "ltsaberswing05" } },
    { "imp_weap_lightsabre_deflect", 1.0f, 1.0f, { "saber_deflect01", "saber_deflect02", "saber_deflect03" } },
    { "imp_weap_lightsabre_hit", 1.0f, 1.0f, { "saber_deflect01", "saber_deflect02", "saber_deflect03" } },
    { "saber_throw", 0.6f, 1.05f, { "saber_throw" } },
    { "wampa_impact", 1.0f, 1.0f, { "mvt_wookiee_Snow_lgBF_01", "mvt_wookiee_Snow_lgBF_01", "mvt_wookiee_Snow_smBF" } },
};
static void PlaySaberSound(const std::string& prop)
{
    for (const SaberSound& ss : kSaberSounds)
    {
        if (strcasecmp(prop.c_str(), ss.prop) != 0) continue;
        int n = 0; while (n < 5 && ss.samples[n] != nullptr) ++n;
        auto it = g_soundClipIndexByName.find(ss.samples[rand() % n]);
        if (it == g_soundClipIndexByName.end()) { static int s_miss = 0; if (++s_miss <= 5) checkpointf("HEROES sound \"%s\": sample not loaded", ss.prop); return; }
        PlaySoundClip(it->second, ss.gain, SOUND_OWNER_PLAYER_THROW, ss.pitch);
        return;
    }
}
static bool PlayerDeflects(const Vector3& from)
{
    if (g_pc.st < 0 || !g_pc.deflect) return false;
    const float dx = from.m_X - g_pc.pos.m_X, dz = from.m_Z - g_pc.pos.m_Z;
    float a = (atan2f(-dx, -dz) - g_pc.yaw) * 57.29578f;
    while (a > 180.0f) a -= 360.0f;
    while (a < -180.0f) a += 360.0f;
    if (!PlayerComboAngleIn(a, g_pc.defMin, g_pc.defMax)) return false;
    if (++g_pc.deflects <= 20 || g_pc.deflects % 50 == 0) checkpointf("HEROES deflected a shot (%.0f deg off the facing, #%u)", a, g_pc.deflects);
    PlaySaberSound("imp_weap_lightsabre_deflect");
    return true;
}
static bool MeleeTokenSet(const char* tok)
{
    static std::string s_b; static bool s_read = false;
    if (!s_read) { s_read = true; char b[512] = {}; if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); s_b.assign(b, n); fclose(f); } }
    return s_b.find(tok) != std::string::npos;
}
static bool MeleeWalkOldToken() { return MeleeTokenSet("meleewalkold"); }
static bool MeleeSlideOldToken() { return MeleeTokenSet("meleeslideold"); }
static bool AiDeflectOldToken()
{
    static int s = -1;
    if (s < 0) { s = 0; char b[512] = {}; if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); if (strstr(b, "aideflectold")) s = 1; } }
    return s == 1;
}
static const combo::State* AiDeflectState(const WeaponStats& w)
{
    for (const combo::State& js : w.jedi.states) if (js.deflect.on && js.name == "DEFLECT") return &js;
    return nullptr;
}
static bool AiDeflects(size_t ui, const Vector3& from, const std::vector<PlacedInstance>& placedRef, const Vector3& listener)
{
    if (AiDeflectOldToken() || ui >= g_aiUnits.size()) return false;
    const AIUnitState& au = g_aiUnits[ui];
    if (!au.aiDeflect || au.meleeState >= 0 || au.life != AI_LIFE_ALIVE || au.placedIndex >= placedRef.size()) return false;
    const PlacedInstance& pi = placedRef[au.placedIndex];
    if (pi.weaponIndex < 0 || (size_t)pi.weaponIndex >= g_weaponTable.size()) return false;
    const combo::State* ds = AiDeflectState(g_weaponTable[(size_t)pi.weaponIndex]);
    if (ds == nullptr) return false;
    const float yaw = 2.0f * atan2f(pi.rotation.m_Y, pi.rotation.m_W) - 3.14159265f;
    const float dx = from.m_X - pi.position.m_X, dz = from.m_Z - pi.position.m_Z;
    float a = (atan2f(-dx, -dz) - yaw) * 57.29578f;
    while (a > 180.0f) a -= 360.0f;
    while (a < -180.0f) a += 360.0f;
    if (!PlayerComboAngleIn(a, ds->deflect.angMin, ds->deflect.angMax)) return false;
    static uint32_t s_n = 0;
    if (++s_n <= 10 || s_n % 100 == 0) checkpointf("AIDEFLECT #%u AI %u \"%s\" deflected a shot (%.0f deg off the facing)", s_n, (unsigned)ui, pi.unitClass.c_str(), a);
    const float lx = pi.position.m_X - listener.m_X, lz = pi.position.m_Z - listener.m_Z, ld = sqrtf(lx * lx + lz * lz);
    if (ld < 60.0f) PlaySaberSound("imp_weap_lightsabre_deflect");
    return true;
}
static SaberBlade g_playerBlade;
static SaberBlade g_playerBlades[4];
static int g_playerBladeCount = 0;
static bool SaberDbgToken() { return SaberTokenRead("saberdbg") != 0; }
static bool MaulDmgToken() { return SaberTokenRead("mauldmg") != 0; }
static bool MaulOldToken() { return SaberTokenRead("maulold") != 0; }
static bool g_playerOffhandHeld = false;
struct SaberThrow { bool active = false; float t = 0.0f; Vector3 origin, dir, turn, pos; int hits[16] = {}; int hitN = 0; float hitFrac = 1.0f;
                    Vector3 prevPos;
                    bool hasRot = false; Vector4 rot0 = Vector4(0.0f, 0.0f, 0.0f, 1.0f); Vector3 axis = Vector3(0.0f, 1.0f, 0.0f); float omega = 4.0f * 6.2831853f; };
static SaberThrow g_saberThrow;
static Vector4 SaberThrowRot(const SaberThrow& th)
{
    const float h = 0.5f * th.omega * th.t, sh = sinf(h);
    const Vector4 spin(th.axis.m_X * sh, th.axis.m_Y * sh, th.axis.m_Z * sh, cosf(h));
    return QuatMultiply(spin, th.rot0);
}
static int SaberThrowEdges(const SaberThrow& th, const WeaponStats& w, const std::vector<ModelData>& models, Vector3* outA, Vector3* outD,
                           float* outLen, const char** outTex, float* outWid, int maxOut)
{
    if (!th.hasRot || w.modelIndex >= models.size()) return 0;
    const ModelData& wm = models[w.modelIndex];
    const Vector4 R = SaberThrowRot(th);
    int n = 0;
    for (const MeleeEdge& e : w.saberEdges)
    {
        if (n >= maxOut || !e.modelName.empty() || !e.bone.empty() || e.firePoint.empty()) continue;
        for (size_t i = 0; i < wm.hardpoints.size(); ++i)
            if (strcasecmp(wm.hardpoints[i].first.c_str(), e.firePoint.c_str()) == 0)
            {
                const Vector3 off = QuatRotateVector(R, wm.hardpoints[i].second);
                const Vector4 hr = i < wm.hardpointRot.size() ? wm.hardpointRot[i] : Vector4(0.0f, 0.0f, 0.0f, 1.0f);
                outA[n] = Vector3(th.pos.m_X + off.m_X, th.pos.m_Y + off.m_Y, th.pos.m_Z + off.m_Z);
                outD[n] = QuatRotateVector(QuatMultiply(R, hr), Vector3(0.0f, 0.0f, 1.0f));
                outLen[n] = e.length; outTex[n] = e.texture.c_str(); outWid[n] = e.width;
                ++n; break;
            }
    }
    return n;
}
static std::string ComboCharacterFor(const std::string& cls)
{
    auto it = g_unitClassAnimName.find(cls);
    if (it != g_unitClassAnimName.end() && !it->second.empty()) return it->second;
    return AnimCharacterTypeForClass(cls);
}

static bool PlayerComboAngleIn(float a, float lo, float hi)
{
    for (float k = -360.0f; k <= 360.0f; k += 360.0f) if (a + k >= lo && a + k <= hi) return true;
    return false;
}
static bool PlayerComboOp(char op, float v, float ref)
{
    switch (op) { case '>': return v > ref; case '<': return v < ref; case 'g': return v >= ref; case 'l': return v <= ref; default: return true; }
}
static bool AiSalvoOldToken()
{
    static int s = -1;
    if (s < 0) { s = 0; char tb[512] = {}; if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(tb, 1, sizeof(tb) - 1, f); tb[n] = 0; fclose(f); s = strstr(tb, "aisalvoold") != nullptr; } }
    return s == 1;
}
static bool CrowdNadeOldToken()
{
    static int s = -1;
    if (s < 0) { s = 0; char tb[512] = {}; if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(tb, 1, sizeof(tb) - 1, f); tb[n] = 0; fclose(f); s = strstr(tb, "crowdnadeold") != nullptr; } }
    return s == 1;
}
static bool NadeWindowOldToken()
{
    static int s = -1;
    if (s < 0) { s = 0; char tb[512] = {}; if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(tb, 1, sizeof(tb) - 1, f); tb[n] = 0; fclose(f); s = strstr(tb, "nadewindowold") != nullptr; } }
    return s == 1;
}
static bool NadeOrderOldToken()
{
    static int s = -1;
    if (s < 0) { s = 0; char tb[512] = {}; if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(tb, 1, sizeof(tb) - 1, f); tb[n] = 0; fclose(f); s = strstr(tb, "nadeorderold") != nullptr; } }
    return s == 1;
}
static float AiFloatSkill01(int team)
{
    return AiFloatSkill(team == g_playerTeam || !IsHostile(g_playerTeam, team));
}
static bool MeleeExpOldToken()
{
    static int s = -1;
    if (s < 0) { s = 0; char tb[512] = {}; if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(tb, 1, sizeof(tb) - 1, f); tb[n] = 0; fclose(f); s = strstr(tb, "meleeexpold") != nullptr; } }
    return s == 1;
}
static Vector3 g_playerMeleePushPending(0.0f, 0.0f, 0.0f);
static int g_meleePushTrace = -1; static float g_meleePushTraceT = 0.0f;
static bool MeleePushTraceToken()
{
    static int s = -1;
    if (s < 0) { s = 0; char b[512] = {}; if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); if (strstr(b, "meleepushtrace")) s = 1; } }
    return s == 1;
}
static bool MeleePushOldToken()
{
    static int s = -1;
    if (s < 0) { s = 0; char b[512] = {}; if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); if (strstr(b, "meleepushold")) s = 1; } }
    return s == 1;
}
static void MeleePushAI(AIUnitState& au, PlacedInstance& pi, const Vector3& swing, float push)
{
    if (push <= 0.0f || MeleePushOldToken() || pi.isDroideka) return;
    if (au.thrown) return;
    float vx = au.pushVelX, vy = au.pushVelY, vz = au.pushVelZ;
    const float dot = vx * swing.m_X + vy * swing.m_Y + vz * swing.m_Z;
    if (dot < 0.0f) { vx -= swing.m_X * dot * 0.5f; vy -= swing.m_Y * dot * 0.5f; vz -= swing.m_Z * dot * 0.5f; }
    vx += swing.m_X * push; vy += swing.m_Y * push; vz += swing.m_Z * push;
    const bool air = au.jumpLeg || (au.flyer && au.airborne);
    if (air ? push > 5.0f : (vx * vx + vy * vy + vz * vz) > 64.0f)
    {
        au.pushVelX = vx; au.pushVelY = fmaxf(vy, 0.0f); au.pushVelZ = vz;
        AIBeginThrown(au, pi, Vector3(vx, vy, vz));
        if (au.pushVelY <= 0.0f) au.pushVelY = -0.01f;
        static int s_mp = 0;
        if (MeleePushTraceToken() && ++s_mp <= 30) { g_meleePushTrace = (int)(&au - g_aiUnits.data()); g_meleePushTraceT = 0.0f;
            checkpointf("MELEEPUSH u%d \"%s\" push %.0f -> vel (%.1f,%.1f,%.1f) at (%.1f,%.1f,%.1f)", g_meleePushTrace, pi.unitClass.c_str(), push, vx, vy, vz, pi.position.m_X, pi.position.m_Y, pi.position.m_Z); }
    }
    else if (push > 2.0f) { au.chokeTimer = fmaxf(au.chokeTimer, air ? 1.0f : 0.5f); if (!PushNoChokeOld()) au.chokeAnim = false; }
}
static bool OffhandSlotIsHoldPower(const std::string& cls, int slot)
{
    auto lit = g_unitClassLoadout.find(cls);
    if (lit == g_unitClassLoadout.end() || slot < 0 || (size_t)slot >= lit->second.slotWeapon.size()) return false;
    const int wi = lit->second.slotWeapon[(size_t)slot];
    if (wi < 0 || (size_t)wi >= g_weaponTable.size()) return false;
    const WeaponStats& w = g_weaponTable[(size_t)wi];
    return (w.isAreaEffect && w.aeHold) || (w.ordIsEmitter && !w.triggerSingle);
}
static bool HoldRetryOldToken() { return MeleeTokenSet("holdretryold"); }
static Vector3 g_knockFrom; static float g_knockT = 0.0f, g_knockUp = 0.0f, g_knockMax = 0.0f; static bool g_knockOn = false;
static void MeleePushPlayer(const Vector3& swing, float push)
{
    if (push <= 0.0f || MeleePushOldToken()) return;
    g_playerMeleePushPending.m_X += swing.m_X * push;
    g_playerMeleePushPending.m_Z += swing.m_Z * push;
}
static void MeleeRadSwingEnd();
static void PlayerComboEnter(const WeaponStats& w, int idx, const std::string& character, float carried = 0.0f)
{
    const int prevSt = g_pc.st;
    const float prevT = g_pc.t;
    const std::string prevAnim = g_pc.anim;
    if (MaulDmgToken() && prevSt >= 0 && (size_t)prevSt < w.jedi.states.size())
    {
        const combo::State& ps = w.jedi.states[(size_t)prevSt];
        if (!ps.attacks.empty())
        {
            checkpointf("MAULDMG swing %s t_end=%.2f attacks=%u windows_open=%d hits=%d %s", ps.name.c_str(), prevT,
                        (unsigned)ps.attacks.size(), g_pc.swTested, g_pc.swHits, g_pc.swHits > 0 ? "HIT" : "MISS");
            for (size_t ai2 = 0; ai2 < ps.attacks.size(); ++ai2)
            {
                const combo::Attack& a2 = ps.attacks[ai2];
                checkpointf("MAULDMG   attack %u edge=%d dmg=%.0f t0=%.3f t1=%.3f len=%.2f wid=%.2f fromEdge=%d seen=%d",
                            (unsigned)ai2, a2.edge, a2.damage, a2.t0.At(g_pc.animLen, prevT), a2.t1.At(g_pc.animLen, prevT),
                            a2.length, a2.width, (int)a2.lengthFromEdge, (int)(ai2 < 8 && g_pc.swSeen[ai2]));
            }
        }
    }
    MeleeRadSwingEnd();
    g_pc.entryPos = g_pc.pos;
    g_pc.st = idx; g_pc.t = carried; g_pc.latched = -1; g_pc.latchAt = -1.0f; g_pc.bladeCount = 0; for (int k = 0; k < 4; ++k) g_pc.bladeValid[k] = false; ++g_pc.serial;
    if (idx >= 0 && (size_t)idx < w.jedi.states.size() && w.jedi.states[(size_t)idx].playExplosion && w.meleeExplosion.valid
        && g_placedForScripts != nullptr && !MeleeExpOldToken())
    {
        const RealExplosion& rx = w.meleeExplosion;
        WeaponStats xw = w;
        xw.explImpact = rx; xw.explExpire = RealExplosion(); xw.hasExplosion = true;
        xw.explDamage = rx.damage; xw.explRadiusInner = rx.dmgRadiusInner; xw.explRadiusOuter = rx.dmgRadiusOuter;
        xw.explPersonScale = rx.personScale; xw.explDroidScale = rx.droidScale; xw.explVehicleScale = rx.vehicleScale;
        xw.explBuildingScale = rx.buildingScale; xw.explPush = rx.push; xw.explPushRadius = rx.pushRadiusOuter;
        Vector3 at = g_pc.pos; at.m_Y += 0.2f;
        g_blastByPlayer = true;
        ApplyRealExplosion(at, xw, const_cast<std::vector<PlacedInstance>&>(*g_placedForScripts), SIZE_MAX, true);
        g_blastByPlayer = false;
        checkpointf("MELEEEXP player state %s: explosion damage %.0f at (%.1f,%.1f,%.1f)", w.jedi.states[(size_t)idx].name.c_str(),
                    rx.damage, at.m_X, at.m_Y, at.m_Z);
    }
    {
        int keep = 0;
        for (int k = 0; k < g_pc.hitRecN; ++k)
        {
            bool keepIt = false;
            if (!MaulOldToken() && !g_pc.hitRecs[k].id.empty() && idx >= 0 && (size_t)idx < w.jedi.states.size())
                for (const combo::Attack& na : w.jedi.states[(size_t)idx].attacks)
                    if (!na.id.empty() && na.id == g_pc.hitRecs[k].id) { keepIt = true; break; }
            if (keepIt) g_pc.hitRecs[keep++] = g_pc.hitRecs[k];
        }
        g_pc.hitRecN = keep;
    }
    g_pc.animLen = 0.0f; g_pc.anim.clear();
    g_pc.clipOffset = 0.0f;
    if (idx < 0 || (size_t)idx >= w.jedi.states.size()) return;
    const combo::State& st = w.jedi.states[(size_t)idx];
    if (!st.restart && prevSt >= 0 && !prevAnim.empty() && prevAnim == st.anim) g_pc.clipOffset = prevT;
    g_pc.restartPending = st.restart;
    if (idx != w.jedi.idle)
    {
        std::string baseAnim = !st.anim.empty() ? st.anim : (!st.animLower.empty() ? st.animLower : st.animUpper);
        for (const char* suf : { "_upper", "_lower" })
        {
            const size_t n = strlen(suf);
            if (baseAnim.size() > n && baseAnim.compare(baseAnim.size() - n, n, suf) == 0) { baseAnim.erase(baseAnim.size() - n); break; }
        }
        g_pc.anim = baseAnim;
    }
    if (!st.sound.empty()) PlaySaberSound(st.sound);
    if (!st.anim.empty())
    {
        MeleeState ms; ms.anim = st.anim;
        const ResolvedAnim* clip = MeleeClipFor(character, w, ms);
        g_pc.animLen = clip != nullptr ? (float)clip->frames / 30.0f : 0.0f;
        {
            int nd = 0; ComboDurations(w, character, nd);
            if (idx >= 0 && idx < nd) g_comboDurs[(size_t)idx] = g_pc.animLen;
        }
        if (clip == nullptr && !st.anim.empty())
        {
            static int s_clipMissLog = 0;
            if (++s_clipMissLog <= 12)
            {
                AnimPosture mp; std::string ma; MeleeSplitAnim(st.anim, mp, ma);
                const int mwt = AnimWeaponTypeForWeapon(w);
                const std::string mch = character.empty() ? "human" : character;
                const std::string base = mch + "_" + kAnimWeaponName[mwt] + "_" + kAnimPostureName[mp] + "_" + ma;
                checkpointf("HEROES clip MISS \"%s\": state %s char \"%s\" wt %s posture %s base \"%s\" banks %u",
                            st.anim.c_str(), st.name.c_str(), mch.c_str(), kAnimWeaponName[mwt], kAnimPostureName[mp],
                            base.c_str(), (unsigned)g_animBanks.size());
                for (const AnimationBank* mb : g_animBanks)
                    for (const char* suf : { "_full", "_upper", "_lower", "" })
                    {
                        const std::string full = base + suf;
                        uint32_t mf = 0, mbn = 0;
                        if (mb->GetAnimationMetadata(CRC::CalcLowerCRC(full.c_str()), mf, mbn) && mf > 0)
                            checkpointf("  HEROES clip MISS: a bank HAS \"%s\" (%u frames)", full.c_str(), mf);
                    }
            }
        }
    }
    static uint32_t s_n = 0;
    if (++s_n <= 40 || s_n % 100 == 0) checkpointf("HEROES combo -> %s (clip \"%s\" %.2f s)", st.name.c_str(), st.anim.c_str(), g_pc.animLen);
}
static bool AiEdgeOldToken()
{
    static int s = -1;
    if (s < 0) { s = 0; char b[256] = {}; if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); if (strstr(b, "aiedgeold")) s = 1; } }
    return s == 1;
}
static unsigned SaberOnMaskForState(const WeaponStats& w, int st)
{
    if (GrievOldToken() || st < 0 || (size_t)st >= w.jedi.states.size()) return 0xfu;
    return (~w.jedi.states[(size_t)st].saberOffMask) & 0xfu;
}
static unsigned SaberOnMaskForStateName(const WeaponStats& w, const std::string& name)
{
    if (GrievOldToken()) return 0xfu;
    for (size_t i = 0; i < w.jedi.states.size(); ++i) if (w.jedi.states[i].name == name) return (~w.jedi.states[i].saberOffMask) & 0xfu;
    return 0xfu;
}
static bool HeroFfFriendlyAllowed()
{
    if (g_heroFfOldDbg) return false;
    return g_map.mode == "eli";
}
static const float HERO_FF_SAME_TEAM_SCALE = 1.0f;
static bool SaberWorldOldToken()
{
    static int s = -1;
    if (s < 0) { s = 0; char b[512] = {}; if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); if (strstr(b, "saberworldold")) s = 1; } }
    return s == 1;
}
static bool AiHeroWorldOldToken() { return AutotestHas("aiheroworldold"); }
static uint32_t g_aiHeroVehHits = 0, g_aiHeroBldHits = 0;
static float g_aiHeroWorldDamage = 0.0f;
static int SaberWorldTargetHit(size_t hitPlaced, int team, const WeaponStats& w, float baseDamage,
                               const PlacedInstance& hp, std::vector<PlacedInstance>& placedRef, bool isThrow,
                               int attackerAi = -1)
{
    if (hp.isVehicle)
    {
        int vi = -1;
        for (size_t i = 0; i < g_vehicles.size(); ++i) if (g_vehicles[i].placedIndex == hitPlaced && g_vehicles[i].alive) { vi = (int)i; break; }
        if (vi < 0) return 0;
        VehicleState& v = g_vehicles[(size_t)vi];
        const int vteam = v.team;
        const bool hostile = IsHostile(team, vteam);
        if (!hostile && !(vteam >= 1 && HeroFfFriendlyAllowed())) return -1;
        const float dmg = baseDamage * (isThrow ? (v.isTurret ? w.ordBuildingScale : w.ordVehicleScale)
                                                : (v.isTurret ? w.meleeBuildingScale : w.meleeVehicleScale));
        const char* who = "?";
        if (attackerAi >= 0 && (size_t)attackerAi < g_aiUnits.size() && g_aiUnits[(size_t)attackerAi].placedIndex < placedRef.size())
            who = placedRef[g_aiUnits[(size_t)attackerAi].placedIndex].unitClass.c_str();
        if (attackerAi >= 0)
            checkpointf("AIHEROMELEE AI %d (%s) %s hit VEHICLE %d \"%s\" team %d for %.0f (scale %.2f) hp %.0f -> %.0f",
                        attackerAi, who, isThrow ? "throw" : "swing", vi, v.cls.c_str(), vteam, dmg,
                        isThrow ? (v.isTurret ? w.ordBuildingScale : w.ordVehicleScale) : (v.isTurret ? w.meleeBuildingScale : w.meleeVehicleScale),
                        v.hitPoints, fmaxf(0.0f, v.hitPoints - dmg));
        else
            checkpointf("HEROES saber %s hit VEHICLE %d \"%s\" team %d for %.0f (scale %.2f) hp %.0f -> %.0f",
                        isThrow ? "throw" : "swing", vi, v.cls.c_str(), vteam, dmg,
                        isThrow ? (v.isTurret ? w.ordBuildingScale : w.ordVehicleScale) : (v.isTurret ? w.meleeBuildingScale : w.meleeVehicleScale),
                        v.hitPoints, fmaxf(0.0f, v.hitPoints - dmg));
        if (attackerAi >= 0) { g_damageByAi = attackerAi; ++g_aiHeroVehHits; g_aiHeroWorldDamage += dmg; }
        const int savedShooter = g_vehicleShooter;
        if (!SeatDeathOldToken()) g_vehicleShooter = attackerAi >= 0 ? attackerAi : -1;
        ApplyDamageToVehicle((size_t)vi, dmg, placedRef, w.name.c_str());
        g_vehicleShooter = savedShooter;
        if (attackerAi >= 0) g_damageByAi = -2;
        if (attackerAi < 0)
        {
            PlayerHitMarker(vteam, false);
            PlaySaberSound("imp_weap_lightsabre_hit");
        }
        return 1;
    }
    const float dmg = baseDamage * (isThrow ? w.ordBuildingScale : w.meleeBuildingScale);
    if (dmg <= 0.0f) return -1;
    const bool hostile = IsHostile(team, hp.team);
    if (!hostile && !(hp.team >= 1 && HeroFfFriendlyAllowed())) return -1;
    if (!ApplyPlacedDestructibleDamage(hitPlaced, dmg, team, w.name.c_str())) return 0;
    if (attackerAi >= 0)
    {
        const char* who = "?";
        if ((size_t)attackerAi < g_aiUnits.size() && g_aiUnits[(size_t)attackerAi].placedIndex < placedRef.size())
            who = placedRef[g_aiUnits[(size_t)attackerAi].placedIndex].unitClass.c_str();
        checkpointf("AIHEROMELEE AI %d (%s) %s hit BUILDING \"%s\" team %d for %.0f at placed #%u", attackerAi,
                    who, isThrow ? "throw" : "swing", hp.unitClass.c_str(), hp.team, dmg, (unsigned)hitPlaced);
    }
    else
        checkpointf("HEROES saber %s hit BUILDING \"%s\" team %d for %.0f at placed #%u", isThrow ? "throw" : "swing",
                    hp.unitClass.c_str(), hp.team, dmg, (unsigned)hitPlaced);
    if (attackerAi >= 0) ++g_aiHeroBldHits;
    if (attackerAi < 0)
    {
        PlayerHitMarker(hp.team, false);
        PlaySaberSound("imp_weap_lightsabre_hit");
    }
    return 1;
}

static bool PlayerSoldierStateOldToken() { return MeleeTokenSet("sabermissold"); }
static void UpdateRetailPlayerSoldierState(int& state, float& stateT, bool& fallArmed,
                                           bool grounded, float velY, bool rolling, bool sprinting, bool crouching, float dt)
{
    stateT += dt;
    if (state == 4 || state == 8)
    {
        if (grounded && stateT > 0.3f) { state = 0; stateT = 0.0f; }
        return;
    }
    if (!grounded)
    {
        if (velY > 0.0f) { state = 4; stateT = 0.0f; return; }
        if (!fallArmed) { fallArmed = true; stateT = 0.0f; }
        else if (stateT > 1.0f) { state = 8; stateT = 0.0f; }
        return;
    }
    fallArmed = false;
    const int want = rolling ? 5 : sprinting ? 3 : crouching ? 1 : 0;
    if (want != state) { state = want; stateT = 0.0f; }
}

struct MeleeHitBody { int kind; Vector3 c; float r, halfH; };
static bool MeleeRadOldToken() { return MeleeTokenSet("meleeradold"); }
static float MeleeBodyScaleOf(const std::string& cls)
{
    auto lit = g_unitClassLoadout.find(cls);
    return lit != g_unitClassLoadout.end() ? lit->second.collisionRootScale : 1.0f;
}
static int MeleeOrdnanceBodies(const Vector3& feet, const Vector4& rot, float s, bool crouch, MeleeHitBody out[3])
{
    const float headR = fmaxf(s, 1.0f) * 0.17f;
    const float torsoR = 0.4f * s;
    const Vector3 f = QuatRotateVector(rot, Vector3(0.0f, 0.0f, 1.0f));
    if (crouch)
    {
        out[0] = { 0, Vector3(feet.m_X + f.m_X * 0.25f, feet.m_Y + s * 1.2f, feet.m_Z + f.m_Z * 0.25f), headR, 0.0f };
        out[1] = { 0, Vector3(feet.m_X, feet.m_Y + s * 0.7f, feet.m_Z), torsoR, 0.0f };
        out[2] = { 1, Vector3(feet.m_X, feet.m_Y + s * 0.35f, feet.m_Z), 0.35f, 0.35f * s };
        return 3;
    }
    out[0] = { 0, Vector3(feet.m_X + f.m_X * 0.16f, feet.m_Y + s * 1.65f, feet.m_Z + f.m_Z * 0.16f), headR, 0.0f };
    out[1] = { 0, Vector3(feet.m_X, feet.m_Y + s * 1.15f, feet.m_Z), torsoR, 0.0f };
    out[2] = { 1, Vector3(feet.m_X, feet.m_Y + s * 0.55f, feet.m_Z), 0.35f, 0.55f * s };
    return 3;
}
static float MeleeSegCylDist2(const Vector3& p, const Vector3& q, const MeleeHitBody& b, float grow)
{
    const float R = b.r + grow, H = b.halfH + grow;
    auto d2 = [&](float t) -> float
    {
        const float x = p.m_X + (q.m_X - p.m_X) * t - b.c.m_X;
        const float z = p.m_Z + (q.m_Z - p.m_Z) * t - b.c.m_Z;
        const float y = fabsf(p.m_Y + (q.m_Y - p.m_Y) * t - b.c.m_Y);
        const float dxz = sqrtf(x * x + z * z) - R, dy = y - H;
        return (dxz > 0.0f ? dxz * dxz : 0.0f) + (dy > 0.0f ? dy * dy : 0.0f);
    };
    float lo = 0.0f, hi = 1.0f;
    for (int i = 0; i < 24; ++i)
    {
        const float m1 = lo + (hi - lo) * (1.0f / 3.0f), m2 = hi - (hi - lo) * (1.0f / 3.0f);
        if (d2(m1) <= d2(m2)) hi = m2; else lo = m1;
    }
    return d2(0.5f * (lo + hi));
}
static bool MeleeBladeHitsSoldier(const Vector3 segs[][2], int nSeg, const Vector3& feet, const Vector4& rot,
                                  float scale, bool crouch, float width)
{
    if (nSeg <= 0) return false;
    MeleeHitBody b[3];
    const int nb = MeleeOrdnanceBodies(feet, rot, scale, crouch, b);
    for (int k = 0; k < nSeg; ++k)
        for (int j = 0; j < nb; ++j)
        {
            if (b[j].kind == 0)
            {
                const float r = b[j].r + width;
                if (MeleeSegSegDist2(segs[k][0], segs[k][1], b[j].c, b[j].c) <= r * r) return true;
            }
            else if (MeleeSegCylDist2(segs[k][0], segs[k][1], b[j], width) <= 0.0f) return true;
        }
    return false;
}
static float MeleeAttackLen(const WeaponStats& w, float len, bool fromEdge, int edge)
{
    if (!fromEdge) return len;
    size_t e = (edge >= 0 && (size_t)edge < w.saberEdges.size()) ? (size_t)edge : 0;
    return (e < w.saberEdges.size() ? w.saberEdges[e].length : 1.0f) * len;
}
static float MeleeAttackWid(const WeaponStats& w, float wid, bool fromEdge, int edge)
{
    if (!fromEdge) return wid;
    size_t e = (edge >= 0 && (size_t)edge < w.saberEdges.size()) ? (size_t)edge : 0;
    return (e < w.saberEdges.size() ? w.saberEdges[e].width : 0.08f) * wid;
}
static int g_meleeRadSwings = 0, g_meleeRadLanded = 0;
static void MeleeRadSwingEnd()
{
    if (MeleeTokenSet("meleerad") && g_pc.swTested > 0)
    {
        ++g_meleeRadSwings; if (g_pc.swHits > 0) ++g_meleeRadLanded;
        if (g_meleeRadSwings % 25 == 0)
            checkpointf("MELEERAD %d swings: %d landed (%d %%)", g_meleeRadSwings, g_meleeRadLanded,
                        (int)((100 * g_meleeRadLanded) / g_meleeRadSwings));
    }
    g_pc.swTested = 0; g_pc.swHits = 0;
    for (int k = 0; k < 8; ++k) g_pc.swSeen[k] = false;
}

static void PlayerComboTick(const WeaponStats& w, const PlayerComboIn& in, const std::string& character,
                            std::vector<PlacedInstance>& placedRef, const std::vector<ModelData>& uniqueModels, size_t bodyModel)
{
    const combo::Combo& cb = w.jedi;
    g_pc.energySpend = 0.0f;
    if (cb.idle < 0) { g_pc.st = -1; return; }
    const bool g_comboOld = ComboOldToken();
    if (g_pc.st < 0 || (size_t)g_pc.st >= cb.states.size())
    {
        PlayerComboEnter(w, cb.idle, character);
        if (!g_comboOld) g_comboRun.Reset();
    }
    bool press[combo::B_COUNT], release[combo::B_COUNT];
    for (int b = 0; b < combo::B_COUNT; ++b)
    {
        press[b] = in.down[b] && !g_pc.prevDown[b];
        release[b] = !in.down[b] && g_pc.prevDown[b];
        g_pc.downT[b] = in.down[b] ? g_pc.downT[b] + in.dt : 0.0f;
    }
    if (in.posture != g_pc.lastPosture) { g_pc.lastPosture = in.posture; g_pc.postureT = 0.0f; } else g_pc.postureT += in.dt;
    if (!g_comboOld && (g_comboRun.state != g_pc.st || g_comboRun.state < 0))
    {
        g_comboRun.state = g_pc.st; g_comboRun.timer = g_pc.t; g_comboRun.prevState = -1; g_comboRun.prevDuration = 0.0f;
        g_comboRun.animatedMove = (g_pc.st >= 0 && (size_t)g_pc.st < cb.states.size()) && cb.states[(size_t)g_pc.st].animatedMove;
    }
    g_pc.t += in.dt;

    const combo::State& st = cb.states[(size_t)g_pc.st];
    const int stAtStart = g_pc.st;
    const bool endless = st.duration.set && st.duration.v <= 0.0f;
    const float clipLeft = (g_pc.animLen > g_pc.clipOffset) ? g_pc.animLen - g_pc.clipOffset : 0.0f;
    const float oldStateLen = st.duration.set ? (endless ? 1e9f : st.duration.At(g_pc.animLen, 0.0f))
                                              : (g_pc.animLen > 0.0f ? (clipLeft > 0.02f ? clipLeft : g_pc.animLen) : 0.4f);
    int ndur = 0; const float* durs = ComboDurations(w, character, ndur);
    float retailLen = combo::Runner::StateLength(cb, stAtStart, durs, ndur, 0.4f);
    if (retailLen <= 0.0f) retailLen = 1e9f;
    const float stateLen = g_comboOld ? oldStateLen : retailLen;
    auto buttonOk = [&](const combo::Cond& c) -> bool
    {
        if (c.pressedMask || c.releasedMask) { for (int b = 1; b < combo::B_COUNT; ++b) if (press[b]) return true; return false; }
        if (c.button == combo::B_NONE) return true;
        const int b = c.button;
        if (b <= 0 || b >= combo::B_COUNT) return true;
        switch (c.mode)
        {
            case combo::BM_PRESS: return press[b];
            case combo::BM_RELEASE: return release[b];
            case combo::BM_DOWN: return in.down[b];
            case combo::BM_UP: return !in.down[b];
            case combo::BM_HOLD: return in.down[b] && g_pc.downT[b] >= 0.3f;
            case combo::BM_TAP: return release[b] && g_pc.downT[b] < 0.3f;
            default: return press[b];
        }
    };
    auto groupOk = [&](const combo::Cond& c) -> bool
    {
        if (g_pc.t < c.tStart.At(g_pc.animLen, stateLen)) return false;
        if (c.tEnd.set && g_pc.t > c.tEnd.At(g_pc.animLen, stateLen)) return false;
        if (c.postures != 0 && (c.postures & in.posture) == 0) return false;
        if (c.energyOp && !PlayerComboOp(c.energyOp, in.energyNow, c.energy)) return false;
        if (c.thrustOp && !PlayerComboOp(c.thrustOp, in.thrust, c.thrust)) return false;
        if (c.hasAngle && (in.thrust < 0.1f || !PlayerComboAngleIn(in.thrustAngDeg, c.angMin, c.angMax))) return false;
        if (c.velYOp && !PlayerComboOp(c.velYOp, in.vertSpeed, c.velY)) return false;
        if (c.tipOp && !PlayerComboOp(c.tipOp, g_pc.postureT, c.timeInPosture)) return false;
        return buttonOk(c);
    };
    int go = -1;
    if (g_comboOld)
    {
        for (size_t i = 0; i < st.transitions.size() && go < 0; ++i)
        {
            const combo::Transition& tr = st.transitions[i];
            if (tr.groups.empty() || (g_pc.latched >= 0 && g_pc.latched <= (int)i)) continue;
            if (tr.energyCost > 0.0f && in.energyNow < tr.energyCost) continue;
            for (const combo::Cond& c : tr.groups)
            {
                if (!groupOk(c)) continue;
                const float at = c.hasBreak ? c.brk.At(g_pc.animLen, stateLen) : stateLen;
                if (g_pc.t >= at) go = (int)i;
                else if (g_pc.latched < 0 || (int)i < g_pc.latched) { g_pc.latched = (int)i; g_pc.latchAt = at; }
                break;
            }
        }
        if (go < 0 && g_pc.latched >= 0 && g_pc.t >= g_pc.latchAt) go = g_pc.latched;
        if (st.mustShowOneFrame && g_pc.t < (1.0f / 30.0f)) { go = -1; g_pc.latched = -1; }
        if (go < 0 && g_pc.t >= stateLen)
        {
            if (g_pc.latched >= 0) go = g_pc.latched;
            else for (size_t i = 0; i < st.transitions.size(); ++i) if (st.transitions[i].groups.empty()) { go = (int)i; break; }
            if (go < 0) { PlayerComboEnter(w, cb.idle, character); go = -2; }
        }
    }
    else
    {
        combo::Snapshot s;
        for (int b = 1; b < combo::B_COUNT; ++b) s.down[b] = in.down[b];
        s.soldierState = (unsigned)in.soldierState;
        s.soldierStateTime = g_pc.postureT;
        s.energyNow = in.energyNow;
        s.thrust = in.thrust; s.thrustAngDeg = in.thrustAngDeg;
        s.velLocalX = in.velX; s.velYLocal = in.vertSpeed; s.velLocalZ = in.velZ;
        s.dt = in.dt;
        combo::Step steps[8];
        const int nSteps = g_comboRun.Tick(cb, durs, ndur, s, steps, 8);
        g_pc.energySpend += g_comboRun.energySpent; g_comboRun.energySpent = 0.0f;
        for (int k = 0; k < nSteps; ++k)
        {
            static uint32_t s_seq = 0;
            if (++s_seq <= 600)
                checkpointf("COMBOEVAL %.2f s: %s -> %s at %.2f s%s", g_pc.t,
                            cb.states[(size_t)steps[k].from].name.c_str(), cb.states[(size_t)steps[k].to].name.c_str(),
                            steps[k].at, steps[k].overtime ? " (overtime tail)" : "");
            PlayerComboEnter(w, steps[k].to, character, steps[k].timerAfter);
        }
        g_pc.t = g_comboRun.timer;
        if (nSteps > 0) { go = steps[nSteps - 1].to; g_pc.latched = -1; }
    }

    g_pc.energyOverride = st.hasEnergyRestore && !st.energyFromSoldier;
    g_pc.energyRate = st.energyRestore;
    const bool lockNow = st.inputLockSec >= 0.0f && (st.inputLockSec == 0.0f || g_pc.t <= st.inputLockSec);
    bool all = false, exJump = false, exCrouch = false, exSprint = false;
    for (const std::string& l : st.inputLock)
    {
        if (strcasecmp(l.c_str(), "All") == 0) all = true;
        else if (strcasecmp(l.c_str(), "!Jump") == 0) exJump = true;
        else if (strcasecmp(l.c_str(), "!Crouch") == 0) exCrouch = true;
        else if (strcasecmp(l.c_str(), "!Sprint") == 0) exSprint = true;
        else if (strcasecmp(l.c_str(), "Jump") == 0) exJump = false;
    }
    auto locks = [&](const char* n, bool ex) { if (!lockNow) return false; if (all) return !ex;
        for (const std::string& l : st.inputLock) if (strcasecmp(l.c_str(), n) == 0) return true; return false; };
    g_pc.lockJump = locks("Jump", exJump); g_pc.lockCrouch = locks("Crouch", exCrouch); g_pc.lockSprint = locks("Sprint", exSprint);
    g_pc.lockAll = lockNow && all;
    g_pc.deflect = st.deflect.on; g_pc.defMin = st.deflect.angMin; g_pc.defMax = st.deflect.angMax;
    g_pc.pos = in.pos; g_pc.yaw = in.bodyYaw;
    g_pc.aligned = st.alignedToThrust && g_pc.st != cb.idle;
    g_pc.turnFactor = st.turnFactor >= 0.0f ? st.turnFactor : 1.0f;
    g_pc.move = st.animatedMove && g_pc.st != cb.idle && !(st.until && groupOk(st.untilCond));
    {
        const float rel = in.thrustAngDeg * 0.017453293f;
        g_pc.moveFwd = st.velZ + st.velFromThrust * in.thrust * cosf(rel);
        g_pc.moveSide = st.velX + st.velFromStrafe * in.thrust * sinf(rel);
    }

    if (!st.attacks.empty() && bodyModel < uniqueModels.size())
    {
        PlacedInstance me; me.position = in.pos; me.rotation = ModelQuatFromFacingYaw(in.bodyYaw); me.team = in.team;
        SaberBlade blades[4];
        const int nBlades = MeleeBladeEdges(me, uniqueModels[bodyModel], w.modelIndex < uniqueModels.size() ? &uniqueModels[w.modelIndex] : nullptr, w, blades, 4,
                                            SaberOnMaskForState(w, g_pc.st), true);
        const float prevT = g_pc.t - in.dt;
        for (size_t ai2 = 0; ai2 < st.attacks.size(); ++ai2)
        {
            const combo::Attack& a = st.attacks[ai2];
            const float t0 = a.t0.At(g_pc.animLen, stateLen), t1 = a.t1.At(g_pc.animLen, stateLen);
            if (nBlades == 0 || g_pc.t < t0 || prevT > t1) continue;
            if (ai2 < 8 && !g_pc.swSeen[ai2]) { g_pc.swSeen[ai2] = true; ++g_pc.swTested; }
            int e0 = (a.edge >= 0 && a.edge < nBlades) ? a.edge : 0;
            int e1 = (a.edge >= 0 && a.edge < nBlades) ? a.edge + 1 : nBlades;
            if (!GrievOldToken() && a.edge >= 0)
            {
                e0 = e1 = 0;
                for (int k = 0; k < nBlades; ++k) if (blades[k].edge == a.edge) { e0 = k; e1 = k + 1; break; }
            }
            const bool radOld = MeleeRadOldToken();
            const float width = radOld ? a.width : MeleeAttackWid(w, a.width, a.widthFromEdge, a.edge);
            const float len = (radOld ? a.length : MeleeAttackLen(w, a.length, a.lengthFromEdge, a.edge)) + 0.2f + (radOld ? 0.0f : width);
            const float back = 0.2f + (radOld ? 0.0f : width);
            Vector3 segs[8][2]; int nSeg = 0;
            auto addSeg = [&](const Vector3& p, const Vector3& d)
            {
                if (nSeg >= 8) return;
                segs[nSeg][0] = Vector3(p.m_X - back * d.m_X, p.m_Y - back * d.m_Y, p.m_Z - back * d.m_Z);
                segs[nSeg][1] = Vector3(segs[nSeg][0].m_X + len * d.m_X, segs[nSeg][0].m_Y + len * d.m_Y, segs[nSeg][0].m_Z + len * d.m_Z);
                ++nSeg;
            };
            for (int e = e0; e < e1; ++e)
            {
                Vector3 d(blades[e].b.m_X - blades[e].a.m_X, blades[e].b.m_Y - blades[e].a.m_Y, blades[e].b.m_Z - blades[e].a.m_Z);
                const float dl = sqrtf(d.m_X * d.m_X + d.m_Y * d.m_Y + d.m_Z * d.m_Z);
                if (dl < 1e-4f) continue;
                d = Vector3(d.m_X / dl, d.m_Y / dl, d.m_Z / dl);
                addSeg(blades[e].a, d);
                if (e < g_pc.bladeCount && g_pc.bladeValid[e])
                {
                    Vector3 mp((blades[e].a.m_X + g_pc.bladeP[e].m_X) * 0.5f, (blades[e].a.m_Y + g_pc.bladeP[e].m_Y) * 0.5f, (blades[e].a.m_Z + g_pc.bladeP[e].m_Z) * 0.5f);
                    Vector3 md(d.m_X + g_pc.bladeD[e].m_X, d.m_Y + g_pc.bladeD[e].m_Y, d.m_Z + g_pc.bladeD[e].m_Z);
                    const float ml = sqrtf(md.m_X * md.m_X + md.m_Y * md.m_Y + md.m_Z * md.m_Z);
                    if (ml > 1e-4f) addSeg(mp, Vector3(md.m_X / ml, md.m_Y / ml, md.m_Z / ml));
                }
            }
            const float reach = 0.4f + a.width;
            int ri = -1;
            {
                const bool oldRule = MaulOldToken();
                const std::string keyId = oldRule ? std::string() : a.id;
                const int keyIdx = oldRule ? -1 : (int)ai2;
                for (int k = 0; k < g_pc.hitRecN; ++k)
                    if (g_pc.hitRecs[k].id == keyId && g_pc.hitRecs[k].attack == keyIdx) { ri = k; break; }
                if (ri < 0 && g_pc.hitRecN < 8)
                {
                    ri = g_pc.hitRecN++;
                    g_pc.hitRecs[ri].id = keyId;
                    g_pc.hitRecs[ri].attack = keyIdx;
                    g_pc.hitRecs[ri].n = 0;
                }
            }
            if (ri < 0) continue;
            for (size_t oi = 0; oi < g_aiUnits.size(); ++oi)
            {
                const AIUnitState& o = g_aiUnits[oi];
                if (o.life != AI_LIFE_ALIVE || o.placedIndex >= placedRef.size()) continue;
                const PlacedInstance& op = placedRef[o.placedIndex];
                if (op.inVehicle && !op.riderExposed && !SeatDeathOldToken()) continue;
                const bool hostile = IsHostile(in.team, op.team);
                const bool friendly = op.team >= 1 && !hostile;
                if (!hostile && !(friendly && HeroFfFriendlyAllowed())) continue;
                bool seen = false; for (int k = 0; k < g_pc.hitRecs[ri].n; ++k) if (g_pc.hitRecs[ri].objs[k] == (int)oi) seen = true;
                if (seen) continue;
                const Vector3 lo(op.position.m_X, op.position.m_Y + 0.4f, op.position.m_Z), hi(op.position.m_X, op.position.m_Y + 1.45f, op.position.m_Z);
                const bool hit = radOld
                    ? [&]{ float d2 = 1e18f; for (int k = 0; k < nSeg; ++k) d2 = fminf(d2, MeleeSegSegDist2(segs[k][0], segs[k][1], lo, hi)); return d2 <= reach * reach; }()
                    : MeleeBladeHitsSoldier(segs, nSeg, op.position, op.rotation, MeleeBodyScaleOf(op.unitClass),
                                            o.currentPose == AIPOSE_CROUCH, width);
                float dmin2 = 1e18f;
                if (MeleeTokenSet("macetrace"))
                    for (int k = 0; k < nSeg; ++k) dmin2 = fminf(dmin2, MeleeSegSegDist2(segs[k][0], segs[k][1], lo, hi));
                if (!hit && dmin2 < 16.0f && MeleeTokenSet("macetrace"))
                {
                    static int s_mt = 0;
                    if (++s_mt <= 400)
                        checkpointf("MACETRACE %s attack %u t %.2f win %.2f..%.2f posture %d tgt AI %u \"%s\" dist %.3f reach %.2f (Radius: width %.2f scale %.2f crouch %d) nSeg %d player (%.2f,%.2f,%.2f) tgt (%.2f,%.2f,%.2f)",
                                    st.name.c_str(), (unsigned)ai2, g_pc.t, t0, t1, (int)in.posture, (unsigned)oi, op.unitClass.c_str(),
                                    sqrtf(dmin2), reach, width, MeleeBodyScaleOf(op.unitClass), (int)(o.currentPose == AIPOSE_CROUCH), nSeg,
                                    in.pos.m_X, in.pos.m_Y, in.pos.m_Z,
                                    op.position.m_X, op.position.m_Y, op.position.m_Z);
                }
                if (!hit) continue;
                if (g_pc.hitRecs[ri].n < 8) g_pc.hitRecs[ri].objs[g_pc.hitRecs[ri].n++] = (int)oi;
                if (!MeleeTokenSet("saberblockold") && AiDeflects(oi, in.pos, placedRef, in.pos))
                { checkpointf("SABERBLOCK AI %u \"%s\" blocked the player's %s", (unsigned)oi, op.unitClass.c_str(), st.name.c_str()); continue; }
                ++g_pc.swHits;
                const float dmg = a.damage * (op.isDroideka ? 1.0f : w.meleePersonScale) * (friendly ? HERO_FF_SAME_TEAM_SCALE : 1.0f);
                const float hpBefore = o.health;
                checkpointf("HEROES saber %s hit AI %u for %.0f (edge %d, weapon \"%s\" scale %.2f) target \"%s\" hp %.0f/%.0f%s", st.name.c_str(), (unsigned)oi, dmg, a.edge,
                            w.name.c_str(), w.meleePersonScale, op.unitClass.c_str(), o.health, o.maxHealth, friendly ? " FRIENDLY" : "");
                {
                    const bool wampa = strcasecmp(w.meleeHitSound.c_str(), "wampa_impact") == 0;
                    const bool have = wampa && g_soundClipIndexByName.count("mvt_wookiee_Snow_lgBF_01") != 0;
                    PlaySaberSound(have ? std::string("wampa_impact") : std::string("imp_weap_lightsabre_hit"));
                }
                PlayerHitMarker(op.team, false);
                g_damageByPlayer = true;
                g_damageSource = w.name.c_str();
                ApplyDamageToAIUnit(oi, dmg, placedRef);
                g_damageSource = nullptr;
                g_damageByPlayer = false;
                MeleePushAI(g_aiUnits[oi], placedRef[g_aiUnits[oi].placedIndex], QuatRotateVector(ModelQuatFromFacingYaw(in.bodyYaw), Vector3(0.0f, 0.0f, 1.0f)), a.push);
                if (MaulDmgToken())
                    checkpointf("MAULDMG hit %s edge=%d dmg=%.0f target \"%s\" hp %.0f -> %.0f", st.name.c_str(), a.edge, dmg,
                                op.unitClass.c_str(), hpBefore, g_aiUnits[oi].health);
            }
            if (!SaberWorldOldToken())
            {
                size_t hitPlaced = SIZE_MAX;
                float bestHit = 1e9f;
                for (int k = 0; k < nSeg; ++k)
                {
                    const Vector3 d(segs[k][1].m_X - segs[k][0].m_X, segs[k][1].m_Y - segs[k][0].m_Y, segs[k][1].m_Z - segs[k][0].m_Z);
                    const float dl = sqrtf(d.m_X * d.m_X + d.m_Y * d.m_Y + d.m_Z * d.m_Z);
                    if (dl < 0.05f) continue;
                    float hd = dl; Vector3 hpt; size_t hpIdx = SIZE_MAX;
                    if (!FireRayHitTest(segs[k][0], Vector3(d.m_X / dl, d.m_Y / dl, d.m_Z / dl), dl,
                                        uniqueModels, placedRef, hd, hpt, SIZE_MAX, true, &hpIdx)) continue;
                    if (hpIdx != SIZE_MAX && hd < bestHit) { bestHit = hd; hitPlaced = hpIdx; }
                }
                if (hitPlaced != SIZE_MAX && hitPlaced < placedRef.size())
                {
                    const PlacedInstance& wpi = placedRef[hitPlaced];
                    int id = 0;
                    if (wpi.isVehicle)
                    {
                        int vi = -1;
                        for (size_t i = 0; i < g_vehicles.size(); ++i)
                            if (g_vehicles[i].placedIndex == hitPlaced && g_vehicles[i].alive) { vi = (int)i; break; }
                        if (vi >= 0) id = -(2 + vi);
                    }
                    else
                    {
                        const int di = DestructibleIndexForPlaced(hitPlaced);
                        if (di >= 0) id = -(1000 + di);
                    }
                    bool seen = false;
                    for (int k = 0; k < g_pc.hitRecs[ri].n; ++k) if (g_pc.hitRecs[ri].objs[k] == id) seen = true;
                    if (id != 0 && !seen && g_pc.hitRecs[ri].n < 8)
                    {
                        g_pc.hitRecs[ri].objs[g_pc.hitRecs[ri].n++] = id;
                        SaberWorldTargetHit(hitPlaced, in.team, w, a.damage, wpi, placedRef, false);
                    }
                }
            }
        }
        g_pc.bladeCount = nBlades;
        for (int k = 0; k < 4; ++k)
        {
            g_pc.bladeValid[k] = k < nBlades;
            if (k < nBlades)
            {
                g_pc.bladeP[k] = blades[k].a;
                g_pc.bladeD[k] = Vector3(blades[k].b.m_X - blades[k].a.m_X, blades[k].b.m_Y - blades[k].a.m_Y, blades[k].b.m_Z - blades[k].a.m_Z);
                const float dl = sqrtf(g_pc.bladeD[k].m_X * g_pc.bladeD[k].m_X + g_pc.bladeD[k].m_Y * g_pc.bladeD[k].m_Y + g_pc.bladeD[k].m_Z * g_pc.bladeD[k].m_Z);
                if (dl > 1e-4f) g_pc.bladeD[k] = Vector3(g_pc.bladeD[k].m_X / dl, g_pc.bladeD[k].m_Y / dl, g_pc.bladeD[k].m_Z / dl);
            }
        }
    }
    for (int b = 0; b < combo::B_COUNT; ++b) g_pc.prevDown[b] = in.down[b];
    if (go != -1 && g_pc.move && g_pc.st >= 0)
    {
        static uint32_t s_ln = 0;
        const float ddx = in.pos.m_X - g_pc.entryPos.m_X, ddz = in.pos.m_Z - g_pc.entryPos.m_Z;
        if (++s_ln <= 12) checkpointf("HEROES lunge %s: %.2f m along the facing, %.2f across (thrust %.2f)", st.name.c_str(),
            -ddx * sinf(in.bodyYaw) - ddz * cosf(in.bodyYaw), ddx * cosf(in.bodyYaw) - ddz * sinf(in.bodyYaw), in.thrust);
    }
    if (g_comboOld && go >= 0)
    {
        const combo::Transition& tr = st.transitions[(size_t)go];
        g_pc.energySpend += tr.energyCost;
        PlayerComboEnter(w, tr.to >= 0 ? tr.to : cb.idle, character);
    }
}

struct PlanVehBox;
static bool AIStraightWalkClear(const Vector3& from, const Vector3& to, const std::vector<ModelData>& uniqueModels,
    const std::vector<PlacedInstance>& placedRef, size_t selfIndex, float* outBlockDist, const std::vector<PlanVehBox>* vehBoxes, int ignoreVeh);
static bool MeleeJumpOldToken()
{
    static int s = -1;
    if (s < 0) { s = 0; char b[512] = {}; if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); if (strstr(b, "meleejumpold")) s = 1; } }
    return s == 1;
}
static bool WampaJumpArmOldToken() { return MeleeTokenSet("wampajumparmold"); }
static bool WampaJumpLifeOldToken() { return MeleeTokenSet("wampajumplifeold"); }
static bool EngageOldToken() { return MeleeTokenSet("mlengoff"); }
static bool JumpGateOldToken() { return MeleeTokenSet("mljgoff"); }
static bool HuntBalToken() { return MeleeTokenSet("huntbal"); }
static bool WampaTraceToken() { return MeleeTokenSet("wampatrace"); }
static int WampaTraceUnit()
{
    static int s = -3;
    if (s == -3)
    {
        s = -2;
        char b[512] = {}; size_t n = 0;
        if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); }
        if (const char* p = strstr(b, "wampatrace=")) s = atoi(p + 11);
    }
    return s;
}
static int g_wampaTraceUnit = -3;
static bool WampaTraceIs(int ui, const std::string& cls)
{
    if (!WampaTraceToken() || cls.find("wampa") == std::string::npos) return false;
    if (g_wampaTraceUnit == -3)
    {
        g_wampaTraceUnit = WampaTraceUnit();
        if (g_wampaTraceUnit == -2) g_wampaTraceUnit = ui;
        checkpointf("WAMPATRACE unit %d (class \"%s\")", g_wampaTraceUnit, cls.c_str());
    }
    return g_wampaTraceUnit == ui;
}
static int MeleeStateNamed(const WeaponStats& w, const char* name)
{
    for (size_t i = 0; i < w.combo.states.size(); ++i) if (w.combo.states[i].name == name) return (int)i;
    return -1;
}
static bool WampaPressOldToken()
{
    static int s = -1;
    if (s < 0) { s = 0; char b[512] = {}; if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); if (strstr(b, "wampapressold")) s = 1; } }
    return s == 1;
}
static void MeleeEnterState(AIUnitState& au, const PlacedInstance& pi, const WeaponStats& w, int idx, bool fromIdle,
                            const Vector3& playerPos)
{
    const std::string prevAnim = (au.meleeState >= 0 && (size_t)au.meleeState < w.combo.states.size())
        ? w.combo.states[(size_t)au.meleeState].anim : std::string();
    au.meleePrevState = au.meleeState;
    au.meleePrevDur = au.meleeStateLen;
    au.meleeState = idx;
    au.meleeStateClock = 0.0f;
    au.meleeFireQueued = false;
    au.meleeFireTarget = -2;
    au.meleeHitN = 0;
    au.meleeBladeValid = false;
    if (idx < 0) { au.meleeStateLen = 0.0f; return; }
    const MeleeState& st = w.combo.states[(size_t)idx];
    if (fromIdle || st.restart || (!WampaPressOldToken() && prevAnim != st.anim)) { au.meleeAnimClock = 0.0f; au.animLastCRC = 0; }
    if (!MeleeExpOldToken() && !MeleeJumpOldToken() && w.meleeExplosion.valid && g_placedForScripts != nullptr)
        for (const combo::State& js : w.jedi.states)
            if (js.name == st.name && js.playExplosion)
            {
                const RealExplosion& rx = w.meleeExplosion;
                WeaponStats xw = w;
                xw.explImpact = rx; xw.explExpire = RealExplosion(); xw.hasExplosion = true;
                xw.explDamage = rx.damage; xw.explRadiusInner = rx.dmgRadiusInner; xw.explRadiusOuter = rx.dmgRadiusOuter;
                xw.explPersonScale = rx.personScale; xw.explDroidScale = rx.droidScale; xw.explVehicleScale = rx.vehicleScale;
                xw.explBuildingScale = rx.buildingScale; xw.explPush = rx.push; xw.explPushRadius = rx.pushRadiusOuter;
                Vector3 at = pi.position; at.m_Y += 0.2f;
                ApplyRealExplosion(at, xw, const_cast<std::vector<PlacedInstance>&>(*g_placedForScripts), (size_t)(&au - g_aiUnits.data()), false);
                checkpointf("MELEEEXP AI %u \"%s\" state %s: explosion damage %.0f", (unsigned)(&au - g_aiUnits.data()), pi.unitClass.c_str(), st.name.c_str(), rx.damage);
                break;
            }
    if (fromIdle) { static uint32_t s_swings = 0; ++s_swings; if (s_swings <= 5 || s_swings % 50 == 0) checkpointf("MELEE swing #%u by %s", s_swings, pi.unitClass.c_str()); }
    const ResolvedAnim* clip = MeleeClipFor(pi.animCharacterType, w, st);
    au.meleeAnimLen = clip != nullptr ? (float)clip->frames / 30.0f   : 0.0f;
    au.meleeStateLen = st.duration > 0.0f ? (st.durationFromAnim ? st.duration * au.meleeAnimLen : st.duration) : au.meleeAnimLen;
    if (g_heroAiDiag) checkpointf("MELEE ENTER u%u \"%s\" state %s (%d) fromIdle %d clip %.2f s anim \"%s\" t %.2f", (unsigned)(&au - g_aiUnits.data()), pi.unitClass.c_str(), st.name.c_str(), idx, (int)fromIdle, au.meleeAnimLen, st.anim.c_str(), g_aiClock);
    if (st.swingSound)
    {
        const float dx = pi.position.m_X - playerPos.m_X, dy = pi.position.m_Y - playerPos.m_Y, dz = pi.position.m_Z - playerPos.m_Z;
        PlayRealThrowSoundFrom(sqrtf(dx * dx + dy * dy + dz * dz), SOUND_OWNER_NONE);
    }
}
static void MeleeFirePress(AIUnitState& au, const PlacedInstance& pi, const WeaponStats& w, const Vector3& playerPos)
{
    if (w.combo.start < 0) return;
    if (au.meleeState < 0) { MeleeEnterState(au, pi, w, w.combo.start, true, playerPos); return; }
    const MeleeState& st = w.combo.states[(size_t)au.meleeState];
    const float len = au.meleeStateLen;
    const float winEnd = g_meleePrevOld ? len - st.fireEndFromEnd : len + st.fireEndFromEnd;
    const float at = (!WampaPressOldToken() && st.fireBreak < 0.0f) ? len : st.fireBreak;
    auto pressFor = [&](int target, float when) { au.meleeFireQueued = true; au.meleeFireTarget = target; au.meleeFireAt = when; };
    if (st.onFire != -2 && au.meleeStateClock >= st.fireStart && au.meleeStateClock <= winEnd)
    { pressFor(st.onFire >= 0 ? st.onFire : w.combo.start, at); return; }
    if (g_meleePrevOld) return;
    if (au.meleePrevState >= 0 && (size_t)au.meleePrevState < w.combo.states.size())
    {
        const MeleeState& ps = w.combo.states[(size_t)au.meleePrevState];
        const float t2 = au.meleePrevDur + au.meleeStateClock;
        if (ps.onFire != -2 && t2 >= ps.fireStart && t2 <= au.meleePrevDur + ps.fireEndFromEnd)
            pressFor(ps.onFire >= 0 ? ps.onFire : w.combo.start, 0.0f);
    }
}
static void MeleeAiFirePress(AIUnitState& au, const PlacedInstance& pi, const WeaponStats& w, const Vector3& playerPos, float skill01)
{
    if (WampaPressOldToken()) { MeleeFirePress(au, pi, w, playerPos); return; }
    if (g_aiClock < au.meleePressWaitUntil) return;
    const float delayMult = 0.1f + 0.8f * fminf(fmaxf(skill01, 0.0f), 1.0f);
    const float fScale = fmaxf(0.0f, 1.0f - delayMult);
    const float u = (float)rand() / (float)RAND_MAX;
    au.meleePressWaitUntil = g_aiClock + fScale * (0.2f + 1.8f * u);
    if (g_heroAiDiag) checkpointf("MELEE PRESS u%u \"%s\" t %.2f wait %.2f state %d clock %.2f queued %d -> %d",
                                  (unsigned)(&au - g_aiUnits.data()), pi.unitClass.c_str(), g_aiClock,
                                  au.meleePressWaitUntil - g_aiClock, au.meleeState, au.meleeStateClock,
                                  (int)au.meleeFireQueued, au.meleeFireTarget);
    MeleeFirePress(au, pi, w, playerPos);
}
static void UpdateAIMelee(size_t ui, std::vector<PlacedInstance>& placedRef, const std::vector<ModelData>& uniqueModels,
                          const WeaponStats& w, float deltaSec, const Vector3& playerPos, int playerTeam,
                          float& playerHealth, bool& outPlayerKilled,
                          const Vector4& playerRot, bool playerCrouch)
{
    AIUnitState& au = g_aiUnits[ui];
    if (au.meleeState < 0 || (size_t)au.meleeState >= w.combo.states.size()) { au.meleeState = -1; return; }
    PlacedInstance& pi = placedRef[au.placedIndex];
    const MeleeState& st = w.combo.states[(size_t)au.meleeState];
    const float prevAnim = au.meleeAnimClock;
    au.meleeStateClock += deltaSec;
    au.meleeAnimClock += deltaSec;

    const size_t bodyIdx = au.ownModelIndex < uniqueModels.size() ? au.ownModelIndex : pi.modelIndex;
    const size_t wModel = w.modelIndex;
    Vector3 bp, bd;
    const bool bladeOk = bodyIdx < uniqueModels.size()
        && MeleeBladeWorld(pi, uniqueModels[bodyIdx], wModel < uniqueModels.size() ? &uniqueModels[wModel] : nullptr, w, bp, bd);
    for (const MeleeAttack& a : st.attacks)
    {
        float t0 = a.fromAnim ? a.t0 * au.meleeAnimLen : a.t0, t1 = a.fromAnim ? a.t1 * au.meleeAnimLen : a.t1;
        if (au.meleeAnimLen > 0.0f) { t0 = fminf(t0, au.meleeAnimLen); t1 = fminf(t1, au.meleeAnimLen); }
        if (!bladeOk || au.meleeAnimClock < t0 || prevAnim > t1) continue;
        if (g_heroAiDiag && prevAnim < t0)
        {
            float nearest = 1e9f;
            for (size_t oi = 0; oi < g_aiUnits.size(); ++oi)
            {
                if (oi == ui) continue;
                const AIUnitState& o = g_aiUnits[oi];
                if (o.life != AI_LIFE_ALIVE || o.placedIndex >= placedRef.size()) continue;
                const PlacedInstance& op = placedRef[o.placedIndex];
                if (!IsHostile(pi.team, op.team)) continue;
                const float ddx = op.position.m_X - pi.position.m_X, ddz = op.position.m_Z - pi.position.m_Z;
                nearest = fminf(nearest, sqrtf(ddx * ddx + ddz * ddz));
            }
            checkpointf("MELEE WINDOW \"%s\" %s t0 %.2f..%.2f bladeOk %d base (%.1f %.1f %.1f) dir (%.2f %.2f %.2f) nearest enemy %.2f m", pi.unitClass.c_str(), st.name.c_str(), t0, t1, (int)bladeOk, bp.m_X, bp.m_Y, bp.m_Z, bd.m_X, bd.m_Y, bd.m_Z, nearest);
        }
        Vector3 abp = bp, abd = bd;
        const bool perEdge = !AiEdgeOldToken();
        if (perEdge && a.edge > 0 && bodyIdx < uniqueModels.size())
        {
            SaberBlade eb[4];
            static int s_w2Old = -1;
            if (s_w2Old < 0) { char ab[512] = {}; if (FILE* af = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t an = fread(ab, 1, sizeof(ab) - 1, af); ab[an] = 0; fclose(af); } s_w2Old = strstr(ab, "wampa2old") ? 1 : 0; }
            const int nb = MeleeBladeEdges(pi, uniqueModels[bodyIdx], wModel < uniqueModels.size() ? &uniqueModels[wModel] : nullptr, w, eb, 4,
                                           SaberOnMaskForStateName(w, st.name), !s_w2Old);
            bool found = false;
            for (int k = 0; k < nb; ++k)
                if (eb[k].edge == a.edge)
                {
                    const Vector3 dd(eb[k].b.m_X - eb[k].a.m_X, eb[k].b.m_Y - eb[k].a.m_Y, eb[k].b.m_Z - eb[k].a.m_Z);
                    const float dl = sqrtf(dd.m_X * dd.m_X + dd.m_Y * dd.m_Y + dd.m_Z * dd.m_Z);
                    if (dl > 1e-4f) { abp = eb[k].a; abd = Vector3(dd.m_X / dl, dd.m_Y / dl, dd.m_Z / dl); found = true; }
                    break;
                }
            if (!found) continue;
        }
        const bool radOld = MeleeRadOldToken();
        const float width = radOld ? a.width : MeleeAttackWid(w, a.width, a.widthFromEdge, a.edge);
        const float len = (radOld ? a.length : MeleeAttackLen(w, a.length, a.lengthFromEdge, a.edge)) + 0.2f + (radOld ? 0.0f : width);
        const float back = 0.2f + (radOld ? 0.0f : width);
        Vector3 segs[2][2]; int nSeg = 0;
        auto addSeg = [&](const Vector3& p, const Vector3& d)
        {
            segs[nSeg][0] = Vector3(p.m_X - back * d.m_X, p.m_Y - back * d.m_Y, p.m_Z - back * d.m_Z);
            segs[nSeg][1] = Vector3(segs[nSeg][0].m_X + len * d.m_X, segs[nSeg][0].m_Y + len * d.m_Y, segs[nSeg][0].m_Z + len * d.m_Z);
            ++nSeg;
        };
        addSeg(abp, abd);
        if (au.meleeBladeValid && (!perEdge || a.edge <= 0))
        {
            Vector3 mp((bp.m_X + au.meleeBladeP.m_X) * 0.5f, (bp.m_Y + au.meleeBladeP.m_Y) * 0.5f, (bp.m_Z + au.meleeBladeP.m_Z) * 0.5f);
            Vector3 md(bd.m_X + au.meleeBladeD.m_X, bd.m_Y + au.meleeBladeD.m_Y, bd.m_Z + au.meleeBladeD.m_Z);
            const float ml = sqrtf(md.m_X * md.m_X + md.m_Y * md.m_Y + md.m_Z * md.m_Z);
            if (ml > 1e-4f) addSeg(mp, Vector3(md.m_X / ml, md.m_Y / ml, md.m_Z / ml));
        }
        const float reach = 0.4f + a.width;
        auto hitBy = [&](const Vector3& feet, const Vector4& rot, float scale, bool crouch, float top) -> bool
        {
            if (!radOld) return MeleeBladeHitsSoldier(segs, nSeg, feet, rot, scale, crouch, width);
            const Vector3 lo(feet.m_X, feet.m_Y + 0.4f, feet.m_Z), hi(feet.m_X, feet.m_Y + top - 0.4f, feet.m_Z);
            for (int k = 0; k < nSeg; ++k) if (MeleeSegSegDist2(segs[k][0], segs[k][1], lo, hi) <= reach * reach) return true;
            return false;
        };
        const int atkKey = perEdge ? (int)(&a - &st.attacks[0]) * 1000 : 0;
        auto already = [&](int id) { const int key = perEdge ? atkKey + id + 1 : id; for (int k = 0; k < au.meleeHitN; ++k) if (au.meleeHit[k] == key) return true; return false; };
        auto record = [&](int id) { if (au.meleeHitN < 16) au.meleeHit[au.meleeHitN++] = perEdge ? atkKey + id + 1 : id; };
        const float dmg = a.damage * w.meleePersonScale;
        for (size_t oi = 0; oi < g_aiUnits.size() && au.meleeHitN < 16; ++oi)
        {
            if (oi == ui) continue;
            const AIUnitState& o = g_aiUnits[oi];
            if (o.life != AI_LIFE_ALIVE || o.placedIndex >= placedRef.size()) continue;
            const PlacedInstance& op = placedRef[o.placedIndex];
            const bool hostile = IsHostile(pi.team, op.team);
            if ((op.inVehicle && (SeatDeathOldToken() || !op.riderExposed)) || already((int)oi)) continue;
            if (!hostile && !(op.team >= 1 && HeroFfFriendlyAllowed())) continue;
            if (!hitBy(op.position, op.rotation, MeleeBodyScaleOf(op.unitClass), o.currentPose == AIPOSE_CROUCH, 1.85f)) continue;
            record((int)oi);
            if (!MeleeTokenSet("saberblockold") && AiDeflects(oi, pi.position, placedRef, playerPos))
            { checkpointf("SABERBLOCK AI %u \"%s\" blocked AI %u's %s", (unsigned)oi, op.unitClass.c_str(), (unsigned)ui, st.name.c_str()); continue; }
            checkpointf("MELEE AI %u (%s) hit AI %u for %.0f (%s) edge %d%s", (unsigned)ui, pi.unitClass.c_str(), (unsigned)oi, dmg, st.name.c_str(), a.edge,
                        hostile ? "" : " FRIENDLY");
            g_damageByAi = (int)ui;
            {
                const char* const savedSrc = g_damageSource;
                g_damageSource = w.name.c_str();
                ApplyDamageToAIUnit(oi, dmg, placedRef);
                g_damageSource = savedSrc;
            }
            g_damageByAi = -2;
            MeleePushAI(g_aiUnits[oi], placedRef[g_aiUnits[oi].placedIndex], QuatRotateVector(pi.rotation, Vector3(0.0f, 0.0f, 1.0f)), a.push);
        }
        if (au.meleeHitN < 16 && playerTeam >= 1 && playerHealth > 0.0f && IsHostile(pi.team, playerTeam) && !already(-1)
            && hitBy(playerPos, playerRot, MeleeBodyScaleOf(g_playerLoadoutClass), playerCrouch, 1.85f))
        {
            record(-1);
            if (!MeleeTokenSet("saberblockold") && PlayerDeflects(pi.position))
                checkpointf("SABERBLOCK the player blocked AI %u's %s", (unsigned)ui, st.name.c_str());
            else {
            checkpointf("MELEE AI %u (%s) hit the PLAYER for %.0f (%s)", (unsigned)ui, pi.unitClass.c_str(), dmg, st.name.c_str());
            playerHealth -= PlayerShieldAbsorb(dmg);
            g_lastPlayerAttackerPos = pi.position;
            g_lastPlayerAttackerAi = (int)ui;
            NoteAttackerHint((int)ui, pi.position);
            MeleePushPlayer(QuatRotateVector(pi.rotation, Vector3(0.0f, 0.0f, 1.0f)), a.push);
            if (playerHealth <= 0.0f) { playerHealth = 0.0f; outPlayerKilled = true; }
            }
        }
        if (!SaberWorldOldToken() && !AiHeroWorldOldToken() && au.meleeHitN < 16)
        {
            size_t hitPlaced = SIZE_MAX; float bestHit = 1e9f;
            for (int k = 0; k < nSeg; ++k)
            {
                const Vector3 d(segs[k][1].m_X - segs[k][0].m_X, segs[k][1].m_Y - segs[k][0].m_Y, segs[k][1].m_Z - segs[k][0].m_Z);
                const float dl = sqrtf(d.m_X * d.m_X + d.m_Y * d.m_Y + d.m_Z * d.m_Z);
                if (dl < 0.05f) continue;
                float hd = dl; Vector3 hpt; size_t hpIdx = SIZE_MAX;
                if (!FireRayHitTest(segs[k][0], Vector3(d.m_X / dl, d.m_Y / dl, d.m_Z / dl), dl,
                                    uniqueModels, placedRef, hd, hpt, au.placedIndex, true, &hpIdx)) continue;
                if (hpIdx != SIZE_MAX && hpIdx != au.placedIndex && hd < bestHit) { bestHit = hd; hitPlaced = hpIdx; }
            }
            if (hitPlaced != SIZE_MAX && hitPlaced < placedRef.size())
            {
                const PlacedInstance& wpi = placedRef[hitPlaced];
                int id = 0;
                if (wpi.isVehicle)
                {
                    int vi = -1;
                    for (size_t i = 0; i < g_vehicles.size(); ++i)
                        if (g_vehicles[i].placedIndex == hitPlaced && g_vehicles[i].alive) { vi = (int)i; break; }
                    if (vi >= 0) id = -(10000 + vi);
                }
                else
                {
                    const int di = DestructibleIndexForPlaced(hitPlaced);
                    if (di >= 0) id = -(20000 + di);
                }
                if (id != 0 && !already(id))
                {
                    record(id);
                    g_damageByAi = (int)ui;
                    const char* const savedSrc = g_damageSource;
                    g_damageSource = w.name.c_str();
                    SaberWorldTargetHit(hitPlaced, pi.team, w, a.damage, wpi, placedRef, false, (int)ui);
                    g_damageSource = savedSrc;
                    g_damageByAi = -2;
                }
            }
        }
    }
    au.meleeBladeValid = bladeOk;
    if (bladeOk) { au.meleeBladeP = bp; au.meleeBladeD = bd; }

    if (!MeleeJumpOldToken() && st.name == "JUMPATTACK_FALL")
    {
        if (au.jumpLeg) { au.meleeStateClock = fminf(au.meleeStateClock, fmaxf(0.0f, au.meleeStateLen - 0.01f)); au.meleeAnimClock = fminf(au.meleeAnimClock, fmaxf(0.0f, au.meleeAnimLen - 0.01f)); return; }
        const int jl = MeleeStateNamed(w, "JUMPATTACK_LAND");
        if (jl >= 0) { MeleeEnterState(au, pi, w, jl, false, playerPos); return; }
    }
    const float dur = au.meleeStateLen;
    if (au.meleeFireQueued && au.meleeFireTarget != -2 && au.meleeStateClock >= au.meleeFireAt
        && !(g_meleePrevOld && au.meleeStateClock >= dur))
    {
        MeleeEnterState(au, pi, w, au.meleeFireTarget, au.meleeFireTarget == w.combo.start, playerPos);
        return;
    }
    if (au.meleeStateClock >= dur)
    {
        if (!g_meleePrevOld && au.meleeFireQueued && au.meleeFireTarget != -2) MeleeEnterState(au, pi, w, au.meleeFireTarget, au.meleeFireTarget == w.combo.start, playerPos);
        else if (st.next >= 0) MeleeEnterState(au, pi, w, st.next, false, playerPos);
        else if (g_meleePrevOld && au.meleeFireQueued) MeleeEnterState(au, pi, w, w.combo.start, true, playerPos);
        else au.meleeState = -1;
    }
}

struct AiSaberThrowFlight
{
    SaberThrow th;
    int weapon = -1;
    int team = 0;
    size_t unit = SIZE_MAX;
    bool active = false;
    float t = 0.0f;
};
static std::vector<AiSaberThrowFlight> g_aiSaberThrows;
static std::vector<ForceChokeChannel> g_aiChokes;
static std::vector<float> g_aiChokeRetry;
static std::map<std::string, uint32_t> g_aiThrowStarts, g_aiThrowHits, g_aiThrowReturns, g_aiChokeCasts, g_aiChokeEnds;
static float g_aiChokeDamage = 0.0f;
static bool HeroAiForceToken()
{
    static int s = -1;
    if (s < 0) { s = 0; char b[512] = {}; if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); if (strstr(b, "heroaiforce")) s = 1; } }
    return s == 1;
}
static bool HeroAiForceOld()
{
    static int s = -1;
    if (s < 0) { s = 0; char b[512] = {}; if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); if (strstr(b, "heroaiforceold")) s = 1; } }
    return s == 1;
}
static bool AiThrowBusy(size_t ui)
{
    return ui < g_aiSaberThrows.size() && g_aiSaberThrows[ui].active;
}
static void AiSaberThrowBegin(size_t ui, PlacedInstance& pi, int weapon, const Vector3& origin, const Vector3& dir,
                              const std::vector<ModelData>& uniqueModels, std::vector<PlacedInstance>& placedRef,
                              const TerrainData& terrainData)
{
    if (ui >= g_aiSaberThrows.size()) g_aiSaberThrows.resize(ui + 1);
    AiSaberThrowFlight& f = g_aiSaberThrows[ui];
    f.th = SaberThrow();
    f.th.active = true; f.th.origin = origin; f.th.dir = dir; f.th.pos = origin; f.th.prevPos = origin;
    f.weapon = weapon; f.team = pi.team; f.unit = ui; f.active = true; f.t = 0.0f;
    const float range = kMeleeThrowVelocity * kMeleeThrowLifeSpan;
    {
        float d = range; Vector3 pt; size_t hitPlaced = SIZE_MAX;
        bool hitWall = FireRayHitTest(origin, dir, range, uniqueModels, placedRef, d, pt, SIZE_MAX, true, &hitPlaced);
        if (hitWall && hitPlaced != SIZE_MAX)
        {
            if (hitPlaced == (size_t)(&pi - placedRef.data())) hitWall = false;
            for (size_t ai = 0; ai < g_aiUnits.size() && hitWall; ++ai)
                if (g_aiUnits[ai].life == AI_LIFE_ALIVE && g_aiUnits[ai].placedIndex == hitPlaced) hitWall = false;
        }
        static uint32_t s_aiThrowTerrainHint = 0;
        const float terrD = RayTerrainImpactDist(origin, dir, range, terrainData, s_aiThrowTerrainHint);
        if (terrD >= 0.0f && terrD < d) { d = terrD; hitWall = true; }
        if (hitWall && d < range) f.th.hitFrac = fmaxf(0.05f, d / range);
    }
    const std::string& cls = pi.unitClass;
    ++g_aiThrowStarts[cls];
    if (HeroAiForceToken())
        checkpointf("HEROAIFORCE throw START u%u \"%s\" weapon \"%s\" at (%.1f,%.1f,%.1f) dir (%.2f,%.2f,%.2f) static-hit frac %.2f",
                    (unsigned)ui, cls.c_str(), g_weaponTable[(size_t)weapon].name.c_str(), origin.m_X, origin.m_Y, origin.m_Z,
                    dir.m_X, dir.m_Y, dir.m_Z, f.th.hitFrac);
}
static void UpdateAiSaberThrows(std::vector<PlacedInstance>& placedRef, const std::vector<ModelData>& uniqueModels,
                                float deltaSec, const Vector3& playerPos, int playerTeam, float& playerHealth,
                                bool& outPlayerKilled)
{
    for (size_t ui = 0; ui < g_aiSaberThrows.size(); ++ui)
    {
        AiSaberThrowFlight& f = g_aiSaberThrows[ui];
        if (!f.active) continue;
        SaberThrow& th = f.th;
        if (f.unit >= g_aiUnits.size() || g_aiUnits[f.unit].life != AI_LIFE_ALIVE
            || g_aiUnits[f.unit].placedIndex >= placedRef.size())
        {
            f.active = false; th.active = false; continue;
        }
        PlacedInstance& owner = placedRef[g_aiUnits[f.unit].placedIndex];
        f.t += deltaSec; th.t += deltaSec;
        const float life = kMeleeThrowLifeSpan * th.hitFrac, ret = kMeleeThrowReturn * th.hitFrac;
        const Vector3 hand(owner.position.m_X, owner.position.m_Y + 1.2f, owner.position.m_Z);
        if (th.t < life || ret <= 0.0f)
            th.pos = Vector3(th.origin.m_X + th.dir.m_X * kMeleeThrowVelocity * th.t,
                             th.origin.m_Y + th.dir.m_Y * kMeleeThrowVelocity * th.t,
                             th.origin.m_Z + th.dir.m_Z * kMeleeThrowVelocity * th.t);
        else
        {
            const float k = fminf(1.0f, (th.t - life) / ret);
            th.pos = Vector3(th.origin.m_X + th.dir.m_X * kMeleeThrowVelocity * life + (hand.m_X - (th.origin.m_X + th.dir.m_X * kMeleeThrowVelocity * life)) * k,
                             th.origin.m_Y + th.dir.m_Y * kMeleeThrowVelocity * life + (hand.m_Y - (th.origin.m_Y + th.dir.m_Y * kMeleeThrowVelocity * life)) * k,
                             th.origin.m_Z + th.dir.m_Z * kMeleeThrowVelocity * life + (hand.m_Z - (th.origin.m_Z + th.dir.m_Z * kMeleeThrowVelocity * life)) * k);
            if (k >= 1.0f)
            {
                f.active = false; th.active = false;
                ++g_aiThrowReturns[owner.unitClass];
                if (HeroAiForceToken()) checkpointf("HEROAIFORCE throw RETURNED u%u \"%s\" after %.2f s", (unsigned)ui, owner.unitClass.c_str(), th.t);
                continue;
            }
        }
        const float reach = kMeleeThrowWidth + 0.4f;
        auto passes = [&](const Vector3& feet) -> bool {
            const float dx = feet.m_X - th.pos.m_X, dz = feet.m_Z - th.pos.m_Z, dy = th.pos.m_Y - feet.m_Y;
            return dx * dx + dz * dz <= reach * reach && dy >= -0.3f && dy <= 2.2f;
        };
        for (size_t oi = 0; oi < g_aiUnits.size() && th.hitN < 16; ++oi)
        {
            const AIUnitState& o = g_aiUnits[oi];
            if (o.life != AI_LIFE_ALIVE || o.placedIndex >= placedRef.size()) continue;
            const PlacedInstance& op = placedRef[o.placedIndex];
            if (op.team < 1 || op.inVehicle || !IsHostile(f.team, op.team)) continue;
            bool seen = false; for (int k = 0; k < th.hitN; ++k) if (th.hits[k] == (int)oi) seen = true;
            if (seen || !passes(op.position)) continue;
            th.hits[th.hitN++] = (int)oi;
            ++g_aiThrowHits[owner.unitClass];
            checkpointf("HEROAIFORCE throw HIT u%u \"%s\" -> AI %u \"%s\" for %.0f (weapon \"%s\", %.1f m along the flight, t %.2f s)", (unsigned)ui,
                        owner.unitClass.c_str(), (unsigned)oi, op.unitClass.c_str(), kMeleeThrowDamage,
                        (f.weapon >= 0 && (size_t)f.weapon < g_weaponTable.size()) ? g_weaponTable[(size_t)f.weapon].name.c_str() : "?",
                        kMeleeThrowVelocity * th.t, th.t);
            g_damageByAi = (int)ui;
            {   const char* const savedSrc = g_damageSource;
                g_damageSource = (f.weapon >= 0 && (size_t)f.weapon < g_weaponTable.size()) ? g_weaponTable[(size_t)f.weapon].name.c_str() : "saber throw";
                ApplyDamageToAIUnit(oi, kMeleeThrowDamage, placedRef);
                g_damageSource = savedSrc; }
            g_damageByAi = -2;
        }
        if (th.hitN < 16 && playerTeam >= 1 && playerHealth > 0.0f && IsHostile(f.team, playerTeam) && passes(playerPos))
        {
            bool seen = false; for (int k = 0; k < th.hitN; ++k) if (th.hits[k] == -1) seen = true;
            if (!seen)
            {
                th.hits[th.hitN++] = -1;
                ++g_aiThrowHits[owner.unitClass];
                checkpointf("HEROAIFORCE throw HIT u%u \"%s\" -> the PLAYER for %.0f", (unsigned)ui, owner.unitClass.c_str(), kMeleeThrowDamage);
                playerHealth -= PlayerShieldAbsorb(kMeleeThrowDamage);
                g_lastPlayerAttackerPos = owner.position;
                g_lastPlayerAttackerAi = (int)ui;
                NoteAttackerHint((int)ui, owner.position);
                if (playerHealth <= 0.0f) { playerHealth = 0.0f; outPlayerKilled = true; }
            }
        }
        if (!SaberWorldOldToken() && !AiHeroWorldOldToken() && th.hitN < 16 && th.t < life
            && f.weapon >= 0 && (size_t)f.weapon < g_weaponTable.size())
        {
            const Vector3 sd(th.pos.m_X - th.prevPos.m_X, th.pos.m_Y - th.prevPos.m_Y, th.pos.m_Z - th.prevPos.m_Z);
            const float sdl = sqrtf(sd.m_X * sd.m_X + sd.m_Y * sd.m_Y + sd.m_Z * sd.m_Z);
            if (sdl > 0.01f)
            {
                float hd = sdl; Vector3 hpt; size_t hpIdx = SIZE_MAX;
                if (FireRayHitTest(th.prevPos, Vector3(sd.m_X / sdl, sd.m_Y / sdl, sd.m_Z / sdl), sdl,
                                   uniqueModels, placedRef, hd, hpt, g_aiUnits[f.unit].placedIndex, true, &hpIdx)
                    && hpIdx != SIZE_MAX && hpIdx < placedRef.size())
                {
                    const PlacedInstance& wpi = placedRef[hpIdx];
                    int id = 0;
                    if (wpi.isVehicle)
                    {
                        int vi = -1;
                        for (size_t i = 0; i < g_vehicles.size(); ++i)
                            if (g_vehicles[i].placedIndex == hpIdx && g_vehicles[i].alive) { vi = (int)i; break; }
                        if (vi >= 0) id = -(10000 + vi);
                    }
                    else
                    {
                        const int di = DestructibleIndexForPlaced(hpIdx);
                        if (di >= 0) id = -(20000 + di);
                    }
                    bool seen = false;
                    for (int k = 0; k < th.hitN; ++k) if (th.hits[k] == id && id != 0) seen = true;
                    if (id != 0 && !seen)
                    {
                        th.hits[th.hitN++] = id;
                        g_damageByAi = (int)ui;
                        const char* const savedSrc = g_damageSource;
                        g_damageSource = g_weaponTable[(size_t)f.weapon].name.c_str();
                        SaberWorldTargetHit(hpIdx, f.team, g_weaponTable[(size_t)f.weapon], kMeleeThrowDamage,
                                            wpi, placedRef, true, (int)ui);
                        g_damageSource = savedSrc;
                        g_damageByAi = -2;
                    }
                }
            }
        }
        th.prevPos = th.pos;
    }
}
static bool AiChokeFrame(size_t ui, PlacedInstance& pi, const Vector3& origin, const Vector3& dir, float deltaSec,
                         std::vector<PlacedInstance>& placedRef, const std::vector<ModelData>& uniqueModels)
{
    if (ui >= g_aiChokes.size()) { g_aiChokes.resize(ui + 1); g_aiChokeRetry.resize(ui + 1, 0.0f); }
    ForceChokeChannel& ch = g_aiChokes[ui];
    if (ch.active && ch.weapon >= 0 && (size_t)ch.weapon < g_weaponTable.size())
    {
        const WeaponStats& w = g_weaponTable[(size_t)ch.weapon];
        int ft = 0;
        const int r = ForceChokeFrame(ch, origin, dir, w, pi.team, uniqueModels, placedRef, deltaSec, &ft);
        if (r < 0)
        {
            ++g_aiChokeEnds[pi.unitClass];
            if (HeroAiForceToken())
                checkpointf("HEROAIFORCE choke END u%u \"%s\" after %.2f s, %.1f damage", (unsigned)ui, pi.unitClass.c_str(),
                            ch.elapsed, ch.dmgTotal);
            g_aiChokeDamage += ch.dmgTotal;
            ch = ForceChokeChannel();
            return false;
        }
        if (!ch.castLogged && ch.target >= 0)
        {
            ch.castLogged = true;
            ++g_aiChokeCasts[pi.unitClass];
            const PlacedInstance& tp = placedRef[g_aiUnits[(size_t)ch.target].placedIndex];
            const float ddx = tp.position.m_X - origin.m_X, ddz = tp.position.m_Z - origin.m_Z;
            if (w.fireSoundClip >= 0) PlaySoundClip(w.fireSoundClip, 0.7f, (int)ui);
            checkpointf("HEROAIFORCE choke CAST u%u \"%s\" weapon \"%s\": %.0f m, %.0f dmg/s, %.0f deg, target AI %d \"%s\" at %.1f m",
                        (unsigned)ui, pi.unitClass.c_str(), w.name.c_str(), w.aeRange, w.aeDamage, w.aeRadius * 2.0f,
                        ch.target, tp.unitClass.c_str(), sqrtf(ddx * ddx + ddz * ddz));
        }
        return true;
    }
    g_aiChokeRetry[ui] -= deltaSec;
    if (g_aiChokeRetry[ui] > 0.0f) return false;
    g_aiChokeRetry[ui] = 0.3333f;
    const int wi = AIPickChokeFor(pi);
    if (wi < 0 || (size_t)wi >= g_weaponTable.size()) return false;
    const WeaponStats& cw = g_weaponTable[(size_t)wi];
    ch = ForceChokeChannel();
    ch.active = true; ch.weapon = wi; ch.delay = cw.initialSalvoDelay;
    const int r = ForceChokeFrame(ch, origin, dir, cw, pi.team, uniqueModels, placedRef, deltaSec, nullptr);
    if (r < 0) { ch = ForceChokeChannel(); return false; }
    return true;
}

static Vector3 AiTargetBodyPos(const AIUnitState& t, const PlacedInstance& tp, const std::vector<PlacedInstance>& placedRef)
{
    static int s_old = -1;
    if (s_old < 0) { char ab[512] = {}; if (FILE* af = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t an = fread(ab, 1, sizeof(ab) - 1, af); ab[an] = 0; fclose(af); } s_old = strstr(ab, "vehtgtold") ? 1 : 0; }
    if (!s_old && t.vehicle >= 0 && (size_t)t.vehicle < g_vehicles.size() && tp.inVehicle && !tp.riderExposed)
    {
        const VehicleState& v = g_vehicles[(size_t)t.vehicle];
        if (v.placedIndex < placedRef.size()) return placedRef[v.placedIndex].position;
    }
    return tp.position;
}

static bool DekaTgtTraceToken()
{
    static int s_on = -1;
    if (s_on < 0) { char ab[512] = {}; if (FILE* af = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t an = fread(ab, 1, sizeof(ab) - 1, af); ab[an] = 0; fclose(af); } s_on = strstr(ab, "dekatgt") ? 1 : 0; }
    return s_on != 0;
}

static bool DekaThreatToken()
{
    static int s_on = -1;
    if (s_on < 0) { char ab[512] = {}; if (FILE* af = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t an = fread(ab, 1, sizeof(ab) - 1, af); ab[an] = 0; fclose(af); } s_on = strstr(ab, "dekathreat") ? 1 : 0; }
    return s_on != 0;
}

static int AiThreatPriority(const AiThreatRec& t, const Vector3& me, float now, bool shooterInVeh)
{
    if (t.ai == (size_t)-1 && !t.isPlayer) return 0;
    const float dx = t.lastSeenPos.m_X - me.m_X, dy = t.lastSeenPos.m_Y - me.m_Y, dz = t.lastSeenPos.m_Z - me.m_Z;
    const float dist = sqrtf(dx * dx + dy * dy + dz * dz);
    const float sinceSeen = now - t.lastSeenT;
    if (t.status == 4) return (sinceSeen < 4.0f) ? 255 : 0;
    int pri = 18 * t.status + 100;
    int visual = 100 - (int)(AiTargetCost(dist, 10, t.isPlayer, shooterInVeh) * 100.0f / 60000.0f);
    if (!t.isPlayer) visual /= 2;
    pri += visual;
    if (t.status != 0) pri += (int)(sinceSeen * -10.0f);
    if (t.status == 2) pri += (int)(sinceSeen * -10.0f);
    return pri > 0 ? (pri > 255 ? 255 : pri) : 0;
}

static void AiThreatSet(AIUnitState& u, bool isPlayer, size_t ai, int status, const Vector3& pos, float now, const Vector3& me, bool inVeh)
{
    int slot = -1;
    for (int i = 0; i < 6; ++i)
    {
        AiThreatRec& t = u.threats[i];
        if (t.isPlayer == isPlayer && t.ai == ai && (isPlayer || t.ai != (size_t)-1)) { slot = i; break; }
    }
    if (slot < 0)
    {
        if (status == 1) return;
        AiThreatRec probe; probe.ai = ai; probe.isPlayer = isPlayer; probe.status = status; probe.lastSeenPos = pos; probe.lastSeenT = now;
        const int newPri = AiThreatPriority(probe, me, now, inVeh);
        int worst = -1, worstPri = newPri;
        for (int i = 0; i < 6; ++i)
        {
            const AiThreatRec& t = u.threats[i];
            if (t.ai == (size_t)-1 && !t.isPlayer) { worst = i; worstPri = 0; break; }
            const int p = AiThreatPriority(t, me, now, inVeh);
            if (p < worstPri) { worst = i; worstPri = p; }
        }
        if (worst < 0) return;
        slot = worst;
        u.threats[slot] = AiThreatRec();
        u.threats[slot].ai = ai; u.threats[slot].isPlayer = isPlayer;
    }
    AiThreatRec& t = u.threats[slot];
    t.ai = ai; t.isPlayer = isPlayer;
    t.lastStatusT = now;
    t.status = status;
    if (status == 2 || status == 3 || status == 4) { t.lastSeenT = now; t.lastSeenPos = pos; }
}

static int AiThreatBest(const AIUnitState& u, float now, const Vector3& me, bool inVeh)
{
    int best = -1, bestPri = -1;
    for (int i = 0; i < 6; ++i)
    {
        const AiThreatRec& t = u.threats[i];
        if (t.ai == (size_t)-1 && !t.isPlayer) continue;
        if (t.status != 2 && t.status != 3 && t.status != 4) continue;
        const int p = AiThreatPriority(t, me, now, inVeh);
        if (p > bestPri) { bestPri = p; best = i; }
    }
    return best;
}

static bool AiThreatShouldRaytest(const AIUnitState& u, bool isPlayer, size_t ai, float now, int lod, bool playerVisible)
{
    if (!isPlayer && playerVisible) return false;
    float last = -1.0e9f;
    for (int i = 0; i < 6; ++i)
    {
        const AiThreatRec& t = u.threats[i];
        if (t.isPlayer == isPlayer && t.ai == ai && (isPlayer || t.ai != (size_t)-1)) { last = t.lastStatusT; break; }
    }
    static const float kRayInterval[5] = { 4.0f, 4.0f, 2.0f, 1.0f, 1.0f };
    return (now - last) >= kRayInterval[lod < 0 ? 0 : (lod > 4 ? 4 : lod)];
}

static void UpdateAICombat(std::vector<PlacedInstance>& placedRef, const std::vector<ModelData>& uniqueModels,
    float deltaSec, const Vector3& playerPos, int playerTeam, float& playerHealth, bool& outPlayerKilledThisCall,
    const TerrainData& terrainData,
    const Vector4& playerRot, bool playerCrouch)
{
    outPlayerKilledThisCall = false;
    if (!HeroAiForceOld())
        UpdateAiSaberThrows(placedRef, uniqueModels, deltaSec, playerPos, playerTeam, playerHealth, outPlayerKilledThisCall);
    if (AutotestHas("aiheromelee"))
    {
        static float s_ahw = 0.0f; s_ahw += deltaSec;
        if (s_ahw >= 30.0f)
        {
            s_ahw = 0.0f;
            checkpointf("AIHEROMELEE t %.0f: AI-hero swing hits on vehicles %u, on buildings %u, total damage %.0f (%s)",
                        MissionClockSec(), g_aiHeroVehHits, g_aiHeroBldHits, g_aiHeroWorldDamage,
                        AiHeroWorldOldToken() ? "old rule: soldiers only" : "T1d 0x3a world sweep");
        }
    }
    if (HeroAiForceToken())
    {
        static float s_haf = 0.0f; s_haf += deltaSec;
        if (s_haf >= 5.0f)
        {
            s_haf = 0.0f;
            std::string ts, cs; uint32_t hits = 0, rets = 0, ends = 0;
            for (const auto& kv : g_aiThrowStarts) ts += " " + kv.first + "=" + std::to_string(kv.second);
            for (const auto& kv : g_aiThrowHits) hits += kv.second;
            for (const auto& kv : g_aiThrowReturns) rets += kv.second;
            for (const auto& kv : g_aiChokeEnds) ends += kv.second;
            for (const auto& kv : g_aiChokeCasts) cs += " " + kv.first + "=" + std::to_string(kv.second);
            checkpointf("HEROAIFORCE t %.1f: throws%s (total %u hit / %u returned) | chokes%s (%u ended, %.0f damage)",
                        MissionClockSec(), ts.empty() ? " none" : ts.c_str(), hits, rets,
                        cs.empty() ? " none" : cs.c_str(), ends, g_aiChokeDamage);
        }
    }
    uint32_t combatThinksThisFrame = 0;
    uint32_t combatShotsThisFrame = 0;
    const float DEG2RAD = 3.14159265f / 180.0f;
    const float AI_EYE_HEIGHT = 1.6f;
    const float AIM_POINT_HEIGHT = 1.2f;

    for (size_t ui = 0; ui < g_aiUnits.size(); ++ui)
    {
        struct CombatPhaseClock {
            int phase = 0; uint64_t mark = sceKernelGetProcessTimeWide();
            void to(int p) { const uint64_t n = sceKernelGetProcessTimeWide(); g_combatPhaseUs[phase] += n - mark; mark = n; phase = p; }
            uint64_t start = mark; size_t unit = 0;
            ~CombatPhaseClock()
            {
                const uint64_t n = sceKernelGetProcessTimeWide();
                g_combatPhaseUs[phase] += n - mark;
                if (n - start > g_combatWorstUs) { g_combatWorstUs = n - start; g_combatWorstUnit = unit; g_combatWorstPhase = phase; }
            }
        } phaseClock;
        phaseClock.unit = ui;
        AIUnitState& shooter = g_aiUnits[ui];
        if (shooter.fireCooldown > 0.0f) shooter.fireCooldown -= deltaSec;
        if (shooter.placedIndex >= placedRef.size()) continue;
        PlacedInstance& shooterPi = placedRef[shooter.placedIndex];
        if (shooterPi.team < 0 || !IsCombatTeam(shooterPi.team)) continue;
        if (shooterPi.inVehicle) continue;
        if (g_aiUnits[ui].life != AI_LIFE_ALIVE) continue;
        if (shooter.chokeTimer > 0.0f) continue;

        const WeaponStats* meleeW = (shooterPi.weaponIndex >= 0 && (size_t)shooterPi.weaponIndex < g_weaponTable.size()
                                     && g_weaponTable[(size_t)shooterPi.weaponIndex].isMelee) ? &g_weaponTable[(size_t)shooterPi.weaponIndex] : nullptr;
        if (WampaTraceIs((int)ui, shooterPi.unitClass))
        {
            const float tdx = shooter.cachedTargetPos.m_X - shooterPi.position.m_X, tdz = shooter.cachedTargetPos.m_Z - shooterPi.position.m_Z;
            checkpointf("WT t %.2f u%u lg %u melee %d tgt0 %d hid %d st %d jl %d cd %.2f d %.1f",
                        g_aiClock, (unsigned)ui, (unsigned)shooter.lifeGen, meleeW ? 1 : 0, (int)shooter.haveCachedTarget,
                        (int)shooter.targetHidden, shooter.meleeState, (int)shooter.jumpLeg,
                        shooter.meleeJumpAt >= 0.0f ? shooter.meleeJumpAt - g_aiClock : -99.0f,
                        sqrtf(tdx * tdx + tdz * tdz));
        }
        const bool meleeWasInBlock = shooter.meleeJumpInBlock;
        shooter.meleeJumpInBlock = false;
        if ((kDiagVerbose || g_heroAiDiag) && shooterPi.unitClass.find("_hero_") != std::string::npos)
        {
            static float s_hai = 0.0f; s_hai += deltaSec;
            if (s_hai > 5.0f && (ui % 3) == 0)
                checkpointf("HERO AI \"%s\": weapon %d \"%s\" melee %d range %.1f target %d hidden %d mode %d meleeState %d dist %.1f pos (%.0f,%.0f,%.0f) hint %d veh %d why %d",
                            shooterPi.unitClass.c_str(), shooterPi.weaponIndex,
                            (shooterPi.weaponIndex >= 0 && (size_t)shooterPi.weaponIndex < g_weaponTable.size()) ? g_weaponTable[(size_t)shooterPi.weaponIndex].name.c_str() : "-",
                            meleeW ? 1 : 0, meleeW ? meleeW->maxRange : 0.0f, (int)shooter.haveCachedTarget, (int)shooter.targetHidden, shooter.cmMode, shooter.meleeState,
                            sqrtf((shooter.cachedTargetPos.m_X - shooterPi.position.m_X) * (shooter.cachedTargetPos.m_X - shooterPi.position.m_X)
                                + (shooter.cachedTargetPos.m_Z - shooterPi.position.m_Z) * (shooter.cachedTargetPos.m_Z - shooterPi.position.m_Z)),
                            shooterPi.position.m_X, shooterPi.position.m_Y, shooterPi.position.m_Z,
                            shooter.hintNodeIdx, shooter.vehicle, (int)shooter.why);
            if (s_hai > 5.0f && ui + 1 == g_aiUnits.size()) s_hai = 0.0f;
        }
        if (meleeW != nullptr && shooter.meleeState >= 0)
            UpdateAIMelee(ui, placedRef, uniqueModels, *meleeW, deltaSec, playerPos, playerTeam, playerHealth, outPlayerKilledThisCall,
                          playerRot, playerCrouch);

        if (shooter.actionTimer > 0.0f)
        {
            shooter.actionElapsed += deltaSec;
            shooter.actionTimer -= deltaSec;
            shooter.throwPoseTimer = fmaxf(shooter.throwPoseTimer, shooter.actionTimer);
            if (!shooter.actionReleased && shooter.actionElapsed >= shooter.actionReleaseDelay
                && shooter.actionWeapon >= 0 && (size_t)shooter.actionWeapon < g_weaponTable.size())
            {
                shooter.actionReleased = true;
                const Vector3 hand(shooterPi.position.m_X, shooterPi.position.m_Y + 1.3f, shooterPi.position.m_Z);
                SpawnRealOrdnance(hand, shooter.actionDir, shooter.actionWeapon,  false, ui, 0.0f);
                {
                    const float ldx = hand.m_X - playerPos.m_X, ldy = hand.m_Y - playerPos.m_Y, ldz = hand.m_Z - playerPos.m_Z;
                    PlayRealThrowSoundFrom(sqrtf(ldx * ldx + ldy * ldy + ldz * ldz), (int)ui);
                }
                for (AIUnitState::Ability& ab : shooter.abilities)
                    if (ab.weaponIndex == shooter.actionWeapon)
                    {
                        if (shooter.actionKind == ABIL_DISPENSER) { --ab.reserve; ab.cooldown = 20.0f; }
                        break;
                    }
                ++g_aiAbilityUses[shooter.actionKind];
                checkpointf("M408 AI %s released: unit %u (%s) \"%s\" at %.2fs of %.2fs",
                    AIAbilityName(shooter.actionKind), (unsigned)ui, shooterPi.unitClass.c_str(),
                    g_weaponTable[(size_t)shooter.actionWeapon].name.c_str(), shooter.actionElapsed,
                    shooter.actionElapsed + fmaxf(0.0f, shooter.actionTimer));
            }
            if (shooter.actionTimer <= 0.0f) { shooter.actionKind = 0; shooter.actionTimer = 0.0f; }
            continue;
        }

        if (!shooter.abilitiesReady)
        {
            shooter.abilities.clear();
            auto lit = g_unitClassLoadout.find(shooterPi.unitClass);
            if (lit != g_unitClassLoadout.end())
                for (size_t si = 0; si < lit->second.slotWeapon.size(); ++si)
                {
                    const int wi = lit->second.slotWeapon[si];
                    if (wi < 0 || (size_t)wi >= g_weaponTable.size() || !g_weaponTable[(size_t)wi].offhandWeapon) continue;
                    const WeaponStats& ow = g_weaponTable[(size_t)wi];
                    AIUnitState::Ability ab; ab.weaponIndex = wi;
                    if (ow.isBuffWeapon) ab.kind = ABIL_BUFF;
                    else if (ow.isDebuffWeapon) ab.kind = ABIL_DEBUFF;
                    else if (ow.isPickupType || ow.ordClassLabel == "powerupitem") ab.kind = ABIL_DISPENSER;
                    else if (ow.ordClassLabel == "grenade" || ow.ordClassLabel == "sticky") ab.kind = ABIL_GRENADE;
                    else if (ow.ordClassLabel == "mine" && !ow.isDetonatorType) ab.kind = ABIL_MINE;
                    else continue;
                    const int ammo = (si < lit->second.slotAmmo.size()) ? lit->second.slotAmmo[si] : 0;
                    ab.reserve = ammo > 0 ? ammo : 1;
                    ab.cooldown = 3.0f + 4.0f * ((float)rand() / (float)RAND_MAX);
                    shooter.abilities.push_back(ab);
                }
            shooter.abilitiesReady = true;
        }
        for (AIUnitState::Ability& ab : shooter.abilities)
        {
            if (ab.cooldown > 0.0f) { ab.cooldown -= deltaSec; continue; }
            if (ab.reserve <= 0 || ab.kind == ABIL_GRENADE || ab.kind == ABIL_MINE) continue;
            const WeaponStats& ow = g_weaponTable[(size_t)ab.weaponIndex];
            const Vector3& me = shooterPi.position;
            auto dist2 = [&](const Vector3& o) { const float dx = o.m_X - me.m_X, dz = o.m_Z - me.m_Z; return dx * dx + dz * dz; };
            const bool playerAlly = (playerTeam == shooterPi.team) && playerHealth > 0.0f;
            const bool playerEnemy = (playerTeam != shooterPi.team) && playerTeam > 0 && playerHealth > 0.0f;

            if (ab.kind == ABIL_DISPENSER)
            {
                if (shooter.supportAlly != -2) { ab.cooldown = 0.5f; continue; }
                const float R2 = 75.0f * 75.0f;
                int ally = -2;
                if (playerAlly && g_playerVehicle < 0 && playerHealth < PlayerMaxHealthFor(false) && dist2(playerPos) < R2) ally = -1;
                if (ally == -2) { ab.cooldown = 1.0f; continue; }
                shooter.supportAlly = ally;
                shooter.supportTimer = 20.0f;
                ab.cooldown = 0.5f;
                checkpointf("M408 AI dispenser: unit %u (%s) heading to %s%d", (unsigned)ui, shooterPi.unitClass.c_str(),
                    ally == -1 ? "the player" : "unit ", ally == -1 ? 0 : ally);
            }
            else if (ab.kind == ABIL_BUFF || ab.kind == ABIL_DEBUFF)
            {
                const float radius = (ow.buffDebuffConeRadius > 0.0f) ? ow.buffDebuffConeRadius : ow.lockOnRange;
                const float R2 = radius * radius;
                const bool wantAlly = (ab.kind == ABIL_BUFF);
                std::vector<std::pair<float, size_t>> cand;
                for (size_t oi = 0; oi < g_aiUnits.size(); ++oi)
                {
                    const AIUnitState& o = g_aiUnits[oi];
                    if (oi == ui || o.life != AI_LIFE_ALIVE || o.placedIndex >= placedRef.size()) continue;
                    const PlacedInstance& op = placedRef[o.placedIndex];
                    if (op.team <= 0 || (op.team == shooterPi.team) != wantAlly) continue;
                    const float d2 = dist2(op.position);
                    if (d2 <= R2) cand.push_back({ d2, oi });
                }
                const bool playerIn = (wantAlly ? playerAlly : playerEnemy) && dist2(playerPos) <= R2;
                const int count = (int)cand.size() + (playerIn ? 1 : 0);
                const bool use = wantAlly ? (count >= 2 && shooter.haveCachedTarget) : (count >= 1);
                if (!use) { ab.cooldown = 1.0f; continue; }
                std::sort(cand.begin(), cand.end());
                int budget = (ow.buffDebuffMaxTargets > 0) ? ow.buffDebuffMaxTargets : 1, hit = 0;
                if (playerIn && budget > 0)
                {
                    if (wantAlly && ow.isHealthBuff) { g_aiRegenForPlayer.timer = ow.buffDebuffDuration; g_aiRegenForPlayer.value = ow.buffHealthRate; }
                    else if (wantAlly && ow.isOffenseBuff) { g_aiOffenseForPlayer.timer = ow.buffDebuffDuration; g_aiOffenseForPlayer.value = ow.buffOffenseMult; }
                    else if (wantAlly) { g_aiBuffForPlayer.timer = ow.buffDebuffDuration; g_aiBuffForPlayer.value = ow.buffDamageMult; }
                    else          { g_aiPoisonForPlayer.timer = ow.buffDebuffDuration; g_aiPoisonForPlayer.value = ow.debuffDamageRate; }
                    --budget; ++hit;
                }
                for (size_t ci = 0; ci < cand.size() && budget > 0; ++ci, --budget, ++hit)
                {
                    AIUnitState& t = g_aiUnits[cand[ci].second];
                    if (wantAlly && ow.isHealthBuff) { t.regenTimer = fmaxf(t.regenTimer, ow.buffDebuffDuration); t.regenRate = ow.buffHealthRate; }
                    else if (wantAlly && ow.isOffenseBuff) { t.offenseBuffTimer = ow.buffDebuffDuration; t.offenseBuffMult = ow.buffOffenseMult; }
                    else if (wantAlly) { t.defenseBuffTimer = ow.buffDebuffDuration; t.defenseBuffMult = ow.buffDamageMult; }
                    else          { t.poisonTimer = ow.buffDebuffDuration; t.poisonRate = ow.debuffDamageRate; }
                }
                if (wantAlly && ow.buffApplyToOwnerToo && ow.isHealthBuff) { shooter.regenTimer = fmaxf(shooter.regenTimer, ow.buffDebuffDuration); shooter.regenRate = ow.buffHealthRate; }
                else if (wantAlly && ow.buffApplyToOwnerToo && ow.isOffenseBuff) { shooter.offenseBuffTimer = ow.buffDebuffDuration; shooter.offenseBuffMult = ow.buffOffenseMult; }
                else if (wantAlly && ow.buffApplyToOwnerToo) { shooter.defenseBuffTimer = ow.buffDebuffDuration; shooter.defenseBuffMult = ow.buffDamageMult; }
                if (ow.fireSoundClip >= 0)
                {
                    const float adx = me.m_X - playerPos.m_X, ady = me.m_Y - playerPos.m_Y, adz = me.m_Z - playerPos.m_Z;
                    const float dl = sqrtf(adx * adx + ady * ady + adz * adz);
                    const float bg = CisFireOldToken()
                        ? (dl < 400.0f ? (dl <= 11.0f ? 1.0f : 11.0f / (11.0f + 3.5f * (dl - 11.0f))) : 0.0f)
                        : RetailFireLevel(dl, FireAttribForWeapon(ow.name));
                    if (bg > 0.0f) PlaySoundClip(ow.fireSoundClip, bg, (int)ui);
                }
                ab.cooldown = fmaxf(ow.shotDelay, 15.0f);
                if (!ow.buffOwnerFx.empty()) SpawnEffect(ow.buffOwnerFx, me, 32);
                ++g_aiAbilityUses[ab.kind];
                checkpointf("M407 AI %s: unit %u (%s) pulsed \"%s\" r=%.1f - %d target(s)%s", AIAbilityName(ab.kind), (unsigned)ui,
                    shooterPi.unitClass.c_str(), ow.name.c_str(), radius, hit, playerIn ? " incl. the player" : "");
            }
        }
        {
            const float PICK_R = PLAYER_COLLISION_RADIUS + 1.0f;
            for (auto oit = g_activeOrdnance.begin(); oit != g_activeOrdnance.end(); ++oit)
            {
                if (!oit->stuck || oit->weaponIndex < 0 || (size_t)oit->weaponIndex >= g_weaponTable.size()) continue;
                const WeaponStats& pw = g_weaponTable[(size_t)oit->weaponIndex];
                if (!pw.isPickupType) continue;
                const bool useH = pw.pickupHealth > 0.0f && shooter.health < shooter.maxHealth && !UnitClassIsHero(shooterPi.unitClass, shooter.homeTeam);
                const bool useBuff = !g_dropItemOld && (pw.pickupOffT > 0.0f || pw.pickupDefT > 0.0f);
                if (!useH && !useBuff) continue;
                const float dx = oit->pos.m_X - shooterPi.position.m_X, dy = oit->pos.m_Y - shooterPi.position.m_Y, dz = oit->pos.m_Z - shooterPi.position.m_Z;
                if (dx * dx + dy * dy + dz * dz > PICK_R * PICK_R) continue;
                if (useH) shooter.health = fminf(shooter.maxHealth, shooter.health + pw.pickupHealth);
                if (useBuff && pw.pickupOffT > 0.0f) { shooter.offenseBuffTimer = pw.pickupOffT; shooter.offenseBuffMult = pw.pickupOffMult; }
                if (useBuff && pw.pickupDefT > 0.0f) { shooter.defenseBuffTimer = pw.pickupDefT; shooter.defenseBuffMult = pw.pickupDefMult; }
                if (pw.pickupSoundClip >= 0)
                {
                    const float ldx = oit->pos.m_X - playerPos.m_X, ldy = oit->pos.m_Y - playerPos.m_Y, ldz = oit->pos.m_Z - playerPos.m_Z;
                    const float dl = sqrtf(ldx * ldx + ldy * ldy + ldz * ldz);
                    if (dl < 400.0f) PlaySoundClip(pw.pickupSoundClip, dl <= 11.0f ? 1.0f : 11.0f / (11.0f + 3.5f * (dl - 11.0f)), (int)ui);
                }
                checkpointf("M407 AI pickup: unit %u took \"%s\" - health %.0f/%.0f%s", (unsigned)ui, pw.name.c_str(), shooter.health, shooter.maxHealth,
                            useBuff ? " + buff" : "");
                g_activeOrdnance.erase(oit);
                break;
            }
        }

        WeaponStats wpn;
        int wpnIndexForShot = -1;
        if (shooterPi.weaponIndex >= 0 && (size_t)shooterPi.weaponIndex < g_weaponTable.size())
        {
            wpn = g_weaponTable[(size_t)shooterPi.weaponIndex];
            wpnIndexForShot = shooterPi.weaponIndex;
        }
        else
        {
            wpn.shotDelay = PlayerWeapon().shotDelay; wpn.maxRange = PlayerWeapon().maxRange;
            wpn.yawSpread = PlayerWeapon().yawSpread; wpn.pitchSpread = PlayerWeapon().pitchSpread;
            wpn.maxDamage = PlayerWeapon().maxDamage; wpn.finalDamage = PlayerWeapon().finalDamage;
            wpn.laserTexIsBlue = (shooterPi.team == 1);
            if (!wpn.laserTexIsBlue) { wpn.r = 253.0f / 255.0f; wpn.g = 43.0f / 255.0f; wpn.b = 43.0f / 255.0f; }
        }

        shooter.combatThinkTimer -= deltaSec;
        const uint32_t COMBAT_THINK_BUDGET_PER_FRAME = 10;
        phaseClock.to(1);
        if (shooter.combatThinkTimer <= 0.0f && combatThinksThisFrame < COMBAT_THINK_BUDGET_PER_FRAME)
        {
            combatThinksThisFrame++;
            {
                const float yw = shooter.aimYawValid ? shooter.aimYaw : 2.0f * atan2f(shooterPi.rotation.m_Y, shooterPi.rotation.m_W) - 3.14159265f;
                const float agentF = AiRulesMode() == AI_RULES_PS2 ? (shooter.haveCachedTarget ? 0.4f : 2.0f) : 1.0f;
                shooter.combatThinkTimer = agentF * kAiTierInterval[AiLodTier(shooterPi.position, playerPos, AiLodPlayerInWorld(), -sinf(yw), -cosf(yw))];
            }

            static size_t s_dkTraceUnit = (size_t)-1;
            static uint32_t s_dkTraceLines = 0;
            const bool dkTraceOn = DekaTgtTraceToken();
            if (dkTraceOn && s_dkTraceUnit == (size_t)-1 && shooterPi.team == 1 &&
                shooterPi.unitClass.find("rifleman") != std::string::npos)
                s_dkTraceUnit = ui;
            const bool dkTraceThis = dkTraceOn && s_dkTraceUnit == ui && s_dkTraceLines < 400;
            struct DkRec { size_t ai; float d; float cost; bool offered; bool tested; bool los; };
            DkRec dkRecs[4]; int nDkRec = 0; int nHostile = 0;
            struct AiCand { float cost; Vector3 pos; bool isPlayer; size_t ai; };
            const bool threatOld = !DekaThreatToken();
            const int kCandCap = threatOld ? 5 : 32;
            AiCand cands[32]; int nCand = 0;
            auto offer = [&](const AiCand& c) {
                int i = nCand < kCandCap ? nCand++ : kCandCap - 1;
                if (nCand == kCandCap && i == kCandCap - 1 && c.cost >= cands[kCandCap - 1].cost) return;
                cands[i] = c;
                for (; i > 0 && cands[i].cost < cands[i - 1].cost; --i) std::swap(cands[i], cands[i - 1]);
            };
            const bool shooterInVeh = shooterPi.inVehicle;
            const int playerKind = AITargetKindFrom(g_playerVehicle >= 0, false);
            if (playerTeam >= 0 && IsHostile(shooterPi.team, playerTeam) && playerHealth > 0.0f)
            {
                float r = 1.0f;
                float plHullHp = -1.0f, plHullSpd = 0.0f;
                if (g_playerVehicle >= 0 && (size_t)g_playerVehicle < g_vehicles.size())
                { auto vd = g_vehicleClassDefs.find(g_vehicles[(size_t)g_playerVehicle].cls); if (vd != g_vehicleClassDefs.end()) r = vd->second.hullRadius;
                  const VehicleState& pv = g_vehicles[(size_t)g_playerVehicle];
                  plHullHp = (pv.maxHpOverride > 0.0f) ? pv.maxHpOverride : pv.hitPoints;
                  plHullSpd = sqrtf(pv.driveVelX * pv.driveVelX + pv.driveVelZ * pv.driveVelZ + pv.flySpeed * pv.flySpeed); }
                const float dx = playerPos.m_X - shooterPi.position.m_X, dy = playerPos.m_Y - shooterPi.position.m_Y, dz = playerPos.m_Z - shooterPi.position.m_Z;
                const float d = sqrtf(dx * dx + dy * dy + dz * dz);
                if (d <= AiSightRange(r, true, (g_playerVehicle >= 0) ? 0.0f : g_playerStealthInv) && (meleeW != nullptr || d <= wpn.maxRange)
                    && AIPickWeaponFor(shooterPi, playerKind, d, plHullHp, plHullSpd) >= 0)
                    offer({ AiTargetCost(d, 10, true, shooterInVeh), playerPos, true, (size_t)-1 });
            }
            for (size_t tj = 0; tj < g_aiUnits.size(); ++tj)
            {
                if (tj == ui) continue;
                const AIUnitState& other = g_aiUnits[tj];
                if (other.placedIndex >= placedRef.size()) continue;
                const PlacedInstance& otherPi = placedRef[other.placedIndex];
                if (other.life != AI_LIFE_ALIVE) { if (other.life == AI_LIFE_DYING) ++g_deadTgtSkipped; continue; }
                if (otherPi.team < 0 || !IsCombatTeam(otherPi.team) || !IsHostile(shooterPi.team, otherPi.team)) continue;
                if (other.vehicle >= 0 && other.vehicleSeat >= 1) continue;
                float r = 1.0f;
                if (other.vehicle >= 0 && (size_t)other.vehicle < g_vehicles.size())
                { auto vd = g_vehicleClassDefs.find(g_vehicles[(size_t)other.vehicle].cls); if (vd != g_vehicleClassDefs.end()) r = vd->second.hullRadius; }
                const Vector3 otherAt = AiTargetBodyPos(other, otherPi, placedRef);
                const float dx = otherAt.m_X - shooterPi.position.m_X, dy = otherAt.m_Y - shooterPi.position.m_Y, dz = otherAt.m_Z - shooterPi.position.m_Z;
                const float d = sqrtf(dx * dx + dy * dy + dz * dz);
                if (d > AiSightRange(r, false) || (meleeW == nullptr && d > wpn.maxRange * (shooter.hintKind == 1 && shooter.hintAt ? 2.0f : 1.0f))) continue;
                if (dkTraceThis) ++nHostile;
                const int otherKind = AITargetKindFrom(otherPi.inVehicle, otherPi.isDroideka);
                float otherHullHp = -1.0f, otherHullSpd = 0.0f;
                if (other.vehicle >= 0 && (size_t)other.vehicle < g_vehicles.size())
                {
                    const VehicleState& ov = g_vehicles[(size_t)other.vehicle];
                    otherHullHp = (ov.maxHpOverride > 0.0f) ? ov.maxHpOverride : ov.hitPoints;
                    otherHullSpd = sqrtf(ov.driveVelX * ov.driveVelX + ov.driveVelZ * ov.driveVelZ + ov.flySpeed * ov.flySpeed);
                }
                const int dkSlot = (dkTraceThis && otherPi.isDroideka && nDkRec < 4) ? nDkRec++ : -1;
                if (dkSlot >= 0) dkRecs[dkSlot] = DkRec{ tj, d, AiTargetCost(d, 10, false, shooterInVeh), false, false, false };
                if (AIPickWeaponFor(shooterPi, otherKind, d, otherHullHp, otherHullSpd) < 0) continue;
                offer({ AiTargetCost(d, 10, false, shooterInVeh), otherAt, false, tj });
                if (dkSlot >= 0) dkRecs[dkSlot].offered = true;
                if (otherPi.isDroideka) ++g_dekaOffered;
            }
            Vector3 targetPos = Vector3(0.0f, 0.0f, 0.0f);
            bool targetIsPlayer = false;
            size_t targetAiIdx = (size_t)-1;

            {
                const float spd = sqrtf(shooter.velX * shooter.velX + shooter.velZ * shooter.velZ);
                const float nr = shooter.firedSinceThink ? 30.0f : fmaxf(8.0f, fminf(fminf(5.0f * spd, 50.0f), 30.0f));
                shooter.firedSinceThink = false;
                if (!shooterPi.inVehicle && !(g_fightOff & 2)) AiHearNoise(shooterPi.position, shooterPi.team, nr, ui, placedRef);
            }
            const bool hadT = shooter.haveCachedTarget;
            const bool prevTP = shooter.cachedTargetIsPlayer; const size_t prevTI = shooter.cachedTargetAiIdx;
            shooter.thinkRan = true; shooter.thinkHadT = hadT; shooter.thinkPrevTP = prevTP; shooter.thinkPrevTI = prevTI;
            shooter.haveCachedTarget = false;
            int nRay = 3;
            int lodNow = 2;
            {
                static const int kRays[5] = { 1, 1, 2, 4, 5 };
                const float yw2 = shooter.aimYawValid ? shooter.aimYaw : 2.0f * atan2f(shooterPi.rotation.m_Y, shooterPi.rotation.m_W) - 3.14159265f;
                lodNow = AiLodTier(shooterPi.position, playerPos, AiLodPlayerInWorld(), -sinf(yw2), -cosf(yw2));
                if (AiRulesMode() == AI_RULES_PS2 && !(g_fightOff & 32)) nRay = kRays[lodNow];
            }
            const float nowT = MissionClockSec();
            const bool playerWasVisible = hadT && prevTP;
            int raysUsed = 0;
            for (int ck = 0; ck < nCand && raysUsed < nRay && (threatOld ? !shooter.haveCachedTarget : true); ++ck)
            {
                targetPos = cands[ck].pos; targetIsPlayer = cands[ck].isPlayer; targetAiIdx = cands[ck].ai;
                if (!threatOld && !AiThreatShouldRaytest(shooter, targetIsPlayer, targetAiIdx, nowT, lodNow, playerWasVisible)) continue;
                ++raysUsed;
                Vector3 eyeT = shooterPi.position; eyeT.m_Y += AI_EYE_HEIGHT;
                Vector3 aimPointT = targetPos; aimPointT.m_Y += AIM_POINT_HEIGHT;
                Vector3 toT(aimPointT.m_X - eyeT.m_X, aimPointT.m_Y - eyeT.m_Y, aimPointT.m_Z - eyeT.m_Z);
                float dT = sqrtf(toT.m_X * toT.m_X + toT.m_Y * toT.m_Y + toT.m_Z * toT.m_Z);
                if (dT >= 0.001f)
                {
                    Vector3 dirT(toT.m_X / dT, toT.m_Y / dT, toT.m_Z / dT);
                    float losD; Vector3 losP;
                    float losShort = 0.2f;
                    int tVeh = -1;
                    if (targetIsPlayer) tVeh = g_playerVehicle;
                    else if (targetAiIdx < g_aiUnits.size()) tVeh = g_aiUnits[targetAiIdx].vehicle;
                    if (tVeh >= 0 && (size_t)tVeh < g_vehicles.size())
                    {
                        auto tdit = g_vehicleClassDefs.find(g_vehicles[(size_t)tVeh].cls);
                        if (tdit != g_vehicleClassDefs.end()) losShort = tdit->second.hullRadius + 0.5f;
                    }
                    size_t losPlaced = SIZE_MAX;
                    const bool losBlocked = FireRayHitTest(eyeT, dirT, fmaxf(0.1f, dT - losShort), uniqueModels, placedRef, losD, losP, shooter.placedIndex, true, &losPlaced);
                    const bool hitOwnHull = losBlocked && tVeh >= 0 && (size_t)tVeh < g_vehicles.size() && losPlaced == g_vehicles[(size_t)tVeh].placedIndex;
                    static int s_losSelfOld = -1;
                    if (s_losSelfOld < 0) { char ab[512] = {}; if (FILE* af = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t an = fread(ab, 1, sizeof(ab) - 1, af); ab[an] = 0; fclose(af); } s_losSelfOld = strstr(ab, "losselfold") ? 1 : 0; }
                    const bool hitOwnBody = losBlocked && !s_losSelfOld && !targetIsPlayer && tVeh < 0 && targetAiIdx < g_aiUnits.size()
                        && losPlaced == g_aiUnits[targetAiIdx].placedIndex;
                    if (hitOwnBody) ++g_losSelfHits;
                    if (dkTraceThis) for (int q = 0; q < nDkRec; ++q)
                        if (dkRecs[q].ai == targetAiIdx) { dkRecs[q].tested = true; dkRecs[q].los = (!losBlocked || hitOwnHull || hitOwnBody); }
                    {
                        const bool cDk = !targetIsPlayer && targetAiIdx < g_aiUnits.size() && g_aiUnits[targetAiIdx].placedIndex < placedRef.size()
                            && placedRef[g_aiUnits[targetAiIdx].placedIndex].isDroideka;
                        if (cDk) { ++g_dekaRayTried; if (!losBlocked || hitOwnHull || hitOwnBody) ++g_dekaRayPassed; }
                    }
                    const bool rayPassed = !losBlocked || hitOwnHull || hitOwnBody;
                    if (!threatOld)
                    {
                        AIUnitState& self = shooter;
                        AiThreatSet(self, targetIsPlayer, targetAiIdx, rayPassed ? 3 : 1, targetPos, nowT, shooterPi.position, shooterInVeh);
                        if (rayPassed && !targetIsPlayer && targetAiIdx < g_aiUnits.size() && tVeh < 0 && !(g_fightOff & 1))
                        {
                            AIUnitState& seen = g_aiUnits[targetAiIdx];
                            if (!seen.haveCachedTarget && seen.life == AI_LIFE_ALIVE)
                                AiThreatSet(seen, false, ui, 2, shooterPi.position, nowT, targetPos, false);
                        }
                    }
                    if (rayPassed && threatOld)
                    {
                        const int pickKind = AITargetKindFrom(tVeh >= 0, targetIsPlayer ? false
                            : placedRef[g_aiUnits[targetAiIdx].placedIndex].isDroideka);
                        float pickHullHp = -1.0f, pickHullSpd = 0.0f;
                        if (tVeh >= 0 && (size_t)tVeh < g_vehicles.size())
                        {
                            const VehicleState& tv = g_vehicles[(size_t)tVeh];
                            pickHullHp = (tv.maxHpOverride > 0.0f) ? tv.maxHpOverride : tv.hitPoints;
                            pickHullSpd = sqrtf(tv.driveVelX * tv.driveVelX + tv.driveVelZ * tv.driveVelZ + tv.flySpeed * tv.flySpeed);
                        }
                        const int pick = AIPickWeaponFor(shooterPi, pickKind, dT, pickHullHp, pickHullSpd);
                        if (pick >= 0 && pick != shooterPi.weaponIndex) { shooterPi.weaponIndex = pick; shooter.ammoInClip = -1; }
                        shooter.haveCachedTarget = true; shooter.targetHidden = false;
                        shooter.cachedTargetIsPlayer = targetIsPlayer;
                        shooter.cachedTargetIsObject = false;
                        shooter.cachedTargetAiIdx = targetAiIdx;
                        shooter.cachedTargetPos = targetPos;
                        if (!(g_fightOff & 1) && !targetIsPlayer && targetAiIdx < g_aiUnits.size() && tVeh < 0)
                        {
                            AIUnitState& seen = g_aiUnits[targetAiIdx];
                            if (!seen.haveCachedTarget && seen.life == AI_LIFE_ALIVE)
                            {
                                seen.haveCachedTarget = true; seen.cachedTargetIsPlayer = false; seen.cachedTargetAiIdx = ui;
                                seen.cachedTargetPos = shooterPi.position; seen.noiseSec = 0.0f; seen.lookSec = 0.0f;
                            }
                        }
                        if (!hadT || (targetIsPlayer && !prevTP))
                        {
                            shooter.aimSec = fmaxf(shooter.aimSec, 0.4f);
                            ++g_aiDiagReact;
                        }
                        if (!hadT || prevTP != targetIsPlayer || (!targetIsPlayer && prevTI != targetAiIdx))
                        {
                            const std::string& tcls = targetIsPlayer ? g_playerClassName
                                : (targetAiIdx < g_aiUnits.size() && g_aiUnits[targetAiIdx].placedIndex < placedRef.size())
                                ? placedRef[g_aiUnits[targetAiIdx].placedIndex].unitClass : g_playerClassName;
                            TryChatter(shooterPi.unitClass, shooterPi.position, "AcquiredTarget",
                                       ChatterTargetCtx(tcls, shooterPi.position.m_Y, targetPos.m_Y));
                        }
                    }
                }
            }
            if (!threatOld)
            {
                int curSlot = -1;
                if (hadT) for (int i = 0; i < 6; ++i)
                {
                    const AiThreatRec& t = shooter.threats[i];
                    if (t.ai == (size_t)-1 && !t.isPlayer) continue;
                    if (t.isPlayer == prevTP && (t.isPlayer || t.ai == prevTI)) { curSlot = i; break; }
                }
                const int bestSlot = AiThreatBest(shooter, nowT, shooterPi.position, shooterInVeh);
                bool take = false;
                if (bestSlot >= 0)
                {
                    if (curSlot < 0) take = true;
                    else
                    {
                        const AiThreatRec& ct = shooter.threats[curSlot];
                        const bool curSel = (ct.status == 2 || ct.status == 3 || ct.status == 4) &&
                                            AiThreatPriority(ct, shooterPi.position, nowT, shooterInVeh) > 0;
                        take = !curSel || AiThreatPriority(shooter.threats[bestSlot], shooterPi.position, nowT, shooterInVeh) >
                                           AiThreatPriority(ct, shooterPi.position, nowT, shooterInVeh) + 10;
                    }
                }
                if (!take && bestSlot >= 0 && curSlot >= 0)
                {
                    const AiThreatRec& ct = shooter.threats[curSlot];
                    if ((ct.status == 2 || ct.status == 3 || ct.status == 4) &&
                        AiThreatPriority(ct, shooterPi.position, nowT, shooterInVeh) > 0)
                    { shooter.haveCachedTarget = true; shooter.targetHidden = false; }
                }
                if (take)
                {
                    const AiThreatRec& bt = shooter.threats[bestSlot];                    const bool bP = bt.isPlayer;
                    const size_t bAi = bt.ai;
                    Vector3 bPos = bt.lastSeenPos;
                    float bHullHp = -1.0f, bHullSpd = 0.0f; bool bDk = false; int bVeh = -1;
                    if (!bP && bAi < g_aiUnits.size() && g_aiUnits[bAi].placedIndex < placedRef.size())
                    {
                        const AIUnitState& bu = g_aiUnits[bAi];
                        const PlacedInstance& bpi = placedRef[bu.placedIndex];
                        bPos = AiTargetBodyPos(bu, bpi, placedRef);
                        bDk = bpi.isDroideka; bVeh = bu.vehicle;
                        if (bVeh >= 0 && (size_t)bVeh < g_vehicles.size())
                        {
                            const VehicleState& bv = g_vehicles[(size_t)bVeh];
                            bHullHp = (bv.maxHpOverride > 0.0f) ? bv.maxHpOverride : bv.hitPoints;
                            bHullSpd = sqrtf(bv.driveVelX * bv.driveVelX + bv.driveVelZ * bv.driveVelZ + bv.flySpeed * bv.flySpeed);
                        }
                    }
                    else if (bP) bVeh = g_playerVehicle;
                    const float bdx = bPos.m_X - shooterPi.position.m_X, bdy = bPos.m_Y - shooterPi.position.m_Y, bdz = bPos.m_Z - shooterPi.position.m_Z;
                    const float bd = sqrtf(bdx * bdx + bdy * bdy + bdz * bdz);
                    const int pick = AIPickWeaponFor(shooterPi, AITargetKindFrom(bVeh >= 0, bDk), bd, bHullHp, bHullSpd);
                    if (pick >= 0 && pick != shooterPi.weaponIndex) { shooterPi.weaponIndex = pick; shooter.ammoInClip = -1; }
                    shooter.haveCachedTarget = true; shooter.targetHidden = false;
                    shooter.cachedTargetIsPlayer = bP;
                    shooter.cachedTargetIsObject = false;
                    shooter.cachedTargetAiIdx = bP ? (size_t)-1 : bAi;
                    shooter.cachedTargetPos = bPos;
                    if (!hadT || (bP && !prevTP)) { shooter.aimSec = fmaxf(shooter.aimSec, 0.4f); ++g_aiDiagReact; }
                    if (!hadT || prevTP != bP || (!bP && prevTI != bAi))
                    {
                        const std::string& tcls = bP ? g_playerClassName
                            : (!bP && bAi < g_aiUnits.size() && g_aiUnits[bAi].placedIndex < placedRef.size())
                            ? placedRef[g_aiUnits[bAi].placedIndex].unitClass : g_playerClassName;
                        TryChatter(shooterPi.unitClass, shooterPi.position, "AcquiredTarget",
                                   ChatterTargetCtx(tcls, shooterPi.position.m_Y, bPos.m_Y));
                    }
                }
                targetIsPlayer = shooter.haveCachedTarget && shooter.cachedTargetIsPlayer;
                targetAiIdx = shooter.haveCachedTarget ? shooter.cachedTargetAiIdx : (size_t)-1;
            }
            if (!shooter.haveCachedTarget && shooter.mgKind == AI_GOAL_DESTROY && shooter.mgDestr >= 0
                && (size_t)shooter.mgDestr < g_placedDestructibles.size())
            {
                const PlacedDestructibleState& d = g_placedDestructibles[(size_t)shooter.mgDestr];
                const float dx = d.colCenter.m_X - shooterPi.position.m_X, dy = d.colCenter.m_Y - shooterPi.position.m_Y,
                            dz = d.colCenter.m_Z - shooterPi.position.m_Z;
                if (d.alive && d.placed < placedRef.size() && dx * dx + dy * dy + dz * dz <= wpn.maxRange * wpn.maxRange)
                {
                    Vector3 eyeT = shooterPi.position; eyeT.m_Y += AI_EYE_HEIGHT;
                    Vector3 toT(d.colCenter.m_X - eyeT.m_X, d.colCenter.m_Y - eyeT.m_Y, d.colCenter.m_Z - eyeT.m_Z);
                    const float dT = sqrtf(toT.m_X * toT.m_X + toT.m_Y * toT.m_Y + toT.m_Z * toT.m_Z);
                    bool clear = false;
                    if (dT >= 0.001f)
                    {
                        float losD; Vector3 losP; size_t losPlaced = SIZE_MAX;
                        const bool blocked = FireRayHitTest(eyeT, Vector3(toT.m_X / dT, toT.m_Y / dT, toT.m_Z / dT),
                                                            fmaxf(0.1f, dT - 0.2f), uniqueModels, placedRef, losD, losP,
                                                            shooter.placedIndex, true, &losPlaced);
                        clear = !blocked || losPlaced == d.placed;
                    }
                    if (clear)
                    {
                        shooter.haveCachedTarget = true; shooter.targetHidden = false;
                        shooter.cachedTargetIsPlayer = false; shooter.cachedTargetIsObject = true;
                        shooter.cachedTargetObjPlaced = d.placed; shooter.cachedTargetAiIdx = (size_t)-1;
                        shooter.cachedTargetPos = d.colCenter;
                    }
                }
            }
            if (dkTraceThis && nDkRec > 0)
            {
                ++s_dkTraceLines;
                std::string dks, candsS, thrS;
                for (int i = 0; i < 6; ++i)
                {
                    const AiThreatRec& t = shooter.threats[i];
                    if (t.ai == (size_t)-1 && !t.isPlayer) continue;
                    char tb[96];
                    snprintf(tb, sizeof(tb), " %u/p%d/s%d/pri%d", (unsigned)t.ai, (int)t.isPlayer, t.status,
                             AiThreatPriority(t, shooterPi.position, nowT, shooterInVeh));
                    thrS += tb;
                }
                for (int q = 0; q < nDkRec; ++q)
                {
                    char db[160];
                    int rank = 0; for (int c = 0; c < nCand; ++c) if (cands[c].ai != dkRecs[q].ai && cands[c].cost <= dkRecs[q].cost) ++rank;
                    snprintf(db, sizeof(db), " dk%u d=%.1f cost=%.0f list=%d rank=%d ray=%d los=%d", (unsigned)dkRecs[q].ai, dkRecs[q].d,
                             dkRecs[q].cost, dkRecs[q].offered ? 1 : 0, dkRecs[q].offered ? rank : -1,
                             dkRecs[q].tested ? 1 : 0, dkRecs[q].los ? 1 : 0);
                    dks += db;
                }
                for (int c = 0; c < nCand; ++c)
                {
                    char cb[96];
                    const bool isDk = c < nCand && cands[c].ai < g_aiUnits.size() && g_aiUnits[cands[c].ai].placedIndex < placedRef.size()
                        && placedRef[g_aiUnits[cands[c].ai].placedIndex].isDroideka;
                    snprintf(cb, sizeof(cb), " #%d=%u%s(%.0f)", c, (unsigned)cands[c].ai, isDk ? "dk" : "", cands[c].cost);
                    candsS += cb;
                }
                checkpointf("DEKATGT t=%.1f u%u %s pos(%.0f %.0f %.0f) hostiles=%d nray=%d target=%s%s |%s | cands%s | thr%s",
                            MissionClockSec(), (unsigned)ui, shooterPi.unitClass.c_str(), shooterPi.position.m_X, shooterPi.position.m_Y,
                            shooterPi.position.m_Z, nHostile, nRay,
                            shooter.haveCachedTarget ? (targetIsPlayer ? "player" : "ai") : "none",
                            (shooter.haveCachedTarget && !targetIsPlayer) ? ("#" + std::to_string(targetAiIdx)).c_str() : "",
                            dks.c_str(), candsS.c_str(), thrS.c_str());
            }
        }

        if (shooter.thinkRan)
        {
            shooter.thinkRan = false;
            if (!shooter.haveCachedTarget && shooter.thinkHadT && !(g_fightOff & 16))
            {
                bool alive = false; Vector3 tp;
                if (shooter.thinkPrevTP) { alive = playerHealth > 0.0f; tp = playerPos; }
                else if (shooter.thinkPrevTI < g_aiUnits.size())
                {
                    const AIUnitState& t = g_aiUnits[shooter.thinkPrevTI];
                    alive = t.life == AI_LIFE_ALIVE && t.placedIndex < placedRef.size() && placedRef[t.placedIndex].team >= 0;
                    if (alive) tp = placedRef[t.placedIndex].position;
                }
                const float rng = wpn.maxRange > 0.0f ? wpn.maxRange : 60.0f;
                const float dx = tp.m_X - shooterPi.position.m_X, dz = tp.m_Z - shooterPi.position.m_Z;
                if (alive && dx * dx + dz * dz < (rng + 10.0f) * (rng + 10.0f))
                {
                    shooter.haveCachedTarget = true; shooter.targetHidden = true;
                    shooter.cachedTargetIsPlayer = shooter.thinkPrevTP; shooter.cachedTargetAiIdx = shooter.thinkPrevTI;
                    shooter.cachedTargetIsObject = false;
                }
            }
        }
        phaseClock.to(2);
        if (shooter.haveCachedTarget && shooter.targetHidden) { shooter.trig.state = 0; shooter.trkValid = false; continue; }
        if (!shooter.haveCachedTarget) { shooter.trig.state = 0; shooter.trkValid = false; continue; }

        bool targetIsPlayer = shooter.cachedTargetIsPlayer;
        Vector3 targetPos = shooter.cachedTargetPos;
        const bool targetIsObject = shooter.cachedTargetIsObject;
        if (targetIsObject)
        {
            const int di = shooter.mgDestr;
            if (di < 0 || (size_t)di >= g_placedDestructibles.size() || !g_placedDestructibles[(size_t)di].alive)
            { shooter.haveCachedTarget = false; shooter.cachedTargetIsObject = false; continue; }
            targetPos = g_placedDestructibles[(size_t)di].colCenter;
            targetIsPlayer = false;
        }
        else if (!targetIsPlayer)
        {
            if (shooter.cachedTargetAiIdx >= g_aiUnits.size()) { shooter.haveCachedTarget = false; continue; }
            const AIUnitState& tgt = g_aiUnits[shooter.cachedTargetAiIdx];
            if (tgt.placedIndex >= placedRef.size()) { shooter.haveCachedTarget = false; continue; }
            const PlacedInstance& tgtPi = placedRef[tgt.placedIndex];
            if (tgtPi.team < 0 || tgt.life != AI_LIFE_ALIVE) { if (tgtPi.team >= 0) ++g_deadTgtDropped; shooter.haveCachedTarget = false; continue; }
            targetPos = AiTargetBodyPos(tgt, tgtPi, placedRef);
        }
        else if (playerHealth <= 0.0f) { shooter.haveCachedTarget = false; continue; }

        const size_t shooterWeaponModel = (shooterPi.weaponIndex >= 0 && (size_t)shooterPi.weaponIndex < g_weaponTable.size())
            ? g_weaponTable[(size_t)shooterPi.weaponIndex].modelIndex : (size_t)-1;
        Vector3 eye = (shooterPi.modelIndex < uniqueModels.size())
            ? WeaponFireWorldPos(shooterPi.position, shooterPi.rotation, uniqueModels[shooterPi.modelIndex],
                  shooterWeaponModel < uniqueModels.size() ? &uniqueModels[shooterWeaponModel] : nullptr, AI_EYE_HEIGHT)
            : Vector3(shooterPi.position.m_X, shooterPi.position.m_Y + AI_EYE_HEIGHT, shooterPi.position.m_Z);
        Vector3 aimPoint = targetPos; aimPoint.m_Y += AIM_POINT_HEIGHT;
        Vector3 toTarget(aimPoint.m_X - eye.m_X, aimPoint.m_Y - eye.m_Y, aimPoint.m_Z - eye.m_Z);
        float dist = sqrtf(toTarget.m_X * toTarget.m_X + toTarget.m_Y * toTarget.m_Y + toTarget.m_Z * toTarget.m_Z);
        if (dist < 0.001f) continue;
        Vector3 dir(toTarget.m_X / dist, toTarget.m_Y / dist, toTarget.m_Z / dist);
        float bubbleOffLen = -1.0f;
        Vector3 bubbleDir = dir;
        {
            const AimBubble* tb = targetIsObject ? nullptr : targetIsPlayer ? &g_playerBubble
                : (shooter.cachedTargetAiIdx < g_aiUnits.size() ? &g_aiUnits[shooter.cachedTargetAiIdx].bubble : nullptr);
            if (tb)
            {
                const Vector3 off = BubbleAimPointOffset(*tb, eye, aimPoint, wpn.aiBubbleSizeMult, wpn.aiBubbleDistDiv, wpn.aiBubbleClamp, targetIsPlayer, false);
                const Vector3 bt(toTarget.m_X + off.m_X, toTarget.m_Y + off.m_Y, toTarget.m_Z + off.m_Z);
                const float bl = sqrtf(bt.m_X * bt.m_X + bt.m_Y * bt.m_Y + bt.m_Z * bt.m_Z);
                if (bl > 0.001f) bubbleDir = Vector3(bt.m_X / bl, bt.m_Y / bl, bt.m_Z / bl);
                bubbleOffLen = sqrtf(off.m_X * off.m_X + off.m_Y * off.m_Y + off.m_Z * off.m_Z);
            }
        }
        {
            const retail_ai::V3 want{ bubbleDir.m_X, bubbleDir.m_Y, bubbleDir.m_Z };
            if (!shooter.trkValid)
            {
                const float y0 = (shooter.aimYawValid && !shooterPi.isDroideka) ? shooter.aimYaw : 2.0f * atan2f(shooterPi.rotation.m_Y, shooterPi.rotation.m_W) - 3.14159265f;
                shooter.trkDir = retail_ai::V3{ -sinf(y0), 0.0f, -cosf(y0) }; shooter.trkVel = retail_ai::V3{ 0.0f, 0.0f, 0.0f }; shooter.trkValid = true;
            }
            if (!targetIsPlayer && AiLodTier(shooterPi.position, playerPos, AiLodPlayerInWorld(), shooter.trkDir.x, shooter.trkDir.z) < 3) { shooter.trkDir = want; shooter.trkVel = retail_ai::V3{ 0.0f, 0.0f, 0.0f }; }
            else
            {
                const float skF = BubbleSkillF(!(g_playerTeam >= 1 && shooterPi.team == g_playerTeam));
                const float half = retail_ai::IsWeaponCannonLabel(wpn.weaponClassLabel.c_str()) ? 1.0f : 0.5f;
                retail_ai::TrackStep(shooter.trkDir, shooter.trkVel, want, deltaSec, retail_ai::TrackAccel(skF) * half, retail_ai::TrackDamp(skF) * half);
            }
        }
        if (meleeW != nullptr)
        {
            const float targetYaw = atan2f(-dir.m_X, -dir.m_Z);
            if (WampaTraceIs((int)ui, shooterPi.unitClass))
                checkpointf("WB t %.2f d %.1f st %d jl %d cd %.2f tgt %d wx %.1f", g_aiClock, dist, shooter.meleeState,
                            (int)shooter.jumpLeg, shooter.meleeJumpAt >= 0.0f ? shooter.meleeJumpAt - g_aiClock : -99.0f,
                            targetIsPlayer ? -1 : (int)shooter.cachedTargetAiIdx, targetPos.m_X);
            shooter.wantYaw = targetYaw; shooter.haveWantYaw = true; shooter.wantSrc = 1;
            const float curYaw = shooter.aimYawValid ? shooter.aimYaw : 2.0f * atan2f(shooterPi.rotation.m_Y, shooterPi.rotation.m_W) - 3.14159265f;
            if (g_heroAiDiag)
            {
                static float s_md = 0.0f; s_md += deltaSec;
                if (s_md > 1.0f)
                    checkpointf("MELEE GATE unit %u \"%s\": dist %.2f max %.2f angle %.1f (yaw %.1f target %.1f) aimValid %d state %d",
                                (unsigned)ui, shooterPi.unitClass.c_str(), dist, meleeW->maxRange, fabsf(AngleDiff(curYaw, targetYaw)) * 57.2958f,
                                curYaw * 57.2958f, targetYaw * 57.2958f, (int)shooter.aimYawValid, shooter.meleeState);
            }
            float meleeWpnSpeed = -1.0f;
            { auto mlit = g_unitClassLoadout.find(shooterPi.unitClass); if (mlit != g_unitClassLoadout.end() && mlit->second.maxSpeed > 0.0f) meleeWpnSpeed = mlit->second.maxSpeed; }
            const bool inMeleePattern = EngageOldToken() || meleeWpnSpeed <= 0.0f || dist <= meleeW->maxRange + 5.0f * meleeWpnSpeed;
            if (!inMeleePattern)
            {
                shooter.meleeJumpAt = -1.0f; shooter.meleeSpellTgt = -9;
                continue;
            }
            const float mdx = targetPos.m_X - shooterPi.position.m_X, mdz = targetPos.m_Z - shooterPi.position.m_Z;
            const bool meleeSliding = (shooter.cmMode == 7 && sqrtf(mdx * mdx + mdz * mdz) > 1.0f);
            if (!AiDeflectOldToken() && g_aiClock > shooter.aiDeflectAt)
            {
                shooter.aiDeflect = !shooter.aiDeflect;
                const float u = (float)rand() / (float)RAND_MAX;
                shooter.aiDeflectAt = g_aiClock + (shooter.aiDeflect ? 3.0f + 4.0f * u : 1.5f + 2.5f * u);
            }
            if (!MeleeJumpOldToken() && !shooterPi.isDroideka && shooterPi.unitClass.find("acklay") == std::string::npos)
            {
                shooter.meleeJumpInBlock = true;
                const int tgtKey = targetIsPlayer ? -1 : (int)shooter.cachedTargetAiIdx;
                static uint32_t s_armN = 0, s_gateN = 0, s_lineN = 0, s_jumpN = 0, s_blkN = 0, s_expN = 0, s_slideN = 0; static float s_reportAt = 0.0f;
                ++s_blkN;
                const bool expired = g_aiClock > shooter.meleeJumpAt && shooter.meleeJumpAt >= 0.0f;
                if (expired) ++s_expN;
                if (expired && !shooter.jumpLeg && !shooter.thrown && shooter.meleeState < 0 && shooter.chokeTimer <= 0.0f
                    && meleeSliding && !JumpGateOldToken())
                    ++s_slideN;
                if (HuntBalToken() && expired && (shooter.jumpLeg || shooter.thrown || shooter.meleeState >= 0 || shooter.chokeTimer > 0.0f))
                    ++s_gateN;
                const bool targetChanged = !EngageOldToken() && shooter.meleeSpellTgt != tgtKey;
                shooter.meleeSpellTgt = tgtKey;
                const int jumpKey = WampaJumpArmOldToken() ? tgtKey : (int)shooter.lifeGen;
                const bool entryArm = !WampaJumpLifeOldToken() && (!meleeWasInBlock || targetChanged);
                if (entryArm || shooter.meleeJumpTgt != jumpKey || shooter.meleeJumpAt < 0.0f)
                {
                    shooter.meleeJumpTgt = jumpKey;
                    shooter.meleeJumpAt = g_aiClock + 3.0f * (float)rand() / (float)RAND_MAX;
                    if (HuntBalToken())
                    {
                        static bool s_armOnce = false;
                        if (!s_armOnce) { s_armOnce = true; checkpointf("HUNTBAL melee jump clock: %s (T1d InitMelee 0x00660a70)", WampaJumpArmOldToken() ? "re-armed on every target change - OLD" : (WampaJumpLifeOldToken() ? "armed once per life - HUNTBAL2" : "re-armed on every melee-pattern entry / Engage re-entry - new")); }
                        ++s_armN;
                    }
                    if (targetChanged) continue;
                }
                else if (g_aiClock > shooter.meleeJumpAt && !shooter.jumpLeg && !shooter.thrown && shooter.meleeState < 0
                         && shooter.chokeTimer <= 0.0f && (!meleeSliding || JumpGateOldToken()))
                {
                    float jx = targetPos.m_X - shooterPi.position.m_X, jz = targetPos.m_Z - shooterPi.position.m_Z;
                    const float d2 = jx * jx + jz * jz, dl = sqrtf(fmaxf(d2, 1e-6f));
                    jx /= dl; jz /= dl;
                    bool toward = true;
                    if (!(d2 > 25.0f))
                    {
                        toward = false;
                        const int pick = rand() % 3;
                        if (pick == 0) { const float t = jx; jx = jz; jz = t; }
                        else { const float sg = pick == 1 ? 1.0f : -1.0f; const float nx = -jz * sg, nz = jx * sg; jx = nx; jz = nz; }
                    }
                    const Vector3 to(shooterPi.position.m_X + jx * 25.0f, shooterPi.position.m_Y, shooterPi.position.m_Z + jz * 25.0f);
                    const bool clear = AIStraightWalkClear(shooterPi.position, to, uniqueModels, placedRef, shooter.placedIndex, nullptr, nullptr, -1);
                    if (clear)
                    {
                        auto lit = g_unitClassLoadout.find(shooterPi.unitClass);
                        const float jh = (lit != g_unitClassLoadout.end() && lit->second.classJumpHeight > 0.0f) ? lit->second.classJumpHeight : 1.0f;
                        const float runV = (lit != g_unitClassLoadout.end() && lit->second.maxSpeed > 0.0f) ? lit->second.maxSpeed : 7.0f;
                        const float g = MeleeTokenSet("wampajumpold") ? 9.81f : 18.0f;
                        const float vy = sqrtf(2.0f * g * jh), dur = 2.0f * vy / g;
                        float len = runV * 1.3f * dur;
                        if (toward) len = fminf(len, fmaxf(0.0f, dl - 1.0f));
                        shooter.jumpFrom = shooterPi.position;
                        shooter.jumpTo = Vector3(shooterPi.position.m_X + jx * len, shooterPi.position.m_Y, shooterPi.position.m_Z + jz * len);
                        shooter.jumpVy = vy; shooter.jumpDur = dur; shooter.jumpT = 0.0f; shooter.jumpG = g;
                        shooter.jumpLeg = true; shooter.meleeJumpLeg = true; shooter.localPathValid = false; shooter.jumpArcKey = 0;
                        shooter.meleeJumpAt = g_aiClock + 5.0f + 5.0f * (float)rand() / (float)RAND_MAX;
                        static uint32_t s_mj = 0;
                        ++s_mj; ++s_jumpN;
                        if (HuntBalToken() || s_mj <= 20 || s_mj % 50 == 0)
                            checkpointf("MELEEJUMP #%u u%u \"%s\" t %.2f %s, %.1f m, target %.1f m", s_mj, (unsigned)ui, shooterPi.unitClass.c_str(),
                                        g_aiClock, toward ? "at the target" : "sideways", len, dl);
                    }
                    else { ++s_lineN; shooter.meleeJumpAt = g_aiClock + 4.0f; }
                }
                if (HuntBalToken() && g_aiClock >= s_reportAt)
                {
                    s_reportAt = g_aiClock + 60.0f;
                    unsigned aliveW = 0;
                    for (const AIUnitState& o : g_aiUnits)
                        if (o.life == AI_LIFE_ALIVE && o.placedIndex < placedRef.size()
                            && placedRef[o.placedIndex].unitClass.find("wampa") != std::string::npos) ++aliveW;
                    checkpointf("HUNTBAL t %.0f alive_wampas %u | block-frames %u expired %u arms %u gated %u line-blocked %u jumps %u slide-refused %u",
                                g_aiClock, aliveW, s_blkN, s_expN, s_armN, s_gateN, s_lineN, s_jumpN, s_slideN);
                }
                if (shooter.jumpLeg && shooter.meleeJumpLeg && shooter.meleeState < 0 && shooter.jumpT > 0.5f
                    && shooter.jumpVy - shooter.jumpG * shooter.jumpT > -6.3f
                    && fabsf(AngleDiff(curYaw, targetYaw)) <= 45.0f * DEG2RAD && dist <= meleeW->maxRange + 2.0f)
                {
                    const int jf = MeleeStateNamed(*meleeW, "JUMPATTACK_FALL");
                    if (jf >= 0)
                    {
                        MeleeEnterState(shooter, shooterPi, *meleeW, jf, true, playerPos);
                        static uint32_t s_ja = 0; if (++s_ja <= 20 || s_ja % 50 == 0) checkpointf("MELEEJUMP attack #%u u%u \"%s\" JUMPATTACK_FALL", s_ja, (unsigned)ui, shooterPi.unitClass.c_str());
                    }
                }
                if (shooter.jumpLeg) continue;
            }
            if (!HeroAiForceOld())
            {
                if (AiThrowBusy(ui)) continue;
                if (AiChokeFrame(ui, shooterPi, eye, dir, deltaSec, placedRef, uniqueModels)) continue;
                const int throwW = AIPickMeleeThrowFor(shooterPi, dist);
                if (throwW >= 0 && fabsf(AngleDiff(curYaw, targetYaw)) <= 45.0f * DEG2RAD)
                {
                    AiSaberThrowBegin(ui, shooterPi, throwW, eye, dir, uniqueModels, placedRef, terrainData);
                    continue;
                }
            }
            if (fabsf(AngleDiff(curYaw, targetYaw)) <= 45.0f * DEG2RAD && dist <= meleeW->maxRange)
                MeleeAiFirePress(shooter, shooterPi, *meleeW, playerPos, BubbleSkillF(!(g_playerTeam >= 1 && shooterPi.team == g_playerTeam)));
            continue;
        }
        bool nadeOrderOk = true;
        if (NadeOrderOldToken())
        {
            const float nty = atan2f(-dir.m_X, -dir.m_Z);
            const float ncy = (shooter.aimYawValid && !shooterPi.isDroideka) ? shooter.aimYaw
                            : 2.0f * atan2f(shooterPi.rotation.m_Y, shooterPi.rotation.m_W) - 3.14159265f;
            nadeOrderOk = shooter.fireCooldown <= 0.0f
                && (shooterPi.isDroideka || fabsf(AngleDiff(ncy, nty)) <= 0.35f);
        }
        if (nadeOrderOk)
        {
            if (shooter.grenadeCooldown > 0.0f) shooter.grenadeCooldown -= deltaSec;
            {
                AIUnitState::Ability* gab = nullptr;
                for (AIUnitState::Ability& ab : shooter.abilities) if (ab.kind == ABIL_GRENADE && ab.reserve > 0) { gab = &ab; break; }
                const bool canThrow = gab != nullptr && shooter.grenadeCooldown <= 0.0f;
                if (canThrow)
                {
                    const int gw = gab->weaponIndex;
                    const WeaponStats& gwpn = g_weaponTable[(size_t)gw];
                    shooter.grenadeReserve = gab->reserve;
                    bool crowdOk = true;
                    if (!CrowdNadeOldToken())
                    {
                        const int tTeam = targetIsPlayer ? playerTeam
                            : (shooter.cachedTargetAiIdx < g_aiUnits.size() && g_aiUnits[shooter.cachedTargetAiIdx].placedIndex < placedRef.size())
                            ? placedRef[g_aiUnits[shooter.cachedTargetAiIdx].placedIndex].team : -1;
                        const bool tInVeh = targetIsPlayer ? g_playerVehicle >= 0
                            : (shooter.cachedTargetAiIdx < g_aiUnits.size() && g_aiUnits[shooter.cachedTargetAiIdx].vehicle >= 0);
                        const bool tDeka = !targetIsPlayer && shooter.cachedTargetAiIdx < g_aiUnits.size()
                            && g_aiUnits[shooter.cachedTargetAiIdx].placedIndex < placedRef.size()
                            && placedRef[g_aiUnits[shooter.cachedTargetAiIdx].placedIndex].isDroideka;
                        if (!tInVeh && !tDeka && tTeam >= 0)
                        {
                            int allies = 0, enemies = 0;
                            auto count = [&](const Vector3& p, int team) {
                                const float dx = p.m_X - targetPos.m_X, dy = p.m_Y - targetPos.m_Y, dz = p.m_Z - targetPos.m_Z;
                                if (dx * dx + dy * dy + dz * dz >= 81.0f) return;
                                if (IsHostile(tTeam, team)) ++enemies; else ++allies;
                            };
                            for (size_t oi = 0; oi < g_aiUnits.size(); ++oi)
                            {
                                const AIUnitState& o = g_aiUnits[oi];
                                if (o.life != AI_LIFE_ALIVE || o.vehicle >= 0 || o.placedIndex >= placedRef.size()) continue;
                                if (!targetIsPlayer && oi == shooter.cachedTargetAiIdx) continue;
                                count(placedRef[o.placedIndex].position, placedRef[o.placedIndex].team);
                            }
                            if (!targetIsPlayer && playerHealth > 0.0f && g_playerVehicle < 0) count(playerPos, playerTeam);
                            const bool inCrowd = allies > 3 && enemies == 0;
                            const bool windowOld = NadeWindowOldToken();
                            const bool windowOk = ((int)(ui % 10u) == (int)(((int)(g_aiClock / 3.0f)) % 10));
                            const float skill01 = AiFloatSkill01(shooterPi.team);
                            const int roll = windowOld
                                ? (int)(((uint32_t)ui * 2654435761u + (uint32_t)(MissionClockSec() * 10.0f)) % 100u)
                                : (int)((((int)(ui % 100000u) + (int)(g_aiClock * 10.0f)) % 100 + 100) % 100);
                            crowdOk = (inCrowd || (!windowOld && windowOk)) && roll <= (int)(skill01 * 100.0f);
                            static uint32_t s_cn = 0, s_cnOk = 0; ++s_cn; if (crowdOk) ++s_cnOk;
                            if (s_cn <= 8 || s_cn % 200 == 0)
                                checkpointf("CROWDNADE unit %u: target team %d allies %d enemies %d window %d -> %s (roll %d / %.0f) [%u of %u allowed]",
                                            (unsigned)ui, tTeam, allies, enemies, (!windowOld && windowOk) ? 1 : 0, crowdOk ? "throw" : "no grenade", roll, skill01 * 100.0f, s_cnOk, s_cn);
                        }
                    }
                    if (crowdOk && shooter.grenadeReserve > 0
                        && dist >= gwpn.minRange && dist <= gwpn.maxRange)
                    {
                        Vector3 gd = dir;
                        if (gwpn.shotElevate > 0.0001f)
                        {
                            const float el = gwpn.shotElevate;
                            const float hL = sqrtf(dir.m_X * dir.m_X + dir.m_Z * dir.m_Z);
                            if (hL > 0.0001f)
                            {
                                const float ce = cosf(el), se = sinf(el);
                                const float nh = dir.m_Y * -se + hL * ce;
                                const float ny = dir.m_Y * ce + hL * se;
                                gd = Vector3(dir.m_X / hL * nh, ny, dir.m_Z / hL * nh);
                            }
                        }
                        StartAIAction(shooter, ABIL_GRENADE, gw,  true, gd, targetPos);
                        shooter.grenadeReserve--;
                        gab->reserve = shooter.grenadeReserve;
                        shooter.grenadeCooldown = 8.0f;
                        checkpointf("M202 AI grenade: unit %u threw \"%s\" at %.1fm (band %.0f-%.0f) reserve=%d",
                            (unsigned)ui, gwpn.name.c_str(), dist, gwpn.minRange, gwpn.maxRange,
                            shooter.grenadeReserve);
                        continue;
                    }
                }
            }
        }

        if (shooter.fireCooldown > 0.0f) continue;

        {
            const float targetYaw = atan2f(-dir.m_X, -dir.m_Z);
            if (shooter.poseSpeed < 1.0f || !shooterPi.isDroideka) { shooter.wantYaw = targetYaw; shooter.haveWantYaw = true; shooter.wantSrc = 1;   }
            const float curYaw = (shooter.aimYawValid && !shooterPi.isDroideka) ? shooter.aimYaw
                               : 2.0f * atan2f(shooterPi.rotation.m_Y, shooterPi.rotation.m_W) - 3.14159265f;
            const float FIRE_FACING_TOL = 0.35f;
            if (!shooterPi.isDroideka && fabsf(AngleDiff(curYaw, targetYaw)) > FIRE_FACING_TOL) { ++g_aiFireHeldForTurn; continue; }
        }

        const bool aiUnlimited = (wpn.roundsPerClip <= 0.0f);

        if (wpn.heatRecoverRate > 0.0f)
        {
            shooter.weaponHeat -= wpn.heatRecoverRate * deltaSec;
            if (shooter.weaponHeat < 0.0f) shooter.weaponHeat = 0.0f;
            if (shooter.overheated && shooter.weaponHeat < wpn.heatThreshold) shooter.overheated = false;
        }
        if (shooter.overheated) continue;

        if (!aiUnlimited && shooter.ammoInClip < 0)
            shooter.ammoInClip = (int)wpn.roundsPerClip;
        if (shooter.reloadTimer > 0.0f) continue;
        if (!aiUnlimited && shooter.ammoInClip <= 0)
        {
            shooter.reloadTimer = (wpn.reloadTime > 0.0f) ? wpn.reloadTime : 1.5f;
            shooter.reloadAnimClock = 0.0f;
            continue;
        }
        if (!AiTriggerAllows(shooter.trig, wpn, BubbleSkillF(!(g_playerTeam >= 1 && shooterPi.team == g_playerTeam)))) continue;
        const bool aiSalvoOld = AiSalvoOldToken();
        int salvoShots = wpn.salvoCount > 1 ? wpn.salvoCount : 1;
        if (!aiUnlimited)
        {
            if (aiSalvoOld) shooter.ammoInClip--;
            else { if (salvoShots > shooter.ammoInClip) salvoShots = shooter.ammoInClip; shooter.ammoInClip -= salvoShots; }
        }
        if (aiSalvoOld) salvoShots = wpn.salvoCount > 1 ? wpn.salvoCount : 1;

        const int aiShots = (wpn.shotsPerSalvo > 1 ? wpn.shotsPerSalvo : 1) * salvoShots;

        if (wpn.heatPerShot > 0.0f)
        {
            shooter.weaponHeat += wpn.heatPerShot * (float)aiShots;
            if (shooter.weaponHeat >= 1.0f) { shooter.weaponHeat = 1.0f; shooter.overheated = true; }
        }

        shooter.fireCooldown = wpn.shotDelay;
        if (!aiSalvoOld && salvoShots > 1) shooter.fireCooldown += (float)(salvoShots - 1) * wpn.salvoDelay;
        if (wpn.maxPressedTime > 0.0f)
        {
            const float tf = BubbleSkillF(!(g_playerTeam >= 1 && shooterPi.team == g_playerTeam));
            const float u = (float)rand() / (float)RAND_MAX;
            shooter.fireCooldown += (0.15f + (fmaxf(0.15f, tf) - 0.15f) * u) * wpn.maxPressedTime;
        }
        else if (wpn.triggerSingle && !MeleeTokenSet("trigsingleold"))
        {
            const float u = (float)rand() / (float)RAND_MAX;
            float wait;
            if (wpn.zoomMax >= 6.0f) wait = 2.0f + u;
            else
            {
                const float tf = BubbleSkillF(!(g_playerTeam >= 1 && shooterPi.team == g_playerTeam));
                const float scale = fmaxf(0.0f, 1.0f - (tf * 0.8f + 0.1f));
                wait = scale * (0.2f + 1.8f * u);
            }
            shooter.fireCooldown = fmaxf(shooter.fireCooldown, wait);
        }
        shooter.aimSec = 1.0f;
        combatShotsThisFrame++;

        if (wpn.fireSoundClip >= 0)
        {
            const float adx = eye.m_X - playerPos.m_X;
            const float ady = eye.m_Y - playerPos.m_Y;
            const float adz = eye.m_Z - playerPos.m_Z;
            const float distToListener = sqrtf(adx * adx + ady * ady + adz * adz);
            const float spaceGain = SoundSpaceGain(eye);
            const float shippedGain = RetailFireLevel(distToListener, FireAttribForWeapon(wpn.name)) * spaceGain;
            const float oldCurveGain = (distToListener >= 400.0f) ? 0.0f
                : ((distToListener <= 11.0f) ? 1.0f : 11.0f / (11.0f + 3.5f * (distToListener - 11.0f))) * spaceGain;
            const float gain = CisFireOldToken() ? oldCurveGain : shippedGain;
            bool cgPlayed = false;
            if (gain > 0.0f)
                cgPlayed = PlaySoundClip(wpn.fireSoundClip, gain, (int)ui, RandomWeaponFirePitchRate());
            CisFireRecord(shooterPi.team, wpn.name, gain, oldCurveGain, distToListener, cgPlayed, g_aiClock);
            if (wpn.name == "rep_weap_inf_chaingun")
            { static int s_cgN = 0; if (s_cgN++ < 8) checkpointf("M254 chaingun AI: clip %d gain %.2f dist %.1f played %d", wpn.fireSoundClip, gain, distToListener, (int)cgPlayed); }
        }

        if (targetIsPlayer && bubbleOffLen >= 0.0f) { ++g_bubbleDiagShots; g_bubbleDiagOffSum += bubbleOffLen; }
        if (targetIsPlayer) { g_smpShotsAtPlayer += (uint32_t)aiShots; g_cisInfShotsAtPlayer += (uint32_t)aiShots; }
        {
            const bool tDk = !targetIsPlayer && shooter.cachedTargetAiIdx < g_aiUnits.size() && g_aiUnits[shooter.cachedTargetAiIdx].placedIndex < placedRef.size()
                && placedRef[g_aiUnits[shooter.cachedTargetAiIdx].placedIndex].isDroideka;
            (tDk ? g_shotsAtDeka : g_shotsAtOther) += (uint32_t)aiShots;
            if (tDk)
            {
                static int s_dwStat = -1;
                if (s_dwStat < 0) { char ab[512] = {}; if (FILE* af = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t an = fread(ab, 1, sizeof(ab) - 1, af); ab[an] = 0; fclose(af); } s_dwStat = strstr(ab, "dwstat") ? 1 : 0; }
                if (s_dwStat)
                {
                    g_dekaWeapShots[shooterPi.unitClass + " " + wpn.name] += (uint32_t)aiShots;
                    g_dekaWeapTotal += (uint32_t)aiShots;
                    static uint32_t s_dwPrinted = 0;
                    if (g_dekaWeapTotal - s_dwPrinted >= 5u)
                    {
                        s_dwPrinted = g_dekaWeapTotal;
                        std::string tb;
                        for (const auto& kv : g_dekaWeapShots) tb += " " + kv.first + "=" + std::to_string(kv.second);
                        checkpointf("DEKAWEAP AI shots at droidekas %u, by class+weapon:%s", g_dekaWeapTotal, tb.c_str());
                    }
                }
            }
            if (shooterPi.team >= 1 && shooterPi.team <= 3) g_teamShots[shooterPi.team] += (uint32_t)aiShots;
            if (!targetIsPlayer && shooter.cachedTargetAiIdx < g_aiUnits.size() && g_aiUnits[shooter.cachedTargetAiIdx].placedIndex < placedRef.size())
            {
                const std::string& tc = placedRef[g_aiUnits[shooter.cachedTargetAiIdx].placedIndex].unitClass;
                g_shotsAtClass[tc] += (uint32_t)aiShots; g_shotDistAtClass[tc] += (double)dist * aiShots;
            }
        }
        const Vector3 aimLine(shooter.trkDir.x, shooter.trkDir.y, shooter.trkDir.z);
        if (wpn.ordIsEmitter)
            FireEmitterShot(eye, dir, wpn, shooterPi.team, ui, uniqueModels, placedRef, nullptr, (float)aiShots);
        if (shooter.aiSpreadWeapon != shooterPi.weaponIndex) { shooter.aiSpread = 0.0f; shooter.aiSpreadWeapon = shooterPi.weaponIndex; }
        const float spMove = fminf(1.0f, sqrtf(shooter.velX * shooter.velX + shooter.velZ * shooter.velZ) / fmaxf(0.1f, g_soldierMaxSpeed));
        const float spBase = wpn.standStill + (wpn.standMove - wpn.standStill) * spMove;
        const float spS = fmaxf(0.0f, shooter.aiSpread);
        for (int pellet = 0; pellet < (wpn.ordIsEmitter ? 0 : aiShots); ++pellet)
        {
        float sniperYawRad = 0.0f;
        if (wpn.yawSpread == 0.0f && wpn.triggerSingle && wpn.zoomMax >= 6.0f)
        {
            const float tb = dist < 20.0f ? 0.0997f : dist < 40.0f ? 0.0499f : dist < 60.0f ? 0.0333f : dist < 80.0f ? 0.025f
                           : dist < 100.0f ? 0.02f : dist < 120.0f ? 0.0167f : 0.0143f;
            sniperYawRad = tb * retail_ai::Lerp(2.0f, 0.0f, BubbleSkillF(!(g_playerTeam >= 1 && shooterPi.team == g_playerTeam)));
        }
        const int patN = (int)wpn.patYaw.size();
        const float patY = patN ? wpn.patYaw[(size_t)(shooter.patIdx % patN)] * DEG2RAD : 0.0f;
        const float patP = patN ? wpn.patPitch[(size_t)(shooter.patIdx % patN)] * DEG2RAD : 0.0f;
        if (patN) shooter.patIdx = (shooter.patIdx + 1) % patN;
        float randYaw = AiSpreadTri() * ((spS + spBase + wpn.yawSpread) * DEG2RAD + sniperYawRad) + patY;
        float randPitch = AiSpreadTri() * (spS + spBase + wpn.pitchSpread) * DEG2RAD + patP;
        float baseYaw = atan2f(-aimLine.m_X, -aimLine.m_Z);
        float basePitch = asinf(fmaxf(-1.0f, fminf(1.0f, aimLine.m_Y)));
        Vector3 fireDir = GetForward(baseYaw + randYaw, basePitch + randPitch);

        if (JetRocketTrace() && wpn.hasExplosion)
            checkpointf("JETROCKET fire t=%.3f ai %u \"%s\" dist=%.1f rule=%s", MissionClockSec(), (unsigned)ui,
                        wpn.name.c_str(), dist, AiProjOldToken() ? "hitscan-blast" : "projectile");
        if (wpn.hasExplosion && wpnIndexForShot >= 0 && !AiProjOldToken())
        {
            SpawnRealOrdnance(eye, fireDir, wpnIndexForShot,  false, ui, 0.0f);
            continue;
        }

        static int s_boltReachOld = -1;
        if (s_boltReachOld < 0) { char ab[512] = {}; if (FILE* af = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t an = fread(ab, 1, sizeof(ab) - 1, af); ab[an] = 0; fclose(af); } s_boltReachOld = strstr(ab, "boltreachold") ? 1 : 0; }
        const float boltReach = (!s_boltReachOld && wpn.ordLifeSpan > 0.0f && wpn.boltVelocity > 0.0f)
            ? fmaxf(wpn.maxRange, wpn.boltVelocity * wpn.ordLifeSpan) : wpn.maxRange;
        const float fireRayRange = fminf(boltReach, dist * 1.5f + 10.0f);
        float worldHitDist; Vector3 worldHitPoint;
        size_t worldPlaced = SIZE_MAX;
        bool worldHit = FireRayHitTest(eye, fireDir, fireRayRange, uniqueModels, placedRef, worldHitDist, worldHitPoint, shooter.placedIndex,
                                       true, &worldPlaced);

        if (worldHit) g_diagShotWorldBlocked++;
        {
            static uint32_t s_aiTerrHint = 0;
            const float aiTerrDist = RayTerrainImpactDist(eye, fireDir, fireRayRange, terrainData, s_aiTerrHint);
            if (aiTerrDist < (worldHit ? worldHitDist : fireRayRange))
            {
                worldHit = true; worldHitDist = aiTerrDist;
                worldHitPoint = Vector3(eye.m_X + fireDir.m_X * aiTerrDist, eye.m_Y + fireDir.m_Y * aiTerrDist,
                                        eye.m_Z + fireDir.m_Z * aiTerrDist);
                worldPlaced = SIZE_MAX;
                ++g_aiShotTerrain;
                static const bool s_terrBlockLog = getenv("SWBF2_TERRBLOCK") != nullptr;
                static uint32_t s_terrBlockLogged = 0;
                if (s_terrBlockLog && s_terrBlockLogged < 400)
                {
                    float tY = 0.0f; Vector3 tN; uint32_t tHint = 0;
                    const bool tOk = GetTerrainHeightAt(terrainData, eye.m_X, eye.m_Z, tY, tN, tHint);
                    ++s_terrBlockLogged;
                    checkpointf("TERRBLOCK eye=(%.1f,%.1f,%.1f) terrY=%.1f(%d) hitAt=%.2f targetAt=%.1f", eye.m_X, eye.m_Y, eye.m_Z,
                                tY, tOk ? 1 : 0, aiTerrDist, dist);
                }
            }
        }
        float charHitDist = fireRayRange; bool charHeadshot = false; bool hitPlayerChar = false; size_t hitAIUnitIdx = (size_t)-1;
        if (targetIsPlayer)
        {
            hitPlayerChar = FireRayHitPlayer(eye, fireDir, worldHit ? worldHitDist : fireRayRange, playerPos, charHitDist, charHeadshot);
        }
        else if (!targetIsObject)
        {
            hitPlayerChar = false;
            float aiOutDist; bool aiOutHead; size_t aiOutIdx;
            if (FireRayHitAIUnit(eye, fireDir, worldHit ? worldHitDist : fireRayRange, placedRef, aiOutIdx, aiOutDist, aiOutHead, ui))
            {
                hitAIUnitIdx = aiOutIdx; charHitDist = aiOutDist; charHeadshot = aiOutHead;
            }
        }

        bool hitSomething = hitPlayerChar || (hitAIUnitIdx != (size_t)-1);
        if (hitSomething) g_diagShotCharHit++; else if (!worldHit) g_diagShotClean++;
        if (!targetIsPlayer && shooter.cachedTargetAiIdx < g_aiUnits.size() && g_aiUnits[shooter.cachedTargetAiIdx].placedIndex < placedRef.size())
        {
            std::array<uint32_t, 4>& oc = g_shotOutcome[placedRef[g_aiUnits[shooter.cachedTargetAiIdx].placedIndex].unitClass];
            if (hitAIUnitIdx == shooter.cachedTargetAiIdx) ++oc[0]; else if (hitSomething) ++oc[1]; else if (worldHit) ++oc[2]; else ++oc[3];
        }
        {
            static int s_st = -1; static std::map<std::string, int> s_stC[4]; static int s_stN[4] = {};
            if (s_st < 0) { char ab[512] = {}; if (FILE* af = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t an = fread(ab, 1, sizeof(ab) - 1, af); ab[an] = 0; fclose(af); } s_st = strstr(ab, "shottrace") ? 1 : 0; }
            const int stt = shooterPi.team;
            const std::string tclsSt = (!targetIsPlayer && shooter.cachedTargetAiIdx < g_aiUnits.size()
                && g_aiUnits[shooter.cachedTargetAiIdx].placedIndex < placedRef.size())
                ? placedRef[g_aiUnits[shooter.cachedTargetAiIdx].placedIndex].unitClass : std::string("-");
            if (s_st && !targetIsPlayer && stt >= 1 && stt <= 2 && s_stN[stt] < 4000 && s_stC[stt][tclsSt] < 200
                && shooter.cachedTargetAiIdx < g_aiUnits.size()
                && g_aiUnits[shooter.cachedTargetAiIdx].placedIndex < placedRef.size())
            {
                ++s_stN[stt]; ++s_stC[stt][tclsSt];
                const PlacedInstance& tp = placedRef[g_aiUnits[shooter.cachedTargetAiIdx].placedIndex];
                const float rx = tp.position.m_X - eye.m_X, rz = tp.position.m_Z - eye.m_Z;
                const float hl2 = fireDir.m_X * fireDir.m_X + fireDir.m_Z * fireDir.m_Z;
                const float tc = hl2 > 1e-6f ? (rx * fireDir.m_X + rz * fireDir.m_Z) / hl2 : 0.0f;
                const float cx = eye.m_X + fireDir.m_X * tc - tp.position.m_X, cz = eye.m_Z + fireDir.m_Z * tc - tp.position.m_Z;
                const float lineY = eye.m_Y + fireDir.m_Y * tc - tp.position.m_Y;
                const float tAlong = tc * sqrtf(hl2 + fireDir.m_Y * fireDir.m_Y);
                std::string what = "-";
                if (worldHit) what = (worldPlaced < placedRef.size() && placedRef[worldPlaced].modelIndex < uniqueModels.size())
                    ? std::string("model:") + uniqueModels[placedRef[worldPlaced].modelIndex].debugName : std::string("terrain");
                checkpointf("SHOTTRACE t%d %s -> %s d %.1f | gun y+%.2f (eye y %.1f, shooter y %.1f) target y %.1f | aim pitch %.1f fire pitch %.1f | passes axis at %.2f m, height %.2f m | %s at %.1f (target at %.1f) | result %s",
                            stt, shooterPi.unitClass.c_str(), tp.unitClass.c_str(), dist, eye.m_Y - shooterPi.position.m_Y, eye.m_Y, shooterPi.position.m_Y,
                            tp.position.m_Y, asinf(fmaxf(-1.0f, fminf(1.0f, aimLine.m_Y))) * 57.2958f, asinf(fmaxf(-1.0f, fminf(1.0f, fireDir.m_Y))) * 57.2958f,
                            sqrtf(cx * cx + cz * cz), lineY, what.c_str(), worldHit ? worldHitDist : -1.0f, tAlong,
                            hitAIUnitIdx == shooter.cachedTargetAiIdx ? "HIT" : hitSomething ? "other" : worldHit ? "WORLD" : "miss");
                if (!hitSomething && !worldHit && sqrtf(cx * cx + cz * cz) < 0.35f && lineY > 0.1f && lineY < 1.75f)
                {
                    const AIUnitState& ta = g_aiUnits[shooter.cachedTargetAiIdx];
                    float hd = 0.0f; bool hh = false; size_t hi = SIZE_MAX;
                    const bool again = FireRayHitAIUnit(eye, fireDir, fireRayRange, placedRef, hi, hd, hh, ui);
                    checkpointf("SHOTTRACE   inside-cylinder miss: target u%u life %d team %d inVehicle %d exposed %d deka %d pose %d | tAlong %.1f fireRayRange %.1f | retest hit %d (u%u at %.1f)",
                                (unsigned)shooter.cachedTargetAiIdx, (int)ta.life, tp.team, (int)tp.inVehicle, (int)tp.riderExposed, (int)tp.isDroideka, (int)ta.currentPose,
                                tAlong, fireRayRange, (int)again, (unsigned)hi, hd);
                }
                checkpointf("SHOTTRACE   geo eye (%.1f %.1f %.1f) aim (%.1f %.1f %.1f) tgt (%.1f %.1f %.1f) tgtInVeh %d veh %d seat %d | world at %.1f | tgtAt %.1f | dY aim-pos %.2f",
                            eye.m_X, eye.m_Y, eye.m_Z, aimPoint.m_X, aimPoint.m_Y, aimPoint.m_Z,
                            tp.position.m_X, tp.position.m_Y, tp.position.m_Z, (int)tp.inVehicle,
                            shooter.cachedTargetAiIdx < g_aiUnits.size() ? g_aiUnits[shooter.cachedTargetAiIdx].vehicle : -1,
                            shooter.cachedTargetAiIdx < g_aiUnits.size() ? g_aiUnits[shooter.cachedTargetAiIdx].vehicleSeat : -1,
                            worldHit ? worldHitDist : -1.0f, tAlong, aimPoint.m_Y - tp.position.m_Y);
            }
        }
        if (g_atstAimDbg && targetIsPlayer && g_playerVehicle >= 0 && (size_t)g_playerVehicle < g_vehicles.size()
            && g_vehicles[(size_t)g_playerVehicle].placedIndex < placedRef.size())
        {
            const PlacedInstance& pvp = placedRef[g_vehicles[(size_t)g_playerVehicle].placedIndex];
            const int hv = worldHit ? VehicleIndexForPlaced(worldPlaced) : -1;
            ++g_atstAimShots;
            if (hv == g_playerVehicle) ++g_atstAimHullHits;
            else if (hv >= 0) ++g_atstAimOtherVeh;
            else if (worldHit) ++g_atstAimWorld;
            else ++g_atstAimNoWorld;
            const float ox = pvp.position.m_X - eye.m_X, oy = pvp.position.m_Y - eye.m_Y, oz = pvp.position.m_Z - eye.m_Z;
            const float tt = fmaxf(0.0f, ox * fireDir.m_X + oy * fireDir.m_Y + oz * fireDir.m_Z);
            const float mx = eye.m_X + fireDir.m_X * tt - pvp.position.m_X;
            const float my = eye.m_Y + fireDir.m_Y * tt - pvp.position.m_Y;
            const float mz = eye.m_Z + fireDir.m_Z * tt - pvp.position.m_Z;
            const float miss = sqrtf(mx * mx + my * my + mz * mz);
            g_atstAimMissSum += miss;
            g_atstAimAimAboveSum += aimPoint.m_Y - pvp.position.m_Y;
            g_atstAimEyeAboveSum += eye.m_Y - pvp.position.m_Y;
            if (g_atstAimLines < 40)
            {
                ++g_atstAimLines;
                checkpointf("ATSTAIM shot %u: aim (%.1f %.1f %.1f) hull (%.1f %.1f %.1f) d %.1f | ray miss %.2f m, reached %.2f m -> %s (%s)",
                            g_atstAimShots, aimPoint.m_X, aimPoint.m_Y, aimPoint.m_Z,
                            pvp.position.m_X, pvp.position.m_Y, pvp.position.m_Z, dist, miss,
                            worldHit ? worldHitDist : fireRayRange,
                            hv == g_playerVehicle ? "the role's vehicle" : hv >= 0 ? "another vehicle" : worldHit ? "world" : "nothing",
                            wpn.name.c_str());
            }
            if (g_atstAimShots % 20u == 0u)
                checkpointf("ATSTAIM summary: %u shots at the player's \"%s\": %u hit it, %u hit another vehicle, %u hit world, %u hit nothing | mean ray miss %.2f m, mean aim point %.2f m above the hull, AI eye %.2f m above it",
                            g_atstAimShots, g_vehicles[(size_t)g_playerVehicle].cls.c_str(), g_atstAimHullHits, g_atstAimOtherVeh,
                            g_atstAimWorld, g_atstAimNoWorld, g_atstAimMissSum / (float)g_atstAimShots,
                            g_atstAimAimAboveSum / (float)g_atstAimShots, g_atstAimEyeAboveSum / (float)g_atstAimShots);
        }
        float tracerDist = hitSomething ? charHitDist : (worldHit ? worldHitDist : fireRayRange);
        if (wpn.ordHidden)
            HiddenBoltImpact(wpn, Vector3(eye.m_X + fireDir.m_X * tracerDist, eye.m_Y + fireDir.m_Y * tracerDist, eye.m_Z + fireDir.m_Z * tracerDist));
        else if (wpn.secTracer)
        {
            if ((hitSomething || worldHit) && !wpn.ordImpactEffect.empty())
                SpawnEffect(wpn.ordImpactEffect, Vector3(eye.m_X + fireDir.m_X * tracerDist, eye.m_Y + fireDir.m_Y * tracerDist, eye.m_Z + fireDir.m_Z * tracerDist), 16);
            if (shooter.tracerShots++ % (uint32_t)std::max(1, wpn.secTracerPeriod) == 0)
            {
                float tcR = wpn.secR, tcG = wpn.secG, tcB = wpn.secB;
                GcBonusTintBolt(shooterPi.team, wpn.secBonusColorR, wpn.secBonusColorG, wpn.secBonusColorB, wpn.name.c_str(), tcR, tcG, tcB);
                AddActiveTracer(eye, fireDir, tracerDist, tcR, tcG, tcB, wpn.secTexBlue ? g_laserTexBlue : g_laserTexRed, false);
                ActiveTracer& atr = g_activeTracers.back();
                if (wpn.secTracerVel > 0.1f) atr.vel = wpn.secTracerVel;
                if (wpn.secLaserLen > 0.01f) atr.len = wpn.secLaserLen;
                if (wpn.secLaserWidth > 0.001f) atr.wid = wpn.secLaserWidth;
                atr.fadeOut = wpn.secFadeOutTime;
            }
        }
        else
        {
            float pcR = wpn.r, pcG = wpn.g, pcB = wpn.b;
            GcBonusTintBolt(shooterPi.team, wpn.ordBonusColorR, wpn.ordBonusColorG, wpn.ordBonusColorB, wpn.name.c_str(), pcR, pcG, pcB);
            AddActiveTracer(eye, fireDir, tracerDist, pcR, pcG, pcB,
                wpn.laserTexIsBlue ? g_laserTexBlue : g_laserTexRed,
                wpn.hasExplosion, wpn.ordImpactEffect);
            if (!wpn.hasExplosion) SetNewestTracerShape(wpn);
            if (!g_activeTracers.empty())
            {
                g_activeTracers.back().hitVeh = (worldHit && worldPlaced != SIZE_MAX) ? VehicleIndexForPlaced(worldPlaced) : -1;
                g_activeTracers.back().hitSurf = hitSomething ? 4
                    : (g_activeTracers.back().hitVeh >= 0 ? 3 : (!worldHit ? 0 : (worldPlaced == SIZE_MAX ? 1 : 2)));
            }
        }
        if (wpn.flashRadius > 0.0f) { shooterPi.flashEnd = g_flashClock + wpn.flashLength; shooterPi.flashDir = fireDir; }
        {
            static int s_asLog = 0;
            if (s_asLog < 400)
            {
                ++s_asLog;
                const ActiveTracer& at = g_activeTracers.empty() ? ActiveTracer{} : g_activeTracers.back();
                const size_t amb = (shooter.ownModelIndex != (size_t)-1 && shooter.ownModelIndex < uniqueModels.size()) ? shooter.ownModelIndex : shooterPi.modelIndex;
                const uint32_t aCrc = (amb < uniqueModels.size()) ? (uint32_t)uniqueModels[amb].animCRC : 0u;
                const float aClk = (amb < uniqueModels.size()) ? uniqueModels[amb].animLocalClock : 0.0f;
                checkpointf("M549 shot A: ai %u \"%s\" sd=%.3f pellet %d pose %d | bolt %s len %.2f wid %.3f vel %.0f dist %.1f | sound %d | model clip %08x clk %.2f",
                            (unsigned)ui, wpn.name.c_str(), wpn.shotDelay, pellet, (int)shooter.currentPose,
                            wpn.ordHidden ? "hidden" : (wpn.secTracer ? "secondary" : "primary"),
                            at.len, at.wid, at.vel, tracerDist, wpn.fireSoundClip, aCrc, aClk);
            }
        }
        const BonusDamageScope bonusScopeAi(shooterPi.team);
        if (wpn.secIsFatRay && pellet == 0)
            FireFatRayWave(eye, fireDir, wpn, shooterPi.weaponIndex, shooterPi.team, ui, worldHit ? worldHitDist : wpn.secRange, placedRef);

        if (!hitSomething && worldHit && ApplyCriticalSystemDamage(worldPlaced,
                RealDamageAtFlightTime(wpn, worldHitDist / ((wpn.boltVelocity > 0.1f) ? wpn.boltVelocity : 300.0f)) * wpn.ordBuildingScale,
                shooterPi.team, wpn.name.c_str(), &worldHitPoint))
        {
        }
        else if (!hitSomething && worldHit && VehicleIndexForPlaced(worldPlaced) >= 0)
        {
            const int hv = VehicleIndexForPlaced(worldPlaced);
            if (g_vehicles[(size_t)hv].team != shooterPi.team)
            {
                g_vehicleShooter = (int)ui;
                ApplyDamageToVehicle((size_t)hv, RealDamageAtFlightTime(wpn, worldHitDist / ((wpn.boltVelocity > 0.1f) ? wpn.boltVelocity : 300.0f))
                                     * wpn.ordVehicleScale, placedRef, wpn.name.c_str());
                g_vehicleShooter = -2;
            }
        }
        else if (!hitSomething && worldHit && !g_spaceAssaultOn && worldPlaced != SIZE_MAX
                 && SpaceBuildingDamageHit(worldPlaced, RealDamageAtFlightTime(wpn, worldHitDist / ((wpn.boltVelocity > 0.1f) ? wpn.boltVelocity : 300.0f))
                                           * wpn.ordBuildingScale, shooterPi.team, wpn.name.c_str(), false))
        {
            if (targetIsObject && DestructibleIndexForPlaced(worldPlaced) == shooter.mgDestr)
            {
                const int t = shooterPi.team;
                ++g_mgObjHits[t >= 0 && t < 8 ? t : 0];
                g_mgObjDamage[t >= 0 && t < 8 ? t : 0] +=
                    RealDamageAtFlightTime(wpn, worldHitDist / ((wpn.boltVelocity > 0.1f) ? wpn.boltVelocity : 300.0f)) * wpn.ordBuildingScale;
            }
        }
        else if (!hitSomething && worldHit)
            DirectHitStation(worldPlaced, RealDamageAtFlightTime(wpn, worldHitDist / ((wpn.boltVelocity > 0.1f) ? wpn.boltVelocity : 300.0f)),
                             wpn.ordBuildingScale, placedRef, wpn.name.c_str());

        if (wpn.hasExplosion)
        {
            float blastDist = hitSomething ? charHitDist
                            : (worldHit ? worldHitDist : fireRayRange);
            {
                static uint32_t blastHint = 0;
                const float groundDist = RayTerrainImpactDist(eye, fireDir, blastDist,
                                                              terrainData, blastHint);
                if (groundDist < blastDist) blastDist = groundDist;
            }
            const Vector3 blastAt(eye.m_X + fireDir.m_X * blastDist,
                                  eye.m_Y + fireDir.m_Y * blastDist,
                                  eye.m_Z + fireDir.m_Z * blastDist);
            ApplyRealExplosion(blastAt, wpn, placedRef, ui);
            const float pdx = playerPos.m_X - blastAt.m_X;
            const float pdy = (playerPos.m_Y + 0.9f) - blastAt.m_Y;
            const float pdz = playerPos.m_Z - blastAt.m_Z;
            const float pd = sqrtf(pdx * pdx + pdy * pdy + pdz * pdz);
            if (pd <= wpn.explRadiusOuter && g_playerVehicle < 0)
            {
                float t = 1.0f;
                if (pd > wpn.explRadiusInner && wpn.explRadiusOuter > wpn.explRadiusInner)
                    t = 1.0f - (pd - wpn.explRadiusInner) / (wpn.explRadiusOuter - wpn.explRadiusInner);
                if (t > 0.0f)
                {
                    playerHealth -= wpn.explDamage * t * wpn.explPersonScale;
                    g_lastPlayerAttackerPos = blastAt;
                    g_lastPlayerAttackerAi = (int)ui;
                    NoteAttackerHint((int)ui, shooterPi.position);
                    if (playerHealth <= 0.0f) { playerHealth = 0.0f; outPlayerKilledThisCall = true; }
                }
            }
            continue;
        }
        {
            static int s_acc2 = -1;
            static uint32_t s_acc2N = 0, s_acc2Cap[4] = {};
            if (s_acc2 < 0)
            {
                char ab[512] = {};
                if (FILE* af = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t an = fread(ab, 1, sizeof(ab) - 1, af); ab[an] = 0; fclose(af); }
                s_acc2 = strstr(ab, "aiacc2") ? 1 : 0;
            }
            const int a2t = shooterPi.team;
            if (s_acc2 && targetIsPlayer && a2t >= 1 && a2t <= 2 && s_acc2N < 20000 && s_acc2Cap[a2t] < 6000)
            {
                ++s_acc2N; ++s_acc2Cap[a2t];
                checkpointf("AIACC2 t%d %s \"%s\" d %.1f pellet %d/%d aim (%.1f %.1f %.1f) -> %s | hp %.0f",
                            a2t, shooterPi.unitClass.c_str(), wpn.name.c_str(), dist, pellet + 1, (int)aiShots,
                            aimLine.m_X, aimLine.m_Y, aimLine.m_Z,
                            hitPlayerChar ? "HIT" : hitSomething ? "other" : worldHit ? "WORLD" : "miss", playerHealth);
            }
        }
        if (!hitSomething) continue;

        const float aiBoltVel = (wpn.boltVelocity > 0.1f) ? wpn.boltVelocity : 300.0f;
        float realDamage = ApplyHitLocation(RealDamageAtFlightTime(wpn, charHitDist / aiBoltVel),
                                            charHeadshot, false);
        charHeadshot = charHeadshot && HitLocationMult(true, false) > 1.0f;

        if (hitPlayerChar && PlayerDeflects(shooterPi.position)) {}
        else if (!hitPlayerChar && AiDeflects(hitAIUnitIdx, shooterPi.position, placedRef, playerPos)) {}
        else if (hitPlayerChar)
        {
            checkpointf("AIACC2H IN PLAYER BRANCH dmg %.1f before hp %.1f weapon \"%s\"",
                        realDamage, playerHealth, wpn.name.c_str());
            checkpointf("MILESTONE 72 - real AI unit hit the PLAYER for %.1f real damage%s (weapon \"%s\")",
                        realDamage, charHeadshot ? " (HEADSHOT x3)" : "", wpn.name.c_str());
            playerHealth -= PlayerShieldAbsorb(realDamage);
            ++g_smpHitsOnPlayer;
            g_lastPlayerAttackerPos = shooterPi.position;
            g_lastPlayerAttackerAi = (int)ui;
            NoteAttackerHint((int)ui, shooterPi.position);
            if (playerHealth <= 0.0f) { playerHealth = 0.0f; outPlayerKilledThisCall = true; }
        }
        else
        {
            checkpointf("MILESTONE 72 - real AI unit hit AI unit #%u for %.1f real damage%s",
                (unsigned)hitAIUnitIdx, realDamage, charHeadshot ? " (HEADSHOT x3)" : "");
            g_damageByAi = (int)ui; g_damageHeadshot = charHeadshot;
            {
                const char* const savedSrc = g_damageSource;
                g_damageSource = wpn.name.c_str();
                ApplyDamageToAIUnit(hitAIUnitIdx, realDamage, placedRef);
                g_damageSource = savedSrc;
            }
            g_damageByAi = -2; g_damageHeadshot = false;
        }
        }
        {
            const bool shooterOnPlayerTeam = (g_playerTeam >= 1 && shooterPi.team == g_playerTeam);
            const float add = retail_ai::SpreadMult(BubbleSkillF(!shooterOnPlayerTeam)) * wpn.spreadPerShot;
            shooter.aiSpread += add;
            if (wpn.spreadLimit > 0.0f && shooter.aiSpread > wpn.spreadLimit) shooter.aiSpread = wpn.spreadLimit;
        }
    }
    g_combatThinkCount += combatThinksThisFrame;
    g_combatShotCount += combatShotsThisFrame;
}

static bool TeamHasConquestGoal(int team)
{
    auto it = g_aiGoalsByTeam.find(team);
    if (it == g_aiGoalsByTeam.end()) return false;
    for (const AIGoalEntry& g : it->second)
    {
        if (g.weight <= 0.0f) continue;
        if (strcasecmp(g.type.c_str(), "Conquest") == 0) return true;
        if (strcasecmp(g.type.c_str(), "Deathmatch") == 0 || strcasecmp(g.type.c_str(), "Hunt") == 0) return true;
    }
    return false;
}
static bool TeamDeathmatchOnly(int team)
{
    auto it = g_aiGoalsByTeam.find(team);
    if (it == g_aiGoalsByTeam.end()) return false;
    bool dm = false;
    for (const AIGoalEntry& g : it->second)
    {
        if (g.weight <= 0.0f) continue;
        if (strcasecmp(g.type.c_str(), "Conquest") == 0) return false;
        if (strcasecmp(g.type.c_str(), "Deathmatch") == 0 || strcasecmp(g.type.c_str(), "Hunt") == 0) dm = true;
    }
    return dm;
}

