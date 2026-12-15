#include "port_state.h"
#include "engine_sound.h"

static const int ENGINE_OWNER_BASE = -1000;

void SetOwnerVoice(int owner, int clip, float gain, float rate, bool startIfIdle)
{
    if (clip < 0 || g_audioMutex < 0) return;
    bool found = false;
    sceKernelLockMutex(g_audioMutex, 1, nullptr);
    for (int i = 0; i < MAX_VOICES; ++i)
        if (g_voices[i].active && g_voices[i].ownerId == owner && g_voices[i].clipIndex == clip)
        { g_voices[i].volume = gain; g_voices[i].rate = rate; found = true; }
    sceKernelUnlockMutex(g_audioMutex, 1);
    if (!found && startIfIdle && gain > 0.001f) PlaySoundClip(clip, gain, owner, rate);
}
void StopOwnerVoices(int owner)
{
    if (g_audioMutex < 0) return;
    sceKernelLockMutex(g_audioMutex, 1, nullptr);
    for (int i = 0; i < MAX_VOICES; ++i) if (g_voices[i].active && g_voices[i].ownerId == owner) g_voices[i].active = false;
    sceKernelUnlockMutex(g_audioMutex, 1);
}

const EngineDef* FindEngineDef(const std::string& cls)
{
    for (int i = 0; i < kEngineDefCount; ++i) if (cls == kEngineDefs[i].cls) return &kEngineDefs[i];
    return nullptr;
}

static int g_cueHeard = 0, g_cueSilentDist = 0, g_cueMissing = 0;
static int g_cuePlayer[VEH_CUE_COUNT] = { 0 };
static int s_playerHullSeen = -1;
static std::map<std::string, int> g_cueHeardCls;
static float g_cueCensusSec = 0.0f;

bool PlayVehicleCue(const std::string& cls, VehicleCue cue, float legacyGain, float pitch, const Vector3* srcPos,
                    bool fromPlayer)
{
    const EngineDef* d = FindEngineDef(cls);
    const EngineCue* c = nullptr;
    if (d) c = &d->cues[(int)cue];
    static const char* kCueName[VEH_CUE_COUNT] = { "takeoff", "land", "turnon", "turningoff", "turnoff", "trick", "flip", "collision" };
    if (!c || !c->sample)
    {
        if (g_flySoundDbg) checkpointf("FLYSOUND \"%s\" %s: no such cue in the shipped ODF", cls.c_str(), kCueName[(int)cue]);
        return false;
    }
    const char* name = c->sample;
    auto it = g_soundClipIndexByName.find(name);
    const bool have = it != g_soundClipIndexByName.end();
    float gain = g_cueDistOldDbg ? legacyGain : c->gain;
    float rate = g_cueDistOldDbg ? pitch : c->pitch;
    float dist = 0.0f;
    if (!g_cueDistOldDbg && srcPos && g_listenerValid)
    {
        const float dx = srcPos->m_X - g_listenerPos.m_X, dy = srcPos->m_Y - g_listenerPos.m_Y,
                    dz = srcPos->m_Z - g_listenerPos.m_Z;
        dist = sqrtf(dx * dx + dy * dy + dz * dz);
        if (dist >= c->maxDist)
        {
            if (g_flySoundDbg)
                checkpointf("FLYSOUND \"%s\" %s -> %s dist %.1f >= maxDist %.1f: SILENT", cls.c_str(),
                            kCueName[(int)cue], name, dist, c->maxDist);
            ++g_cueSilentDist;
            return false;
        }
        if (dist > c->minDist)
            gain *= c->minDist / (c->minDist + c->rollOff * (dist - c->minDist));
    }
    if (g_flySoundDbg || !have)
        checkpointf("FLYSOUND \"%s\" %s -> %s clip %d dist %.1f gain %.2f%s", cls.c_str(), kCueName[(int)cue], name,
                    have ? it->second : -1, dist, gain, have ? "" : " (NOT in the loaded bank - silent)");
    if (g_flySoundDbg && have && gain > 0.05f) { ++g_cueHeard; g_cueHeardCls[cls] += 1; }
    if (fromPlayer && have && gain > 0.001f) ++g_cuePlayer[(int)cue];
    if (!have) ++g_cueMissing;
    if (!have || gain <= 0.001f) return false;
    PlaySoundClip(it->second, gain, SOUND_OWNER_NONE, rate);
    return true;
}

void NotePlayerCue(VehicleCue cue)
{
    if ((int)cue >= 0 && (int)cue < VEH_CUE_COUNT) ++g_cuePlayer[(int)cue];
}

void FlyerBoostSounds(const std::string& cls, float speedNorm, float prevSpeedNorm, const Vector3* srcPos)
{
    const EngineDef* d = FindEngineDef(cls);
    if (!d) return;
    for (int i = 0; i < d->boostCount; ++i)
    {
        const EngineBoost& b = d->boosts[i];
        const bool crossed = b.positive ? (speedNorm > b.threshold && b.threshold >= prevSpeedNorm)
                                        : (b.threshold > speedNorm && prevSpeedNorm >= b.threshold);
        if (!crossed) continue;
        auto it = g_soundClipIndexByName.find(b.sample);
        float gain = g_cueDistOldDbg ? 1.0f : b.gain;
        float dist = 0.0f;
        bool silent = false;
        if (!g_cueDistOldDbg && srcPos && g_listenerValid)
        {
            const float dx = srcPos->m_X - g_listenerPos.m_X, dy = srcPos->m_Y - g_listenerPos.m_Y,
                        dz = srcPos->m_Z - g_listenerPos.m_Z;
            dist = sqrtf(dx * dx + dy * dy + dz * dz);
            silent = dist >= b.maxDist;
            if (!silent && dist > b.minDist) gain *= b.minDist / (b.minDist + b.rollOff * (dist - b.minDist));
        }
        if (g_flySoundDbg || it == g_soundClipIndexByName.end())
            checkpointf("FLYSOUND \"%s\" boost %s (%.2f -> %.2f, threshold %.2f %s) clip %d dist %.1f gain %.2f%s", cls.c_str(), b.sample,
                        prevSpeedNorm, speedNorm, b.threshold, b.positive ? "up" : "down",
                        it != g_soundClipIndexByName.end() ? it->second : -1, dist, gain, silent ? " SILENT" : "");
        if (silent) { ++g_cueSilentDist; continue; }
        if (it != g_soundClipIndexByName.end() && gain > 0.001f)
        {
            if (g_flySoundDbg && gain > 0.05f) { ++g_cueHeard; g_cueHeardCls[cls] += 1; }
            PlaySoundClip(it->second, gain);
        }
    }
}

