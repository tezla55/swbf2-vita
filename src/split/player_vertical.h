

    struct PlayerSoldierState
    {
        Vector3 position;
        float yaw = 0.0f;
        float pitch = 0.0f;
        float velForward = 0.0f;
        float velStrafe = 0.0f;
        int team = 1;

        float velY = 0.0f;
        bool grounded = true;
        bool sprinting = false;
        bool crouching = false;
        bool rolling = false;
        int   soldierState = 0;
        float soldierStateT = 0.0f;
        bool  fallTimerArmed = false;
        bool  isDroideka = false;
        int   dekaLoco = 0;
        int   dekaStep = 0;
        int   dekaTurn = 0;
        float dekaTimer = 0.0f;
        bool  dekaBoost = false;
        int   shieldWeaponIdx = -1;
        bool  shieldRaised = false;
        float shieldPool = 0.0f;
        float rollTimer = 0.0f;
    float rollInputLock = 0.0f;
        float rollDirX = 0.0f, rollDirZ = 0.0f;
        bool dying = false;
        float deathAnimTimer = 0.0f;
        float respawnTimer = 0.0f;
        CRCChecksum deathAnim = 0;
        const char* deathAnimName = "stand_death_forward";
        float energy = 0.0f;
        float health = 0.0f;
        float defenseBuffTimer = 0.0f;
        float defenseBuffMult = 1.0f;
        float offenseBuffTimer = 0.0f, offenseBuffMult = 1.0f;
        float poisonTimer = 0.0f;
        float poisonRate = 0.0f;
        float regenTimer = 0.0f, regenRate = 0.0f;
        int   stealthWeapon = -1;
        float stealthInv = 0.0f;
        float stealthFlickT = 0.0f, stealthLastHealth = 0.0f;
        float stealthPersist = 0.0f, stealthArm = 0.0f;
        bool  stealthOn = false;
        CRCChecksum currentAnim = 0;
        float animClockSec = 0.0f;

        float animBlendWeight = 1.0f;

        CRCChecksum layer1Anim = 0;
        const AnimationBank* layer1Bank = nullptr;
        float layer1ClockSec = 0.0f;
        float layer1BlendWeight = 1.0f;
        bool layer1Active = false;
        bool layer1IsThrow = false;
        bool layer1IsReload = false;
        AnimScope layer1Scope = AS_UPPER;
        int   airState = 0;
        float airClock = 0.0f;
        float lastImpactSpeed = 0.0f;
        bool  landHard = false;
        bool  thrown = false;
        CRCChecksum layer1AnimPrevFired = 0;
        float sprintSteer = 0.0f;
        int   thrownPhase = 0;
        float deathElapsed = 0.0f;
        float thrownTimer = 0.0f;
        bool  thrownFront = true;
        int   thrownDir = 0;
        float flingVelX = 0.0f, flingVelZ = 0.0f;
        float landSlowTimer = 0.0f;
        float landSlowTotal = 0.0f;
        int   salvoRemaining = 0;
        float salvoTimer = 0.0f;
        bool  fireWasHeld = false;
        float layer1BlendTime = 0.0f;
        float weaponHeat = 0.0f;
        bool  overheated = false;
        bool  baseIsMoving = false;
        float layer1LowerWeight = 0.0f;
        float moveRelAngle = 0.0f;
        bool  haveMoveDir = false;
        std::string loadoutClass;
        int   weaponSlot = 0;
        bool  lockOn = false;
        int   lockTarget = -1;
        float lockHeldTime = 0.0f;
        bool  lockAcquired = false;
        bool  zoomed = false;
        bool  zoomAtMax = false;
        int   zoomWeapon = -1;
        float zoomFactor = 1.0f;
        int   offhandSlot = -1;
        float offhandCooldown = 0.0f;
        float buffReload = 0.0f;
        float offhandWindup = 0.0f;
        bool  offhandThrowPending = false;
        uint32_t plantedDetpackId = 0;
        std::vector<int> slotClip;
        std::vector<int> slotReserve;
        std::vector<int> slotReserveMax;
        float baseBlendTime = 0.0f;
        bool baseLoop = true;
        bool baseLoopValid = false;

        ResolvedAnim moveUpperResolved;
        bool moveUpperActive = false;
        SoldierAnimChannel moveUpperChannel;

        float bodyYaw = 0.0f;
        float turnTimer = 0.0f;
        float turnStartYaw = 0.0f;
        bool turnAnimRequest = false;
        bool turnAnimLeft = false;
        float turnAnimSec = 0.0f;

        float renderBodyYaw = 0.0f;

        bool inStrafeMode = false;
        bool  jumpLocked = false;
        float jumpVelX = 0.0f, jumpVelZ = 0.0f;
        bool  jetting = false;
        float jetFuel = 1.0f;
        bool backpedal = false;

        Vector3 groundNormal = Vector3(0.0f, 1.0f, 0.0f);

        int ammoInClip = 0;
        bool reloading = false;
        float reloadTimer = 0.0f;
        float fireCooldown = 0.0f;
        float weaponSpread = 0.0f;
        int spreadWeapon = -1, patIdx = 0;
        float chargeHeld = 0.0f, chargeStrength = 0.0f;
        bool fireHeldLastFrame = false;

        float alertTimer = 0.0f;
    };

