
#include "port_state.h"
#include "melee_ai.h"
#include <map>
#include <algorithm>

void MeleeSplitAnim(const std::string& clip, AnimPosture& posture, std::string& anim)
{
    posture = AP_STAND; anim = clip;
    for (int p = 0; p < AP_POSTURE_COUNT; ++p)
    {
        const size_t n = strlen(kAnimPostureName[p]);
        if (clip.size() > n + 1 && strncmp(clip.c_str(), kAnimPostureName[p], n) == 0 && clip[n] == '_')
        { posture = (AnimPosture)p; anim = clip.substr(n + 1); }
    }
}

const ResolvedAnim* MeleeClipFor(const std::string& character, const WeaponStats& w, const MeleeState& st)
{
    AnimPosture posture; std::string anim;
    MeleeSplitAnim(st.anim, posture, anim);

    for (const char* suf : { "_upper", "_lower" })
    {
        if (g_meleePrevOld) break;
        const size_t n = strlen(suf);
        if (anim.size() > n && anim.compare(anim.size() - n, n, suf) == 0) { anim.erase(anim.size() - n); break; }
    }
    const LayeredAnim& la = ResolveSoldierAnimForCharacter(ACAT_WEAPON, character.empty() ? nullptr : character.c_str(),
                                                           AnimWeaponTypeForWeapon(w), posture, anim.c_str());
    const ResolvedAnim& c = PickSingleLayerClip(la);
    return (la.valid && c.valid && c.frames > 0) ? &c : nullptr;
}

static bool MeleeBodyBone(const ModelData& body, const std::string& bone, BoneWorldTransform& out)
{
    if (bone.empty() || strcasecmp(bone.c_str(), "hp_weapons") == 0) { if (!body.hpWeaponsValid) return false; out = body.hpWeapons; return true; }
    if (strcasecmp(bone.c_str(), "bone_l_hand") == 0) { if (!body.lHandValid) return false; out = body.lHand; return true; }
    if (GrievOldToken()) return false;
    const uint32_t crc = CRC::CalcLowerCRC(bone.c_str());
    for (const ModelData::WantBone& wb : body.wantBones) if (wb.crc == crc) { if (!wb.valid) return false; out = wb.xf; return true; }
    ModelData::WantBone wb; wb.crc = crc; body.wantBones.push_back(wb);
    return false;
}

bool MeleeHiltPose(const PlacedInstance& pi, const ModelData& body, const std::string& bone, Vector3& outPos, Vector4& outRot)
{
    BoneWorldTransform b;
    if (!MeleeBodyBone(body, bone, b)) return false;
    const Vector3 off = QuatRotateVector(pi.rotation, b.position);
    outPos = Vector3(pi.position.m_X + off.m_X, pi.position.m_Y + off.m_Y, pi.position.m_Z + off.m_Z);
    outRot = QuatMultiply(pi.rotation, b.rotation);
    return true;
}
static bool MeleeEdgeWorld(const PlacedInstance& pi, const ModelData& body, const ModelData* wmd,
                           const MeleeEdge& e, Vector3& outP, Vector3& outD, float& outLen)
{

    if (!e.modelName.empty())
    {
        BoneWorldTransform hand;
        if (e.firePoint.empty() || !MeleeBodyBone(body, e.attachBone.empty() ? std::string("bone_l_hand") : e.attachBone, hand)) return false;
        const Vector3 tip = QuatRotateVector(hand.rotation, e.offPos);
        outP = Vector3(pi.position.m_X + QuatRotateVector(pi.rotation, hand.position).m_X + QuatRotateVector(pi.rotation, tip).m_X,
                       pi.position.m_Y + QuatRotateVector(pi.rotation, hand.position).m_Y + QuatRotateVector(pi.rotation, tip).m_Y,
                       pi.position.m_Z + QuatRotateVector(pi.rotation, hand.position).m_Z + QuatRotateVector(pi.rotation, tip).m_Z);
        outD = QuatRotateVector(QuatMultiply(pi.rotation, hand.rotation), e.offDir);
        const float l = sqrtf(outD.m_X * outD.m_X + outD.m_Y * outD.m_Y + outD.m_Z * outD.m_Z);
        if (l < 1e-4f) return false;
        outD = Vector3(outD.m_X / l, outD.m_Y / l, outD.m_Z / l);
        outLen = e.length;
        return true;
    }

    BoneWorldTransform grip0;
    if (wmd == nullptr || e.firePoint.empty() || !e.bone.empty() || !MeleeBodyBone(body, e.attachBone, grip0)) return false;
    bool found = false;
    Vector3 hpPos(0.0f, 0.0f, 0.0f);
    Vector4 hpRot(0.0f, 0.0f, 0.0f, 1.0f);
    for (size_t i = 0; i < wmd->hardpoints.size(); ++i)
        if (strcasecmp(wmd->hardpoints[i].first.c_str(), e.firePoint.c_str()) == 0)
        {
            hpPos = wmd->hardpoints[i].second;
            if (i < wmd->hardpointRot.size()) hpRot = wmd->hardpointRot[i];
            found = true;
            break;
        }
    if (!found) return false;
    const Vector4 weaponRot = QuatMultiply(pi.rotation, grip0.rotation);
    const Vector3 grip = QuatRotateVector(pi.rotation, grip0.position);
    const Vector3 tip = QuatRotateVector(weaponRot, hpPos);
    outP = Vector3(pi.position.m_X + grip.m_X + tip.m_X, pi.position.m_Y + grip.m_Y + tip.m_Y, pi.position.m_Z + grip.m_Z + tip.m_Z);
    outD = QuatRotateVector(QuatMultiply(weaponRot, hpRot), Vector3(0.0f, 0.0f, 1.0f));
    const float l = sqrtf(outD.m_X * outD.m_X + outD.m_Y * outD.m_Y + outD.m_Z * outD.m_Z);
    if (l < 1e-4f) return false;
    outD = Vector3(outD.m_X / l, outD.m_Y / l, outD.m_Z / l);
    outLen = e.length;
    return true;
}