void UpdateVehicleEngineSounds(float dt, const Vector3& listener, const std::vector<PlacedInstance>& placedRef)
{
    for (size_t vi = 0; vi < g_vehicles.size(); ++vi)
    {
        VehicleState& v = g_vehicles[vi];
        const int owner = -2000 - (int)vi;
        if (v.loopFireSec > 0.0f && v.alive) { SetOwnerVoice(owner, v.loopFireClip, v.loopFireGain, v.loopFirePitch, true); v.loopFireSec -= dt; }
        else StopOwnerVoices(owner);
    }
    int nearest = -1; float nd = 60.0f;
    for (size_t vi = 0; vi < g_vehicles.size(); ++vi)
    {
        VehicleState& v = g_vehicles[vi];
        const bool driven = v.alive && (v.pilot != -1 || VehicleHasGunnerAboard(v));
        const Vector3* cuePos = (v.placedIndex < placedRef.size() && (int)vi != g_playerVehicle)
                              ? &placedRef[v.placedIndex].position : nullptr;
        const bool playerHull = ((int)vi == g_playerVehicle);
        if (driven) { if (v.engineOnSec < 0.0f) v.engineOnSec = 0.0f; else v.engineOnSec += dt; v.engineOffSec = -1.0f;
                      if (v.engineOnSec == 0.0f && !g_flySoundOldDbg) PlayVehicleCue(v.cls, VEH_CUE_TURN_ON, 0.65f, 0.85f, cuePos, playerHull); }
        else if (v.engineOnSec >= 0.0f) { const bool wasPlayer = playerHull || (int)vi == s_playerHullSeen;
                      v.engineOnSec = -1.0f; v.engineOffSec = 0.0f;
                      if (!g_flySoundOldDbg) { PlayVehicleCue(v.cls, VEH_CUE_TURNING_OFF, 1.0f, 1.0f, cuePos, wasPlayer);
                                                PlayVehicleCue(v.cls, VEH_CUE_TURN_OFF, 0.65f, 0.85f, cuePos, wasPlayer); } }
        else if (v.engineOffSec >= 0.0f) { v.engineOffSec += dt; if (v.engineOffSec > 3.0f || !v.alive) v.engineOffSec = -1.0f; }
        if ((int)vi == g_playerVehicle || v.placedIndex >= placedRef.size()) continue;
        if (v.engineOnSec < 0.0f && v.engineOffSec < 0.0f) continue;
        const Vector3& p = placedRef[v.placedIndex].position;
        const float d = sqrtf((p.m_X - listener.m_X) * (p.m_X - listener.m_X) + (p.m_Z - listener.m_Z) * (p.m_Z - listener.m_Z));
        if (d < nd) { nd = d; nearest = (int)vi; }
    }
    for (size_t vi = 0; vi < g_vehicles.size(); ++vi)
    {
        VehicleState& v = g_vehicles[vi];
        const bool voiced = ((int)vi == g_playerVehicle || (int)vi == nearest) && (v.engineOnSec >= 0.0f || v.engineOffSec >= 0.0f);
        const EngineDef* ed = FindEngineDef(v.cls);
        for (int L = 0; L < (ed ? ed->layerCount : 0); ++L)
        {
            const int owner = ENGINE_OWNER_BASE - (int)(vi * 6 + L);
            if (!voiced || v.placedIndex >= placedRef.size()) { StopOwnerVoices(owner); continue; }
            const EngineLayer& el = ed->layers[L];
            auto it = g_soundClipIndexByName.find(el.sample);
            if (it == g_soundClipIndexByName.end()) continue;
            auto dit = g_vehicleClassDefs.find(v.cls);
            const bool flyerEng = (dit != g_vehicleClassDefs.end() && dit->second.IsFlyer());
            const float maxSpd = (dit != g_vehicleClassDefs.end() && dit->second.forwardSpeed > 0.1f) ? dit->second.forwardSpeed
                               : (dit != g_vehicleClassDefs.end() && dit->second.walkMaxSpeed > 0.1f) ? dit->second.walkMaxSpeed
                               : (dit != g_vehicleClassDefs.end() && dit->second.boostSpeed > 0.1f) ? dit->second.boostSpeed : 10.0f;
            const float spd = flyerEng ? fabsf(v.flySpeed) / maxSpd
                                       : sqrtf(v.driveVelX * v.driveVelX + v.driveVelZ * v.driveVelZ) / maxSpd;
            float gain = el.gain * EvalGraph(el.accelGain, v.throttleIn);
            {
                auto hit = g_vehicleClassDefs.find(v.cls);
                const float maxHp = (hit != g_vehicleClassDefs.end()) ? hit->second.maxHealth : 0.0f;
                if (maxHp > 0.0f) gain *= EvalGraph(el.healthGain, v.hitPoints / maxHp);
            }
            float pitch = EvalGraph(el.speedPitch, spd);
            if (v.engineOnSec >= 0.0f) { gain *= EvalGraph(kTurnOnGain, v.engineOnSec); pitch *= EvalGraph(kTurnOnPitch, v.engineOnSec); }
            else { gain *= EvalGraph(kTurnOffGain, v.engineOffSec); pitch *= EvalGraph(kTurnOffPitch, v.engineOffSec); }
            if ((int)vi != g_playerVehicle)
            {
                const Vector3& p = placedRef[v.placedIndex].position;
                const float d = sqrtf((p.m_X - listener.m_X) * (p.m_X - listener.m_X) + (p.m_Z - listener.m_Z) * (p.m_Z - listener.m_Z));
                gain *= (d <= el.minDist) ? 1.0f : el.minDist / d;
            }
            SetOwnerVoice(owner, it->second, gain, fmaxf(0.25f, pitch), true);
        }
    }
    if (g_playerVehicle >= 0) s_playerHullSeen = g_playerVehicle;
    if (g_flySoundDbg)
    {
        g_cueCensusSec += dt;
        if (g_cueCensusSec >= 60.0f)
        {
            g_cueCensusSec -= 60.0f;
            std::string top;
            int shown = 0;
            for (auto it = g_cueHeardCls.begin(); it != g_cueHeardCls.end() && shown < 6; ++it, ++shown)
                top += (shown ? " " : "") + it->first + "=" + std::to_string(it->second);
            checkpointf("FLYSOUND census: %d cue(s) heard (gain > 0.05) / %d silenced past MaxDistance / %d cue(s) with no bank clip%s%s",
                        g_cueHeard, g_cueSilentDist, g_cueMissing, top.empty() ? "" : " : ", top.c_str());
            checkpointf("FLYSOUND census at the player: %d cue(s) (takeoff %d, land %d, turnOn %d, turningOff %d, turnOff %d, trick %d, flip %d, collision %d)",
                        g_cuePlayer[0] + g_cuePlayer[1] + g_cuePlayer[2] + g_cuePlayer[3] + g_cuePlayer[4] + g_cuePlayer[5] + g_cuePlayer[6] + g_cuePlayer[7],
                        g_cuePlayer[0], g_cuePlayer[1], g_cuePlayer[2], g_cuePlayer[3], g_cuePlayer[4], g_cuePlayer[5], g_cuePlayer[6], g_cuePlayer[7]);
            g_cueHeard = g_cueSilentDist = g_cueMissing = 0;
            for (int ci = 0; ci < VEH_CUE_COUNT; ++ci) g_cuePlayer[ci] = 0;
            g_cueHeardCls.clear();
        }
    }
}