struct SoldierMoveIntent
{
    bool    jump = false;
    float   jumpImpulse = 0.0f;
    bool    applyGravity = false;
    float   gravity = 9.81f;
    Vector3 pushImpulse = Vector3(0.0f, 0.0f, 0.0f);
    float   jetImpulse = 0.0f;
    float   jetLift = 0.0f;
    bool    jetHover = false;
    float   jetHoverVy = 0.0f;
};

struct SoldierVerticalResult
{
    float fallDamage = 0.0f;
    bool  recoveredFromVoid = false;
};

static void StopVerticalMotion(PlayerSoldierState& s) { s.velY = 0.0f; }
static void ApplyPlayerHeal(PlayerSoldierState& s, float amount) { s.health = fminf(PlayerMaxHealthFor(s.isDroideka), s.health + amount); }
static void RestorePlayerHealth(PlayerSoldierState& s) { s.health = PlayerMaxHealthFor(s.isDroideka); }

static SoldierVerticalResult ApplySoldierVerticalStep(
    PlayerSoldierState& s, const SoldierMoveIntent& intent, float deltaSec, bool paused,
    const std::vector<ModelData>& uniqueModels,
    std::vector<PlacedInstance>& placed,
    const TerrainData& terrainData,
    uint32_t& terrainHint)
{
    SoldierVerticalResult result;

    if (intent.jump)
    {
        s.velY = intent.jumpImpulse;
        s.grounded = false;
    }
    if (intent.pushImpulse.m_Y != 0.0f)
    {
        s.velY += intent.pushImpulse.m_Y;
        if (intent.pushImpulse.m_Y > 0.5f) s.grounded = false;
    }
    if (intent.jetImpulse > 0.0f) s.velY = fmaxf(s.velY, 0.0f) + intent.jetImpulse;
    if (intent.jetLift > 0.0f && !paused) s.velY += intent.jetLift * deltaSec;
    if (intent.jetHover && !paused) s.velY = intent.jetHoverVy;
    if (intent.applyGravity && !paused) s.velY -= intent.gravity * deltaSec;
            const float prevSoldierY = s.position.m_Y;
            if (!paused) s.position.m_Y += s.velY * deltaSec;
            if ((intent.jetHover || intent.jetLift > 0.0f) && !paused)
            {
                const float belowCeil = (g_maxPlayerFlyHeight - s.position.m_Y) - 5.0f;
                if (belowCeil < 0.0f) s.velY += belowCeil * deltaSec * 10.0f;
            }
            if (!paused && s.velY < -0.001f)
            {
                float gy = 0.0f; Vector3 gnSweep; uint32_t ghSweep = terrainHint;
                if (GetCombinedGroundHeightAt(terrainData, uniqueModels, placed, s.position.m_X, prevSoldierY,
                                              s.position.m_Z, ghSweep, gy, gnSweep, SIZE_MAX, false)
                    && prevSoldierY >= gy - 0.02f && s.position.m_Y < gy)
                {
                    static int s_sweptN = 0;
                    if (s_sweptN++ < 12)
                        checkpointf("SWEPT GROUND: fall of %.2f m in one frame stopped at %.2f (was %.2f, velY %.1f)",
                                    prevSoldierY - s.position.m_Y, gy, s.position.m_Y, s.velY);
                    s.position.m_Y = gy;
                }
            }
            if (g_retailSoldierCollision)
            {
                EnsureRetailWorld(uniqueModels, placed, terrainData);
                const float preVelY = s.velY;
                rsc::Body b;
                b.pos = rsc::V3(s.position.m_X, s.position.m_Y, s.position.m_Z);
                b.vel = rsc::V3(0.0f, s.velY, 0.0f);
                b.airRise = s.jetting || !s.grounded;
                if (!paused)
                {
                    const Vector3 f = GetForward(s.yaw, 0.0f);
                    const float sc = ClassCollisionRootScale(s.loadoutClass);
                    rsc::ResolveContacts(g_rscWorld, b, f.m_X, f.m_Z, sc, nullptr, nullptr, 4, s.crouching, g_playerVehicle);
                    if (!b.grounded && g_rscPlayerStepGround && preVelY <= 0.5f) { b.grounded = true; b.groundN = g_rscPlayerStepN; }
                    if (!b.grounded && s.grounded && preVelY <= 0.5f && !intent.jump)
                        rsc::FollowGround(g_rscWorld, b, g_rscPlayerTravel, f.m_X, f.m_Z, sc, nullptr, nullptr, s.crouching, g_playerVehicle);
                }
                else { b.grounded = s.grounded; b.groundN = rsc::V3(s.groundNormal.m_X, s.groundNormal.m_Y, s.groundNormal.m_Z); }
                g_rscPlayerStepGround = false;
                {
                    static float s_diagClock = 0.0f; static int s_diagLines = 0;
                    s_diagClock += deltaSec;
                    static bool s_cellDumped = false;
                    if (!s_cellDumped && !b.grounded && s.grounded)
                    {
                        s_cellDumped = true;
                        const rsc::CellList itL = g_rscWorld.grid.Cell((int)floorf(b.pos.x / g_rscWorld.cell), (int)floorf(b.pos.z / g_rscWorld.cell));
                        checkpointf("M499 lost ground at (%.2f,%.2f,%.2f): cell has %u item(s)", b.pos.x, b.pos.y, b.pos.z, itL.empty() ? 0u : (unsigned)itL.size());
                        if (!itL.empty())
                            for (uint32_t id : itL)
                            {
                                if (id & 0xC0000000u) continue;
                                const rsc::V3 a = g_rscWorld.tri[id * 3], c1 = g_rscWorld.tri[id * 3 + 1], c2 = g_rscWorld.tri[id * 3 + 2];
                                const rsc::V3 n = rsc::Norm(rsc::Cross(c1 - a, c2 - a));
                                const uint32_t ow = id < g_rscTriOwner.size() ? g_rscTriOwner[id] : 0xffffffffu;
                                const char* mn = (ow < placed.size() && placed[ow].modelIndex < uniqueModels.size()) ? uniqueModels[placed[ow].modelIndex].debugName.c_str() : "?";
                                checkpointf("  tri %u y %.2f..%.2f x %.1f..%.1f z %.1f..%.1f n(%.2f %.2f %.2f) %s",
                                    id, fminf(a.y, fminf(c1.y, c2.y)), fmaxf(a.y, fmaxf(c1.y, c2.y)), fminf(a.x, fminf(c1.x, c2.x)), fmaxf(a.x, fmaxf(c1.x, c2.x)),
                                    fminf(a.z, fminf(c1.z, c2.z)), fmaxf(a.z, fmaxf(c1.z, c2.z)), n.x, n.y, n.z, mn);
                            }
                    }
                    if (s_diagClock >= 2.0f && s_diagLines < 60)
                    {
                        s_diagClock = 0.0f; ++s_diagLines;
                        unsigned nTri = 0; float below = -1e9f, above = 1e9f;
                        const rsc::CellList itL = g_rscWorld.grid.Cell((int)floorf(b.pos.x / g_rscWorld.cell), (int)floorf(b.pos.z / g_rscWorld.cell));
                        if (!itL.empty())
                            for (uint32_t id : itL)
                            {
                                if (id & 0xC0000000u) continue;
                                ++nTri;
                                const rsc::V3 q = rsc::ClosestOnTri(b.pos, g_rscWorld.tri[id * 3], g_rscWorld.tri[id * 3 + 1], g_rscWorld.tri[id * 3 + 2]);
                                if (fabsf(q.x - b.pos.x) < 0.05f && fabsf(q.z - b.pos.z) < 0.05f)
                                { if (q.y <= b.pos.y + 0.6f) below = fmaxf(below, q.y); else above = fminf(above, q.y); }
                            }
                        checkpointf("M499 player: pos=(%.2f,%.2f,%.2f) grounded=%d n=(%.2f,%.2f,%.2f) velY=%.2f | cell tris=%u surfBelow=%.2f surfAbove=%.2f",
                            b.pos.x, b.pos.y, b.pos.z, (int)b.grounded, b.groundN.x, b.groundN.y, b.groundN.z, s.velY, nTri, below, above);
                    }
                }
                s.position = Vector3(b.pos.x, b.pos.y, b.pos.z);
                if (s.position.m_Y < LOST_BELOW_WORLD_Y)
                {
                    checkpointf("MILESTONE 102 - player fell out of the world at (%.1f, %.1f) - recovering", s.position.m_X, s.position.m_Z);
                    const CommandPostState* lostCp = nullptr;
                    for (const CommandPostState& cp : g_commandPosts) { if (cp.team == 1) { lostCp = &cp; break; } }
                    if (lostCp == nullptr && !g_commandPosts.empty()) lostCp = &g_commandPosts[0];
                    if (lostCp != nullptr) s.position = lostCp->position;
                    StopVerticalMotion(s);
                    g_aiDiagLostBelowWorld++;
                }
                ResolveCharacterVsCharacter(s.position, placed, SIZE_MAX, nullptr);
                if (b.grounded && !paused)
                {
                    if (!s.grounded)
                    {
                        const float impactSpeed = -preVelY;
                        s.lastImpactSpeed = impactSpeed;
                        if (s.thrown && s.thrownPhase == 1 && !s.dying) { s.thrownPhase = 2; s.thrownTimer = 0.0f; }
                        else if (!s.thrown || s.dying) { s.thrown = false; s.thrownPhase = 0; }
                        s.landHard = false;
                        const float fallDmg = FallDamageFromImpact(impactSpeed, b.groundN.y);
                        if (fallDmg > 0.0f)
                        {
                            const float dmg = fallDmg;
                            result.fallDamage += dmg;
                            const float hardCut = (g_soldierMaxHealth > 0.0f ? g_soldierMaxHealth : 100.0f) * 0.2f;
                            s.landHard = (dmg >= hardCut);
                            s.airState = 3; s.airClock = 0.0f;
                            s.landSlowTimer = s.landHard ? 0.35f : 0.15f;
                            s.landSlowTotal = s.landSlowTimer;
                        }
                        else s.airState = 0;
                    }
                    s.velY = 0.0f;
                    s.grounded = true;
                    s.groundNormal = Vector3(b.groundN.x, b.groundN.y, b.groundN.z);
                }
                else if (!paused)
                {
                    s.grounded = false;
                    if (b.vel.y < s.velY) s.velY = b.vel.y;
                }
            }
            else
            {

            if (s.velY > 0.0f && !paused)
            {
                const float SOLDIER_HEAD = 1.8f;
                float ceilY = 0.0f;
                if (GetCeilingHeightAt(uniqueModels, placed,
                        s.position.m_X, s.position.m_Z,
                        prevSoldierY + SOLDIER_HEAD, s.position.m_Y + SOLDIER_HEAD, ceilY))
                {
                    s.position.m_Y = ceilY - SOLDIER_HEAD - 0.02f;
                    s.velY = 0.0f;
                }
            }

            bool resolverHeld = false;
            {
                const Vector3 vertStart(s.position.m_X, prevSoldierY, s.position.m_Z);
                const float wantDY = s.position.m_Y - prevSoldierY;
                ResolveSoldierCollisionZero(s.position, vertStart, uniqueModels, placed);
                resolverHeld = !paused && !s.grounded && s.velY < 0.0f && wantDY < -0.005f
                            && (s.position.m_Y - prevSoldierY) > wantDY * 0.25f;
            }

            if (s.position.m_Y < LOST_BELOW_WORLD_Y)
            {
                checkpointf("MILESTONE 102 - player fell out of the world at (%.1f, %.1f) - recovering",
                    s.position.m_X, s.position.m_Z);
                const CommandPostState* lostCp = nullptr;
                for (const CommandPostState& cp : g_commandPosts) { if (cp.team == 1) { lostCp = &cp; break; } }
                if (lostCp == nullptr && !g_commandPosts.empty()) lostCp = &g_commandPosts[0];
                if (lostCp != nullptr) s.position = lostCp->position;
                StopVerticalMotion(s);
                g_aiDiagLostBelowWorld++;
            }

            ResolveCharacterVsCharacter(s.position, placed, SIZE_MAX, nullptr);

            const float STEP_DOWN_TOLERANCE = 1.0f;
            float groundY;
            Vector3 groundN;
            const float preSnapY = s.position.m_Y;
            g_pmt.preSnapY = s.position.m_Y; g_pmt.branch = 4; g_pmt.groundFound = false;
            if (GetGroundUnderFootprint(terrainData, uniqueModels, placed, s.position.m_X, s.position.m_Y, s.position.m_Z, terrainHint, groundY, groundN, SIZE_MAX, true, false, nullptr))
            {
                if (groundY > s.position.m_Y)
                {
                    const float SOLDIER_HEAD = 1.8f;
                    float ceilY = 0.0f;
                    if (GetCeilingHeightAt(uniqueModels, placed, s.position.m_X, s.position.m_Z,
                            s.position.m_Y + SOLDIER_HEAD, groundY + SOLDIER_HEAD, ceilY))
                    {
                        groundY = fminf(groundY, ceilY - SOLDIER_HEAD - 0.02f);
                        if (groundY < s.position.m_Y)
                        {
                            g_pmt.branch = 5;
                            groundY = s.position.m_Y;
                            static uint32_t holdDiagCount = 0;
                            static float lastHoldY = -999999.0f;
                            if (holdDiagCount < 60 && fabsf(s.position.m_Y - lastHoldY) > 0.05f)
                            {
                                holdDiagCount++;
                                lastHoldY = s.position.m_Y;
                                checkpointf("M316 groundHold: pos=(%.1f,%.1f,%.1f) velY=%.2f ceilY=%.2f grounded=%d",
                                    s.position.m_X, s.position.m_Y, s.position.m_Z, s.velY, ceilY, (int)s.grounded);
                            }
                        }
                    }
                }
                const float LAND_TOLERANCE = resolverHeld ? STEP_DOWN_TOLERANCE : 0.10f;
                if (s.position.m_Y <= groundY + (s.velY <= 0.0f ? LAND_TOLERANCE : 0.0f))
                {
                    float impactSpeed = -s.velY;
                    s.lastImpactSpeed = impactSpeed;
                    if (s.thrown && s.thrownPhase == 1 && !s.dying) { s.thrownPhase = 2; s.thrownTimer = 0.0f; }
                    else if (!s.thrown || s.dying) { s.thrown = false; s.thrownPhase = 0; }
                    s.landHard = false;
                    if (FallDamageFromImpact(impactSpeed, s.groundNormal.m_Y) > 0.0f)
                    {
                        const float dmg = FallDamageFromImpact(impactSpeed, s.groundNormal.m_Y);
                        result.fallDamage += dmg;
                        const float hardCut = (g_soldierMaxHealth > 0.0f ? g_soldierMaxHealth : 100.0f) * 0.2f;
                        s.landHard = (dmg >= hardCut);
                        s.airState = 3;
                        s.airClock = 0.0f;
                        s.landSlowTimer = s.landHard ? 0.35f : 0.15f;
                        s.landSlowTotal = s.landSlowTimer;
                    }
                    else
                    {
                        s.airState = 0;
                    }
                    s.position.m_Y = groundY;
                    s.velY = 0.0f;
                    s.grounded = true;
                    s.groundNormal = groundN;
                    if (g_pmt.branch != 5) g_pmt.branch = 1;
                }
                else if (s.grounded)
                {
                    const float drop = s.position.m_Y - groundY;
                    if (drop <= STEP_DOWN_TOLERANCE)
                    {
                        s.position.m_Y = groundY;
                        s.groundNormal = groundN;
                        if (g_pmt.branch != 5) g_pmt.branch = 2;
                    }
                    else
                    {
                        s.grounded = false;
                        g_pmt.branch = 3;
                    }
                }
                g_pmt.groundFound = true; g_pmt.groundY = groundY;

                if (s.position.m_Y > preSnapY)
                {
                    const Vector3 snapStart(s.position.m_X, preSnapY, s.position.m_Z);
                    const float preReY = s.position.m_Y;
                    ResolveSoldierCollisionZero(s.position, snapStart, uniqueModels, placed);
                    g_pmt.snapResolveDY = s.position.m_Y - preReY;
                }
            }
            else
            {
                s.grounded = false;
            }
            }

    {
        static float airSec = 0.0f, lastLogSec = 0.0f;
        static uint32_t airDiagCount = 0;
        if (s.grounded) { airSec = 0.0f; lastLogSec = 0.0f; }
        else if (!paused)
        {
            airSec += deltaSec;
            if (airSec > 0.6f && (airSec - lastLogSec) >= 0.5f && airDiagCount < 80)
            {
                lastLogSec = airSec;
                airDiagCount++;
                float dY = 0.0f; Vector3 dN(0.0f, 1.0f, 0.0f);
                uint32_t dHint = terrainHint;
                const bool dFound = GetCombinedGroundHeightAt(terrainData, uniqueModels, placed,
                    s.position.m_X, s.position.m_Y, s.position.m_Z, dHint, dY, dN, SIZE_MAX, true);
                checkpointf("M321 airborne %.1fs: pos=(%.2f,%.2f,%.2f) velY=%.2f thrown=%d groundFound=%d groundY=%.2f gap=%.2f support=%s",
                    airSec, s.position.m_X, s.position.m_Y, s.position.m_Z, s.velY, (int)s.thrown,
                    (int)dFound, dFound ? dY : 0.0f, dFound ? (s.position.m_Y - dY) : 0.0f, g_floorSupportName);
            }
        }
    }

    return result;
}

