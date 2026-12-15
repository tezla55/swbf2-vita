
std::map<std::string, VehicleClassDef> g_vehicleClassDefs;

static bool g_rdSpaceVehDbg = false;
static bool g_rdSpaceVehCamDbg = false;
static bool g_spaTurretSndOldDbg = false;

static bool SpaceVehOldToken(const char* name)
{
    static std::string s_auto;
    static bool s_read = false;
    if (!s_read)
    {
        s_read = true;
        char b[256] = {};
        if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); s_auto = b; }
    }
    return s_auto.find(name) != std::string::npos;
}

static float FlyerLandedHeight(const std::string& cls, size_t modelIdx, const std::vector<ModelData>& models)
{
    if (SpaceVehOldToken("landedold")) return 0.0f;
    auto d = g_vehicleClassDefs.find(cls);
    if (d == g_vehicleClassDefs.end() || !d->second.IsFlyer()) return 0.0f;
    if (d->second.landedHeight > 0.0f) return d->second.landedHeight;
    if (modelIdx >= models.size()) return 0.0f;
    return fmaxf(0.0f, -models[modelIdx].boundMinY);
}

static Vector3 Vec3FromOdf(const char* s)
{
    float a = 0, b = 0, c = 0; sscanf(s, "%f %f %f", &a, &b, &c); return Vector3(a, b, c);
}

static void ParseVehicleClass(Level* lvl, const std::string& cls)
{
    if (lvl == nullptr || g_vehicleClassDefs.count(cls)) return;
    const std::string label = ClassLabelOf(lvl, cls.c_str());
    if (label != "hover" && label != "walker" && label != "flyer" && label != "commandflyer" && label != "commandwalker" && label != "commandhover"
        && label != "armedbuilding" && label != "portableturret" && label != "remoteterminal" && label != "defensegridturret") return;
    if (label == "commandflyer" && SpaceVehOldToken("laatold")) return;
    Level* activeLvl = lvl;
    std::vector<const EntityClass*> chain;
    for (const EntityClass* cur = GetEntityClassAnyLevel(activeLvl, cls.c_str(), activeLvl); cur != nullptr && chain.size() < 16; )
    {
        chain.insert(chain.begin(), cur);
        const String base = cur->GetBaseName();
        if (base.Length() == 0) break;
        cur = GetEntityClassAnyLevel(activeLvl, base.Buffer(), activeLvl);
    }
    if (chain.empty()) return;

    VehicleClassDef d; d.name = cls; d.label = label; d.seats = 0;
    const bool seatOld = SpaceVehOldToken("flyerseatold");
    const int kMaxGunSeats = SpaceVehOldToken("seatsold") ? 2 : MAX_GUN_SEATS;
    d.hasBarrier = (label != "walker" && label != "commandwalker" && label != "remoteterminal");
    d.isTurret = (label == "armedbuilding" || label == "portableturret" || label == "defensegridturret");
    d.isRemoteTerminal = (label == "remoteterminal");
    if (label == "hover" || label == "treaded" || label == "walker" || label == "commandwalker" || label == "droid")
        d.camTension = VehicleClassDef::CamTension{ {12.0f, 12.0f, 12.0f, 12.0f, 12.0f, 12.0f}, 3.4e38f };
    auto H = [](const char* n) { return LibSWBF2::FNV::Hash(String(n)); };
    static const LibSWBF2::FNVHash hFlyer = H("FLYERSECTION"), hWalker = H("WALKERSECTION"),
        hMaxHealth = H("MaxHealth"), hSetAlt = H("SetAltitude"), hGrav = H("GravityScale"),
        hLiftS = H("LiftSpring"), hLiftD = H("LiftDamp"), hAcc = H("Acceleration"), hAccTypo = H("Acceleraton"),
        hDec = H("Deceleration"), hTrac = H("Traction"), hFwd = H("ForwardSpeed"), hRev = H("ReverseSpeed"),
        hStr = H("StrafeSpeed"), hBoost = H("BoostSpeed"), hBoostA = H("BoostAcceleration"),
        hTurn = H("TurnRate"), hSpin = H("SpinRate"), hTurnF = H("TurnFilter"), hPitch = H("PitchRate"),
        hMovTurn = H("MovingTurnOnly"), hSpring = H("AddSpringBody"), hSpringLen = H("BodySpringLength"),
        hMaxSpd = H("MaxSpeed"), hMaxStr = H("MaxStrafeSpeed"), hMaxTurn = H("MaxTurnSpeed"),
        hEye = H("EyePointOffset"), hTC = H("TrackCenter"), hTO = H("TrackOffset"), hTilt = H("TiltValue"),
        hMoveT = H("MoveTension"), hMoveTX = H("MoveTensionX"), hMoveTY = H("MoveTensionY"), hMoveTZ = H("MoveTensionZ"),
        hAimT = H("AimTension"),
        hWeap = H("WeaponName"), hWeapAmmo = H("WeaponAmmo"), hFire = H("FirePointName"),
        hFireNode = H("FireNodeName"),
        hReboard = H("TimeTilReboard"),
        hBarrel = H("BarrelLength"),
        hEject = H("TimeRequiredToEject"), hEjectR = H("EjectResistance"), hExpl = H("ExplosionName"),
        hDeath = H("DeathSound"), hNoDeathExpl = H("NoDeathExplosions"), hEngine = H("EngineSound"), hVType = H("VehicleType"),
        hHurt = H("HurtSound"), hHurtFall = H("HurtFallSound"),
        hExplAlt = H("Explosion"),
        hEnergy = H("EnergyBar"), hEnergyOH = H("EnergyOverheat"), hEnergyR = H("EnergyAutoRestore"), hEnergyD = H("EnergyBoostDrain"),
        hPitchLim = H("PitchLimits"), hWeapSec = H("WEAPONSECTION"), hAimer = H("AimerNodeName"),
        hAISize = H("AISizeType"), hReserve = H("ReserveOneForPlayer"), hAimYaw = H("AimerYawLimits"),
        hStopTurn = H("StoppedTurnSpeed"), hFwdTurn = H("ForwardTurnSpeed"),
        hSteerYaw = H("SteerAtYawLimit"), hCorrectAim = H("CorrectAimForSteering"), hTurnThr = H("TurnThreshold"), hThrustStrafe = H("ThrustAngleToStrafe"), hThrustStop = H("ThrustAngleToStop"), hRevSteer = H("ReverseBackwardSteering"),
        hPilotAnim = H("PilotAnimation"), hPilot9 = H("Pilot9Pose"),
        hYawLim = H("YawLimits"), hTurretNode = H("TurretNodeName"), hLifeTime = H("LifeTime"),
        hAnimName = H("AnimationName"), hFinAnim = H("FinAnimation"), hPilotPos = H("PilotPosition"), hPilotExposed = H("IsPilotExposed"), hAnimPilotPos = H("AnimatedPilotPosition"),
        hWheelSec = H("WHEELSECTION"), hWheelTex = H("WheelTexture"), hWVU = H("WheelVelocToU"), hWVV = H("WheelVelocToV"),
        hWOU = H("WheelOmegaToU"), hWOV = H("WheelOmegaToV"),
        hFovFirst = H("FirstPersonFOV"), hFovThird = H("ThirdPersonFOV"),
        hFovFx = H("FOVEffect3rd"), hFovFxMin = H("FOVEFFectMinCamOffset3rd"), hFovFxMax = H("FOVEFFectMaxCamOffset3rd"),
        hSpawnLoc = H("SpawnPointLocation"), hMapTex = H("MapTexture"), hMapScale = H("MapScale"),
        hNextAimer = H("NextAimer"), hAimPitch = H("AimerPitchLimits"),
        hBuildingSec = H("BUILDINGSECTION"), hRespawn = H("RespawnTime"), hDeadGeom = H("DestroyedGeometryName"), hUnbuiltGeom = H("UnbuiltGeometryName"),
        hPilotType = H("PilotType"), hAutoFire = H("AutoFire"),
        hMaxPitchSpd = H("MaxPitchSpeed"),
        hAiRadius = H("AICollisionRadius"), hPitchTurnF = H("PitchTurnFactor"),
        hMinSpd = H("MinSpeed"), hMidSpd = H("MidSpeed"), hBank = H("BankAngle"), hBankF = H("BankFilter"),
        hLevelF = H("LevelFilter"), hPitchF = H("PitchFilter"), hPitchFD = H("PitchFilterDecel"),
        hTakeoffT = H("TakeoffTime"), hTakeoffS = H("TakeoffSpeed"), hTakeoffH = H("TakeoffHeight"),
        hLandingT = H("LandingTime"), hLandingS = H("LandingSpeed"), hLandedH = H("LandedHeight"),
        hTurnFD = H("TurnFilterDecel"), hPitchBU = H("PitchBuildupMultiplier"), hTurnBU = H("TurnBuildupMultiplier"),
        hLevelFL = H("LevelFilterLanding"), hRollR = H("RollRate"), hMomF = H("MomentumFilter"), hThrPitch = H("ThrustPitchAngle"),
        hETrickS = H("EnergyTrickDrainSingleTap"), hETrickD = H("EnergyTrickDrainDoubleTap"),
        hTrickRoll = H("TrickRollSpeed"), hTrickFlip = H("TrickFlipSpeed"),
        hTrickStrafe = H("TrickSideRollStrafeSpeed"),
        hTowNode = H("TowCableCollision"),
        hCollThr = H("CollisionThreshold"), hCollScale = H("CollisionScale"), hCollInflict = H("CollisionInflict"),
        hFlyerVsFlyer = H("PathFollowerFlyerVsFlyer"),
        hBlurEffect = H("BlurEffect"), hBlurStart = H("BlurStart");
    auto ParseCamTension = [&](LibSWBF2::FNVHash h, const char* v, VehicleClassDef::CamTension& t) -> bool {
        int axis = (h == hMoveTX) ? 0 : (h == hMoveTY) ? 1 : (h == hMoveTZ) ? 2 : -1;
        if (axis >= 0)
        {
            const int n = sscanf(v, "%f %f", &t.move[axis * 2], &t.move[axis * 2 + 1]);
            if (n == 1) t.move[axis * 2 + 1] = t.move[axis * 2];
            return true;
        }
        if (h == hMoveT) { float m = 0.0f; if (sscanf(v, "%f", &m) == 1) for (float& x : t.move) x = m; return true; }
        if (h == hAimT)  { sscanf(v, "%f", &t.aim); return true; }
        return false;
    };
    size_t seatAimerGroup = 0;
    for (const EntityClass* ec : chain)
    {
        List<LibSWBF2::FNVHash> hs; List<String> vs;
        ec->GetAllProperties(hs, vs);
        int curWeaponSec = -1;
        int curGunSeat = -1;
        auto gunSeatIdx = [&]() -> int {
            if (!seatOld) return curGunSeat;
            return (d.seats >= 2 && d.seats <= 1 + kMaxGunSeats) ? (int)(d.seats - 2) : -1;
        };
        for (size_t i = 0; i < hs.Size() && i < vs.Size(); ++i)
        {
            const LibSWBF2::FNVHash h = hs[i];
            const char* v = vs[i].Buffer();
            if (h == hFlyer || h == hWalker || h == hBuildingSec)
            {
                if (seatOld) { ++d.seats; continue; }
                int num = -1;
                if (strncasecmp(v, "TURRET", 6) == 0) { num = atoi(v + 6); if (num < 1) num = 1; if (num > kMaxGunSeats) num = kMaxGunSeats; }
                if (num > 0)
                {
                    curGunSeat = num - 1;
                    if (d.gunSeats.size() <= (size_t)curGunSeat) d.gunSeats.resize((size_t)curGunSeat + 1);
                    if (d.seats < num + 1) d.seats = num + 1;
                }
                else { curGunSeat = -1; if (d.seats < 1) d.seats = 1; }
                continue;
            }
            if (h == hRespawn) { d.respawnTime = (float)atof(v); continue; }
            if (h == hDeadGeom) { d.deadGeometry = v; continue; }
            if (h == hUnbuiltGeom) { d.unbuiltGeometry = v; continue; }
            if (h == hMaxHealth) { d.maxHealth = (float)atof(v); continue; }
            if (h == hAiRadius) { d.aiRadiusRow = (float)atof(v); continue; }
            if (h == hCollThr)   { sscanf(v, "%f %f %f", &d.collThreshold[0], &d.collThreshold[1], &d.collThreshold[2]); continue; }
            if (h == hCollScale) { sscanf(v, "%f %f %f", &d.collScale[0], &d.collScale[1], &d.collScale[2]); continue; }
            if (h == hCollInflict){ d.collInflict = (float)atof(v); continue; }
            if (h == hFlyerVsFlyer) { d.flyerVsFlyer = atoi(v) != 0; continue; }
            if (h == hReboard) { d.timeTilReboard = (float)atof(v); continue; }
            if (h == hEject)   { d.timeRequiredToEject = (float)atof(v); continue; }
            if (h == hEjectR)  { d.ejectResistance = (float)atof(v); continue; }
            if (h == hExpl)    { d.explosionName = v; continue; }
            if (h == hExplAlt) { if (d.explosionName.empty()) d.explosionName = v; continue; }
            if (h == hDeath)   { d.deathSound = v; continue; }
            if (h == hHurt)    { d.hurtSound = v; continue; }
            if (h == hHurtFall){ d.hurtFallSound = v; continue; }
            if (h == hNoDeathExpl) { d.noDeathExplosions = atoi(v) != 0; continue; }
            if (h == hVType)   { d.vehicleType = v; continue; }
            if (h == hAnimName) { d.animationName = v; continue; }
            if (h == hFovFirst) { d.firstPersonFov = (float)atof(v); continue; }
            if (h == hSpawnLoc) { d.spawnPoints.push_back(Vec3FromOdf(v)); continue; }
            if (h == hMapTex)   { d.mapTexture = v; continue; }
            if (h == hMapScale) { d.mapScale = (float)atof(v); continue; }
            if (h == hFovThird && gunSeatIdx() < 0) { d.thirdPersonFov = (float)atof(v); continue; }
            if (h == hFovFx)    { d.fovEffect3rd = (float)atof(v); continue; }
            if (h == hFovFxMin) { d.fovFxMin = Vec3FromOdf(v); continue; }
            if (h == hFovFxMax) { d.fovFxMax = Vec3FromOdf(v); continue; }
            if (h == hBlurEffect) { d.blurEffect = (float)atof(v); continue; }
            if (h == hBlurStart)  { d.blurStart = (float)atof(v); continue; }
            if (h == hWheelSec) { d.wheels.push_back(VehicleClassDef::Wheel()); continue; }
            if (!d.wheels.empty())
            {
                if (h == hWheelTex) { d.wheels.back().tag = v; continue; }
                if (h == hWVU) { d.wheels.back().velU = (float)atof(v); continue; }
                if (h == hWVV) { d.wheels.back().velV = (float)atof(v); continue; }
                if (h == hWOU) { d.wheels.back().omU = (float)atof(v); continue; }
                if (h == hWOV) { d.wheels.back().omV = (float)atof(v); continue; }
            }
            if (h == hFinAnim)  { d.finAnimation = v; continue; }
            if (h == hReserve) { d.reserveOneForPlayer = atoi(v) != 0; d.reserveAuthored = true; continue; }
            if (h == hAISize)
            {
                if      (strcasecmp(v, "SOLDIER") == 0) d.aiSizeFlag = 1;
                else if (strcasecmp(v, "HOVER") == 0)   d.aiSizeFlag = 2;
                else if (strcasecmp(v, "SMALL") == 0)   d.aiSizeFlag = 4;
                else if (strcasecmp(v, "MEDIUM") == 0)  d.aiSizeFlag = 8;
                else if (strcasecmp(v, "HUGE") == 0 || strcasecmp(v, "LARGE") == 0) d.aiSizeFlag = 16;
                continue;
            }
            if (h == hSpring)
            {
                VehicleSpring sp; sscanf(v, "%f %f %f %f", &sp.x, &sp.y, &sp.z, &sp.radius);
                d.springs.push_back(sp); continue;
            }
            if (h == hSpringLen) { if (!d.springs.empty()) d.springs.back().length = (float)atof(v); continue; }
            const int gsi = gunSeatIdx();
            if (gsi >= 0)
            {
                const size_t g = (size_t)gsi;
                if (d.gunSeats.size() <= g) { d.gunSeats.resize(g + 1); seatAimerGroup = 0; }
                VehicleClassDef::GunSeat& gs = d.gunSeats[g];
                auto aimerAt = [&]() -> VehicleClassDef::GunSeat::Aimer& {
                    while (gs.aimers.size() <= seatAimerGroup) gs.aimers.push_back(VehicleClassDef::GunSeat::Aimer());
                    return gs.aimers[seatAimerGroup]; };
                if      (h == hWeap)      gs.weapon.weaponName = v;
                else if (h == hWeapAmmo)  gs.weapon.weaponAmmo = atoi(v);
                else if (h == hFire)      gs.weapon.firePoints.push_back(v);
                else if (h == hFireNode)  gs.weapon.firePoints.push_back(v);
                else if (h == hFovThird)  gs.thirdPersonFov = (float)atof(v);
                else if (h == hAimer)     { gs.weapon.aimers.push_back(v); aimerAt().node = v; }
                else if (h == hNextAimer) ++seatAimerGroup;
                else if (h == hAimYaw)    { VehicleClassDef::GunSeat::Aimer& a = aimerAt(); sscanf(v, "%f %f", &a.yawMin, &a.yawMax); }
                else if (h == hAimPitch)  { VehicleClassDef::GunSeat::Aimer& a = aimerAt(); sscanf(v, "%f %f", &a.pitchMin, &a.pitchMax); }
                else if (h == hTC)        gs.trackCenter = Vec3FromOdf(v);
                else if (h == hEye)       gs.eyePointOffset = gs.trackCenter = Vec3FromOdf(v);
                else if (h == hTO)        gs.trackOffset = Vec3FromOdf(v);
                else if (h == hTilt)      gs.tilt = (float)atof(v);
                else if (ParseCamTension(h, v, gs.camTension)) {}
                else if (h == hYawLim)    sscanf(v, "%f %f", &gs.yawMin, &gs.yawMax);
                else if (h == hPitchLim)  sscanf(v, "%f %f", &gs.pitchMin, &gs.pitchMax);
                else if (h == hTurn && label != "armedbuilding" && label != "defensegridturret")  gs.turnRate = (float)atof(v);
                else if (h == hPitch && label != "armedbuilding" && label != "defensegridturret") gs.pitchRate = (float)atof(v);
                else if (h == hMaxTurn && (label == "armedbuilding" || label == "defensegridturret"))      gs.turnRate = (float)atof(v);
                else if (h == hMaxPitchSpd && (label == "armedbuilding" || label == "defensegridturret"))  gs.pitchRate = (float)atof(v);
                else if (h == hBarrel)    gs.weapon.barrelLength = (float)atof(v);
                else if (h == hTurretNode) gs.turretNode = v;
                else if (h == hPilotType) gs.pilotType = v;
                else if (h == hAutoFire)  gs.autoFire = atoi(v) != 0;
                else if (h == hPilotPos)  gs.pilotPosition = v;
                else if (h == hPilotAnim) gs.pilotAnimation = v;
                else if (h == hPilot9)    gs.pilot9Pose = v;
                else if (h == hPitchTurnF) gs.pitchTurnFactor = (float)atof(v);
                else if (h == hPilotExposed) gs.pilotExposed = atoi(v) != 0;
                continue;
            }
            if (seatOld && d.seats > 1 + kMaxGunSeats) continue;
            if (gsi < 0 && h == hPilotPos)  { d.drvPilotPosition = v; continue; }
            if (gsi < 0 && h == hPilotExposed) { d.drvPilotExposed = atoi(v) != 0; continue; }
            if (gsi < 0 && h == hAnimPilotPos) { if (d.drvPilotPosition.empty()) d.drvPilotPosition = v; continue; }
            if (gsi < 0 && h == hPilot9) { d.drvHasPilotAnim = true; continue; }
            if (gsi < 0 && h == hPilotAnim) { d.drvPilotAnimation = v; d.drvHasPilotAnim = true; continue; }
            if      (h == hSetAlt)  d.setAltitude = (float)atof(v);
            else if (h == hGrav)    d.gravityScale = (float)atof(v);
            else if (h == hLiftS)   d.liftSpring = (float)atof(v);
            else if (h == hLiftD)   d.liftDamp = (float)atof(v);
            else if (h == hAcc)     { d.acceleration = (float)atof(v); d.walkAcceleration = d.acceleration; }
            else if (h == hAccTypo)
            {
                d.walkAcceleration = (float)atof(v);
                if (d.acceleration <= 0.01f) d.acceleration = d.walkAcceleration;
            }
            else if (h == hDec)     d.deceleration = (float)atof(v);
            else if (h == hTrac)    d.traction = (float)atof(v);
            else if (h == hFwd)     d.forwardSpeed = (float)atof(v);
            else if (h == hRev)     d.reverseSpeed = (float)atof(v);
            else if (h == hStr)     d.strafeSpeed = (float)atof(v);
            else if (h == hBoost)   d.boostSpeed = (float)atof(v);
            else if (h == hBoostA)  d.boostAcceleration = (float)atof(v);
            else if (h == hTurn)    d.turnRate = (float)atof(v);
            else if (h == hSpin)    d.spinRate = (float)atof(v);
            else if (h == hTurnF)   d.turnFilter = (float)atof(v);
            else if (h == hPitch)   d.pitchRate = (float)atof(v);
            else if (h == hMovTurn) d.movingTurnOnly = atoi(v) != 0;
            else if (h == hMaxSpd)  d.walkMaxSpeed = (float)atof(v);
            else if (h == hMinSpd)  d.minSpeed = (float)atof(v);
            else if (h == hMidSpd)  d.midSpeed = (float)atof(v);
            else if (h == hBank)    d.bankAngle = (float)atof(v);
            else if (h == hBankF)   d.bankFilter = (float)atof(v);
            else if (h == hLevelF)  d.levelFilter = (float)atof(v);
            else if (h == hPitchF)  d.pitchFilter = (float)atof(v);
            else if (h == hPitchFD) d.pitchFilterDecel = (float)atof(v);
            else if (h == hTakeoffT) d.takeoffTime = (float)atof(v);
            else if (h == hTakeoffS) d.takeoffSpeed = (float)atof(v);
            else if (h == hTakeoffH) d.takeoffHeight = (float)atof(v);
            else if (h == hLandingT) d.landingTime = (float)atof(v);
            else if (h == hLandingS) d.landingSpeed = (float)atof(v);
            else if (h == hLandedH)  d.landedHeight = (float)atof(v);
            else if (h == hTurnFD)   d.turnFilterDecel = (float)atof(v);
            else if (h == hPitchBU)  d.pitchBuildup = (float)atof(v);
            else if (h == hTurnBU)   d.turnBuildup = (float)atof(v);
            else if (h == hLevelFL)  d.levelFilterLanding = (float)atof(v);
            else if (h == hRollR)    d.rollRate = (float)atof(v);
            else if (h == hETrickS)  d.energyTrickSingle = (float)atof(v);
            else if (h == hETrickD)  d.energyTrickDouble = (float)atof(v);
            else if (h == hTrickRoll) d.trickRollSpeed = (float)atof(v);
            else if (h == hTrickFlip) d.trickFlipSpeed = (float)atof(v);
            else if (h == hTrickStrafe) d.trickSideRollStrafe = (float)atof(v);
            else if (h == hMomF)     d.momentumFilter = (float)atof(v);
            else if (h == hThrPitch) d.thrustPitchAngle = (float)atof(v);
            else if (h == hTowNode)  d.towCableNodes.push_back(v);
            else if (h == hLifeTime) d.lifeTime = (float)atof(v);
            else if (h == hMaxStr)  d.walkMaxStrafeSpeed = (float)atof(v);
            else if (h == hMaxTurn) d.walkMaxTurnSpeed = (float)atof(v);
            else if (h == hStopTurn) d.walkStoppedTurn = (float)atof(v);
            else if (h == hYawLim)     sscanf(v, "%f %f", &d.driverYawMin, &d.driverYawMax);
            else if (h == hSteerYaw)   d.steerAtYawLimit = atoi(v) != 0;
            else if (h == hCorrectAim) d.correctAimForSteering = atoi(v) != 0;
            else if (h == hTurnThr)    d.turnThreshold = (float)atof(v);
            else if (h == hThrustStrafe) d.thrustAngleToStrafe = (float)atof(v);
            else if (h == hThrustStop) d.thrustAngleToStop = (float)atof(v);
            else if (h == hRevSteer) d.reverseBackwardSteering = atoi(v) != 0;
            else if (h == hFwdTurn)  d.walkForwardTurn = (float)atof(v);
            else if (h == hEye)     d.eyePointOffset = d.trackCenter = Vec3FromOdf(v);
            else if (h == hTC)      d.trackCenter = Vec3FromOdf(v);
            else if (h == hTO)      d.trackOffset = Vec3FromOdf(v);
            else if (h == hTilt)    d.tiltValue = (float)atof(v);
            else if (ParseCamTension(h, v, d.camTension)) {}
            else if (h == hWeapSec) { curWeaponSec = atoi(v) - 1; if (curWeaponSec < 0) curWeaponSec = 0;
                                      if ((size_t)curWeaponSec >= d.weapons.size()) d.weapons.resize((size_t)curWeaponSec + 1); }
            else if (h == hWeap)    { if (curWeaponSec < 0) curWeaponSec = 0;
                                      if ((size_t)curWeaponSec >= d.weapons.size()) d.weapons.resize((size_t)curWeaponSec + 1);
                                      VehicleClassDef::WeaponSection& cs2 = d.weapons[(size_t)curWeaponSec];
                                      if (!cs2.weaponName.empty() && cs2.weaponName != v) { d.weapons.push_back(VehicleClassDef::WeaponSection()); curWeaponSec = (int)d.weapons.size() - 1; }
                                      d.weapons[(size_t)curWeaponSec].weaponName = v; }
            else if (h == hFire)    { if (curWeaponSec >= 0 && (size_t)curWeaponSec < d.weapons.size()) d.weapons[(size_t)curWeaponSec].firePoints.push_back(v); }
            else if (h == hWeapAmmo){ if (curWeaponSec >= 0 && (size_t)curWeaponSec < d.weapons.size()) d.weapons[(size_t)curWeaponSec].weaponAmmo = atoi(v); }
            else if (h == hBarrel)  { if (curWeaponSec >= 0 && (size_t)curWeaponSec < d.weapons.size()) d.weapons[(size_t)curWeaponSec].barrelLength = (float)atof(v); }
            else if (h == hAimer)   { if (curWeaponSec >= 0 && (size_t)curWeaponSec < d.weapons.size()) d.weapons[(size_t)curWeaponSec].aimers.push_back(v); }
            else if (h == hAimYaw)  { if (curWeaponSec >= 0 && (size_t)curWeaponSec < d.weapons.size()) { float a = 0, b = 0; sscanf(v, "%f %f", &a, &b);
                                      VehicleClassDef::WeaponSection& cs3 = d.weapons[(size_t)curWeaponSec];
                                      cs3.yawMin = fminf(cs3.yawMin, a); cs3.yawMax = fmaxf(cs3.yawMax, b); cs3.hasAimYaw = true; } }
            else if (h == hAimPitch) { if (curWeaponSec >= 0 && (size_t)curWeaponSec < d.weapons.size()) { float a = 0, b = 0; sscanf(v, "%f %f", &a, &b);
                                      VehicleClassDef::WeaponSection& cs4 = d.weapons[(size_t)curWeaponSec];
                                      cs4.pitchMin = fminf(cs4.pitchMin, a); cs4.pitchMax = fmaxf(cs4.pitchMax, b); cs4.hasAimPitch = true; } }
            else if (h == hEngine)  d.engineSound = v;
            else if (h == hEnergy)  d.energyBar = (float)atof(v);
            else if (h == hEnergyOH) d.energyOverheat = (float)atof(v);
            else if (h == hEnergyR) d.energyAutoRestore = (float)atof(v);
            else if (h == hEnergyD) d.energyBoostDrain = (float)atof(v);
            else if (h == hPitchLim) sscanf(v, "%f %f", &d.pitchLimitMin, &d.pitchLimitMax);
        }
    }
    if (d.seats < 1) d.seats = 1;
    if (!seatOld && d.seats < 1 + (int)d.gunSeats.size()) d.seats = 1 + (int)d.gunSeats.size();
    {
        float r = 0.0f;
        for (const VehicleSpring& sp : d.springs) r = fmaxf(r, sqrtf(sp.x * sp.x + sp.z * sp.z));
        if (r > 0.0f) d.hullRadius = r + 0.5f;
    }
    LoadRealExplosion(lvl, d.explosionName, d.explosion);
    for (size_t g = 0; g < d.gunSeats.size(); ++g)
    {
        VehicleClassDef::GunSeat& gs = d.gunSeats[g];
        checkpointf("SEATTILT class \"%s\" seat %u: turret node \"%s\" PitchTurnFactor %.2f aimers %u IsPilotExposed %d PilotPosition \"%s\" anim \"%s\" 9pose \"%s\"",
                    d.name.c_str(), (unsigned)(g + 1), gs.turretNode.c_str(), gs.pitchTurnFactor, (unsigned)gs.weapon.aimers.size(), (int)gs.pilotExposed,
                    gs.pilotPosition.c_str(), gs.pilotAnimation.c_str(), gs.pilot9Pose.c_str());
        if (gs.weapon.weaponName.empty()) continue;
        gs.weapon.weaponIdx = ResolveWeaponByName(lvl, gs.weapon.weaponName);
        logf("  M441 gunner seat %u %s: \"%s\" -> table %d, turret \"%s\", yaw %.0f..%.0f pitch %.0f..%.0f turn %.2f aimers %u pilot \"%s\"\n",
             (unsigned)(g + 1), cls.c_str(), gs.weapon.weaponName.c_str(), gs.weapon.weaponIdx, gs.turretNode.c_str(), gs.yawMin, gs.yawMax,
             gs.pitchMin, gs.pitchMax, gs.turnRate, (unsigned)gs.aimers.size(), gs.pilotPosition.c_str());
    }
    for (size_t wi = 0; wi < d.weapons.size(); ++wi)
    {
        VehicleClassDef::WeaponSection& ws = d.weapons[wi];
        if (!ws.weaponName.empty()) ws.weaponIdx = ResolveWeaponByName(lvl, ws.weaponName);
        std::string pts;
        for (const std::string& fp : (ws.firePoints.empty() ? ws.aimers : ws.firePoints)) pts += " " + fp;
        const WeaponStats* wl = (ws.weaponIdx >= 0 && (size_t)ws.weaponIdx < g_weaponTable.size()) ? &g_weaponTable[(size_t)ws.weaponIdx] : nullptr;
        logf("  M436 vehicle weapon %s[%u] \"%s\" -> table %d, aimers %u fire points:%s barrel %.1f | laser %.2f x %.2f %s glow %.2f %.2f %.2f\n", cls.c_str(), (unsigned)wi,
             ws.weaponName.c_str(), ws.weaponIdx, (unsigned)ws.aimers.size(), pts.c_str(), ws.barrelLength,
             wl ? wl->laserLength : 0.0f, wl ? wl->laserWidth : 0.0f, (wl && wl->laserTexIsBlue) ? "blue" : "red",
             wl ? wl->r : 0.0f, wl ? wl->g : 0.0f, wl ? wl->b : 0.0f);
    }
    if (d.IsFlyer() && !d.weapons.empty() && d.weapons[0].weaponIdx >= 0 && (size_t)d.weapons[0].weaponIdx < g_weaponTable.size())
    {
        const WeaponStats& tw = g_weaponTable[(size_t)d.weapons[0].weaponIdx];
        checkpointf("TARGETMGR flyer \"%s\" channel 0 \"%s\": mask 0x%x lock %.0f lose %.0f", d.name.c_str(), tw.name.c_str(),
                    (unsigned)tw.lockTypesMask, tw.targetLockMaxDist, tw.targetLockMaxDistLose);
    }
    logf("  M432 vehicle explosion \"%s\": valid=%d damage %.0f radius %.1f/%.1f vehicleScale %.2f\n", d.explosionName.c_str(),
         (int)d.explosion.valid, d.explosion.damage, d.explosion.dmgRadiusInner, d.explosion.dmgRadiusOuter, d.explosion.vehicleScale);
    logf("  M432 vehicle class \"%s\" (%s, %s): health %.0f seats %d | fwd %.1f rev %.1f strafe %.1f acc %.1f dec %.1f traction %.1f | "
         "turn %.2f spin %.2f filter %.1f | altitude %.2f gravity %.1f lift %.1f/%.1f springs %u | walk %.1f/%.1f turn %.2f acc %.1f | "
         "cam center (%.1f,%.1f,%.1f) offset (%.1f,%.1f,%.1f) tilt %.1f | weapons %u firepoints %u | explosion \"%s\" death \"%s\"\n",
         cls.c_str(), label.c_str(), d.vehicleType.c_str(), d.maxHealth, d.seats, d.forwardSpeed, d.reverseSpeed, d.strafeSpeed,
         d.acceleration, d.deceleration, d.traction, d.turnRate, d.spinRate, d.turnFilter, d.setAltitude, d.gravityScale,
         d.liftSpring, d.liftDamp, (unsigned)d.springs.size(), d.walkMaxSpeed, d.walkMaxStrafeSpeed, d.walkMaxTurnSpeed,
         d.walkAcceleration, d.trackCenter.m_X, d.trackCenter.m_Y, d.trackCenter.m_Z, d.trackOffset.m_X, d.trackOffset.m_Y,
         d.trackOffset.m_Z, d.tiltValue, (unsigned)d.weapons.size(), 0u,
         d.explosionName.c_str(), d.deathSound.c_str());
    if (d.IsFlyer())
        logf("  M432 flyer \"%s\": min %.1f mid %.1f max %.1f boost %.1f accel %.1f | turn %.2f/%.1f pitch %.2f/%.1f bank %.2f/%.1f level %.1f | takeoff %.1fs %.1f m/s %.1f m | landing %.1fs %.1f m/s %.2f m | hurt \"%s\" hurtfall \"%s\" | speed cam FOV %.0f->%.0f, offset 3rd (%.1f,%.1f,%.1f)->(%.1f,%.1f,%.1f)\n",
             cls.c_str(), d.minSpeed, d.midSpeed, d.walkMaxSpeed, d.boostSpeed, d.acceleration,
             d.turnRate, d.turnFilter, d.pitchRate, d.pitchFilter, d.bankAngle, d.bankFilter, d.levelFilter,
             d.takeoffTime, d.takeoffSpeed, d.takeoffHeight, d.landingTime, d.landingSpeed, d.landedHeight,
              d.hurtSound.c_str(), d.hurtFallSound.c_str(),
              d.thirdPersonFov, d.fovEffect3rd, d.fovFxMin.m_X, d.fovFxMin.m_Y, d.fovFxMin.m_Z,
              d.fovFxMax.m_X, d.fovFxMax.m_Y, d.fovFxMax.m_Z);
    g_vehicleClassDefs[cls] = d;
}

