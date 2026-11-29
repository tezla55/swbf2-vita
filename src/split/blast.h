
#pragma once

float Ps2TerrainImpactDist(const Vector3& prev, const Vector3& next, const Vector3& dir,
                          float segLen, const TerrainData& td, uint32_t& hint);

struct BlastEffect
{
    float damage = 0.0f;
    Vector3 push = Vector3(0.0f, 0.0f, 0.0f);
    bool hit = false;
};

BlastEffect EvaluateBlastAt(const Vector3& centre, const WeaponStats& wpn,
                            const RealExplosion& rx, const Vector3& targetPos,
                            bool targetIsDroid, bool targetIsDead);

void ApplyRealExplosion(const Vector3& centre, const WeaponStats& wpn,
                               std::vector<PlacedInstance>& placedRef,
                               size_t shooterAiIndex, bool excludePlayerOwner);