static void EquipWeaponSlot(PlayerSoldierState& s, int slot);

static void InitPlayerLoadout(PlayerSoldierState& s, const std::string& cls)
{
    s.loadoutClass = cls;
    s.slotClip.clear();
    s.slotReserve.clear();
    s.slotReserveMax.clear();
    s.weaponSlot = 0;
    s.isDroideka = (cls == "cis_inf_droideka");
    s.dekaLoco = 0; s.dekaTimer = 0.0f; s.dekaBoost = false;
    s.shieldWeaponIdx = -1; s.shieldRaised = false; s.shieldPool = 0.0f;
    g_playerClassMaxHealth = 0.0f;
    auto lit = g_unitClassLoadout.find(cls);
    if (lit == g_unitClassLoadout.end())
    {
        checkpointf("M196 loadout MISSING for \"%s\" - weapon switching unavailable", cls.c_str());
        return;
    }
    const UnitLoadout& lo = lit->second;
    if (lo.classMaxHealth > 0.0f) g_playerClassMaxHealth = lo.classMaxHealth;
    for (size_t si = 0; si < lo.slotWeapon.size(); ++si)
    {
        const int wi = lo.slotWeapon[si];
        const float rpc = (wi >= 0 && (size_t)wi < g_weaponTable.size())
                        ? g_weaponTable[(size_t)wi].roundsPerClip : 0.0f;
        const int clip = (int)rpc;
        s.slotClip.push_back(clip);
        s.slotReserve.push_back(lo.slotAmmo[si] * GcSuppliesClipScale(s.team) * (clip > 0 ? clip : 1));
        s.slotReserveMax.push_back(s.slotReserve.back());
    }
    s.offhandSlot = -1;
    s.offhandCooldown = 0.0f;
    s.buffReload = 0.0f;
    s.offhandWindup = 0.0f;
    s.offhandThrowPending = false;
    s.plantedDetpackId = 0;
    for (size_t si = 0; si < lo.slotWeapon.size(); ++si)
    {
        if (si == 0) continue;
        if (!IsOffhandSlot(lo, si)) continue;
        s.offhandSlot = (int)si;
        break;
    }
    checkpointf("M211 channel-1 slot for \"%s\": %d%s", cls.c_str(), s.offhandSlot,
                s.offhandSlot < 0 ? " (none)" : "");
    for (size_t si = 0; si < lo.slotWeapon.size(); ++si)
    {
        const int wi = lo.slotWeapon[si];
        if (wi < 0 || (size_t)wi >= g_weaponTable.size() || !g_weaponTable[(size_t)wi].isShieldWeapon) continue;
        s.shieldWeaponIdx = wi;
        s.shieldPool = g_weaponTable[(size_t)wi].shieldMax;
        break;
    }
    if (s.isDroideka)
        checkpointf("M465 player droideka: shield weapon %d pool %.0f", s.shieldWeaponIdx, s.shieldPool);
    EquipWeaponSlot(s, 0);
}