void LoadEffectDefs(const Level* lvl, const char* what, const char* nameFilter);
static std::map<std::string, size_t> g_localWeaponModels;
static std::map<std::string, JetWingEffect> g_classJetWings;
static bool FxGeomWingFrames(const Level* lvl, const std::string& fxName, JetWingEffect& out)
{
    if (lvl == nullptr || fxName.empty()) return false;
    const uint32_t want = LibSWBF2::FNV::Hash(String(fxName.c_str()));
    const uint32_t hPE = LibSWBF2::FNV::Hash(String("ParticleEmitter")), hGeo = LibSWBF2::FNV::Hash(String("Geometry")),
                   hType = LibSWBF2::FNV::Hash(String("Type")), hModel = LibSWBF2::FNV::Hash(String("Model")),
                   hStart = LibSWBF2::FNV::Hash(String("StartDelay")), hBurst = LibSWBF2::FNV::Hash(String("BurstDelay")),
                   hTrans = LibSWBF2::FNV::Hash(String("Transformer")), hLife = LibSWBF2::FNV::Hash(String("LifeTime")),
                   hMaxLod = LibSWBF2::FNV::Hash(String("MaxLodDist")),
                   hSp = LibSWBF2::FNV::Hash(String("Spawner")), hOff = LibSWBF2::FNV::Hash(String("Offset")),
                   hCirc = LibSWBF2::FNV::Hash(String("Circle"));
    auto rangeZero = [&](const Field* scope) -> bool {
        if (scope == nullptr) return true;
        for (const char* k : { "PositionX", "PositionY", "PositionZ" })
        {
            List<const Field*> l = scope->m_Scope.GetFields(LibSWBF2::FNV::Hash(String(k)));
            if (l.Size() && (fabsf(l[0]->GetFloat(0)) > 0.001f || (l[0]->GetNumValues() > 1 && fabsf(l[0]->GetFloat(1)) > 0.001f))) return false;
        }
        return true;
    };
    std::function<void(const Field*)> walk = [&](const Field* pe)
    {
        const List<const Field*> geo = pe->m_Scope.GetFields(hGeo);
        if (geo.Size())
        {
            List<const Field*> ty = geo[0]->m_Scope.GetFields(hType), mo = geo[0]->m_Scope.GetFields(hModel);
            if (ty.Size() && mo.Size() && strcasecmp(ty[0]->GetString(0).Buffer(), "GEOMETRY") == 0)
            {
                List<const Field*> sp = pe->m_Scope.GetFields(hSp);
                const Field* circ = nullptr; const Field* off = nullptr;
                if (sp.Size()) { List<const Field*> a = sp[0]->m_Scope.GetFields(hCirc), b = sp[0]->m_Scope.GetFields(hOff); if (a.Size()) circ = a[0]; if (b.Size()) off = b[0]; }
                std::string m = mo[0]->GetString(0).Buffer();
                if (m.size() > 4 && strcasecmp(m.c_str() + m.size() - 4, ".msh") == 0) m.resize(m.size() - 4);
                if (!rangeZero(circ) || !rangeZero(off)) { logf("JETWINGS %s: GEOMETRY emitter \"%s\" has a spawn offset - not drawn\n", fxName.c_str(), m.c_str()); }
                else if (!m.empty())
                {
                    JetWingFrame f; f.model = m;
                    List<const Field*> st = pe->m_Scope.GetFields(hStart);
                    if (st.Size()) f.start = st[0]->GetFloat(0);
                    List<const Field*> tr = pe->m_Scope.GetFields(hTrans);
                    if (tr.Size()) { List<const Field*> lt = tr[0]->m_Scope.GetFields(hLife); if (lt.Size()) f.life = lt[0]->GetFloat(0); }
                    out.frames.push_back(f);
                }
            }
            List<const Field*> bd = pe->m_Scope.GetFields(hBurst);
            if (bd.Size() && bd[0]->GetFloat(0) > 0.001f) out.burst = bd[0]->GetFloat(0);
            List<const Field*> ml = pe->m_Scope.GetFields(hMaxLod);
            if (ml.Size() && ml[0]->GetFloat(0) > 0.001f) out.maxLod = ml[0]->GetFloat(0);
            List<const Field*> kids = geo[0]->m_Scope.GetFields(hPE);
            for (size_t k = 0; k < kids.Size(); ++k) walk(kids[k]);
            List<const Field*> own = pe->m_Scope.GetFields(hPE);
            for (size_t k = 0; k < own.Size(); ++k) walk(own[k]);
        }
    };
    const List<const Config*> cfgs = lvl->GetConfigs(EConfigType::Effect);
    for (size_t c = 0; c < cfgs.Size(); ++c)
    {
        if (cfgs[c]->m_Name != want) continue;
        List<const Field*> pes = cfgs[c]->GetFields(hPE);
        for (size_t e = 0; e < pes.Size(); ++e) walk(pes[e]);
        return !out.frames.empty();
    }
    return false;
}
static std::map<std::string, size_t> g_lateWeaponModelIndex;
static void LoadExternalModelsMixed(const std::string& lvlPath,
    const std::vector<const char*>& directModelNames,
    const std::vector<const char*>& entityClassNames,
    std::vector<ModelData>& uniqueModels,
    std::map<std::string, size_t>& outNameToModelIndex,
    bool restrictLoad = true,
    const AnimationBank* animBank = nullptr, CRCChecksum animCRC = 0, uint16_t animFrame = 0)
{
    for (const char* n : directModelNames) outNameToModelIndex[n] = MODEL_LOAD_FAILED;
    for (const char* n : entityClassNames) outNameToModelIndex[n] = MODEL_LOAD_FAILED;

    size_t total = directModelNames.size() + entityClassNames.size();
    checkpoint(("checkpoint: MILESTONE 30 - about to load external level " + lvlPath +
        " (" + std::to_string(directModelNames.size()) + " direct model(s), " +
        std::to_string(entityClassNames.size()) + " entity class(es), " +
        (restrictLoad ? "sub-LVL-restricted)" : "UNRESTRICTED - small file)")).c_str());

    if (!FileExists(lvlPath.c_str()))
    {
        logf("external level \"%s\" not found - skipping all %u requested name(s)\n", lvlPath.c_str(), (unsigned)total);
        return;
    }

    List<String> subLvls;
    if (restrictLoad)
    {
        for (const char* n : directModelNames) subLvls.Add(String(n));
        for (const char* n : entityClassNames) subLvls.Add(String(n));
    }

    Level* extLvl = nullptr;
    try
    {
        extLvl = TimedLevelFromFile(lvlPath.c_str(), &subLvls);
    }
    catch (const std::exception& e)
    {
        checkpoint(("checkpoint: " + lvlPath + " Level::FromFile THREW: " + std::string(e.what())).c_str());
        logf("external level \"%s\" threw an exception while loading (%s) - skipping all %u requested name(s)\n",
            lvlPath.c_str(), e.what(), (unsigned)total);
        return;
    }
    if (extLvl == nullptr)
    {
        logf("external level \"%s\" Level::FromFile returned null - skipping all %u requested name(s)\n",
            lvlPath.c_str(), (unsigned)total);
        return;
    }
    checkpoint(("checkpoint: " + lvlPath + " loaded successfully").c_str());
    logMemory(("after loading " + lvlPath).c_str());
    if (lvlPath == TUR_LVL_PATH) LoadEffectDefs(extLvl, "tur.lvl", nullptr);
    else if (lvlPath.find("SIDE") != std::string::npos || lvlPath.find("side") != std::string::npos) LoadEffectDefs(extLvl, lvlPath.c_str(), "jetpack");
    if (g_localSideLvls.count(lvlPath)) LoadEffectDefs(extLvl, lvlPath.c_str(), nullptr);

    logLoadTiming(("M532 " + lvlPath.substr(lvlPath.rfind('/') + 1) + " opened + effects").c_str());

    for (const char* n : entityClassNames)
    {
        if (n == nullptr) continue;
        const std::string cls(n);
        {
            std::string rs;
            if (!g_unitClassRootScale.count(cls) && GetPropertyValueInherited(extLvl, cls.c_str(), "SkeletonRootScale", rs) && atof(rs.c_str()) > 0.0)
            {
                g_unitClassRootScale[cls] = (float)atof(rs.c_str());
                logf("M485 class \"%s\": SkeletonRootScale %.2f\n", cls.c_str(), g_unitClassRootScale[cls]);
            }
        }
        if (g_unitClassSkeleton.find(cls) == g_unitClassSkeleton.end())
        {
            std::string skelName;
            if (GetPropertyValueInherited(extLvl, cls.c_str(), "SkeletonName", skelName) && !skelName.empty())
            {
                const std::string lowered = LowerStr(skelName);
                g_unitClassSkeleton[cls] = lowered;
                SkeletonBankRequest& req = g_skeletonBankRequests[lowered];
                if (req.lvlPath.empty()) req.lvlPath = lvlPath;
                req.classes.push_back(cls);
                logf("MILESTONE 309: real character type for \"%s\" = \"%s\" (from its own real SkeletonName)\n",
                     cls.c_str(), lowered.c_str());
            }
            else
            {
                g_unitClassSkeleton[cls] = "";
                logf("MILESTONE 309: real character type for \"%s\" = \"human\" (no SkeletonName declared - the real default)\n",
                     cls.c_str());
            }
        }
        bool isHeroCls = cls.find("_hero_") != std::string::npos;
        for (const TeamInfo& ti : g_teams) if (ti.heroClass == cls) isHeroCls = true;
        if (isHeroCls && g_unitClassAnimName.find(cls) == g_unitClassAnimName.end())
        {
            std::string an;
            if (GetPropertyValueInherited(extLvl, cls.c_str(), "AnimationName", an) && !an.empty())
            {
                const std::string lowered = LowerStr(an);
                g_unitClassAnimName[cls] = lowered;
                SkeletonBankRequest& req = g_skeletonBankRequests[lowered];
                if (req.lvlPath.empty()) req.lvlPath = lvlPath;
                req.classes.push_back(cls);
                logf("HEROES class \"%s\": AnimationName \"%s\" (its own clip bank)\n", cls.c_str(), lowered.c_str());
            }
            else g_unitClassAnimName[cls] = "";
        }
        ReadClassUnlockCost(extLvl, cls);
        if (g_unitClassWeapon.find(cls) != g_unitClassWeapon.end()) continue;
        try
        {
            const int idx = ResolveWeaponForUnitClass(extLvl, cls);
            if (idx >= 0) g_unitClassWeapon[cls] = idx;

            if (g_unitClassLoadout.find(cls) == g_unitClassLoadout.end())
            {
                UnitLoadout lo;
                List<String> names, ammos, chans;
                GetPropertyListInherited(extLvl, cls.c_str(), "WeaponName", names);
                GetPropertyListInherited(extLvl, cls.c_str(), "WeaponAmmo", ammos);
                if (names.Size() == 0)
                {
                    for (int n = 1; n <= 8; ++n)
                    {
                        std::string wn, wa, wc;
                        if (!GetPropertyValueInherited(extLvl, cls.c_str(), ("WeaponName" + std::to_string(n)).c_str(), wn) || wn.empty()) continue;
                        GetPropertyValueInherited(extLvl, cls.c_str(), ("WeaponAmmo" + std::to_string(n)).c_str(), wa);
                        GetPropertyValueInherited(extLvl, cls.c_str(), ("WeaponChannel" + std::to_string(n)).c_str(), wc);
                        names.Add(String(wn.c_str())); ammos.Add(String(wa.c_str())); chans.Add(String(wc.c_str()));
                    }
                }
                for (size_t i = 0; i < names.Size(); ++i)
                {
                    const std::string wn = names[i].Buffer();
                    if (wn.empty()) continue;
                    const int wIdx = ResolveWeaponByName(extLvl, wn);
                    lo.slotWeapon.push_back(wIdx);
                    lo.slotName.push_back(wn);
                    lo.slotAmmo.push_back((i < ammos.Size()) ? atoi(ammos[i].Buffer()) : 0);
                    lo.slotChannel.push_back((i < chans.Size()) ? atoi(chans[i].Buffer()) : 0);
                }
                ReadClassJetpack(extLvl, cls, lo);
                { float ne = 0.0f; if (GetFloatPropertyInherited(extLvl, cls.c_str(), "NoEnterVehicles", ne)) lo.noEnterVehicles = (ne != 0.0f); }
                for (size_t rsi = 0; rsi < lo.slotName.size(); ++rsi)
                {
                    const std::string& rwn = lo.slotName[rsi];
                    if (rwn.find("autoturret_dispenser") != std::string::npos && !g_autoturretClass.count(rwn))
                    {
                        std::string tord;
                        if (GetPropertyValueInherited(extLvl, rwn.c_str(), "OrdnanceName", tord) && !tord.empty())
                        {
                            ParseVehicleClass(extLvl, tord);
                            g_autoturretClass[rwn] = tord;
                            auto vd = g_vehicleClassDefs.find(tord);
                            if (vd != g_vehicleClassDefs.end() && !vd->second.gunSeats.empty())
                            {
                                std::string tw;
                                if (GetPropertyValueInherited(extLvl, tord.c_str(), "WeaponName", tw) && !tw.empty())
                                {
                                    const int wi = ResolveWeaponByName(extLvl, tw);
                                    if (wi >= 0) vd->second.gunSeats[0].weapon.weaponIdx = wi;
                                    logf("AUTOTURRET \"%s\": deploys \"%s\", gun \"%s\" -> %d\n", rwn.c_str(), tord.c_str(), tw.c_str(), wi);
                                }
                                else logf("AUTOTURRET \"%s\": deploys \"%s\", no WeaponName found\n", rwn.c_str(), tord.c_str());
                            }
                            else logf("AUTOTURRET \"%s\": deploys \"%s\" (no gun seat parsed)\n", rwn.c_str(), tord.c_str());
                        }
                    }
                    if (rwn.find("remotedroid") == std::string::npos || g_remoteBlaster.count(rwn)) continue;
                    std::string ord;
                    if (!GetPropertyValueInherited(extLvl, rwn.c_str(), "OrdnanceName", ord) || ord.empty()) continue;
                    List<String> own;
                    GetPropertyListInherited(extLvl, ord.c_str(), "WeaponName", own);
                    int b = -1, d = -1;
                    if (own.Size() > 0) b = ResolveWeaponByName(extLvl, own[0].Buffer());
                    if (own.Size() > 1) d = ResolveWeaponByName(extLvl, own[1].Buffer());
                    if (b >= 0) g_remoteBlaster[rwn] = b;
                    if (d >= 0) g_remoteDestruct[rwn] = d;
                    logf("REMOTE DROID \"%s\": blaster %d \"%s\", destruct %d \"%s\"\n", rwn.c_str(), b,
                         b >= 0 ? g_weaponTable[(size_t)b].name.c_str() : "-", d, d >= 0 ? g_weaponTable[(size_t)d].name.c_str() : "-");
                }
                if (!lo.slotWeapon.empty())
                {
                    g_unitClassLoadout[cls] = lo;
                    if (idx < 0 && lo.slotWeapon[0] >= 0)
                    {
                        g_unitClassWeapon[cls] = lo.slotWeapon[0];
                        logf("  M487 \"%s\": primary weapon from loadout slot 0 \"%s\"\n", cls.c_str(), g_weaponTable[(size_t)lo.slotWeapon[0]].name.c_str());
                    }
                    std::string dump;
                    for (size_t i = 0; i < lo.slotName.size(); ++i)
                    {
                        char b[160];
                        snprintf(b, sizeof(b), " [%u:%s ammo=%d%s]", (unsigned)i,
                                 lo.slotName[i].c_str(), lo.slotAmmo[i],
                                 lo.slotWeapon[i] < 0 ? " UNRESOLVED" : "");
                        dump += b;
                    }
                    logf("  M180 loadout \"%s\":%s\n", cls.c_str(), dump.c_str());
                    {
                        std::string prim, ord;
                        for (size_t i = 0; i < lo.slotName.size(); ++i)
                        {
                            char b[160];
                            snprintf(b, sizeof(b), " [%u:%s ch=%d]", (unsigned)i,
                                     lo.slotName[i].c_str(),
                                     (i < lo.slotChannel.size()) ? lo.slotChannel[i] : 0);
                            (IsOffhandSlot(lo, i) ? ord : prim) += b;
                        }
                        logf("  ORDNANCE SPLIT \"%s\": primary%s | ordnance%s\n", cls.c_str(),
                             prim.c_str(), ord.empty() ? " (none)" : ord.c_str());
                    }

                    if (lo.slotWeapon[0] >= 0)
                    {
                        for (size_t si = 1; si < lo.slotWeapon.size(); ++si)
                        {
                            const int ow = lo.slotWeapon[si];
                            if (ow < 0 || (size_t)ow >= g_weaponTable.size()) continue;
                            if (!g_weaponTable[(size_t)ow].ordIsThrown) continue;
                            if (!g_weaponTable[(size_t)ow].offhandWeapon) continue;
                            AIOffhand oh; oh.weaponIndex = ow; oh.reserve = lo.slotAmmo[si];
                            g_primaryToOffhand[lo.slotWeapon[0]] = oh;
                            logf("  M202 offhand: primary %d -> \"%s\" reserve=%d\n",
                                 lo.slotWeapon[0], g_weaponTable[(size_t)ow].name.c_str(), oh.reserve);
                            break;
                        }
                    }
                }
            }
        }
        catch (...) {   }
    }

    std::map<std::string, size_t> geometryToModelIndex;

    static int s_spiderColOld = -1;
    if (s_spiderColOld < 0) { s_spiderColOld = AutotestHas("spidercolold") ? 1 : 0; }
    auto buildFromModel = [&](const std::string& geomName, const char* clsName = nullptr) -> size_t
    {
        bool wantLayers = (clsName != nullptr && s_spiderColOld == 0);
        CollisionLayerSelect sel;
        const Model* m = extLvl->GetModel(String(geomName.c_str()));
        if (m == nullptr) return MODEL_LOAD_FAILED;
        if (wantLayers)
        {
            sel = ReadCollisionLayers(extLvl, clsName, *m);
            bool drops = false;
            if (sel.soldierSet || !sel.vehicleOnly.empty())
            {
                List<CollisionPrimitive> prs = m->GetCollisionPrimitives();
                for (size_t p = 0; p < prs.Size() && !drops; ++p)
                {
                    std::string ln = prs[p].GetName().Buffer();
                    for (char& ch : ln) ch = (char)tolower((unsigned char)ch);
                    if (sel.Select(ln) == 0) drops = true;
                }
                if (!drops && sel.Select("collisionmesh") == 0)
                {
                    uint32_t vc = 0; Vector3* v = nullptr;
                    m->GetCollisionMesh().GetVertexBuffer(vc, v);
                    if (vc > 0) drops = true;
                }
            }
            if (!drops) wantLayers = false;
        }
        std::string cacheKey = geomName;
        if (wantLayers) cacheKey += "|cls:" + std::string(clsName);
        auto already = geometryToModelIndex.find(cacheKey);
        if (already != geometryToModelIndex.end()) return already->second;
        ModelData md;
        if (wantLayers) BuildModelData(*m, md, animBank, animCRC, animFrame, false, &sel);
        else BuildModelData(*m, md, animBank, animCRC, animFrame);
        if (md.segments.empty()) return MODEL_LOAD_FAILED;
        size_t idx = uniqueModels.size();
        uniqueModels.push_back(md);
        geometryToModelIndex[cacheKey] = idx;
        if (!AutotestHas("farunitsloadold"))
        {
            const Model* lm = extLvl->GetModel(String((geomName + "LOWD").c_str()));
            if (lm != nullptr)
            {
                ModelData lmd;
                BuildModelData(*lm, lmd, animBank, animCRC, animFrame, false, wantLayers ? &sel : nullptr);
                if (!lmd.segments.empty())
                {
                    const size_t li = uniqueModels.size();
                    uniqueModels.push_back(lmd);
                    ModelData& bm = uniqueModels[idx];
                    bm.lowdModelIndex = li;
                    uint32_t tris = 0;
                    for (const SegmentData& sg : bm.segments) tris += (sg.glMode == GL_TRIANGLE_STRIP) ? (sg.iCount > 2 ? sg.iCount - 2 : 0) : sg.iCount / 3;
                    uint32_t lowTris = 0, lowVerts = 0;
                    for (const SegmentData& sg : lmd.segments) { lowTris += (sg.glMode == GL_TRIANGLE_STRIP) ? (sg.iCount > 2 ? sg.iCount - 2 : 0) : sg.iCount / 3; lowVerts += sg.vCount; }
                    g_farUnitsLowdVerts += lowVerts;
                    logf("FARUNITS: \"%s\" LOWD variant loaded (model %u, %u segs, base %u tris -> low %u tris / %u verts; near switch unchanged %.1f m)\n",
                         geomName.c_str(), (unsigned)li, (unsigned)lmd.segments.size(), (unsigned)tris, (unsigned)lowTris, (unsigned)lowVerts, bm.lodSwitchDist);
                }
            }
        }
        return idx;
    };

    static int s_maceHiltOld = -1;
    if (s_maceHiltOld < 0) { s_maceHiltOld = 0; char hb[512] = {}; if (FILE* hf = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t hn = fread(hb, 1, sizeof(hb) - 1, hf); hb[hn] = 0; fclose(hf); if (strstr(hb, "macehiltold")) s_maceHiltOld = 1; } }
    static int s_maceReuseOld = -1;
    if (s_maceReuseOld < 0) { s_maceReuseOld = 0; char rb[512] = {}; if (FILE* rf = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t rn = fread(rb, 1, sizeof(rb) - 1, rf); rb[rn] = 0; fclose(rf); if (strstr(rb, "reuseold")) s_maceReuseOld = 1; } }
    if (s_maceHiltOld == 0)
    {
        std::vector<std::string> lateGeoms;
        for (const char* n : entityClassNames)
        {
            if (n == nullptr) continue;
            auto lit = g_unitClassLoadout.find(n);
            if (lit == g_unitClassLoadout.end()) continue;
            for (int wi : lit->second.slotWeapon)
            {
                if (wi < 0 || (size_t)wi >= g_weaponTable.size() || g_weaponTable[(size_t)wi].offhandWeapon) continue;
                auto git = g_weaponGeometry.find(g_weaponTable[(size_t)wi].name);
                if (git == g_weaponGeometry.end() || git->second.empty()) continue;
                if (std::find(lateGeoms.begin(), lateGeoms.end(), git->second) == lateGeoms.end()) lateGeoms.push_back(git->second);
            }
        }
        for (const std::string& g : lateGeoms)
        {
            auto oit = outNameToModelIndex.find(g);
            if (oit != outNameToModelIndex.end() && oit->second != MODEL_LOAD_FAILED) continue;
            auto rit = g_lateWeaponModelIndex.find(lvlPath + "|" + g);
            if (s_maceReuseOld == 0 && rit != g_lateWeaponModelIndex.end()
                && rit->second != MODEL_LOAD_FAILED && rit->second < uniqueModels.size())
            {
                outNameToModelIndex[g] = rit->second;
                logf("MACELOAD: weapon geometry \"%s\" reused from the earlier open (model index %u) - built once\n",
                     g.c_str(), (unsigned)rit->second);
                continue;
            }
            size_t idx = buildFromModel(g);
            if (idx == MODEL_LOAD_FAILED)
            {
                std::string geo;
                for (size_t w = 0; w < g_weaponTable.size(); ++w)
                    if (g_weaponGeometry.count(g_weaponTable[w].name) && g_weaponGeometry[g_weaponTable[w].name] == g) { geo = g_weaponTable[w].name; break; }
                if (!geo.empty())
                {
                    std::string g2;
                    if (GetPropertyValueInherited(extLvl, geo.c_str(), "GeometryName", g2) && !g2.empty() && strcasecmp(g2.c_str(), g.c_str()) != 0)
                        idx = buildFromModel(g2);
                }
            }
            if (idx != MODEL_LOAD_FAILED)
            {
                outNameToModelIndex[g] = idx;
                if (idx < uniqueModels.size() && !uniqueModels[idx].isAnimated) g_lateWeaponModelIndex[lvlPath + "|" + g] = idx;
                logf("PT1201MACE: weapon geometry \"%s\" loaded with its class from %s (model index %u) - the class scan resolves weapons after the caller built the load list\n",
                     g.c_str(), lvlPath.c_str(), (unsigned)idx);
            }            else logf("PT1201MACE: weapon geometry \"%s\" is not in %s's loaded sub-LVLs\n", g.c_str(), lvlPath.c_str());
        }
    }

    logLoadTiming(("M532 " + lvlPath.substr(lvlPath.rfind('/') + 1) + " unit classes (weapons + models)").c_str());
    if (lvlPath.find("ingame.lvl") != std::string::npos && !g_vehicleClassDefs.count("com_bldg_inf_defenseturret"))
    {
        ParseVehicleClass(extLvl, "com_bldg_inf_defenseturret");
        auto vd = g_vehicleClassDefs.find("com_bldg_inf_defenseturret");
        std::string tw;
        if (vd != g_vehicleClassDefs.end() && !vd->second.gunSeats.empty() && GetPropertyValueInherited(extLvl, "com_bldg_inf_defenseturret", "WeaponName", tw) && !tw.empty())
        { const int wi = ResolveWeaponByName(extLvl, tw); if (wi >= 0) vd->second.gunSeats[0].weapon.weaponIdx = wi; }
        checkpointf("GALCON5 autoturret class: %s, weapon \"%s\"", vd != g_vehicleClassDefs.end() ? "parsed" : "NOT parsed", tw.c_str());
    }
    for (const char* name : directModelNames)
    {
        ParseVehicleClass(extLvl, name);
        size_t idx;
        auto reuseIt = g_lateWeaponModelIndex.find(lvlPath + "|" + name);
        if (s_maceReuseOld == 0 && reuseIt != g_lateWeaponModelIndex.end()
            && reuseIt->second != MODEL_LOAD_FAILED && reuseIt->second < uniqueModels.size())
        {
            idx = reuseIt->second;
            logf("MACELOAD: geometry \"%s\" reused from an earlier open of this file (model index %u) - built once\n",
                 name, (unsigned)idx);
        }
        else
        {
        idx = buildFromModel(name, g_vehicleClassDefs.count(name) ? name : nullptr);
        if (idx == MODEL_LOAD_FAILED)
        {
            std::string geo;
            if (GetPropertyValueInherited(extLvl, name, "GeometryName", geo) && !geo.empty() && strcasecmp(geo.c_str(), name) != 0)
            {
                idx = buildFromModel(geo);
                logf("BETA class \"%s\": its own GeometryName \"%s\" %s\n", name, geo.c_str(), idx != MODEL_LOAD_FAILED ? "loaded" : "not found either");
            }
        }
        if (s_maceReuseOld == 0 && !restrictLoad && idx != MODEL_LOAD_FAILED && idx < uniqueModels.size()
            && !uniqueModels[idx].isAnimated)
            g_lateWeaponModelIndex[lvlPath + "|" + name] = idx;
        }
        {
            auto vit = g_vehicleClassDefs.find(name);
            if (vit != g_vehicleClassDefs.end() && !vit->second.barrierValid && vit->second.hasBarrier)
            {
                VehicleClassDef& vd = vit->second;
                if (idx != MODEL_LOAD_FAILED)
                {
                    const ModelData& vmd = uniqueModels[idx];
                    if (vmd.collValid && vmd.collHalfX > 0.01f && vmd.collHalfZ > 0.01f)
                    {
                        vd.barrierX = vmd.collHalfX * 2.0f; vd.barrierZ = vmd.collHalfZ * 2.0f;
                        vd.barrierOX = vmd.collOffX; vd.barrierOZ = vmd.collOffZ;
                    }
                    else
                    {
                        vd.barrierX = vd.barrierZ = fmaxf(0.5f, vmd.boundRadius);
                        vd.barrierOX = vd.barrierOZ = 0.0f;
                    }
                    vd.barrierValid = true;
                    vd.spawnOX = vmd.boundCenter.m_X; vd.spawnOZ = vmd.boundCenter.m_Z;
                    vd.spawnOY = vmd.boundCenter.m_Y;
                    vd.spawnRadius = fmaxf(0.5f, vmd.boundRadius);
                    logf("  VEHPATH class \"%s\": barrier %.2f x %.2f m, offset (%.2f, %.2f) - %s\n",
                         name, vd.barrierX, vd.barrierZ, vd.barrierOX, vd.barrierOZ,
                         (vmd.collValid ? "collision mesh AABB" : "model bound radius (no collision data)"));
                }
            }
        }
        {
            auto vit = g_vehicleClassDefs.find(name);
            if (vit != g_vehicleClassDefs.end() && vit->second.aiCollisionRadius <= 0.0f && idx != MODEL_LOAD_FAILED)
            {
                VehicleClassDef& vd = vit->second;
                const bool hoverKind = (vd.label == "hover" || vd.label == "treaded" || vd.label == "commandhover");
                const ModelData& vmd = uniqueModels[idx];
                if (vd.aiRadiusRow > 0.0f) vd.aiCollisionRadius = vd.aiRadiusRow;
                else if (hoverKind && vmd.collValid && vmd.collHalfX > 0.01f && vmd.collHalfZ > 0.01f)
                    vd.aiCollisionRadius = sqrtf(vmd.collHalfX * vmd.collHalfX + vmd.collHalfZ * vmd.collHalfZ);
                else if (hoverKind && (vmd.boundHalfX > 0.0f || vmd.boundHalfZ > 0.0f))
                    vd.aiCollisionRadius = sqrtf(vmd.boundHalfX * vmd.boundHalfX + vmd.boundHalfZ * vmd.boundHalfZ);
                if (vd.aiCollisionRadius > 0.0f)
                    logf("  HOVERPATH class \"%s\" (%s): planning radius %.2f m - %s | hull circle %.2f | collision AABB %.2f x %.2f, bound box %.2f x %.2f | forward %.1f strafe %.1f max %.1f turn %.2f\n",
                         name, vd.label.c_str(), vd.aiCollisionRadius,
                         vd.aiRadiusRow > 0.0f ? "the class's own AICollisionRadius row"
                                               : (vmd.collValid ? "hover: collision mesh AABB diagonal / 2" : "hover: visible box diagonal / 2"),
                         vd.hullRadius, vmd.collHalfX * 2.0f, vmd.collHalfZ * 2.0f, vmd.boundHalfX * 2.0f, vmd.boundHalfZ * 2.0f,
                         vd.forwardSpeed, vd.strafeSpeed, vd.walkMaxSpeed, vd.turnRate);
            }
        }
        {
            auto vit = g_vehicleClassDefs.find(name);
            if (vit != g_vehicleClassDefs.end() && !vit->second.finAnimation.empty() && idx != MODEL_LOAD_FAILED
                && vit->second.poses.empty() && uniqueModels[idx].bindBones.Size() > 0)
            {
                VehicleClassDef& vd = vit->second;
                const AnimationBank* pb = extLvl->GetAnimationBank(String(vd.animationName.c_str()));
                const CRCChecksum pc = LibSWBF2::CRC::CalcLowerCRC(vd.finAnimation.c_str());
                uint32_t pf = 0, pnb = 0;
                if (pb != nullptr && pb->GetAnimationMetadata(pc, pf, pnb) && pf > 0)
                {
                    for (uint32_t f = 0; f < 9; ++f)
                    {
                        List<Bone> posed = uniqueModels[idx].bindBones;
                        ApplyAnimationToSkeleton(posed, *pb, pc, (uint16_t)(f < pf ? f : pf - 1));
                        vd.poses.push_back(posed);
                    }
                }
                logf("  M442 vehicle 9-pose \"%s\" / \"%s\": %s (frames %u, bones %u)\n", vd.animationName.c_str(),
                     vd.finAnimation.c_str(), vd.poses.empty() ? "NOT FOUND" : "loaded", pf, pnb);
            }
            if (vit != g_vehicleClassDefs.end() && !vit->second.mapTexture.empty())
                GrabLvlTexture(extLvl, vit->second.mapTexture.c_str());
            if (vit != g_vehicleClassDefs.end() && vit->second.IsFlyer() && idx != MODEL_LOAD_FAILED
                && !vit->second.hasFlyTakeoff && uniqueModels[idx].bindBones.Size() > 0)
            {
                VehicleClassDef& vd = vit->second;
                const AnimationBank* fb = extLvl->GetAnimationBank(String(vd.animationName.c_str()));
                const CRCChecksum tc = LibSWBF2::CRC::CalcLowerCRC("takeoff");
                uint32_t pf = 0, pnb = 0;
                const size_t nb = uniqueModels[idx].bindBones.Size();
                if (fb != nullptr && fb->GetAnimationMetadata(tc, pf, pnb) && pf > 0 && nb > 0)
                {
                    vd.flyTakeoff.frames = pf;
                    vd.flyTakeoff.rot.reserve((size_t)pf * nb);
                    vd.flyTakeoff.pos.reserve((size_t)pf * nb);
                    for (uint32_t f = 0; f < pf; ++f)
                    {
                        List<Bone> posed = uniqueModels[idx].bindBones;
                        ApplyAnimationToSkeleton(posed, *fb, tc, (uint16_t)f);
                        for (size_t b = 0; b < nb; ++b) { vd.flyTakeoff.rot.push_back(posed[b].m_Rotation); vd.flyTakeoff.pos.push_back(posed[b].m_Position); }
                    }
                    vd.hasFlyTakeoff = true;
                }
                logf("  SPACEVEH flyer \"%s\" bank \"%s\": takeoff clip %s (%u frames, %u bones, model %u bones)\n",
                     name, vd.animationName.c_str(), vd.hasFlyTakeoff ? "loaded" : "NOT FOUND", pf, pnb, (unsigned)nb);
            }
            if (vit != g_vehicleClassDefs.end() && (vit->second.label == "walker" || vit->second.label == "commandwalker")
                && idx != MODEL_LOAD_FAILED && !vit->second.hasWalk && uniqueModels[idx].bindBones.Size() > 0)
            {
                VehicleClassDef& vd = vit->second;
                const AnimationBank* wb = extLvl->GetAnimationBank(String(vd.animationName.c_str()));
                static const char* const kWalkNames[VehicleClassDef::WALK_CLIPS] = {
                    "idle", "idle_to_leftfoot", "walk_leftfoot_rightfoot", "walk_rightfoot_leftfoot",
                    "leftfoot_to_idle", "rightfoot_to_idle", "turnl", "turnr", "death01" };
                std::string got;
                const List<Bone>& bind = uniqueModels[idx].bindBones;
                const size_t nb = bind.Size();
                for (int c = 0; wb != nullptr && c < VehicleClassDef::WALK_CLIPS; ++c)
                {
                    const CRCChecksum wc = LibSWBF2::CRC::CalcLowerCRC(kWalkNames[c]);
                    uint32_t wf = 0, wbn = 0;
                    if (!wb->GetAnimationMetadata(wc, wf, wbn) || wf == 0) continue;
                    VehicleClassDef::WalkClip& clip = vd.walk[c];
                    clip.frames = wf;
                    clip.rot.resize((size_t)wf * nb); clip.pos.resize((size_t)wf * nb);
                    std::vector<char> keepBind(nb, 0);
                    {
                        List<Bone> first = bind;
                        ApplyAnimationToSkeleton(first, *wb, wc, 0);
                        const std::vector<BoneWorldTransform> bwt = ComputeBoneWorldTransforms(bind);
                        auto parentIdx = [&](size_t i) -> int {
                            for (size_t j = 0; j < nb; ++j) if (bind[j].m_BoneName == bind[i].m_Parent) return (int)j;
                            return -1; };
                        for (size_t b = 0; b < nb; ++b)
                        {
                            const float dx = first[b].m_Position.m_X - bind[b].m_Position.m_X, dy = first[b].m_Position.m_Y - bind[b].m_Position.m_Y,
                                        dz = first[b].m_Position.m_Z - bind[b].m_Position.m_Z;
                            bool mismatch = false;
                            if (dx * dx + dy * dy + dz * dz > 0.25f && b < bwt.size())
                            {
                                int anc = parentIdx(b);
                                anc = (anc >= 0) ? parentIdx((size_t)anc) : -1;
                                for (int guard = 0; anc >= 0 && guard < 16 && !mismatch; ++guard, anc = parentIdx((size_t)anc))
                                {
                                    const BoneWorldTransform& aw = bwt[(size_t)anc];
                                    const Vector4 inv(-aw.rotation.m_X, -aw.rotation.m_Y, -aw.rotation.m_Z, aw.rotation.m_W);
                                    const Vector3 rel = QuatRotateVector(inv, Vector3(bwt[b].position.m_X - aw.position.m_X,
                                        bwt[b].position.m_Y - aw.position.m_Y, bwt[b].position.m_Z - aw.position.m_Z));
                                    const float ex = first[b].m_Position.m_X - rel.m_X, ey = first[b].m_Position.m_Y - rel.m_Y, ez = first[b].m_Position.m_Z - rel.m_Z;
                                    if (ex * ex + ey * ey + ez * ez < 0.25f) mismatch = true;
                                }
                            }
                            if (mismatch)
                            {
                                keepBind[b] = 1;
                                logf("  M449 walker \"%s\" clip %s: bone %s keyed %.2fm from its bind - kept at bind\n", name, kWalkNames[c],
                                     bind[b].m_BoneName.Buffer(), sqrtf(dx * dx + dy * dy + dz * dz));
                            }
                        }
                    }
                    for (uint32_t f = 0; f < wf; ++f)
                    {
                        List<Bone> posed = bind;
                        ApplyAnimationToSkeleton(posed, *wb, wc, (uint16_t)f);
                        for (size_t b = 0; b < nb; ++b)
                        {
                            const Bone& src = keepBind[b] ? bind[b] : posed[b];
                            clip.rot[(size_t)f * nb + b] = src.m_Rotation; clip.pos[(size_t)f * nb + b] = src.m_Position;
                        }
                    }
                    got += std::string(" ") + kWalkNames[c] + "=" + std::to_string(wf);
                }
                vd.hasWalk = vd.walk[VehicleClassDef::WALK_IDLE].frames > 0 && vd.walk[VehicleClassDef::WALK_L_TO_R].frames > 0
                          && vd.walk[VehicleClassDef::WALK_R_TO_L].frames > 0;
                if (vd.hasWalk)
                {
                    const VehicleClassDef::WalkClip& sc = vd.walk[VehicleClassDef::WALK_L_TO_R];
                    std::vector<float> per;
                    List<Bone> posed = bind;
                    std::vector<char> cand(nb, 0);
                    for (size_t b = 0; b < nb; ++b)
                    {
                        std::string nm = bind[b].m_BoneName.Buffer(); for (char& ch : nm) ch = (char)tolower((unsigned char)ch);
                        if (nm.rfind("hp_", 0) == 0) continue;
                        for (size_t j = 0; j < nb; ++j) if (bind[j].m_BoneName == bind[b].m_Parent) { cand[b] = 1; break; }
                    }
                    int prevLow = -1; Vector3 prevPos;
                    for (uint32_t f = 0; f < sc.frames; ++f)
                    {
                        for (size_t b = 0; b < nb; ++b) { posed[b].m_Rotation = sc.rot[(size_t)f * nb + b]; posed[b].m_Position = sc.pos[(size_t)f * nb + b]; }
                        const std::vector<BoneWorldTransform> w = ComputeBoneWorldTransforms(posed);
                        int low = -1;
                        for (size_t b = 0; b < w.size() && b < nb; ++b) if (cand[b] && (low < 0 || w[b].position.m_Y < w[(size_t)low].position.m_Y)) low = (int)b;
                        if (low >= 0 && low == prevLow)
                        {
                            const float dx = w[(size_t)low].position.m_X - prevPos.m_X, dz = w[(size_t)low].position.m_Z - prevPos.m_Z;
                            per.push_back(sqrtf(dx * dx + dz * dz));
                        }
                        prevLow = low; if (low >= 0) prevPos = w[(size_t)low].position;
                    }
                    if (per.size() >= 4)
                    {
                        std::sort(per.begin(), per.end());
                        vd.walkStrideSpeed = per[per.size() / 2] * 30.0f;
                    }
                    if (sc.frames > 1)
                    {
                        const AnimatedBonePose rp = SampleBonePose(*wb, LibSWBF2::CRC::CalcLowerCRC(kWalkNames[VehicleClassDef::WALK_L_TO_R]),
                                                                   DUMMYROOT_BONE_CRC, (float)(sc.frames - 1));
                        if (rp.valid)
                        {
                            const float w = rp.position.m_Z / AnimClipSec(sc.frames);
                            if (isfinite(w) && w > 0.0f) vd.walkClipSpeed = w;
                        }
                    }
                    logf("  M462 walker \"%s\": stride speed %.2f m/s from %u planted frames, clip speed %.2f m/s (last frame %.3f m / %.3fs), real MaxSpeed %.2f\n",
                         name, vd.walkStrideSpeed, (unsigned)per.size(), vd.walkClipSpeed,
                         vd.walkClipSpeed * AnimClipSec(sc.frames), AnimClipSec(sc.frames), vd.walkMaxSpeed);
                }
                logf("  M446 walker \"%s\" bank \"%s\": %s -%s\n", name, vd.animationName.c_str(), vd.hasWalk ? "walk cycle loaded" : "NO WALK CYCLE", got.c_str());
            }
        }
        outNameToModelIndex[name] = idx;
        if (idx != MODEL_LOAD_FAILED)
            logf("model \"%s\" loaded from %s (unique model index %u)\n", name, lvlPath.c_str(), (unsigned)idx);
        else
            logf("model \"%s\" not found/empty in %s - skipping\n", name, lvlPath.c_str());
    }

    for (const char* className : entityClassNames)
    {
        ParseVehicleClass(extLvl, className);
        const EntityClass* ec = extLvl->GetEntityClass(String(className));
        if (ec == nullptr)
        {
            logf("entity class \"%s\" not found in %s - skipping\n", className, lvlPath.c_str());
            continue;
        }
        String geomName;
        if (!ec->GetProperty(String("GeometryName"), geomName) || geomName.Length() == 0)
        {
            logf("entity class \"%s\" in %s has no real GeometryName property - skipping\n", className, lvlPath.c_str());
            continue;
        }
        const char* clsArg = g_vehicleClassDefs.count(className) ? className : nullptr;
        size_t idx = buildFromModel(geomName.Buffer(), clsArg);
        outNameToModelIndex[className] = idx;
        if (idx != MODEL_LOAD_FAILED)
            logf("entity class \"%s\": real geometry \"%s\" loaded from %s (unique model index %u)\n",
                className, geomName.Buffer(), lvlPath.c_str(), (unsigned)idx);
        else
            logf("entity class \"%s\": real geometry \"%s\" not found/empty in %s - skipping\n",
                className, geomName.Buffer(), lvlPath.c_str());
    }

    for (const char* className : entityClassNames)
    {
        auto dit = g_vehicleClassDefs.find(className);
        if (dit == g_vehicleClassDefs.end() || !dit->second.isTurret || dit->second.deadGeometry.empty()) continue;
        const std::string& dg = dit->second.deadGeometry;
        if (outNameToModelIndex.count(dg)) continue;
        const size_t idx = buildFromModel(dg.c_str());
        outNameToModelIndex[dg] = idx;
        logf("M481 turret \"%s\": destroyed geometry \"%s\" %s\n", className, dg.c_str(), idx != MODEL_LOAD_FAILED ? "loaded" : "not found");
    }

    if (g_localSideLvls.count(lvlPath))
        for (const char* className : entityClassNames)
        {
            auto lit = g_unitClassLoadout.find(className);
            if (lit == g_unitClassLoadout.end()) continue;
            for (int wi : lit->second.slotWeapon)
            {
                if (wi < 0 || (size_t)wi >= g_weaponTable.size()) continue;
                auto git = g_weaponGeometry.find(g_weaponTable[(size_t)wi].name);
                if (git == g_weaponGeometry.end() || git->second.empty() || g_localWeaponModels.count(git->second)) continue;
                const size_t idx = buildFromModel(git->second);
                g_localWeaponModels[git->second] = idx;
                logf("M486 local weapon \"%s\" geometry \"%s\": %s\n", g_weaponTable[(size_t)wi].name.c_str(), git->second.c_str(),
                     idx != MODEL_LOAD_FAILED ? "loaded" : "not found");
            }
        }

    ReleaseLevel(extLvl);
}