Vector4 QuatNormalize4(const Vector4& q)
{
    const float l = sqrtf(q.m_X * q.m_X + q.m_Y * q.m_Y + q.m_Z * q.m_Z + q.m_W * q.m_W);
    return (l > 1e-6f) ? Vector4(q.m_X / l, q.m_Y / l, q.m_Z / l, q.m_W / l) : Vector4(0, 0, 0, 1);
}

void SeatAimerOffsets(const VehicleClassDef::GunSeat& gs, const VehicleClassDef::GunSeat::Aimer& a,
                             float seatYaw, float seatPitch, float& yawOff, float& pitchOff)
{
    float y = seatYaw - gs.RestYawRad();
    while (y > 3.14159265f) y -= 6.2831853f;
    while (y < -3.14159265f) y += 6.2831853f;
    yawOff = fmaxf(a.yawMin * 0.01745329f, fminf(a.yawMax * 0.01745329f, y));
    pitchOff = fmaxf(a.pitchMin * 0.01745329f, fminf(a.pitchMax * 0.01745329f, seatPitch));
}
static bool TurretBindIsPureYaw(const Vector4& q)
{
    return fabsf(q.m_X) < 0.01f && fabsf(q.m_Z) < 0.01f;
}
static float SeatMountPitch(const VehicleState& v, const VehicleClassDef::GunSeat& gs, int g)
{
    return g_seatTiltOldDbg ? v.gunPitch[g] : v.gunPitch[g] * gs.pitchTurnFactor;
}
static Vector4 SeatMountQuat(const VehicleState& v, const VehicleClassDef::GunSeat& gs, int g)
{
    const float gy = v.gunYaw[g], gp = SeatMountPitch(v, gs, g);
    const Vector4 qy(0.0f, sinf(gy * 0.5f), 0.0f, cosf(gy * 0.5f));
    return QuatNormalize4(QuatMultiply(qy, Vector4(sinf(-gp * 0.5f), 0.0f, 0.0f, cosf(-gp * 0.5f))));
}
void SeatNinePoseFrames(const VehicleState& v, const VehicleClassDef::GunSeat& gs, int g, float& f1, float& f2, float& w)
{
    const float pDeg = -v.gunPitch[g] * 57.2957795f;
    float pb = 0.5f;
    if (gs.pitchMax > gs.pitchMin) pb = fmaxf(-1.0f, fminf(1.0f, ((pDeg - gs.pitchMin) / (gs.pitchMax - gs.pitchMin) - 0.5f) * 2.0f));
    float yb = 0.0f;
    if (gs.yawMax > gs.yawMin && gs.yawMax - gs.yawMin < 270.0f)
        yb = fmaxf(-1.0f, fminf(1.0f, ((v.gunYaw[g] * 57.2957795f - gs.yawMin) / (gs.yawMax - gs.yawMin) - 0.5f) * 2.0f));
    f1 = yb + 4.0f; f2 = pb > 0.0f ? yb + 7.0f : yb + 1.0f; w = fabsf(pb);
    if (g_seatTiltOldDbg) { f1 = f2 = 4.0f; w = 0.0f; }
}
bool GunnerSeatWorld(const VehicleState& v, const VehicleClassDef& d, int seat1, const std::vector<ModelData>& uniqueModels,
                            const std::vector<PlacedInstance>& placedRef, Vector3& outPos)
{
    if (seat1 < 1 || (size_t)seat1 > d.gunSeats.size() || v.placedIndex >= placedRef.size()) return false;
    const VehicleClassDef::GunSeat& gs = d.gunSeats[(size_t)seat1 - 1];
    const std::string& seatNode = (d.isTurret && seat1 == 1 && gs.pilotPosition.empty()) ? d.drvPilotPosition : gs.pilotPosition;
    if (seatNode.empty()) return false;
    const PlacedInstance& pi = placedRef[v.placedIndex];
    if (pi.modelIndex >= uniqueModels.size()) return false;
    Vector3 seat, pivot; bool haveSeat = false, havePivot = false;
    for (const auto& nd : uniqueModels[pi.modelIndex].nodes)
    {
        if (!haveSeat && strcasecmp(nd.first.c_str(), seatNode.c_str()) == 0) { seat = nd.second; haveSeat = true; }
        if (!havePivot && strcasecmp(nd.first.c_str(), gs.turretNode.c_str()) == 0) { pivot = nd.second; havePivot = true; }
    }
    if (!haveSeat) return false;
    if (!havePivot) pivot = seat;
    const float gy = v.gunYaw[seat1 - 1];
    const Vector4 qy = g_seatTiltOldDbg ? Vector4(0.0f, sinf(gy * 0.5f), 0.0f, cosf(gy * 0.5f)) : SeatMountQuat(v, gs, seat1 - 1);
    Vector3 relBind(seat.m_X - pivot.m_X, seat.m_Y - pivot.m_Y, seat.m_Z - pivot.m_Z);
    for (size_t b = 0; havePivot && b < uniqueModels[pi.modelIndex].bindBones.Size(); ++b)
        if (strcasecmp(uniqueModels[pi.modelIndex].bindBones[b].m_BoneName.Buffer(), gs.turretNode.c_str()) == 0)
        {
            const Vector4& qb = uniqueModels[pi.modelIndex].bindBones[b].m_Rotation;
            if (TurretBindIsPureYaw(qb)) relBind = QuatRotateVector(Vector4(-qb.m_X, -qb.m_Y, -qb.m_Z, qb.m_W), relBind);
            break;
        }
    const Vector3 rel = QuatRotateVector(qy, relBind);
    const Vector3 local(pivot.m_X + rel.m_X, pivot.m_Y + rel.m_Y, pivot.m_Z + rel.m_Z);
    const Vector3 w = QuatRotateVector(pi.rotation, local);
    outPos = Vector3(pi.position.m_X + w.m_X, pi.position.m_Y + w.m_Y, pi.position.m_Z + w.m_Z);
    return true;
}
void VehicleLaunchWatch(float dt, const std::vector<PlacedInstance>& placedRef)
{
    if (dt <= 0.0f) return;
    for (size_t vi = 0; vi < g_vehicles.size(); ++vi)
    {
        VehicleState& v = g_vehicles[vi];
        if (!v.alive || v.placedIndex >= placedRef.size()) { v.wdValid = false; continue; }
        const PlacedInstance& pi = placedRef[v.placedIndex];
        if (!v.wdValid) { v.wdPos = pi.position; v.wdValid = true; continue; }
        const float dx = pi.position.m_X - v.wdPos.m_X, dy = pi.position.m_Y - v.wdPos.m_Y, dz = pi.position.m_Z - v.wdPos.m_Z;
        const float d = sqrtf(dx * dx + dy * dy + dz * dz);
        auto dit = g_vehicleClassDefs.find(v.cls);
        float top = 12.0f;
        if (dit != g_vehicleClassDefs.end())
        {
            const VehicleClassDef& d2 = dit->second;
            const float drive = (d2.label == "walker" || d2.label == "commandwalker") ? d2.WalkDriveSpeed() : d2.forwardSpeed;
            top = fmaxf(top, fmaxf(drive, d2.forwardSpeed));
            top = fmaxf(top, fmaxf(d2.walkMaxSpeed, fmaxf(d2.boostSpeed, d2.midSpeed)));
        }
        const float cap = (top * 1.25f + 9.8f) * dt;
        if (d > cap)
        {
            static float s_lastLog = -100.0f; static float s_clock = 0.0f;
            s_clock += dt;
            if (s_clock - s_lastLog > 1.0f)
            {
                s_lastLog = s_clock;
                checkpointf("VEH LAUNCH #%u \"%s\" moved %.2f m in one frame (%.1f m/s) at (%.1f,%.1f,%.1f) pilot %d",
                            (unsigned)vi, v.cls.c_str(), d, d / dt, pi.position.m_X, pi.position.m_Y, pi.position.m_Z, v.pilot);
            }
        }
        v.wdPos = pi.position;
    }
}