static const MeleeEdge* MeleePrimaryEdge(const WeaponStats& w)
{
    for (const MeleeEdge& e : w.saberEdges) if (!e.texture.empty() && e.bone.empty()) return &e;
    return w.saberEdges.empty() ? nullptr : &w.saberEdges[0];
}

static bool MeleeOldBlade(const PlacedInstance& pi, const ModelData& body, const ModelData* wmd, const WeaponStats& w,
                          Vector3& outP, Vector3& outD, float& outLen);
bool MeleeBladeWorld(const PlacedInstance& pi, const ModelData& body, const ModelData* wmd, const WeaponStats& w,
                            Vector3& outP, Vector3& outD)
{
    if (SaberOldToken()) { float len = 0.0f; return MeleeOldBlade(pi, body, wmd, w, outP, outD, len); }
    const MeleeEdge* e = MeleePrimaryEdge(w);
    float len = 0.0f;
    return e != nullptr && MeleeEdgeWorld(pi, body, wmd, *e, outP, outD, len);
}

static bool MeleeOldBlade(const PlacedInstance& pi, const ModelData& body, const ModelData* wmd, const WeaponStats& w,
                          Vector3& outP, Vector3& outD, float& outLen)
{
    if (!body.hpWeaponsValid || wmd == nullptr || !wmd->hpFireValid) return false;
    Vector4 fireRot(0.0f, 0.0f, 0.0f, 1.0f);
    for (size_t i = 0; i < wmd->hardpoints.size() && i < wmd->hardpointRot.size(); ++i)
        if (strcasecmp(wmd->hardpoints[i].first.c_str(), "hp_fire") == 0) { fireRot = wmd->hardpointRot[i]; break; }
    const Vector4 weaponRot = QuatMultiply(pi.rotation, body.hpWeapons.rotation);
    const Vector3 grip = QuatRotateVector(pi.rotation, body.hpWeapons.position);
    const Vector3 tip = QuatRotateVector(weaponRot, wmd->hpFire);
    outP = Vector3(pi.position.m_X + grip.m_X + tip.m_X, pi.position.m_Y + grip.m_Y + tip.m_Y, pi.position.m_Z + grip.m_Z + tip.m_Z);
    outD = QuatRotateVector(QuatMultiply(weaponRot, fireRot), Vector3(0.0f, 0.0f, 1.0f));
    const float l = sqrtf(outD.m_X * outD.m_X + outD.m_Y * outD.m_Y + outD.m_Z * outD.m_Z);
    if (l < 1e-4f) return false;
    outD = Vector3(outD.m_X / l, outD.m_Y / l, outD.m_Z / l);
    outLen = w.saberLength;
    return true;
}

static bool WampaHitOldToken()
{
    static int s = -1;
    if (s < 0) { s = 0; char b[512] = {}; if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); if (strstr(b, "wampahitold")) s = 1; } }
    return s == 1;
}
int MeleeBladeEdges(const PlacedInstance& pi, const ModelData& body, const ModelData* wmd, const WeaponStats& w,
                           SaberBlade* out, int maxOut, unsigned onMask, bool forDamage)
{
    if (SaberOldToken())
    {
        if (maxOut < 1 || w.saberTexture.empty()) return 0;
        Vector3 p, d; float len = 0.0f;
        if (!MeleeOldBlade(pi, body, wmd, w, p, d, len)) return 0;
        out[0].on = true; out[0].a = p;
        out[0].b = Vector3(p.m_X + d.m_X * len, p.m_Y + d.m_Y * len, p.m_Z + d.m_Z * len);
        out[0].tex = w.saberTexture; out[0].width = w.saberWidth;
        return 1;
    }
    int n = 0;
    for (size_t ei = 0; ei < w.saberEdges.size(); ++ei)
    {
        const MeleeEdge& e = w.saberEdges[ei];
        if (n >= maxOut) break;
        if (!(onMask & (1u << ei))) continue;

        if (!e.bone.empty()) continue;
        if (e.texture.empty() && !(forDamage && !WampaHitOldToken())) continue;
        Vector3 p, d; float len = 0.0f;
        if (!MeleeEdgeWorld(pi, body, wmd, e, p, d, len)) continue;
        if (forDamage && len < 0.01f) len = 0.01f;
        out[n].on = true;
        out[n].a = p;
        out[n].b = Vector3(p.m_X + d.m_X * len, p.m_Y + d.m_Y * len, p.m_Z + d.m_Z * len);
        out[n].tex = e.texture;
        out[n].width = e.width;
        out[n].edge = (int)ei;
        ++n;
    }
    return n;
}