static void PlaceAtRealInstances(const World* world, const char* className, size_t modelIndex,
    std::vector<PlacedInstance>& placed)
{
    if (world == nullptr || modelIndex == MODEL_LOAD_FAILED) return;

    const List<Instance>& insts = world->GetInstances();
    uint32_t placedCount = 0;
    for (size_t i = 0; i < insts.Size(); ++i)
    {
        const Instance& inst = insts[i];
        const std::string cls = inst.GetEntityClassName().Buffer();
        if (cls != className) continue;

        PlacedInstance pi;
        pi.modelIndex = modelIndex;
        pi.position = inst.GetPosition();
        pi.rotation = inst.GetRotation();
        placed.push_back(pi);
        placedCount++;
        logf("  placed at real \"%s\": pos=(%.1f,%.1f,%.1f) rot=(%.2f,%.2f,%.2f,%.2f)\n",
            className, pi.position.m_X, pi.position.m_Y, pi.position.m_Z,
            pi.rotation.m_X, pi.rotation.m_Y, pi.rotation.m_Z, pi.rotation.m_W);
    }
    logf("PlaceAtRealInstances: placed %u instance(s) of model index %u at real \"%s\" position(s)\n",
        placedCount, (unsigned)modelIndex, className);
}

static const char* VEHICLE_CLASS_PROPS[] = {
    "classrepatk", "classcisdef", "classcisatk", "classhisatk", "classhisdef",
    "classallatk", "classalldef", "classimpatk", "classimpdef"
};