void UpdateVehiclePoses(float dt, const Vector3& camPos, std::vector<ModelData>& uniqueModels, const std::vector<PlacedInstance>& placedRef)
{
    if (g_ballGunnerDbg) g_ballGunnerMountSeat = -1;
    static float s_vpClock = 0.0f;
    for (size_t vi = 0; vi < g_vehicles.size(); ++vi)
    {
        VehicleState& v = g_vehicles[vi];
        if ((!v.alive && v.walkDeathSec < 0.0f) || v.poseModel >= uniqueModels.size() || v.placedIndex >= placedRef.size()) continue;
        const Vector3& p = placedRef[v.placedIndex].position;
        const float cdx = p.m_X - camPos.m_X, cdz = p.m_Z - camPos.m_Z;
        if (g_vehPoseOldDbg && cdx * cdx + cdz * cdz > 120.0f * 120.0f) continue;
        auto dit = g_vehicleClassDefs.find(v.cls);
        if (dit == g_vehicleClassDefs.end()) continue;
        const VehicleClassDef& d = dit->second;
        if (!d.poses.empty())
        {
            const Vector3 f = GetForward(v.yaw, 0.0f), r = GetRight(v.yaw);
            const float vf = v.driveVelX * f.m_X + v.driveVelZ * f.m_Z;
            const float vr = v.driveVelX * r.m_X + v.driveVelZ * r.m_Z;
            const int turn = (v.turnVel > 0.3f) ? -1 : (v.turnVel < -0.3f ? 1 : 0);
            int frame = 4;
            if (vf > 0.5f)       frame = 1 + turn;
            else if (vf < -0.5f) frame = 7 + turn;
            else if (vr > 0.5f)  frame = 5;
            else if (vr < -0.5f) frame = 3;
            else if (turn != 0)  frame = 1 + turn;
            const List<Bone>& want = d.poses[(size_t)frame];
            const float k = fminf(1.0f, 4.0f * dt);
            for (size_t b = 0; b < v.poseBones.Size() && b < want.Size(); ++b)
            {
                v.poseBones[b].m_Rotation = QuatSlerp(v.poseBones[b].m_Rotation, want[b].m_Rotation, k);
                const Vector3& a = v.poseBones[b].m_Position; const Vector3& c = want[b].m_Position;
                v.poseBones[b].m_Position = Vector3(a.m_X + (c.m_X - a.m_X) * k, a.m_Y + (c.m_Y - a.m_Y) * k, a.m_Z + (c.m_Z - a.m_Z) * k);
            }
        }
        if (d.hasFlyTakeoff && d.flyTakeoff.frames > 0)
        {
            typedef VehicleClassDef VD;
            const VD::WalkClip& clip = d.flyTakeoff;
            const float fr = fmaxf(0.0f, fminf((float)clip.frames - 1.0f, (float)(clip.frames - 1) * v.flyFrac));
            const uint32_t f0 = (uint32_t)fr, f1 = (f0 + 1 < clip.frames) ? f0 + 1 : f0;
            const float t = fr - (float)f0;
            const size_t nb = v.poseBones.Size();
            if (clip.rot.size() >= (size_t)clip.frames * nb)
                for (size_t b = 0; b < nb; ++b)
                {
                    v.poseBones[b].m_Rotation = QuatSlerp(clip.rot[(size_t)f0 * nb + b], clip.rot[(size_t)f1 * nb + b], t);
                    const Vector3& a = clip.pos[(size_t)f0 * nb + b]; const Vector3& e = clip.pos[(size_t)f1 * nb + b];
                    v.poseBones[b].m_Position = Vector3(a.m_X + (e.m_X - a.m_X) * t, a.m_Y + (e.m_Y - a.m_Y) * t, a.m_Z + (e.m_Z - a.m_Z) * t);
                }
            if ((int)vi == g_playerVehicle)
            {
                static float s_fyT = 0.0f; s_fyT += dt;
                if (s_fyT >= 0.5f)
                {
                    s_fyT = 0.0f;
                    checkpointf("SPACEVEH flyer anim \"%s\": state %d frac %.2f -> clip \"takeoff\" frame %.1f/%.0f (%u bones)",
                                v.cls.c_str(), v.flyState, v.flyFrac, fr, (float)(clip.frames - 1), (unsigned)nb);
                }
            }
            else if (v.flyAnimLogN < 3)
            {
                const int nowF = (int)fr;
                if (nowF > 0 && (v.flyAnimLogN == 0 || nowF >= v.flyAnimLogFrame + 4))
                {
                    ++v.flyAnimLogN; v.flyAnimLogFrame = nowF;
                    checkpointf("SPACEVEH flyer anim \"%s\": state %d frac %.2f -> clip \"takeoff\" frame %d/%.0f",
                                v.cls.c_str(), v.flyState, v.flyFrac, nowF, (float)(clip.frames - 1));
                }
            }
        }
        if (d.hasWalk)
        {
            typedef VehicleClassDef VD;
            const Vector3 f = GetForward(v.yaw, 0.0f), r = GetRight(v.yaw);
            const float vf = v.driveVelX * f.m_X + v.driveVelZ * f.m_Z, vr = v.driveVelX * r.m_X + v.driveVelZ * r.m_Z;
            const float spd = sqrtf(vf * vf + vr * vr);
            const bool moving = spd > 0.3f;
            const bool turning = !moving && fabsf(v.turnVel) > 0.1f;
            int& c = v.walkClip;
            const float maxSpd = (g_walkStrideCapDbg || g_taunRateOldDbg)
                ? fmaxf(0.5f, (d.walkStrideSpeed > 0.1f) ? d.walkStrideSpeed : d.walkMaxSpeed)
                : fmaxf(0.5f, (d.walkClipSpeed > 0.1f) ? d.walkClipSpeed : (d.walkStrideSpeed > 0.1f) ? d.walkStrideSpeed : d.walkMaxSpeed);
            const bool stepClip = (c == VD::WALK_L_TO_R || c == VD::WALK_R_TO_L || c == VD::WALK_IDLE_TO_L);
            const float rate = stepClip ? (g_walkStrideCapDbg ? fmaxf(0.4f, fminf(1.5f, spd / maxSpd)) : fmaxf(0.5f, fminf(4.0f, spd / maxSpd))) * (vf < -0.2f ? -1.0f : 1.0f) : 1.0f;
            v.walkFrame += 30.0f * dt * rate;
            v.walkRate = rate;
            if (!v.alive) { c = VD::WALK_DEATH; v.walkFrame = fminf(v.walkFrame, fmaxf(0.0f, (float)d.walk[c].frames - 1.0f)); }
            const float nf = (float)d.walk[c].frames;
            auto go = [&](int next) { c = next; v.walkFrame = (rate < 0.0f && (next == VD::WALK_L_TO_R || next == VD::WALK_R_TO_L)) ? (float)d.walk[next].frames - 1.0f : 0.0f; };
            const bool ended = (nf <= 0.0f) || v.walkFrame >= nf - 1.0f || v.walkFrame < 0.0f;
            if (c != VD::WALK_DEATH) switch (c)
            {
            case VD::WALK_IDLE: case VD::WALK_TURN_L: case VD::WALK_TURN_R:
                if (moving) go(d.walk[VD::WALK_IDLE_TO_L].frames ? VD::WALK_IDLE_TO_L : VD::WALK_L_TO_R);
                else if (turning) { const int t = (v.turnVel > 0.0f) ? VD::WALK_TURN_L : VD::WALK_TURN_R;
                                    if (c != t && d.walk[t].frames) go(t); else if (ended) v.walkFrame = 0.0f; }
                else if (c != VD::WALK_IDLE) go(VD::WALK_IDLE);
                else if (ended) v.walkFrame = 0.0f;
                break;
            case VD::WALK_IDLE_TO_L: if (ended) go(VD::WALK_L_TO_R); break;
            case VD::WALK_L_TO_R: if (ended) go(moving ? VD::WALK_R_TO_L : (d.walk[VD::WALK_R_TO_IDLE].frames ? VD::WALK_R_TO_IDLE : VD::WALK_IDLE)); break;
            case VD::WALK_R_TO_L: if (ended) go(moving ? VD::WALK_L_TO_R : (d.walk[VD::WALK_L_TO_IDLE].frames ? VD::WALK_L_TO_IDLE : VD::WALK_IDLE)); break;
            default: if (ended) go(moving ? VD::WALK_IDLE_TO_L : VD::WALK_IDLE); break;
            }
            const VD::WalkClip& clip = d.walk[c];
            if (clip.frames > 0)
            {
                const float fr = fmaxf(0.0f, fminf((float)clip.frames - 1.0f, v.walkFrame));
                const uint32_t f0 = (uint32_t)fr, f1 = (f0 + 1 < clip.frames) ? f0 + 1 : f0;
                const float t = fr - (float)f0;
                const size_t nb = v.poseBones.Size();
                if (clip.rot.size() >= (size_t)clip.frames * nb)
                    for (size_t b = 0; b < nb; ++b)
                    {
                        v.poseBones[b].m_Rotation = QuatSlerp(clip.rot[f0 * nb + b], clip.rot[f1 * nb + b], t);
                        const Vector3& a = clip.pos[f0 * nb + b]; const Vector3& e = clip.pos[f1 * nb + b];
                        v.poseBones[b].m_Position = Vector3(a.m_X + (e.m_X - a.m_X) * t, a.m_Y + (e.m_Y - a.m_Y) * t, a.m_Z + (e.m_Z - a.m_Z) * t);
                    }
                const ModelData& wm = uniqueModels[v.poseModel];
                auto isAimNode = [](const char* bn) { return strncasecmp(bn, "aimer_", 6) == 0 || strncasecmp(bn, "barrel_", 7) == 0 || strncasecmp(bn, "turret_", 7) == 0; };
                auto underAimNode = [&](size_t b) {
                    std::string par = wm.bindBones[b].m_Parent.Buffer();
                    for (int guard = 0; !par.empty() && guard < 32; ++guard)
                    {
                        size_t pi = SIZE_MAX;
                        for (size_t k = 0; k < wm.bindBones.Size(); ++k) if (strcasecmp(wm.bindBones[k].m_BoneName.Buffer(), par.c_str()) == 0) { pi = k; break; }
                        if (pi == SIZE_MAX) return false;
                        if (isAimNode(wm.bindBones[pi].m_BoneName.Buffer())) return true;
                        par = wm.bindBones[pi].m_Parent.Buffer();
                    }
                    return false; };
                for (size_t b = 0; b < v.poseBones.Size() && b < wm.bindBones.Size(); ++b)
                {
                    if (underAimNode(b)) { v.poseBones[b].m_Rotation = wm.bindBones[b].m_Rotation; v.poseBones[b].m_Position = wm.bindBones[b].m_Position; }
                    else if (isAimNode(v.poseBones[b].m_BoneName.Buffer())) v.poseBones[b].m_Rotation = wm.bindBones[b].m_Rotation;
                }
            }
        }
        if (d.hasWalk)
        {
            const std::vector<BoneWorldTransform> bw = ComputeBoneWorldTransforms(v.poseBones);
            float fmin = 1e9f;
            v.nFeet = 0;
            for (size_t b = 0; b < v.poseBones.Size() && b < bw.size(); ++b)
            {
                std::string bn = v.poseBones[b].m_BoneName.Buffer();
                for (char& ch : bn) ch = (char)tolower((unsigned char)ch);
                if (bn.find("foot") != std::string::npos || bn.find("toe") != std::string::npos)
                {
                    fmin = fminf(fmin, bw[b].position.m_Y);
                    if (v.nFeet < 6) v.feet[v.nFeet++] = bw[b].position;
                }
            }
            v.footMinY = fmin;
        }
        if (!d.wheels.empty())
        {
            const Vector3 f = GetForward(v.yaw, 0.0f);
            const float vf = v.driveVelX * f.m_X + v.driveVelZ * f.m_Z;
            for (SegmentData& sd : uniqueModels[v.poseModel].segments)
                for (const VehicleClassDef::Wheel& w : d.wheels)
                    if (!w.tag.empty() && strcasecmp(sd.tag.c_str(), w.tag.c_str()) == 0)
                    {
                        sd.uvOffU = fmodf(sd.uvOffU + dt * (vf * w.velU + v.turnVel * w.omU), 1.0f);
                        sd.uvOffV = fmodf(sd.uvOffV + dt * (vf * w.velV + v.turnVel * w.omV), 1.0f);
                    }
        }
        List<Bone> bones = v.poseBones;
        const ModelData& bm = uniqueModels[v.poseModel];
        for (size_t g = 0; g < d.gunSeats.size() && g < (size_t)MAX_GUN_SEATS; ++g)
        {
            const VehicleClassDef::GunSeat& gs = d.gunSeats[g];
            for (size_t b = 0; b < bones.Size() && b < bm.bindBones.Size(); ++b)
            {
                const char* bn = bones[b].m_BoneName.Buffer();
                if (!gs.turretNode.empty())
                {
                    if (strcasecmp(bn, gs.turretNode.c_str()) == 0)
                    {
                        const Vector4 qy(0.0f, sinf(v.gunYaw[g] * 0.5f), 0.0f, cosf(v.gunYaw[g] * 0.5f));
                        const Vector4 qAim = g_laatBallPitchOldDbg ? qy : SeatMountQuat(v, gs, (int)g);
                        bones[b].m_Rotation = TurretBindIsPureYaw(bm.bindBones[b].m_Rotation) ? qAim
                                            : QuatNormalize4(QuatMultiply(bm.bindBones[b].m_Rotation, qAim));
                        if (g_ballGunnerDbg && (int)vi == g_playerVehicle && g_playerSeat == (int)g + 1)
                        { g_ballGunnerMountQ = bones[b].m_Rotation; g_ballGunnerMountSeat = (int)g + 1; }
                    }
                    else if (!gs.weapon.aimers.empty() && strcasecmp(bn, gs.weapon.aimers[0].c_str()) == 0)
                    {
                        const float ap = g_seatTiltOldDbg || g_laatBallPitchOldDbg ? v.gunPitch[g] : v.gunPitch[g] - SeatMountPitch(v, gs, (int)g);
                        const Vector4 qx(sinf(-ap * 0.5f), 0.0f, 0.0f, cosf(-ap * 0.5f));
                        bones[b].m_Rotation = QuatNormalize4(QuatMultiply(bm.bindBones[b].m_Rotation, qx));
                    }
                    continue;
                }
                for (const VehicleClassDef::GunSeat::Aimer& a : gs.aimers)
                    if (!a.node.empty() && strcasecmp(bn, a.node.c_str()) == 0)
                    {
                        float yo, po; SeatAimerOffsets(gs, a, v.gunYaw[g], v.gunPitch[g], yo, po);
                        const Vector4 qy(0.0f, sinf(yo * 0.5f), 0.0f, cosf(yo * 0.5f));
                        const Vector4 qx(sinf(-po * 0.5f), 0.0f, 0.0f, cosf(-po * 0.5f));
                        bones[b].m_Rotation = QuatNormalize4(QuatMultiply(QuatMultiply(bm.bindBones[b].m_Rotation, qy), qx));
                    }
            }
        }
        ReskinModelFromBones(uniqueModels[v.poseModel], bones, 0, nullptr, nullptr);
        if (g_laatBallDbg && (int)vi == g_playerVehicle)
        {
            static float s_lbPoseT = 0.0f; s_lbPoseT += dt;
            if (s_lbPoseT >= 0.25f)
            {
                s_lbPoseT = 0.0f;
                static Vector4 s_lbLastQ[2]; static bool s_lbHaveQ[2] = { false, false };
                for (size_t g2 = 0; g2 < d.gunSeats.size() && g2 < (size_t)MAX_GUN_SEATS; ++g2)
                {
                    const VehicleClassDef::GunSeat& gs2 = d.gunSeats[g2];
                    if (gs2.turretNode.empty()) continue;
                    int bi = -1;
                    for (size_t b = 0; b < bm.bindBones.Size() && b < bones.Size(); ++b)
                        if (strcasecmp(bm.bindBones[b].m_BoneName.Buffer(), gs2.turretNode.c_str()) == 0) { bi = (int)b; break; }
                    if (bi < 0) { checkpointf("LAATBALL ball seat %d: node \"%s\" is not in the model's skeleton", (int)g2 + 1, gs2.turretNode.c_str()); continue; }
                    Vector3 c(0.0f, 0.0f, 0.0f); int n = 0;
                    Vector3 vmin(1e9f, 1e9f, 1e9f), vmax(-1e9f, -1e9f, -1e9f);
                    for (const SegmentData& sd2 : uniqueModels[v.poseModel].segments)
                    {
                        if (sd2.verts == nullptr || sd2.vertexBoneIndices == nullptr) continue;
                        for (uint32_t vv = 0; vv < sd2.vCount; ++vv)
                            if (sd2.vertexBoneIndices[vv] == (uint8_t)bi)
                            {
                                c.m_X += sd2.verts[vv].m_X; c.m_Y += sd2.verts[vv].m_Y; c.m_Z += sd2.verts[vv].m_Z; ++n;
                                vmin.m_X = fminf(vmin.m_X, sd2.verts[vv].m_X); vmin.m_Y = fminf(vmin.m_Y, sd2.verts[vv].m_Y); vmin.m_Z = fminf(vmin.m_Z, sd2.verts[vv].m_Z);
                                vmax.m_X = fmaxf(vmax.m_X, sd2.verts[vv].m_X); vmax.m_Y = fmaxf(vmax.m_Y, sd2.verts[vv].m_Y); vmax.m_Z = fmaxf(vmax.m_Z, sd2.verts[vv].m_Z);
                            }
                    }
                    const Vector4& q = bones[(size_t)bi].m_Rotation;
                    if (g2 < 2 && s_lbHaveQ[g2]
                        && fabsf(q.m_X - s_lbLastQ[g2].m_X) + fabsf(q.m_Y - s_lbLastQ[g2].m_Y)
                         + fabsf(q.m_Z - s_lbLastQ[g2].m_Z) + fabsf(q.m_W - s_lbLastQ[g2].m_W) < 0.005f) continue;
                    if (g2 < 2) { s_lbLastQ[g2] = q; s_lbHaveQ[g2] = true; }
                    const Vector3 az = QuatRotateVector(q, Vector3(0.0f, 0.0f, 1.0f));
                    checkpointf("LAATBALL ball seat %d \"%s\" bone %d | seat yaw %.1f pitch %.1f | bone quat (%.3f,%.3f,%.3f,%.3f) aimZ (%.2f,%.2f,%.2f) | %d driven vert(s)%s centroid (%.2f,%.2f,%.2f) box (%.2f..%.2f, %.2f..%.2f, %.2f..%.2f)",
                                (int)g2 + 1, gs2.turretNode.c_str(), bi, v.gunYaw[g2] * 57.29578f, v.gunPitch[g2] * 57.29578f,
                                q.m_X, q.m_Y, q.m_Z, q.m_W, az.m_X, az.m_Y, az.m_Z, n, n == 0 ? " (NONE - the node poses no geometry!)" : "",
                                n ? c.m_X / (float)n : 0.0f, n ? c.m_Y / (float)n : 0.0f, n ? c.m_Z / (float)n : 0.0f,
                                n ? vmin.m_X : 0.0f, n ? vmax.m_X : 0.0f, n ? vmin.m_Y : 0.0f, n ? vmax.m_Y : 0.0f, n ? vmin.m_Z : 0.0f, n ? vmax.m_Z : 0.0f);
                }
            }
        }
        static std::set<size_t> s_logged;
        if (s_logged.count(vi) == 0 && !d.wheels.empty())
        {
            int tagged = 0;
            for (const SegmentData& sd : uniqueModels[v.poseModel].segments)
                for (const VehicleClassDef::Wheel& w : d.wheels) if (strcasecmp(sd.tag.c_str(), w.tag.c_str()) == 0) ++tagged;
            checkpointf("M444 vehicle #%u \"%s\": %u wheel section(s), %d tagged segment(s)", (unsigned)vi, v.cls.c_str(), (unsigned)d.wheels.size(), tagged);
        }
        if (s_logged.insert(vi).second)
            checkpointf("M442 vehicle #%u \"%s\" posed: clone model %u gpuSkin %d palette %u bones %u", (unsigned)vi, v.cls.c_str(),
                (unsigned)v.poseModel, (int)uniqueModels[v.poseModel].gpuSkin, (unsigned)uniqueModels[v.poseModel].bonePalette.size(), (unsigned)bones.Size());
    }
    if (g_poseDump)
    {
        s_vpClock += dt;
        if (s_vpClock >= 1.0f)
        {
            s_vpClock = 0.0f;
            static std::map<size_t, float> s_lastWF;
            uint32_t anim = 0, far = 0, farMoving = 0, farAdvanced = 0;
            float farMax = 0.0f;
            std::string farList;
            for (size_t vi = 0; vi < g_vehicles.size(); ++vi)
            {
                const VehicleState& v = g_vehicles[vi];
                if ((!v.alive && v.walkDeathSec < 0.0f) || v.poseModel >= uniqueModels.size() || v.placedIndex >= placedRef.size()) continue;
                auto dIt = g_vehicleClassDefs.find(v.cls);
                if (dIt == g_vehicleClassDefs.end() || (!dIt->second.hasWalk && !dIt->second.hasFlyTakeoff)) continue;
                ++anim;
                const Vector3& p = placedRef[v.placedIndex].position;
                const float d = sqrtf((p.m_X - camPos.m_X) * (p.m_X - camPos.m_X) + (p.m_Z - camPos.m_Z) * (p.m_Z - camPos.m_Z));
                if (d <= 120.0f) continue;
                ++far;
                if (sqrtf(v.driveVelX * v.driveVelX + v.driveVelZ * v.driveVelZ) > 0.3f || v.flyFrac > 0.0f) ++farMoving;
                auto it = s_lastWF.find(vi);
                if (it == s_lastWF.end()) s_lastWF[vi] = v.walkFrame;
                else
                {
                    if (fabsf(it->second - v.walkFrame) > 1e-4f) ++farAdvanced;
                    it->second = v.walkFrame;
                }
                if (d > farMax) { farMax = d; }
                if (farList.size() < 220)
                {
                    char b[96]; snprintf(b, sizeof b, "%s#%u %.0fm clip%d f%.1f", v.cls.c_str(), (unsigned)vi, d, v.walkClip, v.walkFrame);
                    farList += (farList.empty() ? "" : ", ") + std::string(b);
                }
            }
            checkpointf("POSEDUMP VEHICLES clip-animated %u alive, beyond 120 m %u (moving/flying %u), of those clip clock ADVANCED %u | farthest %.0f m%s%s",
                        anim, far, farMoving, farAdvanced, farMax, farList.empty() ? "" : " | ", farList.c_str());
        }
    }
}