static int AnimWeaponTypeCarried(const PlayerSoldierState& s)
{
    auto it = g_unitClassLoadout.find(s.loadoutClass);
    if (it != g_unitClassLoadout.end())
    {
        const UnitLoadout& lo = it->second;
        int slot = s.weaponSlot;
        if (slot < 0 || (size_t)slot >= lo.slotWeapon.size()) slot = 0;
        if ((size_t)slot < lo.slotWeapon.size())
        {
            const int wIdx = lo.slotWeapon[(size_t)slot];
            if (wIdx >= 0 && (size_t)wIdx < g_weaponTable.size())
                return AnimWeaponTypeForWeapon(g_weaponTable[(size_t)wIdx]);
        }
    }
    return g_playerWeaponValid ? AnimWeaponTypeForWeapon(g_playerWeapon) : AWT_RIFLE;
}

static void EquipWeaponSlot(PlayerSoldierState& s, int slot)
{
    auto it = g_unitClassLoadout.find(s.loadoutClass);
    if (it == g_unitClassLoadout.end()) return;
    const UnitLoadout& lo = it->second;
    if (slot < 0 || (size_t)slot >= lo.slotWeapon.size()) return;
    const int wIdx = lo.slotWeapon[(size_t)slot];
    if (wIdx < 0 || (size_t)wIdx >= g_weaponTable.size()) return;

    s.weaponSlot = slot;
    g_playerWeapon = g_weaponTable[(size_t)wIdx];
    g_playerWeaponValid = true;
    g_playerWeaponIndex = wIdx;
    g_weaponModelIndex = g_playerWeapon.modelIsIconOnly ? (size_t)-1 : g_playerWeapon.modelIndex;

    if ((size_t)slot < s.slotClip.size()) s.ammoInClip = s.slotClip[(size_t)slot];

    if (s.ammoInClip <= 0 && (size_t)slot < s.slotReserve.size() && s.slotReserve[(size_t)slot] > 0)
    {
        const float rpc = g_weaponTable[(size_t)wIdx].roundsPerClip;
        const int want = (rpc > 0.0f) ? (int)rpc : 1;
        const int take = (s.slotReserve[(size_t)slot] < want) ? s.slotReserve[(size_t)slot] : want;
        s.ammoInClip = take;
        s.slotReserve[(size_t)slot] -= take;
        if ((size_t)slot < s.slotClip.size()) s.slotClip[(size_t)slot] = take;
    }

    s.reloading = false;
    s.reloadTimer = 0.0f;
    s.salvoRemaining = 0;
    s.salvoTimer = 0.0f;
    s.fireCooldown = 0.0f;
    s.weaponHeat = 0.0f;
    s.overheated = false;
    s.layer1Active = false;

    checkpointf("M183 equipped slot %d \"%s\" clip=%d reserve=%d unlimited=%d",
        slot, lo.slotName[(size_t)slot].c_str(), s.ammoInClip,
        ((size_t)slot < s.slotReserve.size()) ? s.slotReserve[(size_t)slot] : -1,
        (int)PlayerWeaponIsUnlimited());
}