struct VehicleReq
{
    Vector3 position; Vector4 rotation; std::string name; std::string vehicleClass;
    std::string controlZone;
    std::map<std::string, std::string> classByKey;
    int   fixedTeam = -1;
    float spawnTime = 0.0f, expireTimeEnemy = 0.0f, expireTimeField = 0.0f, decayTime = 0.0f;
    int   spawnCount = 1;
    int team = -1;
    std::string geometry;
    bool isRemoteTerminal = false;
    std::string remoteGun, nextTerminal, prevTerminal;
};

std::vector<VehicleState> g_vehicles;
static void ScriptSetVehicleTeam(const std::string& lowerName, int team)
{
    if (g_placedForScripts == nullptr) return;
    for (VehicleState& v : g_vehicles)
    {
        if (v.placedIndex >= g_placedForScripts->size()) continue;
        const std::string& nm = (*g_placedForScripts)[v.placedIndex].instName;
        std::string ln = nm; for (char& c : ln) c = (char)tolower((unsigned char)c);
        if (ln != lowerName) continue;
        v.team = team;
        checkpointf("SYSDAMAGE SetObjectTeam(\"%s\", %d) -> live vehicle #%u \"%s\" now team %d", nm.c_str(), team,
                    (unsigned)(&v - &g_vehicles[0]), v.cls.c_str(), v.team);
    }
}
void AiBoardNoteSpawn(int vi);
void AiBoardNoteAllSpawned();
void AiBoardInstrument(float dt);
int  g_playerVehicle = -1;
static int  g_playerRemoteTerminal = -1;
static bool g_flyerTakeoffLand = false;
static bool g_flyerTrickPress = false;
static bool g_flyerTrickDbl = false;
static bool g_flyTrickOldDbg = false;
static bool g_flyFlipOldDbg = false;
static bool g_flyCamRollOldDbg = false;
static bool g_flyTrickFrameOldDbg = false;
static bool g_flyFlipHalfDbg = false;
static bool g_dodge2OldDbg = false;
static bool g_vehCamOldDbg = false;
static int g_vehCamDroveVeh = -1;
static bool g_vehCamSeatDbg = false;
static bool g_gunnerCamOldDbg = false;
static bool g_gunnerCamSweepDbg = false;
static bool g_vehCamNoSwayDbg = false;
static bool g_camFlipDbg = false;
static bool g_flyStrafeDecayOldDbg = false;
static bool g_seatKeyOldDbg = false;
static bool g_seatEyeOldDbg = false;
static bool g_laatSeatsDbg = false;
static bool g_seatPauseOldDbg = false;
static bool g_flyTrace = false;

int  g_playerSeat = 0;
static void KillPlacedVehicleObject(const std::string& name)
{
    if (g_placedForScripts == nullptr) return;
    const std::vector<PlacedInstance>& pl = *g_placedForScripts;
    for (size_t vi = 0; vi < g_vehicles.size(); ++vi)
    {
        VehicleState& v = g_vehicles[vi];
        if (v.placedIndex >= pl.size() || strcasecmp(pl[v.placedIndex].instName.c_str(), name.c_str()) != 0) continue;
        if (!v.alive) continue;
        v.alive = false; v.autoTurret = false; v.claimedBy = -1;
        v.pilot = -1; for (int g = 0; g < MAX_GUN_SEATS; ++g) v.gunner[g] = -1;
        v.liveModel = SIZE_MAX; v.poseModel = SIZE_MAX;
        if ((int)vi == g_playerVehicle) { g_playerVehicle = -1; g_playerSeat = 0; }
        if ((int)vi == g_playerRemoteTerminal) g_playerRemoteTerminal = -1;
        checkpointf("SPACEROOM KillObject(\"%s\"): vehicle #%u \"%s\" removed from the scene", name.c_str(), (unsigned)vi, v.cls.c_str());
    }
}
static int& VehicleSeatRef(VehicleState& v, int seat) { return seat <= 0 ? v.pilot : v.gunner[seat - 1]; }
bool VehicleHasGunnerAboard(const VehicleState& v)
{
    for (int g = 0; g < MAX_GUN_SEATS; ++g) if (v.gunner[g] != -1) return true;
    return false;
}
static int FirstFreeGunSeat(const VehicleState& v, const VehicleClassDef& d)
{
    for (size_t g = 0; g < d.gunSeats.size() && g < (size_t)MAX_GUN_SEATS; ++g)
        if (v.gunner[g] == -1) return (int)g + 1;
    return 0;
}
static int SeatWeaponSlot(int seat) { return seat <= 0 ? 0 : 1 + seat; }
int g_damageByAi = -2;
const char* g_damageSource = nullptr;
static bool PlayerDeflects(const Vector3& from);
static bool PlayerComboAngleIn(float a, float lo, float hi);
int g_vehicleShooter = -2;
float g_playerOffenseMult = 1.0f;
bool g_damageByPlayer = false;
void AiOnDamagedByPlayer(size_t victim, const std::vector<PlacedInstance>& placedRef);

static float g_menuUnitFovDeg = 35.0f;
static float HorizontalToVerticalFov4x3(float horizontalDeg)
{
    if (horizontalDeg <= 1.0f) return 52.06f;
    const float halfRad = horizontalDeg * 0.5f * 3.14159265f / 180.0f;
    return 2.0f * atanf(tanf(halfRad) * 0.7666f) * 180.0f / 3.14159265f;
}
static const float kPs2SoldierFovHDeg = 65.0f;
static const float kPs2SoldierFovVDeg = 52.06f;
static const float kSoldierFirstPersonFovHDeg = 70.0f;
static float g_soldierFovHDeg = kPs2SoldierFovHDeg;
static bool  g_scopeView = false;
static bool  g_testZoomHeld = false;
static bool GlobMatch(const char* p, const char* s)
{
    if (*p == 0) return *s == 0;
    if (*p == '*') return GlobMatch(p + 1, s) || (*s != 0 && GlobMatch(p, s + 1));
    return *s == *p && GlobMatch(p + 1, s + 1);
}
static bool  g_zoomPressEdge = false;
static bool  g_vehScope = false;
static size_t g_vehScopeHull = SIZE_MAX;
static float g_vehFovH = 0.0f;
static bool g_atteTerOldDbg = false;
static bool g_atteLogDbg = false;
static Vector3 g_atteAimCam(0.0f, 0.0f, 0.0f), g_atteAimDir(0.0f, 0.0f, 1.0f);
static bool g_atteAimValid = false;
extern float g_guidedFovHDeg;
static float CurrentThirdPersonFovDeg()
{
    if (g_guidedFovHDeg > 1.0f) return HorizontalToVerticalFov4x3(g_guidedFovHDeg);
    if (g_playerVehicle >= 0 && (size_t)g_playerVehicle < g_vehicles.size())
    {
        auto dit = g_vehicleClassDefs.find(g_vehicles[(size_t)g_playerVehicle].cls);
        if (dit != g_vehicleClassDefs.end())
        {
            if (g_vehFovH > 1.0f) return HorizontalToVerticalFov4x3(g_vehFovH);
            if (dit->second.thirdPersonFov > 1.0f) return HorizontalToVerticalFov4x3(dit->second.thirdPersonFov);
        }
    }
    return HorizontalToVerticalFov4x3(g_soldierFovHDeg);
}
bool g_playerVehicleKilled = false;
std::vector<VehicleSpawnState> g_vehicleSpawns;
bool g_spawnCountOld = false;
bool g_vehSpawnOld = false;
bool g_vehSpawnDbg = false;

bool g_respawnDbg = false;
void RespawnNoteVehicleDeath(size_t vi);
void RespawnNoteVehicleSpawned(int vi);
void RespawnNoteAiDeath(size_t aiIndex);
void RespawnNoteAiAlive(size_t aiIndex);
void RespawnInstrument(float dt, std::vector<PlacedInstance>& placedRef);

struct SpawnPathNode
{
    Vector3 position;
    float yaw = 0.0f;
};
static std::map<std::string, std::vector<SpawnPathNode>> g_spawnPaths;
static std::set<size_t> g_campDormantPlaced;
static bool CampAutoSpawnAllowed(const AIUnitState& au)
{
    if (CampDormantOldToken()) return true;
    if (au.scriptOnly) return false;
    return !(au.homeTeam >= 0 && (size_t)au.homeTeam < g_teams.size() && !g_teams[(size_t)au.homeTeam].allowAiSpawn);
}
static bool g_spawnPathLastDbg = false;

static std::string LowerStr(const std::string& in)
{
    std::string out = in;
    for (char& c : out) c = (char)tolower((unsigned char)c);
    return out;
}

static void BuildSpawnPathsFromLevel(Level* lvl)
{
    g_spawnPaths.clear();
    if (lvl == nullptr) return;
    List<const Config*> cfgs = lvl->GetConfigs(EConfigType::Path);
    uint32_t totalNodes = 0;
    uint32_t dupPaths = 0;
    std::string dupNote;
    for (uint32_t c = 0; c < cfgs.Size(); ++c)
    {
        List<const Field*> fields = cfgs[c]->GetFields();
        for (uint32_t i = 0; i < fields.Size(); ++i)
        {
            static const LibSWBF2::FNVHash PATH_FIELD_HASH = LibSWBF2::FNV::Hash(String("path"));
            if (fields[i]->GetNameHash() != PATH_FIELD_HASH) continue;
            String pathName = fields[i]->GetString();
            if (pathName.Length() == 0) continue;

            std::vector<SpawnPathNode> nodes;
            List<const Field*> props = fields[i]->m_Scope.GetFields();
            for (uint32_t pi2 = 0; pi2 < props.Size(); ++pi2)
            {
                List<const Field*> maybeNodes = props[pi2]->m_Scope.GetFields();
                for (uint32_t nj = 0; nj < maybeNodes.Size(); ++nj)
                {
                    List<const Field*> nf = maybeNodes[nj]->m_Scope.GetFields();
                    if (nf.Size() == 0) continue;
                    SpawnPathNode node;
                    bool havePos = false, haveRot = false;
                    for (uint32_t k = 0; k < nf.Size(); ++k)
                    {
                        const uint8_t nv = nf[k]->GetNumValues();
                        if (nv == 3 && !havePos) { node.position = nf[k]->GetVector3(); havePos = true; }
                        else if (nv == 4 && !haveRot)
                        {
                            const float qw = nf[k]->GetFloat(0);
                            const float qy = nf[k]->GetFloat(2);
                            node.yaw = 2.0f * atan2f(qy, qw);
                            haveRot = true;
                        }
                    }
                    if (!havePos) continue;
                    node.position.m_Z = -node.position.m_Z;
                    node.yaw = -node.yaw;
                    nodes.push_back(node);
                }
            }
            if (nodes.empty()) continue;
            const std::string lowerName = LowerStr(pathName.Buffer());
            auto prev = g_spawnPaths.find(lowerName);
            if (prev == g_spawnPaths.end())
            {
                g_spawnPaths[lowerName] = nodes;
                totalNodes += (uint32_t)nodes.size();
            }
            else if (g_spawnPathLastDbg)
            {
                totalNodes += (uint32_t)nodes.size() - (uint32_t)prev->second.size();
                prev->second = nodes;
            }
            else
            {
                float maxOffSq = 0.0f;
                const size_t n = (prev->second.size() < nodes.size()) ? prev->second.size() : nodes.size();
                for (size_t k = 0; k < n; ++k)
                {
                    const float dx = prev->second[k].position.m_X - nodes[k].position.m_X;
                    const float dz = prev->second[k].position.m_Z - nodes[k].position.m_Z;
                    if (dx * dx + dz * dz > maxOffSq) maxOffSq = dx * dx + dz * dz;
                }
                ++dupPaths;
                dupNote += dupNote.empty() ? "" : "; ";
                dupNote += lowerName + " (" + std::to_string((unsigned)prev->second.size()) + " vs " +
                           std::to_string((unsigned)nodes.size()) + " nodes, up to " +
                           std::to_string((unsigned)sqrtf(maxOffSq)) + " m apart)";
            }
        }
    }
    logf("BuildSpawnPathsFromLevel: MILESTONE 106 - %u real spawn path(s), %u real node(s) total%s\n",
        (unsigned)g_spawnPaths.size(), totalNodes,
        g_spawnPathLastDbg ? " (LAST copy of a name wins - `spawnlast` A/B)" : " (FIRST copy of a name wins - T1r 0x00820c20)");
    if (dupPaths > 0)
        logf("BuildSpawnPathsFromLevel: SPAWNSAFE - %u duplicate path name(s) with a DIFFERENT path: %s\n",
            (unsigned)dupPaths, dupNote.c_str());
}

static void ReadBoundaryPathNodes(const Field* field, std::vector<Vector3>& out)
{
    out.clear();
    List<const Field*> props = field->m_Scope.GetFields();
    for (uint32_t pi2 = 0; pi2 < props.Size(); ++pi2)
    {
        List<const Field*> maybeNodes = props[pi2]->m_Scope.GetFields();
        for (uint32_t nj = 0; nj < maybeNodes.Size(); ++nj)
        {
            List<const Field*> nf = maybeNodes[nj]->m_Scope.GetFields();
            if (nf.Size() == 0) continue;
            bool havePos = false;
            Vector3 p;
            for (uint32_t k = 0; k < nf.Size(); ++k)
                if (nf[k]->GetNumValues() == 3 && !havePos) { p = nf[k]->GetVector3(); havePos = true; }
            if (!havePos) continue;
            p.m_Z = -p.m_Z;
            out.push_back(p);
        }
    }
}

static void BuildBattlefieldBoundaryFromLevel(Level* lvl)
{
    g_boundaryShapes.clear();
    g_boundaryShapesLast.clear();
    if (lvl == nullptr) return;
    static const LibSWBF2::FNVHash BOUNDARY_HASH = LibSWBF2::FNV::Hash(String("boundary"));
    static const LibSWBF2::FNVHash PATH_HASH = LibSWBF2::FNV::Hash(String("path"));
    std::vector<std::pair<std::string, std::vector<Vector3>>> firstPaths, lastPaths;
    std::map<std::string, size_t> firstIndex, lastIndex;
    List<const Config*> paths = lvl->GetConfigs(EConfigType::Path);
    for (uint32_t c = 0; c < paths.Size(); ++c)
    {
        List<const Field*> fields = paths[c]->GetFields();
        for (uint32_t i = 0; i < fields.Size(); ++i)
        {
            if (fields[i]->GetNameHash() != PATH_HASH) continue;
            String pathName = fields[i]->GetString();
            if (pathName.Length() == 0) continue;
            const std::string name = LowerStr(pathName.Buffer());
            std::vector<Vector3> nodes;
            ReadBoundaryPathNodes(fields[i], nodes);
            if (nodes.empty()) continue;
            auto it = lastIndex.find(name);
            if (it == lastIndex.end()) { firstIndex[name] = firstPaths.size(); firstPaths.push_back({name, nodes}); }
            else { lastPaths[(it->second)] = {name, nodes}; continue; }
            lastIndex[name] = lastPaths.size();
            lastPaths.push_back({name, nodes});
        }
    }
    List<const Config*> cfgs = lvl->GetConfigs(EConfigType::Boundary);
    uint32_t wanted = 0, dangling = 0, totalNodes = 0;
    std::string matchedNames, dupNote;
    for (uint32_t c = 0; c < cfgs.Size(); ++c)
    {
        List<const Field*> fields = cfgs[c]->GetFields();
        for (uint32_t i = 0; i < fields.Size(); ++i)
        {
            if (fields[i]->GetNameHash() != BOUNDARY_HASH) continue;
            List<const Field*> named = fields[i]->m_Scope.GetFields();
            for (uint32_t j = 0; j < named.Size(); ++j)
            {
                if (named[j]->GetNameHash() != PATH_HASH) continue;
                if (named[j]->GetNumValues() == 0) continue;
                ++wanted;
                const uint32_t nameHash = named[j]->GetUInt32(0);
                bool found = false;
                for (size_t p = 0; p < firstPaths.size(); ++p)
                {
                    if (LibSWBF2::FNV::Hash(String(firstPaths[p].first.c_str())) != nameHash) continue;
                    const std::vector<Vector3>& shape = firstPaths[p].second;
                    if (shape.size() >= 3) { g_boundaryShapes.push_back(shape); totalNodes += (uint32_t)shape.size(); matchedNames += (matchedNames.empty() ? "" : ", ") + firstPaths[p].first; }
                    for (size_t q = 0; q < lastPaths.size(); ++q)
                        if (lastPaths[q].first == firstPaths[p].first) { g_boundaryShapesLast.push_back(lastPaths[q].second); break; }
                    for (size_t q = 0; q < lastPaths.size(); ++q)
                    {
                        if (lastPaths[q].first != firstPaths[p].first) continue;
                        if (lastPaths[q].second.size() != shape.size()) { dupNote += dupNote.empty() ? "" : "; "; dupNote += firstPaths[p].first + " duplicate path name (different node count) - PS2 takes the first"; break; }
                        float md = 0.0f;
                        for (size_t n2 = 0; n2 < shape.size(); ++n2)
                        {
                            const float dx = lastPaths[q].second[n2].m_X - shape[n2].m_X;
                            const float dz = lastPaths[q].second[n2].m_Z - shape[n2].m_Z;
                            if (dx * dx + dz * dz > md) md = dx * dx + dz * dz;
                        }
                        if (md > 0.0001f)
                        {
                            dupNote += dupNote.empty() ? "" : "; ";
                            dupNote += firstPaths[p].first + " duplicate path name - PS2 takes the first, the name-keyed map the last";
                        }
                        break;
                    }
                    found = true;
                    break;
                }
                if (!found) ++dangling;
            }
        }
    }
    logf("BOUNDS: %u boundary shape(s), %u node(s) from the map's bnd_ chunk (%u named path(s), %u unresolved) - %s%s%s\n",
        (unsigned)g_boundaryShapes.size(), totalNodes, wanted, dangling,
        g_boundaryShapes.empty() ? "no boundary on this map" : "boundary active",
        matchedNames.empty() ? "" : "; path(s): ", matchedNames.c_str());
    if (!dupNote.empty()) logf("BOUNDS: %s (T1p C4 / T1r 0x00820c20 - `bndlast` for the old behaviour)\n", dupNote.c_str());
    for (size_t s = 0; s < g_boundaryShapes.size(); ++s)
    {
        const std::vector<Vector3>& shape = g_boundaryShapes[s];
        float ax = 0.0f, az = 0.0f, area = 0.0f;
        for (size_t i = 0; i < shape.size(); ++i)
        {
            const Vector3& a = shape[i];
            const Vector3& b = shape[(i + 1) % shape.size()];
            ax += a.m_X; az += a.m_Z;
            area += a.m_X * b.m_Z - b.m_X * a.m_Z;
        }
        ax /= (float)shape.size(); az /= (float)shape.size();
        logf("BOUNDS: shape %u - %u node(s), shoelace area %.0f m2, centre (%.1f,%.1f) %s\n",
            (unsigned)s, (unsigned)shape.size(), 0.5f * area, ax, az,
            IsOutsideBattlefield(ax, az) ? "OUTSIDE (WINDING WRONG - check!)" : "inside");
    }
}

static bool RealSpawnPathNode(const std::string& spawnPath, uint32_t slot, Vector3& outPos, float* outYaw)
{
    if (spawnPath.empty()) return false;
    auto it = g_spawnPaths.find(LowerStr(spawnPath));
    if (it == g_spawnPaths.end() || it->second.empty()) return false;
    const SpawnPathNode& node = it->second[slot % it->second.size()];
    outPos = node.position;
    if (outYaw != nullptr) *outYaw = node.yaw;
    return true;
}

static bool SpawnSnapOldDbg()
{
    static int s_old = -1;
    if (s_old < 0)
    {
        s_old = 0;
        char tb[256] = {};
        if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(tb, 1, sizeof(tb) - 1, f); tb[n] = 0; fclose(f); if (strstr(tb, "spawnsnapold")) s_old = 1; }
    }
    return s_old != 0;
}
static bool RetailSpawnGroundSnap(Vector3& p, const TerrainData& terrainData,
                                  const std::vector<ModelData>& uniqueModels,
                                  const std::vector<PlacedInstance>& placed)
{
    if (SpawnSnapOldDbg()) return false;
    float gy = 0.0f; Vector3 gn(0.0f, 1.0f, 0.0f); uint32_t hint = 0;
    if (GetCombinedGroundHeightAt(terrainData, uniqueModels, placed, p.m_X, p.m_Y + 10.0f, p.m_Z,
                                  hint, gy, gn, SIZE_MAX, false, false, nullptr))
    {
        const float moved = gy - p.m_Y;
        p.m_Y = gy;
        return fabsf(moved) > 0.05f;
    }
    hint = 0;
    if (GetCombinedGroundHeightAt(terrainData, uniqueModels, placed, p.m_X, p.m_Y + 1.0f, p.m_Z,
                                  hint, gy, gn, SIZE_MAX, false, false, nullptr))
    {
        const float moved = gy - p.m_Y;
        p.m_Y = gy;
        return fabsf(moved) > 0.05f;
    }
    return false;
}

static std::map<size_t, int> g_initialAllyCp;
static std::map<int, int> g_initialAllyCount;
struct CommandPostInfo;
static std::map<std::string, CommandPostInfo> g_scriptKilledPosts;
struct CommandPostInfo
{
    std::map<std::string, float> valueAtk, valueDef;
    int strategicBan = 0;
    std::string spawnPath;
    std::string allyPath;
    int allyCount = 0;
    Vector3 position;
    Vector4 rotation;
    std::string name;
    int team = -1;
    int hudIndex = 0;

    bool hasCaptureRegion = false;
    Vector3 captureRegionPos;
    Vector4 captureRegionRot;
    Vector3 captureRegionSize;
    std::string captureRegionType;

    std::string className;
    float captureTime = -1.0f, neutralizeTime = -1.0f;
    bool mapIcon = true;
    bool holo = true;
};

static std::map<std::string, std::string> g_loc;
static std::string LocString(const std::string& key, const std::string& fallback)
{
    auto it = g_loc.find(key);
    return (it != g_loc.end() && !it->second.empty()) ? it->second : fallback;
}

static void UiOpenPauseMenu()
{
    if (!g_uiStack.empty() && g_uiStack.back().id == UI_SCREEN_PAUSE) return;
    UiScreenState pause;
    pause.id = UI_SCREEN_PAUSE;
    pause.title = "Pause";
    pause.prompt = "";
    pause.pausesGame = true;
    UiRow r;
    r = UiRow{}; r.label = "Resume";            r.action = UI_ACT_RESUME;           pause.rows.push_back(r);
    r = UiRow{}; r.label = LocString("ifs.main.options", "Options"); r.action = UI_ACT_OPEN_OPTIONS; pause.rows.push_back(r);
    r = UiRow{}; r.label = "Debug Options";     r.action = UI_ACT_OPEN_DEBUG;       pause.rows.push_back(r);
    r = UiRow{}; r.label = "Suicide"; r.action = UI_ACT_RESPAWN; pause.rows.push_back(r);
    if (!g_gcBattle.active) { r = UiRow{}; r.label = "Restart Match"; r.action = UI_ACT_RESTART_MATCH; pause.rows.push_back(r); }
    r = UiRow{}; r.label = LocString("common.quit", "Quit"); r.action = UI_ACT_QUIT_ASK; pause.rows.push_back(r);
    UiPush(pause);
    PlayUiSoundEffect(UI_SFX_CONFIRM);
}
static std::string LocKeyForClass(const std::string& cls, bool weapon)
{
    const size_t u = cls.find('_');
    if (u == std::string::npos) return cls;
    const std::string side = cls.substr(0, u), rest = cls.substr(u + 1);
    if (weapon && rest.compare(0, 5, "weap_") == 0) return "weapons." + side + ".weap." + rest.substr(5);
    return (weapon ? "weapons." : "entity.") + side + "." + rest;
}
static void LoadLocalizedStrings(const std::vector<std::string>& keys)
{
    Level* lvl = nullptr;
    try { lvl = Level::FromFile(String(CookedLevelPath(CORE_LVL_PATH.c_str()).c_str())); } catch (...) { lvl = nullptr; }
    if (lvl == nullptr) { logf("MILESTONE 452: core.lvl not loaded - UI falls back to built-in text\n"); return; }
    const LibSWBF2::Wrappers::Localization* loc = lvl->GetLocalization(String("english"));
    unsigned found = 0;
    for (const std::string& k : keys)
    {
        uint16_t* ch = nullptr; uint32_t n = 0;
        if (loc == nullptr || !loc->GetLocalizedWideString(String(k.c_str()), ch, n) || ch == nullptr) continue;
        std::string out;
        for (uint32_t i = 0; i < n; ++i) out += (ch[i] > 0 && ch[i] < 128) ? (char)ch[i] : (ch[i] == 0 ? '\0' : '?');
        while (!out.empty() && (out.back() == '\0' || out.back() == ' ' || out.back() == '\r' || out.back() == '\n')) out.pop_back();
        g_loc[k] = out; ++found;
    }
    Level::Destroy(lvl);
    logf("MILESTONE 452: %u/%u localized strings from core.lvl (e.g. chooseteam=\"%s\")\n", found, (unsigned)keys.size(),
         LocString("ifs.sideselect.chooseteam", "?").c_str());
}

static bool  g_mapBoundsValid = false;
static float g_mapMinX = 0.0f, g_mapMinZ = 0.0f, g_mapSizeX = 1.0f, g_mapSizeZ = 1.0f;
static std::vector<uint8_t> g_mapPixels;
static uint16_t g_mapPixW = 0, g_mapPixH = 0;
static GLuint g_mapTex = 0;