bool DriverSeatWorld(const VehicleState& v, const VehicleClassDef& d, const std::vector<ModelData>& uniqueModels,
                            const std::vector<PlacedInstance>& placedRef, Vector3& outPos)
{
    if (d.drvPilotPosition.empty() || v.placedIndex >= placedRef.size()) return false;
    const PlacedInstance& pi = placedRef[v.placedIndex];
    if (pi.modelIndex >= uniqueModels.size()) return false;
    Vector3 local; bool have = false;
    Vector3 bindLocal; bool haveBind = false;
    for (const auto& nd : uniqueModels[pi.modelIndex].nodes)
        if (strcasecmp(nd.first.c_str(), d.drvPilotPosition.c_str()) == 0) { bindLocal = nd.second; haveBind = true; break; }
    if (!g_taunSeatStaticDbg)
    {
        const bool animate = (v.pilot < 0) || g_taunAiSeatDbg;
        if (animate)
            for (size_t b = 0; b < v.poseBones.Size(); ++b)
                if (strcasecmp(v.poseBones[b].m_BoneName.Buffer(), d.drvPilotPosition.c_str()) == 0)
                {
                    const std::vector<BoneWorldTransform> bw = ComputeBoneWorldTransforms(v.poseBones);
                    if (b < bw.size()) { local = bw[b].position; have = true; }
                    break;
                }
    }
    if (!have)
    {
        if (!haveBind) return false;
        local = bindLocal;
    }
    const Vector3 w = QuatRotateVector(pi.rotation, local);
    outPos = Vector3(pi.position.m_X + w.m_X, pi.position.m_Y + w.m_Y, pi.position.m_Z + w.m_Z);
    static std::set<std::string> s_seatLogged;
    if (s_seatLogged.insert(v.cls).second)
        checkpointf("TAUNRIDER seat \"%s\" node %s local (%.2f %.2f %.2f) bind (%.2f %.2f %.2f)", v.cls.c_str(), d.drvPilotPosition.c_str(),
                    local.m_X, local.m_Y, local.m_Z, bindLocal.m_X, bindLocal.m_Y, bindLocal.m_Z);
    if (g_taunRideDbg && haveBind)
    {
        static int s_tr = 0;
        if ((s_tr++ % 30) == 0)
            checkpointf("TAUNRIDE \"%s\" t=%d anim (%.3f %.3f %.3f) bind (%.3f %.3f %.3f) d (%.3f %.3f %.3f) walk %d@%.2f pose %u pilot %d pveh %d",
                        v.cls.c_str(), s_tr / 30, local.m_X, local.m_Y, local.m_Z, bindLocal.m_X, bindLocal.m_Y, bindLocal.m_Z,
                        local.m_X - bindLocal.m_X, local.m_Y - bindLocal.m_Y, local.m_Z - bindLocal.m_Z,
                        v.walkClip, v.walkFrame, (unsigned)v.poseBones.Size(), v.pilot, g_playerVehicle);
    }
    return true;
}