float MeleeSegSegDist2(const Vector3& p1, const Vector3& q1, const Vector3& p2, const Vector3& q2)
{
    const float d1x = q1.m_X - p1.m_X, d1y = q1.m_Y - p1.m_Y, d1z = q1.m_Z - p1.m_Z;
    const float d2x = q2.m_X - p2.m_X, d2y = q2.m_Y - p2.m_Y, d2z = q2.m_Z - p2.m_Z;
    const float rx = p1.m_X - p2.m_X, ry = p1.m_Y - p2.m_Y, rz = p1.m_Z - p2.m_Z;
    const float a = d1x * d1x + d1y * d1y + d1z * d1z, e = d2x * d2x + d2y * d2y + d2z * d2z;
    const float f = d2x * rx + d2y * ry + d2z * rz;
    float sP = 0.0f, tP = 0.0f;
    if (a <= 1e-8f && e <= 1e-8f) {}
    else if (a <= 1e-8f) tP = fminf(1.0f, fmaxf(0.0f, f / e));
    else
    {
        const float c = d1x * rx + d1y * ry + d1z * rz;
        if (e <= 1e-8f) sP = fminf(1.0f, fmaxf(0.0f, -c / a));
        else
        {
            const float b = d1x * d2x + d1y * d2y + d1z * d2z, den = a * e - b * b;
            sP = den > 1e-8f ? fminf(1.0f, fmaxf(0.0f, (b * f - c * e) / den)) : 0.0f;
            tP = (b * sP + f) / e;
            if (tP < 0.0f) { tP = 0.0f; sP = fminf(1.0f, fmaxf(0.0f, -c / a)); }
            else if (tP > 1.0f) { tP = 1.0f; sP = fminf(1.0f, fmaxf(0.0f, (b - c) / a)); }
        }
    }
    const float dx = (p1.m_X + d1x * sP) - (p2.m_X + d2x * tP), dy = (p1.m_Y + d1y * sP) - (p2.m_Y + d2y * tP),
                dz = (p1.m_Z + d1z * sP) - (p2.m_Z + d2z * tP);
    return dx * dx + dy * dy + dz * dz;
}

size_t AppendMeleeHilts(std::vector<PlacedInstance>& placed, const PlacedInstance& pi, const ModelData& body, const WeaponStats& w,
                        size_t primaryIdx)
{
    if (GrievOldToken() || !w.isMelee) return 0;
    size_t n = 0;
    std::vector<size_t> done;
    for (const MeleeEdge& e : w.saberEdges)
    {
        if (e.modelName.empty())
        {
            if (primaryIdx < placed.size() && !e.attachBone.empty() && strcasecmp(e.attachBone.c_str(), "hp_weapons") != 0)
            {
                Vector3 p; Vector4 r;
                if (MeleeHiltPose(pi, body, e.attachBone, p, r)) { placed[primaryIdx].position = p; placed[primaryIdx].rotation = r; }
            }
            continue;
        }
        if (e.modelIndex == SIZE_MAX || std::find(done.begin(), done.end(), e.modelIndex) != done.end()) continue;
        done.push_back(e.modelIndex);
        Vector3 p; Vector4 r;
        if (!MeleeHiltPose(pi, body, e.attachBone.empty() ? std::string("bone_l_hand") : e.attachBone, p, r)) continue;
        PlacedInstance h; h.modelIndex = e.modelIndex; h.position = p; h.rotation = r; h.team = pi.team;
        placed.push_back(h);
        ++n;
    }
    static std::map<std::string, size_t> s_logged;
    if (n > s_logged[w.name])
    {
        s_logged[w.name] = n;
        const PlacedInstance& last = placed.back();
        checkpointf("GRIEVOUS4 hilts \"%s\": %u offhand hilt(s) on their own bones, last at (%.2f %.2f %.2f) for a body at (%.2f %.2f %.2f)%s",
                    w.name.c_str(), (unsigned)n, last.position.m_X, last.position.m_Y, last.position.m_Z,
                    pi.position.m_X, pi.position.m_Y, pi.position.m_Z, primaryIdx < placed.size() ? "" : " (no primary)");
    }
    return n;
}

std::string MeleePrimaryHiltBone(const WeaponStats& w)
{
    if (GrievOldToken() || !w.isMelee) return std::string();
    for (const MeleeEdge& e : w.saberEdges)
        if (e.modelName.empty() && e.bone.empty() && !e.attachBone.empty() && strcasecmp(e.attachBone.c_str(), "hp_weapons") != 0)
            return e.attachBone;
    return std::string();
}