struct CpHologram
{
    bool read = false;
    float height = 3.5f, size = 2.5f, visibleDist = 200.0f, beamI = 1.0f, lightI = 1.0f, imageI = 0.5f, flareI = 1.0f,
          lightRadius = 8.0f, rotateRate = 0.2f, flickerRate = 0.01f, flickerMin = 0.4f, flickerMax = 0.8f,
          fadeIn = 2.0f, turnOnTime = 2.2f, beamWidth0 = 0.2f;
    float emitterY = 0.304f;
    std::vector<std::pair<std::string, std::string>> icons;
    std::map<std::string, size_t> iconModel;
};
static CpHologram g_cpHolo;
struct CpHoloState { int shownTeam = -99; float sinceChange = 1.0e9f; };
static std::vector<CpHoloState> g_cpHoloState;
static bool g_cpHoloEnabled = true;
static void ReadCpHologramData(Level* lvl, const char* cpClass)
{
    if (g_cpHolo.read || lvl == nullptr) return;
    g_cpHolo.read = true;
    std::string holo;
    GetFloatPropertyInherited(lvl, cpClass, "HoloTurnOnTime", g_cpHolo.turnOnTime);
    if (GetPropertyValueInherited(lvl, cpClass, "HoloOdf", holo))
    {
        const char* h = holo.c_str();
        GetFloatPropertyInherited(lvl, h, "HoloHeight", g_cpHolo.height);
        GetFloatPropertyInherited(lvl, h, "HoloSize", g_cpHolo.size);
        GetFloatPropertyInherited(lvl, h, "HoloVisibleDistance", g_cpHolo.visibleDist);
        GetFloatPropertyInherited(lvl, h, "HoloBeamInitialWidth", g_cpHolo.beamWidth0);
        GetFloatPropertyInherited(lvl, h, "HoloBeamIntensity", g_cpHolo.beamI);
        GetFloatPropertyInherited(lvl, h, "HoloLightIntensity", g_cpHolo.lightI);
        GetFloatPropertyInherited(lvl, h, "HoloImageIntensity", g_cpHolo.imageI);
        GetFloatPropertyInherited(lvl, h, "HoloFlareIntensity", g_cpHolo.flareI);
        GetFloatPropertyInherited(lvl, h, "HoloLightRadius", g_cpHolo.lightRadius);
        GetFloatPropertyInherited(lvl, h, "HoloRotateRate", g_cpHolo.rotateRate);
        GetFloatPropertyInherited(lvl, h, "HoloFlickerRate", g_cpHolo.flickerRate);
        GetFloatPropertyInherited(lvl, h, "HoloFlickerAlphaMin", g_cpHolo.flickerMin);
        GetFloatPropertyInherited(lvl, h, "HoloFlickerAlphaMax", g_cpHolo.flickerMax);
        GetFloatPropertyInherited(lvl, h, "HoloFadeInTime", g_cpHolo.fadeIn);
    }
    List<String> imgs;
    if (GetPropertyListInherited(lvl, cpClass, "HoloImageGeometry", imgs))
        for (size_t i = 0; i < imgs.Size(); ++i)
        {
            char geo[96] = {}, fac[64] = {};
            if (sscanf(imgs[i].Buffer(), "%95s %63s", geo, fac) != 2) continue;
            std::string f = fac;
            for (char& ch : f) ch = (char)tolower((unsigned char)ch);
            g_cpHolo.icons.push_back({ f, geo });
        }
    checkpointf("M478 CP hologram: HoloOdf \"%s\" height %.2f size %.2f visible %.0f beam %.2f (w0 %.2f) light %.2f r %.1f image %.2f flare %.2f rotate %.2f flicker %.2f %.2f..%.2f fadeIn %.1f turnOn %.1f, %u logo(s)",
        holo.c_str(), g_cpHolo.height, g_cpHolo.size, g_cpHolo.visibleDist, g_cpHolo.beamI, g_cpHolo.beamWidth0, g_cpHolo.lightI,
        g_cpHolo.lightRadius, g_cpHolo.imageI, g_cpHolo.flareI, g_cpHolo.rotateRate, g_cpHolo.flickerRate, g_cpHolo.flickerMin,
        g_cpHolo.flickerMax, g_cpHolo.fadeIn, g_cpHolo.turnOnTime, (unsigned)g_cpHolo.icons.size());
}
static const char* CpHoloFaction(int team)
{
    if (team <= 0) return nullptr;
    std::string n = ((size_t)team < g_teams.size()) ? g_teams[(size_t)team].name : std::string();
    for (char& ch : n) ch = (char)tolower((unsigned char)ch);
    if (n.compare(0, 3, "rep") == 0) return "republic";
    if (n.compare(0, 3, "cis") == 0) return "cis";
    if (n.compare(0, 3, "imp") == 0 || n.compare(0, 3, "emp") == 0) return "empire";
    if (n.compare(0, 3, "all") == 0) return "alliance";
    if (n.empty()) return team == 1 ? "republic" : team == 2 ? "cis" : nullptr;
    return nullptr;
}
static void CpHoloColour(int team, float c[3])
{
    if (team <= 0) { c[0] = c[1] = c[2] = 1.0f; return; }
    if (team != g_playerTeam && IsHostile(g_playerTeam, team)) { c[0] = 150.0f / 255.0f; c[1] = 30.0f / 255.0f; c[2] = 30.0f / 255.0f; }
    else { c[0] = 1.0f / 255.0f; c[1] = 86.0f / 255.0f; c[2] = 213.0f / 255.0f; }
}
static float CpHoloOnFraction(size_t i)
{
    if (i >= g_cpHoloState.size()) return 1.0f;
    const float t = g_cpHoloState[i].sinceChange - g_cpHolo.turnOnTime;
    return t <= 0.0f ? 0.0f : fminf(1.0f, t / fmaxf(0.01f, g_cpHolo.fadeIn));
}

static bool g_turretOldDbg = false;
static bool g_turretLosOld = false;
static bool g_turretEyeOld = false;
static bool g_pitchOldRule = false;
static bool g_turretBubbleOld = false;
static bool g_boardFighterDbg = false;
static bool g_spacePointsOld = false;
static int g_blastCreditTeam = 0;
static bool g_turPerfOld = false;
static bool g_turLodOld = false;
static bool g_flyTourOld = false;
static uint32_t g_flyTourArrivals = 0;
static bool g_flyNoHubOld = false;
static bool g_flyPostNew = false;
static bool g_flyRaiseOld = false;
static int g_flyRouteTrace = -1;
static uint32_t g_flyRaiseRays = 0, g_flyRaiseHits = 0;
static bool g_flyDirectOldDbg = false;
static bool g_flyBounceOldDbg = false;
static bool g_hangarDwellDbg = false;
static bool g_vehWepSelVehOld = false;
static bool g_boardContactOld = false;
static uint32_t g_boardContactN[2] = {};
static bool g_boardOldDbg = false;
bool g_boardFightOldDbg = false;
bool g_padLandOldDbg = false;
bool g_boardLiveOldDbg = false;
static bool g_boltDrawOld = false;
bool g_flyBubbleOld = false;
static bool g_blastWallOld = false;
inline float VehicleClassDef::GunSeat::ClampPitchRad(float p) const
{
    const float lo = g_pitchOldRule ? pitchMin : -pitchMax, hi = g_pitchOldRule ? pitchMax : -pitchMin;
    return fmaxf(lo * 0.01745329f, fminf(hi * 0.01745329f, p));
}
static bool SpaceKillHullToken()
{
    static int s_read = -1;
    if (s_read < 0)
    {
        s_read = 0;
        char b[256] = {};
        if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); if (strstr(b, "killhull")) s_read = 1; }
    }
    return s_read == 1;
}
static bool TurretOldToken()
{
    static int s_read = -1;
    if (s_read < 0)
    {
        s_read = 0;
        char b[256] = {};
        if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); if (strstr(b, "turretold")) s_read = 1; }
    }
    return s_read == 1;
}
struct RegionList
{
    std::vector<const Region*> v;
    size_t Size() const { return v.size(); }
    const Region& operator[](size_t i) const { return *v[i]; }
};
static void GatherRealSpawnRequests(Level* lvl,
    std::vector<VehicleReq>& outVehicleReqs,
    std::vector<CommandPostInfo>& outCommandPosts,
    std::vector<VehicleReq>& outTurretReqs)
{
    if (lvl == nullptr) return;
    if (TurretOldToken()) g_turretOldDbg = true;
    {
        char b[256] = {};
        if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); }
        if (strstr(b, "turretlosold")) g_turretLosOld = true;
        if (strstr(b, "turreteyeold")) g_turretEyeOld = true;
        if (strstr(b, "pitchold")) g_pitchOldRule = true;
        if (strstr(b, "blastwallold")) g_blastWallOld = true;
        if (strstr(b, "flybubold")) g_flyBubbleOld = true;
        if (strstr(b, "boltdrawold")) g_boltDrawOld = true;
        if (strstr(b, "boardold")) g_boardOldDbg = true;
        if (strstr(b, "turperfold")) g_turPerfOld = true;
        if (strstr(b, "turlodold")) g_turLodOld = true;
        if (strstr(b, "boardcontactold")) g_boardContactOld = true;
        if (strstr(b, "wepselvehold")) g_vehWepSelVehOld = true;
        if (strstr(b, "flyhubold")) g_flyNoHubOld = true;
        if (strstr(b, "flyraiseold")) g_flyRaiseOld = true;
        if (strstr(b, "flydirectold")) g_flyDirectOldDbg = true;
        if (strstr(b, "flybounceold")) g_flyBounceOldDbg = true;
        if (const char* ft = strstr(b, "flyroutetrace=")) g_flyRouteTrace = atoi(ft + 14);
        if (strstr(b, "flypostnew")) g_flyPostNew = true;
        if (strstr(b, "spaceboard")) g_spaceBoardDbg = true;
        if (strstr(b, "hullbounceold")) g_hullBounceOld = true;
        if (strstr(b, "hullroofold")) g_spaceBoardOld = true;
        if (strstr(b, "hangardwell")) g_hangarDwellDbg = true;
        if (strstr(b, "flytourold")) g_flyTourOld = true;
        if (strstr(b, "spacepointsold")) g_spacePointsOld = true;
        if (strstr(b, "boardfighter")) g_boardFighterDbg = true;
        if (strstr(b, "boardfightold")) g_boardFightOldDbg = true;
        if (strstr(b, "padlandold")) g_padLandOldDbg = true;
        if (strstr(b, "boardliveold")) g_boardLiveOldDbg = true;
        if (strstr(b, "turretbubold")) g_turretBubbleOld = true;
    }
    if (SpaceKillHullToken()) g_spaceKillHullDbg = true;
    struct InstList
    {
        std::vector<const Instance*> v;
        size_t Size() const { return v.size(); }
        const Instance& operator[](size_t i) const { return *v[i]; }
    } allInsts;
    RegionList allRegions;
    {
        const List<World>& ws = lvl->GetWorlds();
        for (size_t w = 0; w < ws.Size(); ++w)
        {
            for (size_t k = 0; k < ws[w].GetInstances().Size(); ++k) allInsts.v.push_back(&ws[w].GetInstances()[k]);
            for (size_t k = 0; k < ws[w].GetRegions().Size(); ++k) allRegions.v.push_back(&ws[w].GetRegions()[k]);
        }
    }
    const RegionList* regions = allRegions.Size() > 0 ? &allRegions : nullptr;
    if (regions == nullptr)
    {
        logf("GatherRealSpawnRequests: no regions in any loaded world - command posts will have no real capture-region data\n");
    }

    g_deathRegions.clear();
    g_landingRegions.clear(); g_landingRegionsExist = false;
    g_allRegionsByName.clear();
    if (regions != nullptr)
        for (size_t r = 0; r < regions->Size(); ++r)
        {
            const Region& region = (*regions)[r];
            DeathRegionInfo a; a.name = region.GetName().Buffer(); a.pos = region.GetPosition(); a.rot = region.GetRotation();
            a.size = region.GetSize(); a.type = region.GetType().Buffer();
            g_allRegionsByName.push_back(a);
        }
    if (regions != nullptr)
    {
        for (const std::string& drName : g_deathRegionNames)
        {
            bool found = false, nameTaken = false;
            for (size_t r = 0; r < regions->Size(); ++r)
            {
                const Region& region = (*regions)[r];
                bool match = !nameTaken && strcasecmp(region.GetName().Buffer(), drName.c_str()) == 0;
                if (match) nameTaken = true;
                if (!match)
                {
                    List<LibSWBF2::FNVHash> ph; List<String> pv;
                    region.GetProperties(ph, pv);
                    for (size_t k = 0; k < ph.Size() && k < pv.Size(); ++k)
                        if ((uint32_t)ph[k] == 0x8d39bde6u   && strcasecmp(pv[k].Buffer(), drName.c_str()) == 0) { match = true; break; }
                }
                if (!match) continue;
                bool dup = false;
                for (const DeathRegionInfo& e : g_deathRegions)
                    if (e.pos.m_X == region.GetPosition().m_X && e.pos.m_Y == region.GetPosition().m_Y && e.pos.m_Z == region.GetPosition().m_Z) dup = true;
                if (dup) { found = true; continue; }
                DeathRegionInfo dr;
                dr.name = region.GetName().Buffer();
                dr.pos = region.GetPosition();
                dr.rot = region.GetRotation();
                dr.size = region.GetSize();
                dr.type = region.GetType().Buffer();
                g_deathRegions.push_back(dr);
                checkpointf("death region \"%s\": %s at (%.1f, %.1f, %.1f) size (%.1f, %.1f, %.1f) rot (%.3f, %.3f, %.3f, %.3f)", drName.c_str(), dr.type.c_str(),
                            dr.pos.m_X, dr.pos.m_Y, dr.pos.m_Z, dr.size.m_X, dr.size.m_Y, dr.size.m_Z,
                            dr.rot.m_X, dr.rot.m_Y, dr.rot.m_Z, dr.rot.m_W);
                found = true;
            }
            if (!found)
                logf("GatherRealSpawnRequests: real death region \"%s\" named but not found in base world's region list\n", drName.c_str());
        }
    }
    g_soundStreamRegions.clear();
    if (regions != nullptr)
        for (size_t r = 0; r < regions->Size(); ++r)
        {
            const Region& region = (*regions)[r];
            char seg[96] = {0}; char word[32] = {0};
            if (sscanf(region.GetName().Buffer(), "%31s %95s", word, seg) != 2 || strcasecmp(word, "soundstream") != 0) continue;
            SoundStreamRegion sr;
            sr.pos = region.GetPosition(); sr.rot = region.GetRotation(); sr.size = region.GetSize();
            sr.type = region.GetType().Buffer(); sr.segment = seg;
            const Vector3& z = sr.size;
            sr.volume = sr.type == "sphere" ? z.m_X * z.m_X * z.m_X : z.m_X * z.m_Y * z.m_Z;
            g_soundStreamRegions.push_back(sr);
            logf("  M485 soundstream region \"%s\": %s at (%.1f, %.1f, %.1f) size (%.1f, %.1f, %.1f)\n", seg, sr.type.c_str(),
                 sr.pos.m_X, sr.pos.m_Y, sr.pos.m_Z, z.m_X, z.m_Y, z.m_Z);
        }
    g_soundSpaceRegions.clear();
    std::vector<std::string> soundBanks;
    for (const DataFileRequest& req : g_dataFileManifest)
    {
        const std::string key = NormalizeLvlKey(req.lvlFile.c_str());
        if (key.compare(0, 6, "sound/") != 0 || key == "sound/global.lvl") continue;
        for (const std::string& sub : req.subResources) soundBanks.push_back(sub);
    }
    if (!g_map.soundStream.empty()) soundBanks.push_back(g_map.soundStream);
    if (regions != nullptr)
        for (size_t r = 0; r < regions->Size(); ++r)
        {
            const Region& region = (*regions)[r];
            char word[32] = {0}, nm[64] = {0};
            if (sscanf(region.GetName().Buffer(), "%31s %63s", word, nm) != 2 || strcasecmp(word, "soundspace") != 0) continue;
            SoundSpaceRegionRT sr;
            sr.pos = region.GetPosition(); sr.rot = region.GetRotation(); sr.size = region.GetSize(); sr.type = region.GetType().Buffer();
            for (const std::string& bank : soundBanks) if ((sr.def = SoundSpaceDefFor(bank, nm)) >= 0) break;
            g_soundSpaceRegions.push_back(sr);
            logf("  SOUNDSPACE region \"%s\" (%s) -> %s\n", nm, sr.type.c_str(),
                 sr.def >= 0 ? "space defined" : "NO Space() in the bank");
        }
    if (regions != nullptr)
        for (size_t r = 0; r < regions->Size() && !g_mapBoundsValid; ++r)
        {
            const Region& region = (*regions)[r];
            if (std::string(region.GetType().Buffer()) != "box" || std::string(region.GetName().Buffer()) != "mapbounds") continue;
            const Vector4 q = region.GetRotation();
            const float r00 = fabsf(1.0f - 2.0f * (q.m_Y * q.m_Y + q.m_Z * q.m_Z)), r22 = fabsf(1.0f - 2.0f * (q.m_X * q.m_X + q.m_Y * q.m_Y));
            const float hx = region.GetSize().m_X * r00, hz = region.GetSize().m_Z * r22, h = fmaxf(hx, hz);
            g_mapMinX = region.GetPosition().m_X - h; g_mapMinZ = region.GetPosition().m_Z - h;
            g_mapSizeX = g_mapSizeZ = 2.0f * h;
            g_mapBoundsValid = (h > 0.5f);
        }
    if (lvl != nullptr)
    {
        std::vector<std::string> names = { g_map.code };
        const List<World>& ws = lvl->GetWorlds();
        for (size_t w = 0; w < ws.Size(); ++w) names.push_back(ws[w].GetName().Buffer());
        for (const std::string& nm : names)
        {
            const Texture* mt = lvl->GetTexture(String((nm + "_map").c_str()));
            const uint8_t* mpx = nullptr; uint16_t mw = 0, mh = 0;
            if (mt != nullptr && mt->GetImageData(ETextureFormat::R8_G8_B8_A8, 0, mw, mh, mpx) && mpx != nullptr)
            {
                g_mapPixels.assign(mpx, mpx + (size_t)mw * mh * 4);
                g_mapPixW = mw; g_mapPixH = mh;
                logf("M530 map image \"%s_map\"\n", nm.c_str());
                break;
            }
        }
    }
    logf("MILESTONE 452: map bounds %s min (%.1f,%.1f) size %.1f x %.1f, map image %ux%u\n", g_mapBoundsValid ? "real" : "MISSING",
         g_mapMinX, g_mapMinZ, g_mapSizeX, g_mapSizeZ, (unsigned)g_mapPixW, (unsigned)g_mapPixH);
    logf("GatherRealSpawnRequests: %u/%u real death region(s) resolved\n",
        (unsigned)g_deathRegions.size(), (unsigned)g_deathRegionNames.size());

    g_damageRegions.clear();
    if (regions != nullptr)
        for (size_t r = 0; r < regions->Size(); ++r)
        {
            const Region& region = (*regions)[r];
            DamageRegionInfo d;
            if (!ParseDamageRegionName(region.GetName().Buffer(), d)) continue;
            d.pos = region.GetPosition(); d.rot = region.GetRotation();
            d.size = region.GetSize(); d.type = region.GetType().Buffer();
            List<LibSWBF2::FNVHash> ph; List<String> pv;
            region.GetProperties(ph, pv);
            for (size_t k = 0; k < ph.Size() && k < pv.Size(); ++k)
                if ((uint32_t)ph[k] == 0x8d39bde6u  ) d.name = pv[k].Buffer();
            g_damageRegions.push_back(d);
            logf("  damage region \"%s\": %s at (%.1f, %.1f, %.1f) size (%.1f, %.1f, %.1f) rate %.1f scales %.1f/%.1f/%.1f/%.1f\n",
                 d.name.c_str(), d.type.c_str(), d.pos.m_X, d.pos.m_Y, d.pos.m_Z,
                 d.size.m_X, d.size.m_Y, d.size.m_Z, d.rate, d.scale[0], d.scale[1], d.scale[2], d.scale[3]);
        }
    logf("LAVA: %u real damage region(s) loaded\n", (unsigned)g_damageRegions.size());

    if (regions != nullptr && !g_landingRegionNames.empty())
    {
        for (const std::string& lrName : g_landingRegionNames)
        {
            bool found = false;
            for (size_t r = 0; r < regions->Size(); ++r)
            {
                const Region& region = (*regions)[r];
                bool match = strcasecmp(region.GetName().Buffer(), lrName.c_str()) == 0;
                if (!match)
                {
                    List<LibSWBF2::FNVHash> ph; List<String> pv;
                    region.GetProperties(ph, pv);
                    for (size_t k = 0; k < ph.Size() && k < pv.Size(); ++k)
                        if ((uint32_t)ph[k] == 0x8d39bde6u   && strcasecmp(pv[k].Buffer(), lrName.c_str()) == 0) { match = true; break; }
                }
                if (!match) continue;
                LandingRegionInfo l; l.name = lrName; l.pos = region.GetPosition(); l.rot = region.GetRotation();
                l.size = region.GetSize(); l.type = region.GetType().Buffer();
                g_landingRegions.push_back(l);
                found = true;
                logf("  landing region \"%s\": %s at (%.1f, %.1f, %.1f) size (%.1f, %.1f, %.1f)\n",
                     l.name.c_str(), l.type.c_str(), l.pos.m_X, l.pos.m_Y, l.pos.m_Z, l.size.m_X, l.size.m_Y, l.size.m_Z);
            }
            if (!found) logf("  landing region \"%s\": NOT found in the level (retail would register nothing)\n", lrName.c_str());
        }
        g_landingRegionsExist = !g_landingRegions.empty();
    }

    const InstList& insts = allInsts;

    for (size_t i = 0; i < insts.Size(); ++i)
    {
        const Instance& inst = insts[i];
        if (std::string(inst.GetEntityClassName().Buffer()) != "com_item_vehicle_spawn") continue;

        String vehicleClassProp;
        bool found = false;
        for (const char* propName : VEHICLE_CLASS_PROPS)
        {
            if (inst.GetProperty(String(propName), vehicleClassProp) && vehicleClassProp.Length() > 0)
            {
                found = true;
                break;
            }
        }
        if (!found)
        {
            logf("  vehicle spawn \"%s\": no real vehicle class property found - skipping\n", inst.GetName().Buffer());
            continue;
        }

        std::string cls = vehicleClassProp.Buffer();
        VehicleReq vr;
        vr.position = inst.GetPosition(); vr.rotation = inst.GetRotation(); vr.name = inst.GetName().Buffer(); vr.vehicleClass = cls;
        {
            String v;
            if (inst.GetProperty(String("ControlZone"), v)) vr.controlZone = v.Buffer();
            if (inst.GetProperty(String("Team"), v) && v.Length() > 0) vr.fixedTeam = atoi(v.Buffer());
            if (inst.GetProperty(String("SpawnTime"), v)) vr.spawnTime = (float)atof(v.Buffer());
            if (inst.GetProperty(String("SpawnCount"), v) && v.Length() > 0)
            {
                vr.spawnCount = atoi(v.Buffer());
                if (vr.spawnCount < 1) vr.spawnCount = 1;
                if (vr.spawnCount > 8) vr.spawnCount = 8;
            }
            if (inst.GetProperty(String("ExpireTimeEnemy"), v)) vr.expireTimeEnemy = (float)atof(v.Buffer());
            if (inst.GetProperty(String("ExpireTimeField"), v)) vr.expireTimeField = (float)atof(v.Buffer());
            if (inst.GetProperty(String("DecayTime"), v)) vr.decayTime = (float)atof(v.Buffer());
            for (const char* fac : { "rep", "cis", "imp", "all" })
                for (const char* col : { "atk", "def" })
                {
                    const std::string key = std::string(fac) + col;
                    if (inst.GetProperty(String(("class" + key).c_str()), v) && v.Length() > 0) vr.classByKey[key] = v.Buffer();
                }
            std::string keys;
            for (const auto& kv : vr.classByKey) keys += (keys.empty() ? "" : " ") + kv.first + "=" + kv.second;
            logf("  M432 vehicle spawn \"%s\": cp \"%s\" team %d spawn %.0fs expire enemy %.0fs field %.0fs decay %.0fs, SpawnCount %d, %u class field(s) [%s]\n",
                vr.name.c_str(), vr.controlZone.c_str(), vr.fixedTeam, vr.spawnTime, vr.expireTimeEnemy, vr.expireTimeField,
                vr.decayTime, vr.spawnCount, (unsigned)vr.classByKey.size(), keys.c_str());
        }
        outVehicleReqs.push_back(vr);

        {
            bool knownPrefix = false;
            for (const char* pref : { "rep_", "cis_", "imp_", "all_", "tur_", "gam_", "geo_", "wok_" })
                if (cls.rfind(pref, 0) == 0) { knownPrefix = true; break; }
            if (!knownPrefix)
                logf("  vehicle spawn \"%s\": class \"%s\" has an unknown side prefix (not rep/cis/imp/all/tur) - trying it anyway\n",
                    inst.GetName().Buffer(), cls.c_str());
        }
    }

    std::set<std::string> turClasses;
    for (const DataFileRequest& req : g_dataFileManifest)
        if (NormalizeLvlKey(req.lvlFile.c_str()) == "side/tur.lvl")
            for (const std::string& sub : req.subResources) turClasses.insert(LowerStr(sub));
    for (size_t i = 0; i < insts.Size(); ++i)
    {
        const Instance& inst = insts[i];
        const std::string cls = inst.GetEntityClassName().Buffer();
        const bool fromTurLvl = turClasses.count(LowerStr(cls)) != 0;
        if (!fromTurLvl && g_turretOldDbg) continue;
        const std::string label = ClassLabelOf(lvl, cls.c_str());
        const bool isTerminal = (label == "remoteterminal");
        if (!fromTurLvl && !isTerminal && label != "armedbuilding") continue;
        if (!fromTurLvl) ParseVehicleClass(lvl, cls);
        if (!fromTurLvl && !isTerminal)
        {
            auto dit = g_vehicleClassDefs.find(cls);
            if (dit == g_vehicleClassDefs.end() || !dit->second.HasGunner()) continue;
        }
        VehicleReq tr;
        tr.position = inst.GetPosition(); tr.rotation = inst.GetRotation();
        tr.name = inst.GetName().Buffer(); tr.vehicleClass = cls;
        tr.isRemoteTerminal = isTerminal;
        String tv;
        if (inst.GetProperty(String("Team"), tv) && tv.Length() > 0) tr.team = atoi(tv.Buffer());
        GetPropertyValueInherited(lvl, cls.c_str(), "GeometryName", tr.geometry);
        if (isTerminal)
        {
            String lv;
            if (inst.GetProperty(String("RemoteGameObject"), lv) && lv.Length() > 0) tr.remoteGun = lv.Buffer();
            if (inst.GetProperty(String("NextLinkedTerminal"), lv) && lv.Length() > 0) tr.nextTerminal = lv.Buffer();
            if (inst.GetProperty(String("PrevLinkedTerminal"), lv) && lv.Length() > 0) tr.prevTerminal = lv.Buffer();
            logf("  SPACEROOM remote terminal \"%s\" (%s) at (%.1f,%.1f,%.1f): drives \"%s\", next \"%s\", prev \"%s\"\n",
                 tr.name.c_str(), cls.c_str(), tr.position.m_X, tr.position.m_Y, tr.position.m_Z,
                 tr.remoteGun.c_str(), tr.nextTerminal.c_str(), tr.prevTerminal.c_str());
        }
        outTurretReqs.push_back(tr);
    }

    ReadCpHologramData(lvl, "com_bldg_controlzone");
    std::map<std::string, bool> isPostClass;
    for (size_t i = 0; i < insts.Size(); ++i)
    {
        const Instance& inst = insts[i];
        const std::string postCls = inst.GetEntityClassName().Buffer();
        auto pcIt = isPostClass.find(postCls);
        if (pcIt == isPostClass.end())
            pcIt = isPostClass.emplace(postCls, postCls == "com_bldg_controlzone" || ClassLabelOf(lvl, postCls.c_str()) == "commandpost").first;
        if (!pcIt->second) continue;
        static int s_cpRespawnOld = -1;
        if (s_cpRespawnOld < 0) { char ab[512] = {}; if (FILE* af = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t an = fread(ab, 1, sizeof(ab) - 1, af); ab[an] = 0; fclose(af); } s_cpRespawnOld = strstr(ab, "cprespawnold") ? 1 : 0; }
        const bool killedAtLoad = IsKilledObjectName(inst.GetName().Buffer());
        if (killedAtLoad) logf("  M525 KillObject: command post \"%s\" removed%s\n", inst.GetName().Buffer(), s_cpRespawnOld ? "" : " (kept for RespawnObject)");
        if (killedAtLoad && s_cpRespawnOld) continue;

        CommandPostInfo cp;
        cp.position = inst.GetPosition();
        cp.rotation = inst.GetRotation();
        cp.name = inst.GetName().Buffer();
        for (char& c : cp.name) c = (char)tolower((unsigned char)c);
        cp.className = postCls;
        if (postCls != "com_bldg_controlzone")
        {
            GetFloatPropertyInherited(lvl, postCls.c_str(), "CaptureTime", cp.captureTime);
            GetFloatPropertyInherited(lvl, postCls.c_str(), "NeutralizeTime", cp.neutralizeTime);
            std::string mt, ho;
            cp.mapIcon = GetPropertyValueInherited(lvl, postCls.c_str(), "MapTexture", mt) && !mt.empty();
            cp.holo = GetPropertyValueInherited(lvl, postCls.c_str(), "HoloOdf", ho) && !ho.empty();
            logf("  command post \"%s\": class %s capture %.1f neutralize %.1f map icon %d hologram %d\n", cp.name.c_str(),
                 postCls.c_str(), cp.captureTime, cp.neutralizeTime, cp.mapIcon ? 1 : 0, cp.holo ? 1 : 0);
        }

        String teamStr;
        if (inst.GetProperty(String("Team"), teamStr) && teamStr.Length() > 0)
        {
            cp.team = atoi(teamStr.Buffer());
        }
        else
        {
            logf("  command post \"%s\": no real \"Team\" property found - treating as unowned\n", cp.name.c_str());
        }
        {
            const auto st = g_scriptObjectTeam.find(cp.name);
            if (st != g_scriptObjectTeam.end()) { logf("  M530 command post \"%s\": team %d (SetObjectTeam; map %d)\n", cp.name.c_str(), st->second, cp.team); cp.team = st->second; }
        }

        for (const char* fac : { "Republic", "CIS", "Empire", "Alliance", "Locals" })
        {
            String v;
            if (inst.GetProperty(String((std::string("Value_ATK_") + fac).c_str()), v) && v.Length() > 0) cp.valueAtk[fac] = (float)atof(v.Buffer());
            if (inst.GetProperty(String((std::string("Value_DEF_") + fac).c_str()), v) && v.Length() > 0) cp.valueDef[fac] = (float)atof(v.Buffer());
            float cv;
            if (ConsoleWorldProp(cp.name, (std::string("Value_ATK_") + fac).c_str(), cv)) cp.valueAtk[fac] = cv;
            if (ConsoleWorldProp(cp.name, (std::string("Value_DEF_") + fac).c_str(), cv)) cp.valueDef[fac] = cv;
        }
        for (int bi = 0; bi < 6; ++bi)
        {
            static const char* banProps[6] = { "SoldierBan", "HoverBan", "SmallBan", "MediumBan", "HugeBan", "FlyerBan" };
            String bv;
            if (inst.GetProperty(String(banProps[bi]), bv) && bv.Length() > 0 && atoi(bv.Buffer()) > 0)
                cp.strategicBan |= 1 << bi;
        }
        String spawnPathName;
        if (inst.GetProperty(String("SpawnPath"), spawnPathName) && spawnPathName.Length() > 0)
            cp.spawnPath = spawnPathName.Buffer();
        String allyPathName;
        if (inst.GetProperty(String("AllyPath"), allyPathName) && allyPathName.Length() > 0)
            cp.allyPath = allyPathName.Buffer();
        { String ac; if (inst.GetProperty(String("AllyCount"), ac) && ac.Length() > 0) cp.allyCount = atoi(ac.Buffer()); }
        { float cv; if (ConsoleWorldProp(cp.name, "AllyCount", cv)) { if ((int)cv != cp.allyCount) logf("CONSOLE DATA: %s AllyCount %d (PS2 map) instead of %d\n", cp.name.c_str(), (int)cv, cp.allyCount); cp.allyCount = (int)cv; } }
        {
            String hi;
            if (inst.GetProperty(String("HUDIndex"), hi) && hi.Length() > 0) cp.hudIndex = atoi(hi.Buffer());
        }
        logf("  command post \"%s\": real SpawnPath=\"%s\" AllyPath=\"%s\"\n",
            cp.name.c_str(), cp.spawnPath.c_str(), cp.allyPath.c_str());

        String captureRegionName;
        if (regions != nullptr && inst.GetProperty(String("CaptureRegion"), captureRegionName) && captureRegionName.Length() > 0)
        {
            for (size_t r = 0; r < regions->Size(); ++r)
            {
                const Region& region = (*regions)[r];
                if (strcasecmp(region.GetName().Buffer(), captureRegionName.Buffer()) != 0) continue;
                cp.hasCaptureRegion = true;
                cp.captureRegionPos = region.GetPosition();
                cp.captureRegionRot = region.GetRotation();
                cp.captureRegionSize = region.GetSize();
                cp.captureRegionType = region.GetType().Buffer();
                break;
            }
            if (!cp.hasCaptureRegion)
            {
                logf("  command post \"%s\": CaptureRegion \"%s\" named but not found in real region list\n",
                    cp.name.c_str(), captureRegionName.Buffer());
            }
        }
        else
        {
            logf("  command post \"%s\": no real \"CaptureRegion\" property found - no real capture-presence check possible\n", cp.name.c_str());
        }
        if (!cp.hasCaptureRegion)
        {
            String rv; const float rad = (inst.GetProperty(String("Radius"), rv) && rv.Length() > 0) ? (float)atof(rv.Buffer()) : -1.0f;
            logf("  command post \"%s\": NON-CAPTURABLE (no CaptureRegion, Radius %.1f; T1d CommandPost::SetProperty)\n",
                 cp.name.c_str(), rad);
        }

        if (killedAtLoad) { std::string l = cp.name; for (char& c : l) c = (char)tolower((unsigned char)c); g_scriptKilledPosts[l] = cp; continue; }
        outCommandPosts.push_back(cp);
    }
    if (!g_mapBoundsValid && !outCommandPosts.empty())
    {
        float x0 = 1e9f, x1 = -1e9f, z0 = 1e9f, z1 = -1e9f;
        for (const CommandPostInfo& c : outCommandPosts) { x0 = fminf(x0, c.position.m_X); x1 = fmaxf(x1, c.position.m_X); z0 = fminf(z0, c.position.m_Z); z1 = fmaxf(z1, c.position.m_Z); }
        const float h = fmaxf((x1 - x0) * 0.5f, (z1 - z0) * 0.5f) + 100.0f;
        g_mapMinX = (x0 + x1) * 0.5f - h; g_mapMinZ = (z0 + z1) * 0.5f - h; g_mapSizeX = g_mapSizeZ = 2.0f * h; g_mapBoundsValid = true;
        logf("M530 map bounds from the posts: min (%.1f,%.1f) size %.1f\n", g_mapMinX, g_mapMinZ, g_mapSizeX);
    }
}