static PlayerSoldierState* g_playerSoldierState = nullptr;
float PlayerShieldAbsorb(float damage)
{
    PlayerSoldierState* ps = g_playerSoldierState;
    if (ps == nullptr || !ps->shieldRaised || ps->shieldPool <= 0.0f || damage <= 0.0f) return damage;
    const float absorbed = fminf(damage, ps->shieldPool);
    ps->shieldPool -= absorbed;
    if (ps->shieldPool <= 0.0f) { ps->shieldPool = 0.0f; ps->shieldRaised = false; }
    return damage - absorbed;
}
static void LogSpawnSafety(const char* who, int idx, int team, const Vector3& pos,
                           const std::vector<PlacedInstance>& placedRef)
{
    if (!g_spawnDistDbg) return;
    float best = -1.0f;
    int n15 = 0, n25 = 0, nEnemies = 0;
    auto consider = [&](int otherTeam, float x, float z) {
        if (otherTeam < 0 || otherTeam == team || !IsHostile(otherTeam, team)) return;
        ++nEnemies;
        const float dx = x - pos.m_X, dz = z - pos.m_Z;
        const float d = sqrtf(dx * dx + dz * dz);
        if (best < 0.0f || d < best) best = d;
        if (d <= 15.0f) ++n15;
        if (d <= 25.0f) ++n25;
    };
    for (const AIUnitState& o : g_aiUnits)
        if (o.life == AI_LIFE_ALIVE && o.placedIndex < placedRef.size())
            consider(o.homeTeam, placedRef[o.placedIndex].position.m_X, placedRef[o.placedIndex].position.m_Z);
    if (g_playerAliveForAI && g_playerSoldierState != nullptr)
        consider(g_playerTeamForScripts, g_playerSoldierState->position.m_X, g_playerSoldierState->position.m_Z);
    checkpointf("SPAWND t=%.2f %s %d team=%d pos=%.2f,%.2f,%.2f dmin=%.2f n15=%d n25=%d enemies=%d",
                g_aiClock, who, idx, team, pos.m_X, pos.m_Y, pos.m_Z, best, n15, n25, nEnemies);
}
static void ResetSoldierTransientState(PlayerSoldierState& s)
{
    s.velY = 0.0f;
    s.grounded = true;
    s.thrown = false;
    s.flingVelX = s.flingVelZ = 0.0f;
    s.thrownPhase = 0; s.thrownTimer = 0.0f;
    s.airState = 0;
    s.airClock = 0.0f;
    s.landHard = false;
    s.landSlowTimer = 0.0f;
    s.landSlowTotal = 0.0f;
    s.lastImpactSpeed = 0.0f;
    s.rolling = false;
    s.rollInputLock = 0.0f;
    s.rollTimer = 0.0f;
    s.jumpLocked = false;
    s.jetting = false;
    {
        auto jfuel = g_unitClassLoadout.find(s.loadoutClass);
        s.jetFuel = (jfuel != g_unitClassLoadout.end() && jfuel->second.jetFuelRecharge > 0.0f) ? 0.5f : 0.0f;
        if (g_jetFuelOldDbg) s.jetFuel = 1.0f;
    }
    s.dekaLoco = 0; s.dekaStep = 0; s.dekaTurn = 0; s.dekaTimer = 0.0f; s.dekaBoost = false; s.shieldRaised = false;
    if (s.shieldWeaponIdx >= 0 && (size_t)s.shieldWeaponIdx < g_weaponTable.size()) s.shieldPool = g_weaponTable[(size_t)s.shieldWeaponIdx].shieldMax;
    s.zoomed = false;
    s.zoomFactor = 1.0f;
    s.reloading = false;
    s.reloadTimer = 0.0f;
    s.fireCooldown = 0.0f;
    s.salvoRemaining = 0;
    s.salvoTimer = 0.0f;
    s.fireWasHeld = false;
    s.dying = false;
    s.deathAnimTimer = 0.0f;
    s.respawnTimer = 0.0f;
    s.layer1Active = false;
    s.layer1IsReload = false;
    s.layer1IsThrow = false;
    s.offhandThrowPending = false;
    s.offhandWindup = 0.0f;
    s.moveUpperActive = false;
    s.poisonTimer = 0.0f; s.poisonRate = 0.0f;
    s.regenTimer = 0.0f; s.regenRate = 0.0f;
    s.stealthWeapon = -1; s.stealthInv = 0.0f; s.stealthFlickT = 0.0f;
    s.defenseBuffTimer = 0.0f; s.defenseBuffMult = 1.0f; s.offenseBuffTimer = 0.0f; s.offenseBuffMult = 1.0f;
}