Vector4 GunnerSeatRotation(const VehicleState& v, int seat1, const std::vector<PlacedInstance>& placedRef)
{
    const float gy = v.gunYaw[seat1 - 1];
    Vector4 qy(0.0f, sinf(gy * 0.5f), 0.0f, cosf(gy * 0.5f));
    if (!g_seatTiltOldDbg)
    {
        auto dit = g_vehicleClassDefs.find(v.cls);
        if (dit != g_vehicleClassDefs.end() && (size_t)seat1 <= dit->second.gunSeats.size())
            qy = SeatMountQuat(v, dit->second.gunSeats[(size_t)seat1 - 1], seat1 - 1);
    }
    return QuatNormalize4(QuatMultiply(placedRef[v.placedIndex].rotation, qy));
}
void SyncVehicleRiders(const std::vector<ModelData>& uniqueModels, std::vector<PlacedInstance>& placedRef)
{
    for (VehicleState& v : g_vehicles)
    {
        if (!v.alive || v.pilot < 0 || (size_t)v.pilot >= g_aiUnits.size() || v.placedIndex >= placedRef.size()) continue;
        auto dit = g_vehicleClassDefs.find(v.cls);
        if (dit == g_vehicleClassDefs.end() || dit->second.drvPilotPosition.empty()) continue;
        const AIUnitState& au = g_aiUnits[(size_t)v.pilot];
        if (au.placedIndex >= placedRef.size()) continue;
        PlacedInstance& rpi = placedRef[au.placedIndex];
        Vector3 seat;
        if (dit->second.isTurret && !dit->second.gunSeats.empty())
        {
            const bool seatShown = dit->second.gunSeats[0].pilotExposed || g_seatVisOldDbg;
            rpi.riderVisible = seatShown && GunnerSeatWorld(v, dit->second, 1, uniqueModels, placedRef, seat);
            rpi.riderExposed = rpi.riderVisible;
            if (rpi.riderVisible)
            {
                rpi.position = seat; rpi.rotation = GunnerSeatRotation(v, 1, placedRef);
                const VehicleClassDef::GunSeat& gs = dit->second.gunSeats[0];
                if (au.placedIndex < 4096)
                    g_riderClipByPlaced[au.placedIndex] = !gs.pilot9Pose.empty() ? CRC::CalcLowerCRC(("human_" + gs.pilot9Pose).c_str()) : ANIM_MINIGUN_9POSE;
            }
            continue;
        }
        const bool drvHide = !dit->second.drvPilotExposed && !g_pilotExposeOldDbg && !g_seatVisOldDbg;
        rpi.riderVisible = !drvHide && DriverSeatWorld(v, dit->second, uniqueModels, placedRef, seat);
        rpi.riderExposed = rpi.riderVisible && !drvHide;
        if (rpi.riderVisible)
        {
            rpi.position = seat; rpi.rotation = placedRef[v.placedIndex].rotation;
            if (au.placedIndex < 4096 && !dit->second.drvPilotAnimation.empty())
                g_riderClipByPlaced[au.placedIndex] = CRC::CalcLowerCRC(("human_" + dit->second.drvPilotAnimation).c_str());
        }
    }
    for (VehicleState& v : g_vehicles)
        for (int g = 0; g < MAX_GUN_SEATS; ++g)
        {
            if (!v.alive || v.gunner[g] < 0 || (size_t)v.gunner[g] >= g_aiUnits.size() || v.placedIndex >= placedRef.size()) continue;
            auto dit = g_vehicleClassDefs.find(v.cls);
            if (dit == g_vehicleClassDefs.end() || (size_t)g >= dit->second.gunSeats.size()) continue;
            const AIUnitState& au = g_aiUnits[(size_t)v.gunner[g]];
            if (au.placedIndex >= placedRef.size()) continue;
            PlacedInstance& rpi = placedRef[au.placedIndex];
            Vector3 seat;
            const VehicleClassDef::GunSeat& gs = dit->second.gunSeats[(size_t)g];
            const bool seatShown = gs.pilotExposed || g_seatVisOldDbg;
            rpi.riderVisible = seatShown && GunnerSeatWorld(v, dit->second, g + 1, uniqueModels, placedRef, seat);
            rpi.riderExposed = rpi.riderVisible && !g_riderExposeOldDbg;
            if (rpi.riderVisible)
            {
                rpi.position = seat; rpi.rotation = GunnerSeatRotation(v, g + 1, placedRef);
                if (au.placedIndex < 4096)
                {
                    g_riderClipByPlaced[au.placedIndex] = !gs.pilotAnimation.empty() ? CRC::CalcLowerCRC(("human_" + gs.pilotAnimation).c_str())
                                                        : !gs.pilot9Pose.empty() ? CRC::CalcLowerCRC(("human_" + gs.pilot9Pose).c_str()) : ANIM_MINIGUN_9POSE;
                }
            }
            else rpi.position = placedRef[v.placedIndex].position;
        }
}