static std::string AnimCharacterTypeForClass(const std::string& unitClass);

static void GatherPowerupStations(Level* lvl)
{
    g_stations.clear();
    std::vector<const Instance*> insts;
    {
        const List<World>& ws = lvl->GetWorlds();
        for (size_t w = 0; w < ws.Size(); ++w)
            for (size_t k = 0; k < ws[w].GetInstances().Size(); ++k)
            {
                insts.push_back(&ws[w].GetInstances()[k]);
            }
    }
    for (size_t i = 0; i < insts.size(); ++i)
    {
        const Instance& inst = *insts[i];
        PowerupStationState s;
        s.cls = inst.GetEntityClassName().Buffer();
        s.name = inst.GetName().Buffer();
        std::string label = s.cls;
        {
            Level* al = lvl;
            for (int hop = 0; hop < 8; ++hop)
            {
                const EntityClass* e = GetEntityClassAnyLevel(al, label.c_str(), al);
                if (e == nullptr) break;
                const std::string b = e->GetBaseName().Buffer();
                if (b.empty()) break;
                label = b;
            }
        }
        if (strcasecmp(label.c_str(), "powerupstation") != 0) continue;
        s.position = inst.GetPosition();
        s.rotation = inst.GetRotation();
        GetFloatPropertyInherited(lvl, s.cls.c_str(), "Radius", s.radius);
        {
            String v;
            if (inst.GetProperty(String("Radius"), v) && v.Length() > 0) s.radius = (float)atof(v.Buffer());
        }
        GetFloatPropertyInherited(lvl, s.cls.c_str(), "MaxHealth", s.maxHealth);
        GetFloatPropertyInherited(lvl, s.cls.c_str(), "PowerupDelay", s.powerupDelay);
        GetFloatPropertyInherited(lvl, s.cls.c_str(), "SoldierHealth", s.soldierHealth);
        GetFloatPropertyInherited(lvl, s.cls.c_str(), "SoldierAmmo", s.soldierAmmo);
        s.hitPoints = s.maxHealth;
        GetPropertyValueInherited(lvl, s.cls.c_str(), "GeometryName", s.liveGeometry);
        GetPropertyValueInherited(lvl, s.cls.c_str(), "DestroyedGeometryName", s.deadGeometry);
        GetPropertyValueInherited(lvl, s.cls.c_str(), "UnbuiltGeometryName", s.unbuiltGeometry);
        GetFloatPropertyInherited(lvl, s.cls.c_str(), "IdleRotateSpeed", s.idleRotateSpeed);
        GetFloatPropertyInherited(lvl, s.cls.c_str(), "IdleWaitTime", s.idleWaitTime);
        GetFloatPropertyInherited(lvl, s.cls.c_str(), "IdleWobbleFactor", s.idleWobbleFactor);
        GetPropertyValueInherited(lvl, s.cls.c_str(), "IdleWobbleNode", s.wobbleNode);
        GetPropertyValueInherited(lvl, s.cls.c_str(), "IdleWobbleLeftFoot", s.wobbleFootL);
        GetPropertyValueInherited(lvl, s.cls.c_str(), "IdleWobbleRightFoot", s.wobbleFootR);
        GetPropertyValueInherited(lvl, s.cls.c_str(), "ActiveSpinNode", s.spinNode);
        if (GetPropertyValueInherited(lvl, s.cls.c_str(), "AmbientSound", s.ambientSound))
            s.ambientSound = s.ambientSound.substr(0, s.ambientSound.find(' '));
        {
            const EntityClass* e = GetEntityClassAnyLevel(lvl, s.cls.c_str(), lvl);
            List<String> vals;
            if (e != nullptr && e->GetProperty(String("ActiveRotateNode"), vals))
                for (size_t vi = 0; vi < vals.Size(); ++vi) s.activeNodes.push_back(vals[vi].Buffer());
        }
        logf("  M470 station \"%s\" motion: IdleRotateSpeed %.2f IdleWaitTime %.2f wobble \"%s\" x%.2f feet \"%s\"/\"%s\" spin \"%s\" active %u node(s) ambient \"%s\"\n",
             s.name.c_str(), s.idleRotateSpeed, s.idleWaitTime, s.wobbleNode.c_str(), s.idleWobbleFactor, s.wobbleFootL.c_str(), s.wobbleFootR.c_str(),
             s.spinNode.c_str(), (unsigned)s.activeNodes.size(), s.ambientSound.c_str());
        std::string expName;
        if (GetPropertyValueInherited(lvl, s.cls.c_str(), "ExplosionName", expName)) LoadRealExplosion(lvl, expName, s.explosion);
        logf("  M469 station \"%s\" %s at (%.1f,%.1f,%.1f): MaxHealth %.0f Radius %.1f PowerupDelay %.2f SoldierHealth %.1f SoldierAmmo %.1f explosion %s\n",
             s.name.c_str(), s.cls.c_str(), s.position.m_X, s.position.m_Y, s.position.m_Z, s.maxHealth, s.radius, s.powerupDelay,
             s.soldierHealth, s.soldierAmmo, s.explosion.valid ? s.explosion.name.c_str() : "(none)");
        g_stations.push_back(s);
    }
    checkpointf("M469: %u health/ammo droid(s) from every loaded world (M479)", (unsigned)g_stations.size());
}

static unsigned BindRigidSegmentsToBones(ModelData& clone)
{
                        clone.bindBones = clone.rigidBones;
                        const std::vector<BoneWorldTransform> bw = ComputeBoneWorldTransforms(clone.bindBones);
                        unsigned rigid = 0;
                        for (SegmentData& sd : clone.segments)
                        {
                            int bi = -1;
                            for (size_t b = 0; b < clone.bindBones.Size() && b < 255; ++b)
                                if (strcasecmp(clone.bindBones[b].m_BoneName.Buffer(), sd.rigidBone.c_str()) == 0) { bi = (int)b; break; }
                            if (bi < 0 || (size_t)bi >= bw.size() || sd.verts == nullptr || sd.vCount == 0) continue;
                            const Vector4& q = bw[(size_t)bi].rotation; const Vector4 qi(-q.m_X, -q.m_Y, -q.m_Z, q.m_W);
                            const Vector3& t = bw[(size_t)bi].position;
                            Vector3* lv = new Vector3[sd.vCount]; uint8_t* bix = new uint8_t[sd.vCount]; Vector3* own = new Vector3[sd.vCount];
                            for (uint32_t k = 0; k < sd.vCount; ++k)
                            {
                                lv[k] = QuatRotateVector(qi, Vector3(sd.verts[k].m_X - t.m_X, sd.verts[k].m_Y - t.m_Y, sd.verts[k].m_Z - t.m_Z));
                                bix[k] = (uint8_t)bi; own[k] = sd.verts[k];
                            }
                            sd.localVerts = lv; sd.vertexBoneIndices = bix; sd.verts = own;
                            if (sd.normals != nullptr)
                            {
                                Vector3* ln = new Vector3[sd.vCount]; Vector3* on = new Vector3[sd.vCount];
                                for (uint32_t k = 0; k < sd.vCount; ++k) { ln[k] = QuatRotateVector(qi, sd.normals[k]); on[k] = sd.normals[k]; }
                                sd.localNormals = ln; sd.normals = on;
                            }
                            ++rigid;
                        }
    return rigid;
}

static void ResolveSpaceCriticalSystemDeath(Level* lvl, std::vector<ModelData>& uniqueModels)
{
    if (lvl == nullptr || g_criticalSystems.empty()) return;
    std::vector<const char*> names;
    std::vector<std::string> strs;
    for (CriticalSystemState& s : g_criticalSystems)
    {
        GetFloatPropertyInherited(lvl, s.className.c_str(), "RadiusDamageSizeScale", s.radiusDamageSizeScale);
        if (!(s.radiusDamageSizeScale > 0.0f)) s.radiusDamageSizeScale = 1.0f;
        std::string dg;
        if (!GetPropertyValueInherited(lvl, s.className.c_str(), "DestroyedGeometryName", dg) || dg.empty()) continue;
        if (dg.size() > 4 && strcasecmp(dg.c_str() + dg.size() - 4, ".msh") == 0) dg.resize(dg.size() - 4);
        s.deadGeometry = dg;
        if (std::find(strs.begin(), strs.end(), dg) == strs.end()) strs.push_back(dg);
    }
    if (strs.empty()) { logf("SPACEDMG: no critical system class authors a DestroyedGeometryName\n"); return; }
    for (const std::string& n : strs) names.push_back(n.c_str());
    std::map<std::string, size_t> idx;
    LoadExternalModelsMixed(g_map.worldLvl, names, std::vector<const char*>(), uniqueModels, idx,  false);
    unsigned withDead = 0, removed = 0;
    for (CriticalSystemState& s : g_criticalSystems)
    {
        if (s.deadGeometry.empty()) { ++removed; continue; }
        auto it = idx.find(s.deadGeometry);
        if (it != idx.end() && it->second != MODEL_LOAD_FAILED) { s.deadModel = it->second; ++withDead; }
        else { ++removed; logf("SPACEDMG: \"%s\" damaged hull \"%s\" not loaded - it will be removed like a class without one\n",
                               s.name.c_str(), s.deadGeometry.c_str()); }
    }
    logf("SPACEDMG: %u critical system(s) swap to their DestroyedGeometryName (%u damaged hull model(s) loaded), %u removed\n",
         withDead, (unsigned)idx.size(), removed);
}

static void ResolveSpaceDestructibleProps(const std::string& lvlPath, std::vector<ModelData>& uniqueModels, const std::vector<PlacedInstance>& placed)
{
    g_placedDestructibleDeadModel.clear();
    if (!g_spaceAssaultOn) return;
    std::vector<std::string> strs;
    for (size_t i = 0; i < placed.size(); ++i)
    {
        const PlacedInstance& pi = placed[i];
        if (pi.isVehicle || pi.isSoldier || pi.cpIndex >= 0 || pi.stationIndex >= 0) continue;
        if (pi.worldClass.empty()) continue;
        if (CriticalSystemByName(pi.instName) >= 0) continue;
        auto mh = g_classMaxHealth.find(pi.worldClass);
        if (mh == g_classMaxHealth.end() || mh->second <= 0.0f) continue;
        auto dg = g_classDeadGeometry.find(pi.worldClass);
        if (dg == g_classDeadGeometry.end() || dg->second.empty()) continue;
        if (std::find(strs.begin(), strs.end(), dg->second) == strs.end()) strs.push_back(dg->second);
    }
    if (strs.empty()) { logf("SYSDAMAGE: no placed building class authors a DestroyedGeometryName\n"); return; }
    std::vector<const char*> names; for (const std::string& n : strs) names.push_back(n.c_str());
    std::map<std::string, size_t> idx;
    LoadExternalModelsMixed(lvlPath, names, std::vector<const char*>(), uniqueModels, idx,  false);
    unsigned loaded = 0;
    for (const std::string& n : strs)
    {
        auto it = idx.find(n);
        if (it == idx.end() || it->second == MODEL_LOAD_FAILED) continue;
        g_placedDestructibleDeadModel[n] = it->second; ++loaded;
    }
    for (const auto& cd : g_classDeadGeometry)
    {
        auto it = idx.find(cd.second);
        if (it != idx.end() && it->second != MODEL_LOAD_FAILED) g_placedDestructibleDeadModel[cd.first] = it->second;
    }
    logf("SYSDAMAGE: %u placed-building damaged model(s) loaded (of %u authored)\n", loaded, (unsigned)strs.size());
}
static void CollectSpaceDestructibleProps(Level* lvl)
{
    g_classDeadGeometry.clear();
    g_classDestructibleNoDead.clear();
    if (lvl == nullptr) return;
    for (const auto& kv : g_classMaxHealth)
    {
        if (kv.second <= 0.0f) continue;
        std::string dg;
        if (!GetPropertyValueInherited(lvl, kv.first.c_str(), "DestroyedGeometryName", dg) || dg.empty())
        {
            if (ClassLabelOf(lvl, kv.first.c_str()) == "destructablebuilding") g_classDestructibleNoDead.insert(kv.first);
            continue;
        }
        if (dg.size() > 4 && strcasecmp(dg.c_str() + dg.size() - 4, ".msh") == 0) dg.resize(dg.size() - 4);
        g_classDeadGeometry[kv.first] = dg;
    }
    logf("SYSDAMAGE: %u class(es) with authored health + DestroyedGeometryName, %u destructablebuilding(s) with none (removed on death)\n",
         (unsigned)g_classDeadGeometry.size(), (unsigned)g_classDestructibleNoDead.size());
}

