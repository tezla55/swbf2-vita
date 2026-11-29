
#pragma once

struct SaberBlade { bool on = false; Vector3 a, b; std::string tex; float width = 0.0f; int edge = 0;   };

void MeleeSplitAnim(const std::string& clip, AnimPosture& posture, std::string& anim);

const ResolvedAnim* MeleeClipFor(const std::string& character, const WeaponStats& w, const MeleeState& st);

bool MeleeBladeWorld(const PlacedInstance& pi, const ModelData& body, const ModelData* wmd, const WeaponStats& w,
                     Vector3& outP, Vector3& outD);

int MeleeBladeEdges(const PlacedInstance& pi, const ModelData& body, const ModelData* wmd, const WeaponStats& w,
                    SaberBlade* out, int maxOut, unsigned onMask = 0xfu, bool forDamage = false);

bool MeleeHiltPose(const PlacedInstance& pi, const ModelData& body, const std::string& bone, Vector3& outPos, Vector4& outRot);

size_t AppendMeleeHilts(std::vector<PlacedInstance>& placed, const PlacedInstance& pi, const ModelData& body, const WeaponStats& w,
                        size_t primaryIdx);
std::string MeleePrimaryHiltBone(const WeaponStats& w);

float MeleeSegSegDist2(const Vector3& p1, const Vector3& q1, const Vector3& p2, const Vector3& q2);