static void SpawnRealVehiclesAndUnits(const std::vector<VehicleReq>& vehicleReqs,
    const std::vector<CommandPostInfo>& commandPosts,
    const std::vector<VehicleReq>& turretReqs,
    std::vector<ModelData>& uniqueModels, std::vector<PlacedInstance>& placed,
    size_t& outSoldierModelIndex, const TerrainData& terrainData)
{
    logLoadTiming("M532 SpawnRealVehiclesAndUnits start");
    std::set<std::string> repDirect, cisDirect;
    std::map<std::string, std::set<std::string>> localDirect;
    auto scriptLoads = [](const char* sideKey, const std::string& cls) {
        for (const DataFileRequest& req : g_dataFileManifest)
            if (NormalizeLvlKey(req.lvlFile.c_str()) == sideKey)
                for (const std::string& sub : req.subResources) if (strcasecmp(sub.c_str(), cls.c_str()) == 0) return true;
        return false;
    };
    auto sideKeyListing = [&](const std::string& cls) -> std::string {
        for (const DataFileRequest& req : g_dataFileManifest)
        {
            const std::string key = NormalizeLvlKey(req.lvlFile.c_str());
            if (key.compare(0, 5, "side/") != 0) continue;
            for (const std::string& sub : req.subResources) if (strcasecmp(sub.c_str(), cls.c_str()) == 0) return key;
        }
        return std::string();
    };
    auto addVehicleClass = [&](const std::string& cls) {
        const std::string listed = sideKeyListing(cls);
        if (!listed.empty())
        {
            if (listed == "side/rep.lvl") repDirect.insert(cls);
            else if (listed == "side/cis.lvl") cisDirect.insert(cls);
            else localDirect[std::string(GAME_DATA_ROOT) + listed].insert(cls);
            return;
        }
        if (cls.rfind("rep_", 0) == 0 && scriptLoads("side/rep.lvl", cls)) repDirect.insert(cls);
        else if (cls.rfind("cis_", 0) == 0 && scriptLoads("side/cis.lvl", cls)) cisDirect.insert(cls);
        else if (cls.find('_') != std::string::npos && scriptLoads(("side/" + cls.substr(0, cls.find('_')) + ".lvl").c_str(), cls))
            localDirect[std::string(GAME_DATA_ROOT) + "side/" + cls.substr(0, cls.find('_')) + ".lvl"].insert(cls);
        else logf("  M485 vehicle class \"%s\": not in the mission's ReadDataFile list - not loaded\n", cls.c_str());
    };
    for (const VehicleReq& req : vehicleReqs)
    {
        addVehicleClass(req.vehicleClass);
        for (const auto& kv : req.classByKey) addVehicleClass(kv.second);
    }

    for (const SkyObjectDef& so : g_skyObjectDefs)
        for (const DataFileRequest& req : g_dataFileManifest)
        {
            const std::string key = NormalizeLvlKey(req.lvlFile.c_str());
            bool listed = false;
            for (const std::string& sub : req.subResources) if (strcasecmp(sub.c_str(), so.geometry.c_str()) == 0) listed = true;
            if (!listed) continue;
            if (key == "side/rep.lvl") repDirect.insert(so.geometry);
            else if (key == "side/cis.lvl") cisDirect.insert(so.geometry);
            else if (key.compare(0, 5, "side/") == 0) localDirect[std::string(GAME_DATA_ROOT) + key].insert(so.geometry);
        }

    static const size_t MAX_UNITS_PER_TEAM = 25;

    struct UnitReq { int teamIdx; std::string teamName; std::string unitClass; bool noClass = false; };
    std::vector<UnitReq> unitReqs;
    std::set<std::string> repClass, cisClass, geoClass;
    std::map<std::string, std::set<std::string>> localClass;
    auto localSideFor = [](const std::string& cls) -> std::string {
        for (const DataFileRequest& req : g_dataFileManifest)
        {
            const std::string key = NormalizeLvlKey(req.lvlFile.c_str());
            if (key.rfind("side/", 0) != 0 || key == "side/rep.lvl" || key == "side/cis.lvl") continue;
            for (const std::string& s : req.subResources)
                if (s == cls) return std::string(GAME_DATA_ROOT) + key;
        }
        const size_t us = cls.find('_');
        if (us == std::string::npos) return std::string();
        const std::string key = "side/" + cls.substr(0, us) + ".lvl";
        for (const DataFileRequest& req : g_dataFileManifest)
            if (NormalizeLvlKey(req.lvlFile.c_str()) == key) return std::string(GAME_DATA_ROOT) + key;
        return std::string();
    };
    for (size_t t = 0; t < g_teams.size(); ++t)
    {
        const TeamInfo& team = g_teams[t];
        if (team.unitClasses.empty()) continue;

        for (const std::string& cls : team.unitClasses)
        {
            if (cls.rfind("rep_", 0) == 0) repClass.insert(cls);
            else if (cls.rfind("cis_", 0) == 0) cisClass.insert(cls);
            else if (!localSideFor(cls).empty()) localClass[localSideFor(cls)].insert(cls);
            else logf("  team %d (\"%s\") unit class \"%s\" has an unrecognized side prefix - skipping\n",
                (int)t, team.name.c_str(), cls.c_str());
        }

        size_t target = (size_t)(team.unitCount > 0 ? team.unitCount : 0);
        if (target > MAX_UNITS_PER_TEAM) target = MAX_UNITS_PER_TEAM;
        {
            char ab[512] = {};
            if (FILE* af = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t an = fread(ab, 1, sizeof(ab) - 1, af); ab[an] = 0; fclose(af); }
            g_classPickOld = strstr(ab, "classpickold") != nullptr;
        }
        std::vector<int> pickCounts(team.unitClasses.size(), 0);
        for (size_t u = 0; u < target; ++u)
        {
            if (g_classPickOld)
            {
                const std::string& cls = team.unitClasses[u % team.unitClasses.size()];
                unitReqs.push_back({ (int)t, team.name, cls });
                continue;
            }
            const int ci = TeamPickRandomClassIndex(team, pickCounts, true);
            if (ci >= 0) { ++pickCounts[(size_t)ci]; unitReqs.push_back({ (int)t, team.name, team.unitClasses[(size_t)ci] }); }
            else
            {
                const int c2 = TeamPickRandomClassIndex(team, pickCounts, false);
                if (c2 >= 0) { ++pickCounts[(size_t)c2]; unitReqs.push_back({ (int)t, team.name, team.unitClasses[(size_t)c2], true }); }
                else unitReqs.push_back({ (int)t, team.name, team.unitClasses[0], true });
            }
        }
        if (!g_classPickOld)
        {
            std::string dist;
            for (size_t ci = 0; ci < team.unitClasses.size(); ++ci) dist += " " + team.unitClasses[ci] + "=" + std::to_string(pickCounts[ci]);
            checkpointf("CLASSPICK team %d load roster:%s", (int)t, dist.c_str());
        }
        logf("  team %d (\"%s\"): targeting %u real unit(s) (real SetUnitCount=%d, capped at %u), cycling %u real class(es)\n",
            (int)t, team.name.c_str(), (unsigned)target, team.unitCount, (unsigned)MAX_UNITS_PER_TEAM, (unsigned)team.unitClasses.size());
    }

    static const size_t MAX_REAL_UNIT_CLASSES_PER_SIDE = 8;
    auto capClassSet = [](std::set<std::string>& s, size_t maxCount)
    {
        while (s.size() > maxCount) s.erase(std::prev(s.end()));
    };
    capClassSet(repClass, MAX_REAL_UNIT_CLASSES_PER_SIDE);
    capClassSet(cisClass, MAX_REAL_UNIT_CLASSES_PER_SIDE);
    for (auto& kv : localClass) capClassSet(kv.second, MAX_REAL_UNIT_CLASSES_PER_SIDE);
    for (size_t t = 0; t < g_teams.size(); ++t)
    {
        const std::string& hc = g_teams[t].heroClass;
        if (hc.empty()) continue;
        if (hc.rfind("rep_", 0) == 0) repClass.insert(hc);
        else if (hc.rfind("cis_", 0) == 0) cisClass.insert(hc);
        else if (!localSideFor(hc).empty()) localClass[localSideFor(hc)].insert(hc);
        else { logf("  HEROES team %d hero class \"%s\": no side file names it - no hero\n", (int)t, hc.c_str()); continue; }
        logf("  HEROES team %d hero class \"%s\" loads with its side\n", (int)t, hc.c_str());
    }

    std::vector<const char*> repDirectV, cisDirectV, repClassV, cisClassV, geoClassV, empty;
    for (const std::string& s : repDirect) repDirectV.push_back(s.c_str());
    for (const std::string& s : cisDirect) cisDirectV.push_back(s.c_str());
    for (const std::string& s : repClass) repClassV.push_back(s.c_str());
    for (const std::string& s : cisClass) cisClassV.push_back(s.c_str());
    (void)geoClass; (void)geoClassV;

    if (cisClass.count("cis_inf_rifleman"))
        for (const HudNameMesh* e = kHudNameMesh; e->weapon != nullptr; ++e) cisDirectV.push_back(e->mesh);
    if (cisClass.count("cis_inf_droideka")) cisDirectV.push_back("hud_droideka_shield");

    std::map<std::string, size_t> nameToModelIndex;
    if (!repDirectV.empty() || !repClassV.empty())
        LoadExternalModelsMixed(REP_LVL_PATH, repDirectV, repClassV, uniqueModels, nameToModelIndex);
    logLoadTiming("rep.lvl done");
    if (!cisDirectV.empty() || !cisClassV.empty())
        LoadExternalModelsMixed(CIS_LVL_PATH, cisDirectV, cisClassV, uniqueModels, nameToModelIndex);
    logLoadTiming("cis.lvl done");
    checkpointf("M532 load profile (cumulative after cis): BuildModelData shadow %.2f, prims+mesh %.2f, grids %.2f, visible-floor %.2f, segments+rest %.2f", g_m532BmdUs[0] / 1e6, g_m532BmdUs[4] / 1e6, g_m532BmdUs[5] / 1e6, g_m532BmdUs[1] / 1e6, g_m532BmdUs[3] / 1e6);
    for (const HudNameMesh* e = kHudNameMesh; e->weapon != nullptr; ++e)
    {
        auto hm = nameToModelIndex.find(e->mesh);
        if (hm != nameToModelIndex.end() && hm->second != MODEL_LOAD_FAILED) g_hudIconMeshIndex[e->mesh] = hm->second;
    }
    {
        auto hm = nameToModelIndex.find("hud_droideka_shield");
        if (hm != nameToModelIndex.end() && hm->second != MODEL_LOAD_FAILED) g_hudIconMeshIndex["hud_droideka_shield"] = hm->second;
        logf("M465 hud_droideka_shield from cis.lvl: %s\n", (hm != nameToModelIndex.end() && hm->second != MODEL_LOAD_FAILED) ? "loaded" : "NOT loaded");
    }
    std::set<std::string> localFiles;
    for (const auto& kv : localClass) localFiles.insert(kv.first);
    for (const auto& kv : localDirect) localFiles.insert(kv.first);
    for (const std::string& path : localFiles)
    {
        std::vector<const char*> v, d;
        auto cit = localClass.find(path);
        if (cit != localClass.end()) for (const std::string& c : cit->second) v.push_back(c.c_str());
        auto dit = localDirect.find(path);
        if (dit != localDirect.end()) for (const std::string& c : dit->second) d.push_back(c.c_str());
        long bytes = 0;
        if (FILE* lf = fopen(path.c_str(), "rb")) { fseek(lf, 0, SEEK_END); bytes = ftell(lf); fclose(lf); }
        const bool small = bytes > 0 && bytes < 16L * 1024 * 1024;
        logf("M488 side file %s: %ld KB, %u class(es) + %u model(s), %s\n", path.c_str(), bytes / 1024, (unsigned)v.size(), (unsigned)d.size(),
             small ? "whole" : "restricted");
        if (cit != localClass.end()) g_localSideLvls.insert(path);
        std::vector<std::string> wingModels;
        if (small && cit != localClass.end())
        {
            Level* ll = nullptr;
            try { ll = TimedLevelFromFile(String(path.c_str())); } catch (...) { ll = nullptr; }
            if (ll != nullptr)
            {
                for (const std::string& c : cit->second)
                {
                    {
                        std::string jfx;
                        if (GetPropertyValueInherited(ll, c.c_str(), "JetEffect", jfx) && !jfx.empty())
                        {
                            JetWingEffect we;
                            if (FxGeomWingFrames(ll, jfx, we))
                            {
                                for (const JetWingFrame& f : we.frames)
                                    if (std::find(wingModels.begin(), wingModels.end(), f.model) == wingModels.end())
                                        wingModels.push_back(f.model);
                                g_classJetWings[c] = we;
                            }
                        }
                    }
                    std::string low;
                    if (!GetPropertyValueInherited(ll, c.c_str(), "GeometryLowRes", low) || low.empty()) continue;
                    g_localLowPending.push_back(LocalLowBody{ path, c, low });
                }
                ReleaseLevel(ll);
                for (const std::string& w : wingModels) d.push_back(w.c_str());
            }
        }        LoadExternalModelsMixed(path, d, v, uniqueModels, nameToModelIndex,  !small);
        for (auto& kw : g_classJetWings)
        {
            JetWingEffect& we = kw.second;
            for (JetWingFrame& f : we.frames)
            {
                auto it = nameToModelIndex.find(f.model);
                if (it != nameToModelIndex.end() && it->second != MODEL_LOAD_FAILED && it->second < uniqueModels.size())
                    f.modelIndex = it->second;
            }
            std::string rows;
            for (const JetWingFrame& f : we.frames)
            {
                char b[160];
                snprintf(b, sizeof b, " %s@%.3f+%.3f(model %u)", f.model.c_str(), f.start, f.life, (unsigned)f.modelIndex);
                rows += b;
            }
            logf("JETWINGS class \"%s\": %u frame(s), burst %.3f s, maxLod %.0f m:%s\n", kw.first.c_str(),
                 (unsigned)we.frames.size(), we.burst, we.maxLod, rows.c_str());
        }
    }
    logLoadTiming("local side files done");
    for (SkyObjectDef& so : g_skyObjectDefs)
    {
        auto it = nameToModelIndex.find(so.geometry);
        if (it != nameToModelIndex.end() && it->second != MODEL_LOAD_FAILED) so.modelIndex = it->second;
        logf("M468 sky object \"%s\" x%d: %s\n", so.geometry.c_str(), so.count, so.modelIndex != (size_t)-1 ? "model loaded" : "NO MODEL (not drawn)");
    }
    for (const auto& kv : g_unitClassRootScale)
    {
        auto it = nameToModelIndex.find(kv.first);
        if (it != nameToModelIndex.end() && it->second != MODEL_LOAD_FAILED && it->second < uniqueModels.size()) uniqueModels[it->second].rootScale = kv.second;
    }

    {
        auto it = nameToModelIndex.find(Team1PrimaryClass());
        outSoldierModelIndex = (it != nameToModelIndex.end()) ? it->second : MODEL_LOAD_FAILED;
        logf("SpawnRealVehiclesAndUnits: real player-soldier model index = %u (%s)\n",
            (unsigned)outSoldierModelIndex, outSoldierModelIndex != MODEL_LOAD_FAILED ? "resolved" : "NOT FOUND - soldier will be invisible");
    }

    uint32_t vehiclesPlaced = 0;
    g_vehicles.clear(); g_vehicleSpawns.clear();
    for (const VehicleReq& req : vehicleReqs)
    {
        VehicleSpawnState vs;
        vs.name = req.name; vs.position = req.position; vs.rotation = req.rotation;
        vs.controlZone = req.controlZone; vs.fixedTeam = req.fixedTeam;
        vs.spawnTime = req.spawnTime; vs.expireTimeEnemy = req.expireTimeEnemy;
        vs.expireTimeField = req.expireTimeField; vs.decayTime = req.decayTime;
        vs.spawnCount = req.spawnCount;
        int ownerAtLoad = req.fixedTeam;
        for (const CommandPostInfo& cpi : commandPosts)
            if (!req.controlZone.empty() && strcasecmp(cpi.name.c_str(), req.controlZone.c_str()) == 0) ownerAtLoad = cpi.team;
        for (int team = 1; team <= 2; ++team)
        {
            if ((size_t)team >= g_teams.size()) continue;
            const std::string key = g_teams[(size_t)team].name + (team == 1 ? "atk" : "def");
            auto ck = req.classByKey.find(key);
            if (ck == req.classByKey.end()) continue;
            auto it = nameToModelIndex.find(ck->second);
            if (it == nameToModelIndex.end() || it->second == MODEL_LOAD_FAILED)
            {
                logf("  vehicle spawn \"%s\" (%s): model unavailable - skipping\n", req.name.c_str(), ck->second.c_str());
                continue;
            }
            const int slots = g_spawnCountOld ? 1 : vs.spawnCount;
            for (int k = 0; k < slots; ++k)
            {
            PlacedInstance pi;
            pi.modelIndex = it->second;
            pi.position = req.position;
            pi.rotation = req.rotation;
            pi.isVehicle = true;
            pi.team = team;
            {
                static int s_vnOld = -1;
                if (s_vnOld < 0) { char ab[512] = {}; if (FILE* af = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t an = fread(ab, 1, sizeof(ab) - 1, af); ab[an] = 0; fclose(af); } s_vnOld = strstr(ab, "vehnameold") ? 1 : 0; }
                if (!s_vnOld && !req.name.empty()) pi.instName = (k == 0) ? req.name : req.name + std::to_string(k);
            }
            const bool outNow = (team == ownerAtLoad) && k == 0;
            if (!outNow) pi.position.m_Y = VEHICLE_PARK_Y;
            else
            {
                const float landedH = FlyerLandedHeight(ck->second, pi.modelIndex, uniqueModels);
                pi.position.m_Y += landedH;
                if (landedH > 0.0f)
                    logf("SPACEVEH vehicle \"%s\": landed height +%.2f m above the pad (model bbox min %.2f, class LandedHeight %.2f)\n",
                         ck->second.c_str(), landedH, uniqueModels[pi.modelIndex].boundMinY,
                         g_vehicleClassDefs.count(ck->second) ? g_vehicleClassDefs[ck->second].landedHeight : -1.0f);
            }
            VehicleState v;
            v.spawn = (int)g_vehicleSpawns.size(); v.team = team; v.homeTeam = team; v.cls = ck->second;
            v.placedIndex = placed.size();
            v.landedH = FlyerLandedHeight(v.cls, pi.modelIndex, uniqueModels);
            auto dit = g_vehicleClassDefs.find(v.cls);
            v.hitPoints = (dit != g_vehicleClassDefs.end()) ? dit->second.maxHealth : 1000.0f;
            if (k == 0 && dit != g_vehicleClassDefs.end() && dit->second.barrierX > 0.0f)
            {
                static int s_padBoxOld = -1;
                if (s_padBoxOld < 0) { s_padBoxOld = 0; char pb[256] = {}; if (FILE* pf = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t pn = fread(pb, 1, sizeof(pb) - 1, pf); pb[pn] = 0; fclose(pf); if (strstr(pb, "padboxold")) s_padBoxOld = 1; } }
                const float boxK = (s_padBoxOld == 1) ? 1.0f : 0.5f;
                vs.regionHalfX = dit->second.barrierX * boxK; vs.regionHalfZ = dit->second.barrierZ * boxK;
                if (!g_vehSpawnOld && uniqueModels[pi.modelIndex].boundHalfX > 0.0f && uniqueModels[pi.modelIndex].boundHalfZ > 0.0f)
                { vs.regionHalfX = uniqueModels[pi.modelIndex].boundHalfX; vs.regionHalfZ = uniqueModels[pi.modelIndex].boundHalfZ;
                  vs.regionCenterY = uniqueModels[pi.modelIndex].boundCenter.m_Y; vs.regionHalfY = uniqueModels[pi.modelIndex].boundHalfY; }
                vs.boxHalfX[team] = vs.regionHalfX; vs.boxHalfZ[team] = vs.regionHalfZ;
                vs.boxHalfY[team] = vs.regionHalfY; vs.boxCenterY[team] = vs.regionCenterY; }
            v.alive = outNow;
            if (k == 0) vs.vehicleForTeam[team] = (int)g_vehicles.size();
            if (outNow) vs.active = (int)g_vehicles.size();
            v.yaw = 2.0f * atan2f(req.rotation.m_Y, req.rotation.m_W) + 3.14159265f;
            v.awake = outNow;
            if (dit != g_vehicleClassDefs.end()) v.boostEnergy = dit->second.energyBar;
            if (dit != g_vehicleClassDefs.end())
                for (size_t g = 0; g < dit->second.gunSeats.size() && g < (size_t)MAX_GUN_SEATS; ++g) v.gunYaw[g] = dit->second.gunSeats[g].RestYawRad();
            g_vehicles.push_back(v);
            placed.push_back(pi);
            vehiclesPlaced++;
            if (v.cls.find("snowspeeder") != std::string::npos)
            {
                const ModelData& smd = uniqueModels[it->second];
                logf("FLYERCAM model \"%s\": boundCenter (%.2f %.2f %.2f) radius %.2f halfX %.2f halfY %.2f halfZ %.2f minY %.2f\n",
                     v.cls.c_str(), smd.boundCenter.m_X, smd.boundCenter.m_Y, smd.boundCenter.m_Z, smd.boundRadius,
                     smd.boundHalfX, smd.boundHalfY, smd.boundHalfZ, smd.boundMinY);
            }
            logf("  vehicle spawn \"%s\": team %d \"%s\" at pos=(%.1f,%.1f,%.1f)%s\n", req.name.c_str(), team, v.cls.c_str(),
                req.position.m_X, req.position.m_Y, req.position.m_Z, outNow ? " - out at match start" : " - parked until its team owns the CP");
            {
                const ModelData& vmd = uniqueModels[it->second];
                uint32_t vtris = 0;
                for (const SegmentData& sg : vmd.segments)
                    vtris += (sg.glMode == GL_TRIANGLE_STRIP) ? (sg.iCount > 2 ? sg.iCount - 2 : 0) : sg.iCount / 3;
                logf("SPACEVEH vehicle \"%s\": classDef %s label %s | hp %.0f (MaxHealth %.0f) seats %u | model \"%s\" %u tris, boundRadius %.2f minY %.2f LOWD %d lodSwitch %.1f m | landed +%.2f, pad y %.2f -> hull y %.2f\n",
                     req.name.c_str(), dit != g_vehicleClassDefs.end() ? "OK" : "MISSING", dit != g_vehicleClassDefs.end() ? dit->second.label.c_str() : "-",
                     v.hitPoints, dit != g_vehicleClassDefs.end() ? dit->second.maxHealth : -1.0f,
                     dit != g_vehicleClassDefs.end() ? (unsigned)(dit->second.gunSeats.size() + 1) : 0u,
                     vmd.debugName.c_str(), vtris, vmd.boundRadius, vmd.boundMinY,
                     vmd.lowdModelIndex == (size_t)-1 ? -1 : (int)vmd.lowdModelIndex, vmd.lodSwitchDist,
                     v.landedH, req.position.m_Y, pi.position.m_Y);
            }
            }
        }
        g_vehicleSpawns.push_back(vs);
    }
    for (VehicleState& v : g_vehicles)
    {
        auto dit = g_vehicleClassDefs.find(v.cls);
        if (dit == g_vehicleClassDefs.end() || v.placedIndex >= placed.size()) continue;
        if (dit->second.poses.empty() && !dit->second.HasGunner() && dit->second.wheels.empty() && !dit->second.hasWalk && !dit->second.hasFlyTakeoff) continue;
        const size_t base = placed[v.placedIndex].modelIndex;
        if (base >= uniqueModels.size() || uniqueModels[base].bindBones.Size() == 0) continue;
        ModelData clone = uniqueModels[base];
        clone.textureShareBase = base;
        clone.isAnimated = true;
        clone.animBank = nullptr;
        clone.gpuSkinChecked = false;
        clone.gpuSkin = false;
        v.poseModel = uniqueModels.size();
        v.poseBones = clone.bindBones;
        {
            const std::vector<BoneWorldTransform> bw = ComputeBoneWorldTransforms(clone.bindBones);
            float fmin = 1e9f;
            for (size_t b = 0; b < clone.bindBones.Size() && b < bw.size(); ++b)
            {
                std::string bn = clone.bindBones[b].m_BoneName.Buffer();
                for (char& ch : bn) ch = (char)tolower((unsigned char)ch);
                if (bn.find("foot") != std::string::npos || bn.find("toe") != std::string::npos) fmin = fminf(fmin, bw[b].position.m_Y);
            }
            if (fmin < 1e8f) v.walkSole = fmin - clone.boundMinY;
            if (dit->second.hasWalk && dit->second.walk[VehicleClassDef::WALK_IDLE].frames > 0)
            {
                const VehicleClassDef::WalkClip& idle = dit->second.walk[VehicleClassDef::WALK_IDLE];
                List<Bone> idlePose = clone.bindBones;
                const size_t nb2 = idlePose.Size();
                if (idle.rot.size() >= nb2 && idle.pos.size() >= nb2)
                {
                    for (size_t b = 0; b < nb2; ++b) { idlePose[b].m_Rotation = idle.rot[b]; idlePose[b].m_Position = idle.pos[b]; }
                    const std::vector<BoneWorldTransform> ibw = ComputeBoneWorldTransforms(idlePose);
                    float idleFootMin = 1e9f;
                    for (size_t b = 0; b < nb2 && b < ibw.size(); ++b)
                    {
                        std::string bn = idlePose[b].m_BoneName.Buffer();
                        for (char& ch : bn) ch = (char)tolower((unsigned char)ch);
                        if (bn.find("foot") != std::string::npos || bn.find("toe") != std::string::npos) idleFootMin = fminf(idleFootMin, ibw[b].position.m_Y);
                    }
                    logf("  M450 walker \"%s\": bind foot Y (sole ref) %.2f, real idle-clip foot Y %.2f - %s\n", v.cls.c_str(),
                         fmin < 1e8f ? fmin : -1.0f, idleFootMin,
                         (idleFootMin < 1e8f && fmin < 1e8f && fabsf(idleFootMin - fmin) > 1.0f)
                             ? "MISMATCH: the idle-clip stance is not the bind stance - the bind-derived ground offset does not apply to it"
                             : "consistent");
                }
            }
        }
        if (!dit->second.poses.empty()) v.poseBones = dit->second.poses[4];
        uniqueModels.push_back(clone);
        placed[v.placedIndex].modelIndex = v.poseModel;
    }

    {
        bool oldPick = false;
        if (FILE* rf = fopen("ux0:data/swbf2/autotest.txt", "r"))
        {
            char rb[512]; const size_t rn = fread(rb, 1, sizeof(rb) - 1, rf); rb[rn] = 0; fclose(rf);
            oldPick = strstr(rb, "vwingaiold") != nullptr;
        }
        std::set<std::string> reservedCp;
        for (int pass = 0; pass < 2; ++pass)
        {
            if (oldPick && pass == 0) continue;
            for (VehicleState& v : g_vehicles)
            {
                const VehicleSpawnState& sp = g_vehicleSpawns[(size_t)v.spawn];
                auto dit = g_vehicleClassDefs.find(v.cls);
                if (dit == g_vehicleClassDefs.end() || !dit->second.reserveOneForPlayer) continue;
                if (!oldPick && pass == 0 && !dit->second.reserveAuthored) continue;
                if (!oldPick && pass == 1 && dit->second.reserveAuthored) continue;
                const std::string key = LowerStr(sp.controlZone) + "/" + std::to_string(v.team);
                if (reservedCp.insert(key).second)
                {
                    v.reservedForPlayer = true;
                    logf("  M438 vehicle \"%s\" at %s is left for the player (ReserveOneForPlayer%s)\n",
                         v.cls.c_str(), sp.name.c_str(), dit->second.reserveAuthored ? ", authored by the class" : ", inherited default");
                }
            }
        }
        checkpointf("VWINGAI hold pick: %s arm - one vehicle per command post left for the player", oldPick ? "OLD (vwingaiold)" : "new (the class that authored the row first)");
    }
    logf("SpawnRealVehiclesAndUnits: placed %u vehicle(s) at %u real vehicle spawn(s) (one per team's class field)\n", vehiclesPlaced, (unsigned)vehicleReqs.size());
    AiBoardNoteAllSpawned();

    size_t cpModelIdx = LoadExternalModel(INGAME_LVL_PATH, "com_bldg_controlzone", uniqueModels);
    logLoadTiming("ingame.lvl (command-post model) done");
    uint32_t cpModelsPlaced = 0;
    if (cpModelIdx != MODEL_LOAD_FAILED)
    {
        for (size_t cpi = 0; cpi < commandPosts.size(); ++cpi)
        {
            const CommandPostInfo& cp = commandPosts[cpi];
            PlacedInstance pi;
            pi.modelIndex = cpModelIdx;
            pi.position = cp.position;
            pi.rotation = cp.rotation;
            pi.cpIndex = (int)cpi;
            placed.push_back(pi);
            cpModelsPlaced++;
        }
    }
    if (cpModelIdx != MODEL_LOAD_FAILED)
        for (const auto& kp : g_scriptKilledPosts)
        {
            PlacedInstance pi;
            pi.modelIndex = MODEL_LOAD_FAILED;
            pi.position = kp.second.position;
            pi.rotation = kp.second.rotation;
            pi.instName = kp.second.name;
            pi.cpIndex = -1;
            g_killedPlacedModel[placed.size()] = cpModelIdx;
            placed.push_back(pi);
        }
    logf("SpawnRealVehiclesAndUnits: placed %u of %u real command-post model(s)\n",
        cpModelsPlaced, (unsigned)commandPosts.size());
    g_muzzleFlashModel = LoadExternalModel(INGAME_LVL_PATH, "com_sfx_muzzleflash", uniqueModels);
    logf("MUZZLE FLASH model com_sfx_muzzleflash: %s\n", g_muzzleFlashModel != MODEL_LOAD_FAILED ? "loaded" : "MISSING");
    if (g_muzzleFlashModel == MODEL_LOAD_FAILED) g_muzzleFlashModel = (size_t)-1;
    for (const auto& fi : g_cpHolo.icons)
    {
        const size_t mi = LoadExternalModel(INGAME_LVL_PATH, fi.second.c_str(), uniqueModels);
        if (mi != MODEL_LOAD_FAILED) g_cpHolo.iconModel[fi.first] = mi;
        logf("M478 CP hologram logo \"%s\" (%s): %s\n", fi.second.c_str(), fi.first.c_str(), mi != MODEL_LOAD_FAILED ? "loaded" : "MISSING");
    }

    if (!g_stations.empty())
    {
        std::vector<std::string> names;
        for (const PowerupStationState& s : g_stations)
            for (const std::string* n : { &s.liveGeometry, &s.deadGeometry, &s.unbuiltGeometry })
                if (!n->empty() && std::find(names.begin(), names.end(), *n) == names.end()) names.push_back(*n);
        std::vector<const char*> direct, noClasses;
        for (const std::string& n : names) direct.push_back(n.c_str());
        std::map<std::string, size_t> idx;
        LoadExternalModelsMixed(INGAME_LVL_PATH, direct, noClasses, uniqueModels, idx,  false);
        unsigned placedCount = 0;
        for (PowerupStationState& s : g_stations)
        {
            auto li = idx.find(s.liveGeometry), di = idx.find(s.deadGeometry);
            s.liveModel = (li != idx.end()) ? li->second : MODEL_LOAD_FAILED;
            s.deadModel = (di != idx.end()) ? di->second : MODEL_LOAD_FAILED;
            if (s.liveModel == MODEL_LOAD_FAILED) { logf("  M469 station \"%s\": model \"%s\" not loaded - not placed\n", s.name.c_str(), s.liveGeometry.c_str()); continue; }
            if (s.deadModel == MODEL_LOAD_FAILED) s.deadModel = SIZE_MAX;
            if (!s.unbuiltGeometry.empty())
            {
                auto ui = idx.find(s.unbuiltGeometry);
                if (ui != idx.end() && ui->second != MODEL_LOAD_FAILED) s.unbuiltModel = ui->second;
            }
            if (uniqueModels[s.liveModel].bindBones.Size() > 0)
            {
                ModelData clone = uniqueModels[s.liveModel];
                clone.textureShareBase = s.liveModel;
                clone.isAnimated = true;
                clone.animBank = nullptr;
                clone.gpuSkinChecked = false;
                clone.gpuSkin = false;
                uint32_t unbaked = 0;
                for (SegmentData& sd : clone.segments)
                    if (sd.vertexBoneIndices != nullptr && sd.localVerts != nullptr && sd.interleavedVbo != 0) { sd.interleavedVbo = 0; ++unbaked; }
                s.poseModel = uniqueModels.size();
                s.poseBones = clone.bindBones;
                uniqueModels.push_back(clone);
                auto boneIdx = [&](const std::string& n) -> int {
                    if (n.empty()) return -1;
                    for (size_t b = 0; b < s.poseBones.Size(); ++b)
                        if (strcasecmp(s.poseBones[b].m_BoneName.Buffer(), n.c_str()) == 0) return (int)b;
                    return -1;
                };
                s.boneRoot = boneIdx("dummyroot");
                s.boneWobble = boneIdx(s.wobbleNode);
                s.boneFootL = boneIdx(s.wobbleFootL);
                s.boneFootR = boneIdx(s.wobbleFootR);
                s.boneSpin = boneIdx(s.spinNode);
                for (const std::string& n : s.activeNodes) { s.boneActive.push_back(boneIdx(n)); s.activeAngle.push_back(0.0f); s.activeTarget.push_back(0.0f); }
                s.liveModel = s.poseModel;
                s.idleWait = (float)(rand() % 100) * 0.01f * s.idleWaitTime;
                logf("  M470 station \"%s\" posed clone %u: bones %u root %d wobble %d feet %d/%d spin %d active %d/%d, M471 unbaked %u segment(s)\n", s.name.c_str(),
                     (unsigned)s.poseModel, (unsigned)s.poseBones.Size(), s.boneRoot, s.boneWobble, s.boneFootL, s.boneFootR, s.boneSpin,
                     s.boneActive.size() > 0 ? s.boneActive[0] : -1, s.boneActive.size() > 1 ? s.boneActive[1] : -1, unbaked);
            }
            PlacedInstance pi;
            static const bool s_campNameOld = AutotestHas("campnamedold");
            if (!s_campNameOld) pi.instName = s.name;
            pi.modelIndex = s.liveModel;
            if (s.unbuiltModel != SIZE_MAX) { pi.modelIndex = s.unbuiltModel; s.alive = false; s.hitPoints = 0.0f; }
            pi.position = s.position;
            pi.rotation = s.rotation;
            pi.stationIndex = (int)(&s - &g_stations[0]);
            s.placedIndex = placed.size();
            placed.push_back(pi);
            placedCount++;
        }
        logf("SpawnRealVehiclesAndUnits: M469 placed %u of %u health/ammo droid(s)\n", placedCount, (unsigned)g_stations.size());
    }
    logLoadTiming("M469 health/ammo droids placed");

    std::map<std::string, size_t> turretNameToModelIndex;
    std::set<std::string> turretClassSet;
    for (const VehicleReq& req : turretReqs) turretClassSet.insert(req.vehicleClass);
    if (!turretReqs.empty())
    {
        std::vector<const char*> turretClassNames;
        for (const std::string& c : turretClassSet) turretClassNames.push_back(c.c_str());
        std::vector<const char*> turretDirect;
        LoadExternalModelsMixed(TUR_LVL_PATH, turretDirect, turretClassNames, uniqueModels, turretNameToModelIndex);
    }
    logLoadTiming("tur.lvl done");
    {
        std::vector<std::string> names;
        for (const std::string& c : turretClassSet)
        {
            auto d = g_vehicleClassDefs.find(c);
            if (d != g_vehicleClassDefs.end() && d->second.deadGeometry.empty() && !d->second.unbuiltGeometry.empty() &&
                std::find(names.begin(), names.end(), d->second.unbuiltGeometry) == names.end())
                names.push_back(d->second.unbuiltGeometry);
        }
        if (!names.empty())
        {
            std::vector<const char*> direct, noClasses;
            for (const std::string& n : names) direct.push_back(n.c_str());
            LoadExternalModelsMixed(INGAME_LVL_PATH, direct, noClasses, uniqueModels, turretNameToModelIndex,  false);
        }
    }
    uint32_t turretsPlaced = 0;
    {
        std::vector<std::string> geoms;
        for (const VehicleReq& r : turretReqs)
            if (r.isRemoteTerminal && !r.geometry.empty() && std::find(geoms.begin(), geoms.end(), r.geometry) == geoms.end())
                geoms.push_back(r.geometry);
        if (!geoms.empty())
        {
            std::vector<const char*> direct;
            for (const std::string& g : geoms) direct.push_back(g.c_str());
            LoadExternalModelsMixed(g_map.worldLvl, direct, std::vector<const char*>(), uniqueModels, turretNameToModelIndex,  false);
            logf("SPACEROOM: loaded %u remote-terminal geometry name(s) from %s\n", (unsigned)geoms.size(), g_map.worldLvl.c_str());
        }
    }
    std::map<std::string, size_t> worldModelByName;
    for (size_t mi = 0; mi < uniqueModels.size(); ++mi)
        if (!uniqueModels[mi].debugName.empty()) worldModelByName.emplace(uniqueModels[mi].debugName, mi);
    {
        std::vector<std::string> geoms;
        for (const VehicleReq& r : turretReqs)
        {
            if (r.geometry.empty()) continue;
            auto known = turretNameToModelIndex.find(r.geometry);
            if (known != turretNameToModelIndex.end() && known->second != MODEL_LOAD_FAILED) continue;
            if (worldModelByName.find(r.geometry) != worldModelByName.end()) continue;
            if (std::find(geoms.begin(), geoms.end(), r.geometry) != geoms.end()) continue;
            geoms.push_back(r.geometry);
        }
        if (!geoms.empty())
        {
            std::vector<const char*> direct, noClasses;
            for (const std::string& g : geoms) direct.push_back(g.c_str());
            LoadExternalModelsMixed(g_map.worldLvl, direct, noClasses, uniqueModels, turretNameToModelIndex,  false);
            std::string names;
            for (const std::string& g : geoms) { if (!names.empty()) names += ", "; names += g; }
            logf("CAMPOBJ6: loaded %u turret geometry name(s) from %s: %s\n", (unsigned)geoms.size(), g_map.worldLvl.c_str(), names.c_str());
        }
    }
    for (const VehicleReq& req : turretReqs)
    {
        auto turretModelIt = turretNameToModelIndex.find(req.vehicleClass);
        size_t turretModelIndex = (turretModelIt != turretNameToModelIndex.end()) ? turretModelIt->second : MODEL_LOAD_FAILED;
        if (turretModelIndex == MODEL_LOAD_FAILED && !req.geometry.empty())
        {
            auto git = turretNameToModelIndex.find(req.geometry);
            if (git != turretNameToModelIndex.end() && git->second != MODEL_LOAD_FAILED) turretModelIndex = git->second;
            else
            {
                auto wit = worldModelByName.find(req.geometry);
                if (wit != worldModelByName.end()) turretModelIndex = wit->second;
            }
        }
        if (turretModelIndex == MODEL_LOAD_FAILED)
        {
            logf("  M481 turret \"%s\" (%s): model unavailable - skipping\n", req.name.c_str(), req.vehicleClass.c_str());
            continue;
        }
        auto tdit = g_vehicleClassDefs.find(req.vehicleClass);
        size_t deadModel = SIZE_MAX;
        if (tdit != g_vehicleClassDefs.end() && (!tdit->second.deadGeometry.empty() || !tdit->second.unbuiltGeometry.empty()))
        {
            auto deadIt = turretNameToModelIndex.find(!tdit->second.deadGeometry.empty() ? tdit->second.deadGeometry : tdit->second.unbuiltGeometry);
            if (deadIt != turretNameToModelIndex.end() && deadIt->second != MODEL_LOAD_FAILED) deadModel = deadIt->second;
        }
        {
            PlacedInstance pi;
            pi.modelIndex = turretModelIndex;
            pi.position = req.position;
            pi.rotation = req.rotation;
            pi.instName = req.name;
            pi.worldClass = req.vehicleClass;
            if (tdit != g_vehicleClassDefs.end() && tdit->second.isRemoteTerminal)
            {
                pi.isVehicle = true; pi.team = 0;
                VehicleState v;
                v.spawn = -1; v.team = 0; v.cls = req.vehicleClass; v.isRemoteTerminal = true;
                v.remoteGunName = req.remoteGun;
                v.placedIndex = placed.size(); v.alive = true; v.hitPoints = tdit->second.maxHealth;
                v.yaw = 2.0f * atan2f(req.rotation.m_Y, req.rotation.m_W) + 3.14159265f;
                v.liveModel = pi.modelIndex;
                g_vehicles.push_back(v);
                logf("  SPACEROOM remote terminal \"%s\" (%s) spawned: vehicle #%u, health %.0f, drives \"%s\"\n",
                     req.name.c_str(), req.vehicleClass.c_str(), (unsigned)(g_vehicles.size() - 1),
                     tdit->second.maxHealth, req.remoteGun.c_str());
            }
            else if (tdit != g_vehicleClassDefs.end() && tdit->second.HasGunner())
            {
                const int turretTeam = (req.team >= 0) ? req.team : 0;
                bool selfPiloted = false;
                for (const VehicleClassDef::GunSeat& gs : tdit->second.gunSeats)
                    if (gs.pilotType == "self") selfPiloted = true;
                pi.isVehicle = true; pi.team = turretTeam;
                VehicleState v;
                v.spawn = -1; v.team = turretTeam; v.cls = req.vehicleClass; v.isTurret = true;
                v.autoTurret = selfPiloted && !g_turretOldDbg;
                v.autoScanSec = (0.3f / 9.0f) * (float)(g_vehicles.size() % 9);
                v.placedIndex = placed.size(); v.alive = true; v.hitPoints = tdit->second.maxHealth;
                v.yaw = 2.0f * atan2f(req.rotation.m_Y, req.rotation.m_W) + 3.14159265f;
                v.liveModel = pi.modelIndex; v.deadModel = deadModel;
                const size_t base = pi.modelIndex;
                if (base < uniqueModels.size() && (uniqueModels[base].bindBones.Size() > 0 || uniqueModels[base].rigidBones.Size() > 0))
                {
                    ModelData clone = uniqueModels[base];
                    if (clone.bindBones.Size() == 0)
                    {
                        const unsigned rigid = BindRigidSegmentsToBones(clone);
                        logf("  M490 turret \"%s\": %u rigid segment(s) bound to their bones for posing\n", req.name.c_str(), rigid);
                    }
                    clone.textureShareBase = base;
                    clone.isAnimated = true; clone.animBank = nullptr;
                    clone.gpuSkinChecked = false; clone.gpuSkin = false;
                    v.poseModel = uniqueModels.size();
                    v.poseBones = clone.bindBones;
                    uniqueModels.push_back(clone);
                    pi.modelIndex = v.poseModel; v.liveModel = v.poseModel;
                }
                g_vehicles.push_back(v);
                logf("  M472 turret \"%s\" (%s) usable: vehicle #%u, team %d, %s, health %.0f, respawn %.0fs, seat weapon \"%s\", turret node \"%s\", fire points %u, dead model \"%s\" %s\n",
                     req.name.c_str(), req.vehicleClass.c_str(), (unsigned)(g_vehicles.size() - 1), turretTeam,
                     selfPiloted ? "SELF-PILOTED (auto)" : "not self-piloted (remote/crew)", tdit->second.maxHealth, tdit->second.respawnTime,
                     tdit->second.gunSeats[0].weapon.weaponName.c_str(), tdit->second.gunSeats[0].turretNode.c_str(),
                     (unsigned)tdit->second.gunSeats[0].weapon.firePoints.size(), !tdit->second.deadGeometry.empty() ? tdit->second.deadGeometry.c_str() : tdit->second.unbuiltGeometry.c_str(), deadModel != SIZE_MAX ? "loaded" : "none (stays as it stood)");
            }
            else logf("  M472 turret \"%s\": class not parsed as a vehicle - static prop\n", req.name.c_str());
            placed.push_back(pi);
            for (size_t pj = 0; pj + 1 < placed.size() && !g_turretLosOld; ++pj)
            {
                PlacedInstance& twin = placed[pj];
                if (twin.isVehicle || twin.modelIndex == MODEL_LOAD_FAILED) continue;
                if (twin.instName != pi.instName || twin.modelIndex != turretModelIndex) continue;
                twin.modelIndex = MODEL_LOAD_FAILED;
                logf("  AUTOTURRET \"%s\" (%s): retired its static twin (placed #%u) - one object per instance\n",
                     pi.instName.c_str(), req.vehicleClass.c_str(), (unsigned)pj);
            }
            turretsPlaced++;
        }
    }
    logf("SpawnRealVehiclesAndUnits: placed %u of %u real stationary turret(s)\n",
        turretsPlaced, (unsigned)turretReqs.size());

    for (size_t vi = 0; vi < g_vehicles.size(); ++vi)
    {
        VehicleState& v = g_vehicles[vi];
        if (!v.isRemoteTerminal || v.remoteGunName.empty()) continue;
        for (size_t gj = 0; gj < g_vehicles.size(); ++gj)
        {
            const VehicleState& g = g_vehicles[gj];
            if (g.placedIndex < placed.size() && strcasecmp(placed[g.placedIndex].instName.c_str(), v.remoteGunName.c_str()) == 0)
            { v.remoteGun = (int)gj; break; }
        }
        logf("  SPACEROOM remote terminal \"%s\": drives \"%s\" -> vehicle #%d %s\n",
             placed[v.placedIndex].instName.c_str(), v.remoteGunName.c_str(), v.remoteGun,
             v.remoteGun >= 0 ? g_vehicles[(size_t)v.remoteGun].cls.c_str() : "NOT FOUND");
    }

    std::map<int, std::vector<CommandPostInfo>> cpsByTeam;
    for (const CommandPostInfo& cp : commandPosts) cpsByTeam[cp.team].push_back(cp);

    std::map<int, size_t> perTeamCursor;

    uint32_t unitsPlaced = 0;
    if (commandPosts.empty())
    {
        logf("SpawnRealVehiclesAndUnits: no real command posts in any loaded world - nowhere to spawn units\n");
    }
    else
    {
        for (size_t r = 0; r < unitReqs.size(); ++r)
        {
            const UnitReq& req = unitReqs[r];

            bool localsOwnPost = false;
            for (const CommandPostInfo& ocp : commandPosts) if (ocp.team == req.teamIdx) localsOwnPost = true;
            const bool isLocals = !IsCapturingTeam(req.teamIdx) && !localsOwnPost;
            std::vector<CommandPostInfo> allyCps;
            if (isLocals)
            {
                for (const CommandPostInfo& acp : commandPosts)
                    if (!acp.allyPath.empty() && acp.team >= 1 && IsFriend(acp.team, req.teamIdx)) allyCps.push_back(acp);
                if (allyCps.empty())
                {
                    const bool campaign = (g_gameRules == 2 || g_shellGameRules == 2 || g_map.mode == "c") && !CampDormantOldToken();
                    if (!campaign)
                    {
                        logf("  team %d (\"%s\") unit class \"%s\": no friendly command post with an AllyPath - not spawning\n",
                            req.teamIdx, req.teamName.c_str(), req.unitClass.c_str());
                        continue;
                    }
                    allyCps.push_back(commandPosts[0]);
                    g_campDormantPlaced.insert(placed.size());
                    logf("  CAMPSPAWN team %d (\"%s\") unit class \"%s\": no post - created dormant for the script\n",
                        req.teamIdx, req.teamName.c_str(), req.unitClass.c_str());
                }
            }

            auto it = nameToModelIndex.find(req.unitClass);
            if (it == nameToModelIndex.end() || it->second == MODEL_LOAD_FAILED)
            {
                logf("  team %d (\"%s\") unit class \"%s\": model unavailable - skipping\n",
                    req.teamIdx, req.teamName.c_str(), req.unitClass.c_str());
                continue;
            }

            auto ownedIt = cpsByTeam.find(req.teamIdx);
            const bool hasOwnCPs = (ownedIt != cpsByTeam.end() && !ownedIt->second.empty());
            const std::vector<CommandPostInfo>& eligibleCPs = isLocals ? allyCps : (hasOwnCPs ? ownedIt->second : commandPosts);

            size_t& cursor = perTeamCursor[req.teamIdx];
            const CommandPostInfo& cp = eligibleCPs[cursor % eligibleCPs.size()];
            float angle = (float)cursor * 0.9f;
            float radius = 3.0f + 1.5f * (float)(cursor / eligibleCPs.size());
            Vector3 pos(cp.position.m_X + cosf(angle) * radius, cp.position.m_Y, cp.position.m_Z + sinf(angle) * radius);
            uint32_t allyNode = 0;
            bool allyNodeReal = false;
            float allyYaw = 0.0f;
            {
                static std::map<std::string, uint32_t> s_spawnSlotPerCp;
                Vector3 nodePos;
                if (isLocals)
                {
                    uint32_t& slot = s_spawnSlotPerCp["#ally:" + LowerStr(cp.allyPath)];
                    allyNode = slot;
                    allyNodeReal = RealSpawnPathNode(cp.allyPath, slot++, nodePos, &allyYaw);
                    if (allyNodeReal) pos = nodePos;
                    else logf("  M476 AllyPath \"%s\" has no nodes - using the post itself\n", cp.allyPath.c_str());
                }
                else if (RealSpawnPathNode(cp.spawnPath, s_spawnSlotPerCp[cp.name]++, nodePos, nullptr)) pos = nodePos;
            }
            if (!allyNodeReal && cp.spawnPath.empty()) RetailSpawnGroundSnap(pos, terrainData, uniqueModels, placed);
            cursor++;
            if (isLocals)
                for (size_t ci = 0; ci < commandPosts.size(); ++ci)
                    if (commandPosts[ci].name == cp.name) { g_initialAllyCp[placed.size()] = (int)ci; g_initialAllyCount[(int)ci] = cp.allyCount; }

            PlacedInstance pi;
            pi.modelIndex = it->second;
            pi.position = pos;
            pi.rotation = cp.rotation;
            if (allyNodeReal) pi.rotation = ModelQuatFromFacingYaw(allyYaw);
            pi.team = req.teamIdx;
            pi.isSoldier = true;
            pi.isDroideka = (req.unitClass == "cis_inf_droideka");
            pi.animCharacterType = AnimCharacterTypeForClass(req.unitClass);
            pi.unitClass = req.unitClass;
            {
                auto loIt = g_unitClassLoadout.find(req.unitClass);
                if (loIt != g_unitClassLoadout.end())
                {
                    for (int wIdx : loIt->second.slotWeapon)
                    {
                        if (wIdx >= 0 && (size_t)wIdx < g_weaponTable.size() && g_weaponTable[(size_t)wIdx].isShieldWeapon)
                        { pi.shieldWeaponIdx = wIdx; break; }
                    }
                }
            }
            {
                auto wIt = g_unitClassWeapon.find(req.unitClass);
                pi.weaponIndex = (wIt != g_unitClassWeapon.end()) ? wIt->second : -1;
            }
            if (req.noClass) g_classlessPlaced.insert(placed.size());
            placed.push_back(pi);
            unitsPlaced++;
            if (isLocals)
                logf("  team %d (\"%s\"): placed real \"%s\" at friendly post \"%s\" (owned by team %d) via its real AllyPath \"%s\"%s (node %u) pos=(%.1f,%.1f,%.1f) yaw=%.2f\n",
                    req.teamIdx, req.teamName.c_str(), req.unitClass.c_str(), cp.name.c_str(), cp.team,
                    cp.allyPath.c_str(), allyNodeReal ? "" : " (no nodes - the post itself)", allyNode,
                    pos.m_X, pos.m_Y, pos.m_Z, allyYaw);
            else
                logf("  team %d (\"%s\"): placed real \"%s\" at real command post \"%s\" (owned by team %d%s) pos=(%.1f,%.1f,%.1f)\n",
                    req.teamIdx, req.teamName.c_str(), req.unitClass.c_str(), cp.name.c_str(), cp.team,
                    hasOwnCPs ? "" : " - no real CP owned by this team, used the full list", pos.m_X, pos.m_Y, pos.m_Z);
        }
    }
    logf("SpawnRealVehiclesAndUnits: placed %u of %u real (team, unit class) representative(s)\n", unitsPlaced, (unsigned)unitReqs.size());

}

std::vector<CommandPostState> g_commandPosts;
static void ScriptSetPostTeam(const std::string& lowerName, int team)
{
    for (CommandPostState& cp : g_commandPosts) if (cp.name == lowerName) { cp.team = team; cp.captureTeam = 0; cp.captureTimer = 0.0f; }
}
template <class P> static void PostApplyCaptureRegion(P& post, const char* region)
{
    post.hasCaptureRegion = false;
    for (const DeathRegionInfo& r : g_allRegionsByName)
        if (strcasecmp(r.name.c_str(), region) == 0)
        {
            post.hasCaptureRegion = true;
            post.captureRegionPos = r.pos; post.captureRegionRot = r.rot; post.captureRegionSize = r.size; post.captureRegionType = r.type;
            break;
        }
    checkpointf("CAPREGION post \"%s\" CaptureRegion \"%s\" -> %s", post.name.c_str(), region, post.hasCaptureRegion ? "set" : "none (no such region: not capturable)");
}
static bool ScriptSetPostCaptureRegion(const std::string& lowerName, const char* region)
{
    bool any = false;
    for (CommandPostState& cp : g_commandPosts)
    {
        std::string l = cp.name; for (char& c : l) c = (char)tolower((unsigned char)c);
        if (l != lowerName) continue;
        PostApplyCaptureRegion(cp, region); cp.captureTeam = 0; cp.captureTimer = 0.0f; any = true;
    }
    auto it = g_scriptKilledPosts.find(lowerName);
    if (it != g_scriptKilledPosts.end()) { PostApplyCaptureRegion(it->second, region); any = true; }
    return any;
}

struct CpLostEvent { int cp; int formerTeam; };
static std::vector<CpLostEvent> g_cpLostEvents;
static std::vector<int> g_cpCapturedEvents;
static std::vector<int> s_cpAssigned[8], s_cpEnemiesNear[8];
static int s_teamAlive[8] = {};
static std::vector<int> s_cpDeaths[8];
static std::vector<float> s_cpDeathDistSum[8];

static uint32_t g_shotNearCpDiagCount = 0;
static uint32_t g_aiStuckDiagCount = 0;
static void LogShotNearCommandPost(const Vector3& fireOrigin, const Vector3& fireDir,
    bool hit, float hitDist, const Vector3& hitPoint)
{
    if (g_shotNearCpDiagCount >= 80) return;
    for (const CommandPostState& cp : g_commandPosts)
    {
        const float dx = cp.position.m_X - fireOrigin.m_X, dz = cp.position.m_Z - fireOrigin.m_Z;
        const float d = sqrtf(dx * dx + dz * dz);
        if (d > 40.0f) continue;
        g_shotNearCpDiagCount++;
        if (kDiagVerbose) checkpointf("M316 shotNearCP: cp=\"%s\" cpDist=%.1fm origin=(%.1f,%.1f,%.1f) dir=(%.2f,%.2f,%.2f) hit=%d hitDist=%.1f hitPt=(%.1f,%.1f,%.1f)",
            cp.name.c_str(), d, fireOrigin.m_X, fireOrigin.m_Y, fireOrigin.m_Z,
            fireDir.m_X, fireDir.m_Y, fireDir.m_Z, (int)hit, hit ? hitDist : -1.0f,
            hitPoint.m_X, hitPoint.m_Y, hitPoint.m_Z);
        break;
    }
}

static float g_commandPostCaptureTime = 10.0f;
static float g_commandPostNeutralizeTime = 12.0f;

std::map<std::string, float> g_cpBleedValueByFaction = {
    { "rep", 10.0f }, { "cis", 10.0f }, { "all", 10.0f }, { "imp", 10.0f },
    { "locals", 0.0f }, { "neutral", 0.0f },
};

static void ResolveCommandPostClassTimings()
{
    if (!FileExists(INGAME_LVL_PATH.c_str())) return;
    List<String> subLvls;
    subLvls.Add(String("com_bldg_controlzone"));
    Level* lvl = nullptr;
    try { lvl = TimedLevelFromFile(INGAME_LVL_PATH.c_str(), &subLvls); }
    catch (const std::exception& e)
    {
        logf("ResolveCommandPostClassTimings: Level::FromFile threw: %s - using fallback timings\n", e.what());
        return;
    }
    if (lvl == nullptr)
    {
        logf("ResolveCommandPostClassTimings: Level::FromFile returned null - using fallback timings\n");
        return;
    }
    const EntityClass* ec = lvl->GetEntityClass(String("com_bldg_controlzone"));
    if (ec != nullptr)
    {
        String v;
        if (ec->GetProperty(String("CaptureTime"), v)) g_commandPostCaptureTime = (float)atof(v.Buffer());
        if (ec->GetProperty(String("NeutralizeTime"), v)) g_commandPostNeutralizeTime = (float)atof(v.Buffer());
        logf("ResolveCommandPostClassTimings: real CaptureTime=%.1f NeutralizeTime=%.1f (from ingame.lvl's real EntityClass)\n",
            g_commandPostCaptureTime, g_commandPostNeutralizeTime);

        struct { const char* prop; const char* faction; } bleedProps[] = {
            { "ValueBleed_Republic", "rep" }, { "ValueBleed_CIS", "cis" },
            { "ValueBleed_Alliance", "all" }, { "ValueBleed_Empire", "imp" },
            { "ValueBleed_Locals", "locals" }, { "ValueBleed_Neutral", "neutral" },
        };
        for (const auto& bp : bleedProps)
        {
            if (ec->GetProperty(String(bp.prop), v))
                g_cpBleedValueByFaction[bp.faction] = (float)atof(v.Buffer());
        }
        logf("ResolveCommandPostClassTimings: real per-faction CP bleed values: rep=%.1f cis=%.1f locals=%.1f neutral=%.1f\n",
            g_cpBleedValueByFaction.count("rep") ? g_cpBleedValueByFaction["rep"] : -1.0f,
            g_cpBleedValueByFaction.count("cis") ? g_cpBleedValueByFaction["cis"] : -1.0f,
            g_cpBleedValueByFaction.count("locals") ? g_cpBleedValueByFaction["locals"] : -1.0f,
            g_cpBleedValueByFaction.count("neutral") ? g_cpBleedValueByFaction["neutral"] : -1.0f);
    }
    else
    {
        logf("ResolveCommandPostClassTimings: com_bldg_controlzone EntityClass not found - using fallback timings\n");
    }
    ReleaseLevel(lvl);
}

