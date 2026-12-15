

struct SoldierAnimChannel
{
    CRCChecksum anim = 0;
    const AnimationBank* bank = nullptr;
    float clockSec = 0.0f;
    float blend = 0.0f;
    float targetBlend = 1.0f;
    bool  looping = false;
    bool  active = false;
    bool  rawSample = false;
    List<Bone> pose;
};

static void BlendAnimChannelOnto(List<Bone>& accum, const List<Bone>& channelPose,
    float channelBlend, const std::vector<uint8_t>& perBoneMask)
{
    const size_t n = (size_t)accum.Size();
    if ((size_t)channelPose.Size() != n) return;
    if (channelBlend <= 0.0f) return;
    for (size_t i = 0; i < n; ++i)
    {
        const float alpha = (i < perBoneMask.size() && perBoneMask[i]) ? 1.0f : 0.0f;
        const float w = channelBlend * alpha;
        if (w <= 0.0f) continue;
        if (w >= 0.9999f)
        {
            accum[i].m_Position = channelPose[i].m_Position;
            accum[i].m_Rotation = channelPose[i].m_Rotation;
            continue;
        }
        accum[i].m_Position = Lerp3(accum[i].m_Position, channelPose[i].m_Position, w);
        accum[i].m_Rotation = QuatSlerp(accum[i].m_Rotation, channelPose[i].m_Rotation, w);
    }
}

static bool UpdateAnimChannel(SoldierAnimChannel& ch, const List<Bone>& bindBones,
    float deltaSec, float blendTimeSec, bool paused, float animFps, float retargetRoot = 0.0f, bool ownLengths = false)
{
    if (!ch.active || ch.bank == nullptr) return false;
    uint32_t frames = 0, bones = 0;
    if (!ch.bank->GetAnimationMetadata(ch.anim, frames, bones) || frames == 0)
    {
        ch.active = false; return false;
    }
    if (!paused)
    {
        ch.clockSec += deltaSec;
        const float rate = (blendTimeSec > 0.0001f) ? (deltaSec / blendTimeSec) : 1.0f;
        if (ch.blend < ch.targetBlend)
        {
            ch.blend += rate;
            if (ch.blend > ch.targetBlend) ch.blend = ch.targetBlend;
        }
        else if (ch.blend > ch.targetBlend)
        {
            ch.blend -= rate;
            if (ch.blend < ch.targetBlend) ch.blend = ch.targetBlend;
        }
        if (ch.blend <= 0.0f && ch.targetBlend <= 0.0f)
        {
            ch.blend = 0.0f;
            ch.active = false;
            return false;
        }
    }
    const float durationSec = frames > 1 ? (float)(frames - 1) / animFps : (1.0f / animFps);
    float playSec;
    if (ch.looping)
    {
        playSec = fmodf(ch.clockSec, durationSec);
    }
    else
    {
        if (ch.clockSec >= durationSec) { ch.active = false; return false; }
        playSec = fminf(ch.clockSec, durationSec);
    }
    const float frame = playSec * animFps;
    SampleAndBlendBoneList(bindBones, ch.bank, ch.anim, frame, ch.pose, ch.rawSample ? 1.0f : ch.blend, retargetRoot, ownLengths);
    return ch.blend > 0.0f && ch.pose.Size() == bindBones.Size();
}

static bool IsSoldierCollisionMask(LibSWBF2::ECollisionMaskFlags flags)
{
    const uint32_t f = (uint32_t)flags;
    return (f & 0x01u) != 0 || f == 0u || f == (uint32_t)LibSWBF2::ECollisionMaskFlags::All;
}

static void BuildShadowCasters(const Model& model, ModelData& out)
{
    const uint32_t nParts = model.GetShadowVolumeCount();
    if (nParts == 0) return;
    List<Bone> skel;
    const bool hasSkel = model.GetSkeleton(skel);
    auto set = std::make_shared<ShadowCasterSet>();
    for (uint32_t pi = 0; pi < nParts; ++pi)
    {
        Model::ShadowVolumePart sv;
        if (!model.GetShadowVolume(pi, sv)) continue;
        ShadowCasterSet::Part part;
        part.verts.assign((size_t)sv.vertexCount * 12, 0.0f);
        for (uint32_t i = 2; i < sv.indexCount; ++i)
        {
            uint16_t a = sv.stripIndices[i - 2], b = sv.stripIndices[i - 1], c = sv.stripIndices[i];
            if (a == b || b == c || a == c || a >= sv.vertexCount || b >= sv.vertexCount || c >= sv.vertexCount) continue;
            if (i & 1) std::swap(a, b);
            part.tris.push_back(a); part.tris.push_back(b); part.tris.push_back(c);
        }
        auto put = [&](uint32_t v, const Vector3& A, const Vector3& B, const Vector3& C, float b0, float b1, float b2) {
            float* o = &part.verts[(size_t)v * 12];
            o[0] = A.m_X; o[1] = A.m_Y; o[2] = A.m_Z; o[3] = B.m_X; o[4] = B.m_Y; o[5] = B.m_Z;
            o[6] = C.m_X; o[7] = C.m_Y; o[8] = C.m_Z; o[9] = b0; o[10] = b1; o[11] = b2;
        };
        if (sv.cornerB != nullptr)
        {
            bool okBones = true;
            for (uint32_t v = 0; v < sv.vertexCount && okBones; ++v)
            {
                const LibSWBF2::Types::Vector3u8& cb = sv.cornerBones[v];
                if (cb.m_X >= sv.boneMapCount || cb.m_Y >= sv.boneMapCount || cb.m_Z >= sv.boneMapCount) { okBones = false; break; }
                put(v, sv.positions[v], sv.cornerB[v], sv.cornerC[v], (float)sv.boneMap[cb.m_X], (float)sv.boneMap[cb.m_Y], (float)sv.boneMap[cb.m_Z]);
            }
            if (!okBones) continue;
        }
        else
        {
            int bone = -1;
            if (hasSkel)
                for (size_t bi = 0; bi < skel.Size(); ++bi)
                    if (skel[bi].m_BoneName == sv.boneName) { bone = (int)bi; break; }
            if (bone < 0 || sv.normals == nullptr) continue;
            for (uint32_t v = 0; v < sv.vertexCount; ++v) put(v, sv.positions[v], sv.positions[v], sv.positions[v], (float)bone, (float)bone, (float)bone);
            for (size_t t = 0; t < part.tris.size(); t += 3)
            {
                uint32_t a = part.tris[t], b = part.tris[t + 1], c = part.tris[t + 2];
                const Vector3 &A = sv.positions[a], &B = sv.positions[b], &C = sv.positions[c];
                const float ux = B.m_X - A.m_X, uy = B.m_Y - A.m_Y, uz = B.m_Z - A.m_Z, wx = C.m_X - A.m_X, wy = C.m_Y - A.m_Y, wz = C.m_Z - A.m_Z;
                const float nx = uy * wz - uz * wy, ny = uz * wx - ux * wz, nz = ux * wy - uy * wx;
                if (nx * nx + ny * ny + nz * nz < 1e-12f) continue;
                const Vector3& N = sv.normals[a];
                if (nx * N.m_X + ny * N.m_Y + nz * N.m_Z < 0.0f) std::swap(b, c);
                put(a, sv.positions[a], sv.positions[b], sv.positions[c], (float)bone, (float)bone, (float)bone);
                put(b, sv.positions[b], sv.positions[c], sv.positions[a], (float)bone, (float)bone, (float)bone);
                put(c, sv.positions[c], sv.positions[a], sv.positions[b], (float)bone, (float)bone, (float)bone);
            }
        }
        {
            struct K { float v[9]; bool operator<(const K& o) const { return memcmp(v, o.v, sizeof(v)) < 0; } };
            auto sortedKey = [](const float* A, const float* B, const float* C) {
                const float* p[3] = { A, B, C };
                std::sort(p, p + 3, [](const float* a, const float* b) { return memcmp(a, b, 12) < 0; });
                K k; for (int i = 0; i < 3; ++i) memcpy(&k.v[i * 3], p[i], 12); return k; };
            std::map<K, uint32_t> firstOfFace;
            const uint32_t vc = (uint32_t)(part.verts.size() / 12);
            std::vector<float> canon((size_t)vc * 13, 0.0f);
            for (uint32_t v = 0; v < vc; ++v)
            {
                const float* o = &part.verts[(size_t)v * 12];
                const K key = sortedKey(o, o + 3, o + 6);
                auto it = firstOfFace.find(key);
                const uint32_t f = (it == firstOfFace.end()) ? (firstOfFace[key] = v) : it->second;
                const float* c = &part.verts[(size_t)f * 12];
                float* d = &canon[(size_t)v * 13];
                memcpy(d, c, 12 * sizeof(float));
                float corner = 0.0f;
                if (memcmp(o, c + 3, 12) == 0 && o[9] == c[10]) corner = 1.0f;
                else if (memcmp(o, c + 6, 12) == 0 && o[9] == c[11]) corner = 2.0f;
                d[12] = corner;
            }
            part.verts.swap(canon);
        }
        part.indexCount = (uint32_t)part.tris.size();
        if (part.indexCount > 0) set->parts.push_back(std::move(part));
    }
    if (!set->parts.empty()) out.shadow = set;
}

static bool g_modelTexturesDxt = true;
static bool g_texShareByName = true;
static int g_dxtUploadMode = 0;
static uint32_t g_dxtSegments = 0, g_rgbaSegments = 0;
struct CollisionLayerSelect
{
    bool soldierSet = false, ordnanceSet = false;
    std::vector<std::string> soldier, ordnance, vehicleOnly;
    static bool Has(const std::vector<std::string>& v, const std::string& n) { return std::find(v.begin(), v.end(), n) != v.end(); }
    int Select(const std::string& lowerName) const
    {
        if (Has(vehicleOnly, lowerName)) return 0;
        if (!soldierSet) return -1;
        return (Has(soldier, lowerName) || (ordnanceSet && Has(ordnance, lowerName))) ? 1 : 0;
    }
};

static void BuildModelData(const Model& model, ModelData& out,
    const AnimationBank* animBank = nullptr, CRCChecksum animCRC = 0, uint16_t animFrame = 0,
    bool worldFloorFallback = false,
    const CollisionLayerSelect* layers = nullptr)
{
    struct BmdProf { uint64_t t0 = sceKernelGetProcessTimeWide(), last = t0; ~BmdProf() { g_m532BmdUs[3] += sceKernelGetProcessTimeWide() - last; } void Mark(int k) { const uint64_t t = sceKernelGetProcessTimeWide(); g_m532BmdUs[k] += t - last; last = t; } } bmdProf;
    out.debugName = model.GetName().Buffer();
    BuildShadowCasters(model, out);
    bmdProf.Mark(0);
    std::vector<CollisionFloorTri> visCand;
    std::vector<CollisionFloorTri> visWallCand;

    {
        List<Bone> fpBones;
        if (model.GetSkeleton(fpBones))
        {
            const std::vector<BoneWorldTransform> fpWorld = ComputeBoneWorldTransforms(fpBones);
            for (size_t i = 0; i < fpBones.Size(); ++i)
            {
                const char* bn = fpBones[i].m_BoneName.Buffer();
                if (strncasecmp(bn, "hp_", 3) == 0) { out.hardpoints.push_back({ std::string(bn), fpWorld[i].position }); out.hardpointRot.push_back(fpWorld[i].rotation); }
                if (fpBones.Size() < 200) out.nodes.push_back({ std::string(bn), fpWorld[i].position });
                if (strcmp(bn, "hp_fire") != 0 || out.hpFireValid) continue;
                out.hpFire = fpWorld[i].position;
                out.hpFireValid = true;
            }
        }
    }

    float visMinY = 0.0f, visMaxY = 0.0f;
    bool haveVisBox = false;
    {
        Vector3 mn, mx;
        if (model.GetVisibilityBox(mn, mx))
        {
            out.boundCenter = Vector3((mn.m_X + mx.m_X) * 0.5f, (mn.m_Y + mx.m_Y) * 0.5f, (mn.m_Z + mx.m_Z) * 0.5f);
            float hx = (mx.m_X - mn.m_X) * 0.5f, hy = (mx.m_Y - mn.m_Y) * 0.5f, hz = (mx.m_Z - mn.m_Z) * 0.5f;
            out.boundRadius = sqrtf(hx * hx + hy * hy + hz * hz);
            out.boundHalfY = hy;
            visMinY = mn.m_Y; visMaxY = mx.m_Y;
            out.boundMinY = visMinY;
            out.boundHalfZ = hz;
            out.boundHalfX = hx;
            haveVisBox = true;
        }
    }

    {
        List<CollisionPrimitive> prims = model.GetCollisionPrimitives();
        List<Bone> primBones;
        std::vector<BoneWorldTransform> primBoneWorld;
        static int s_primRigidOld = -1;
        if (s_primRigidOld < 0)
        {
            s_primRigidOld = 0; char tb[256] = {};
            if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(tb, 1, sizeof(tb) - 1, f); tb[n] = 0; fclose(f); if (strstr(tb, "primrigidold")) s_primRigidOld = 1; }
        }
        if ((model.IsSkeletalMesh() || (s_primRigidOld == 0 && !model.IsSkeletonBroken())) && model.GetSkeleton(primBones))
            primBoneWorld = ComputeBoneWorldTransforms(primBones);
        for (size_t p = 0; p < prims.Size(); ++p)
        {
            int layerSel = -1;
            if (layers != nullptr)
            {
                std::string ln = prims[p].GetName().Buffer();
                for (char& ch : ln) ch = (char)tolower((unsigned char)ch);
                layerSel = layers->Select(ln);
            }
            if (layerSel == 0) continue;
            if (layerSel < 0 && !IsSoldierCollisionMask(prims[p].GetMaskFlags())) continue;

            {
                const std::string pname = prims[p].GetName().Buffer();
                if (layerSel < 0 && pname.find("vehicle") != std::string::npos) continue;
            }

            Vector3 primPos = prims[p].GetPosition();
            Vector4 primParentRot(0.0f, 0.0f, 0.0f, 1.0f);
            if (!primBoneWorld.empty())
            {
                const std::string parent = prims[p].GetParentName().Buffer();
                for (size_t bi = 0; bi < primBones.Size() && bi < primBoneWorld.size(); ++bi)
                    if (parent == primBones[bi].m_BoneName.Buffer())
                    {
                        const Vector3 o = QuatRotateVector(primBoneWorld[bi].rotation, primPos);
                        primPos = Vector3(primBoneWorld[bi].position.m_X + o.m_X, primBoneWorld[bi].position.m_Y + o.m_Y,
                                          primBoneWorld[bi].position.m_Z + o.m_Z);
                        primParentRot = primBoneWorld[bi].rotation;
                        break;
                    }
            }
            ECollisionPrimitiveType t = prims[p].GetPrimitiveType();
            float a = 0.0f, b = 0.0f, c = 0.0f;
            if (t == ECollisionPrimitiveType::Sphere && prims[p].GetSphereRadius(a))
            {
                CollisionCircle cc;
                cc.localCenter = primPos;
                cc.radius = a;
                cc.localMinY = primPos.m_Y - a;
                cc.localMaxY = primPos.m_Y + a;
                out.collisionCircles.push_back(cc);
            }
            else if (t == ECollisionPrimitiveType::Cylinder && prims[p].GetCylinderDims(a, b))
            {
                CollisionCircle cc;
                cc.localCenter = primPos;
                cc.radius = a;
                cc.localMinY = primPos.m_Y - b * 0.5f;
                cc.localMaxY = primPos.m_Y + b * 0.5f;
                out.collisionCircles.push_back(cc);
                {
                    const Vector4 cylRot = QuatMultiply(primParentRot, prims[p].GetRotation());
                    logf("  M470 cylinder solid: %s r %.2f h %.2f\n", model.GetName().Buffer(), a, b);
                    const int kSides = 12;
                    Vector3 ring[2][kSides];
                    for (int e = 0; e < kSides; ++e)
                    {
                        const float ang = (float)e * (6.2831853f / (float)kSides);
                        for (int h = 0; h < 2; ++h)
                        {
                            const Vector3 r = QuatRotateVector(cylRot, Vector3(a * cosf(ang), (h ? 0.5f : -0.5f) * b, a * sinf(ang)));
                            ring[h][e] = Vector3(primPos.m_X + r.m_X, primPos.m_Y + r.m_Y, primPos.m_Z + r.m_Z);
                        }
                    }
                    const Vector3 capTop = Vec3Add(primPos, QuatRotateVector(cylRot, Vector3(0.0f, 0.5f * b, 0.0f)));
                    const Vector3 capBot = Vec3Add(primPos, QuatRotateVector(cylRot, Vector3(0.0f, -0.5f * b, 0.0f)));
                    for (int e = 0; e < kSides; ++e)
                    {
                        const int e2 = (e + 1) % kSides;
                        out.solidTris.push_back(CollisionFloorTri{ ring[0][e], ring[0][e2], ring[1][e2] });
                        out.solidTris.push_back(CollisionFloorTri{ ring[0][e], ring[1][e2], ring[1][e] });
                        out.solidTris.push_back(CollisionFloorTri{ capTop, ring[1][e2], ring[1][e] });
                        out.solidTris.push_back(CollisionFloorTri{ capBot, ring[0][e], ring[0][e2] });
                    }
                    if (QuatRotateVector(cylRot, Vector3(0.0f, 1.0f, 0.0f)).m_Y > 0.7f)
                    {
                        const int capSides = std::max(12, std::min(160, (int)ceilf(6.2831853f * a / 4.0f)));
                        Vector3 prev;
                        for (int e = 0; e <= capSides; ++e)
                        {
                            const float ang = (float)e * (6.2831853f / (float)capSides);
                            const Vector3 r = QuatRotateVector(cylRot, Vector3(a * cosf(ang), 0.5f * b, a * sinf(ang)));
                            const Vector3 cur(primPos.m_X + r.m_X, primPos.m_Y + r.m_Y, primPos.m_Z + r.m_Z);
                            if (e > 0) out.floorTris.push_back(CollisionFloorTri{ capTop, prev, cur });
                            prev = cur;
                        }
                    }
                }
            }
            else if (t == ECollisionPrimitiveType::Cube && prims[p].GetCubeDims(a, b, c))
            {
                Vector4 primRot = QuatMultiply(primParentRot, prims[p].GetRotation());
                Vector3 top[4], bot[4];
                {
                    const float sx[4] = { -a,  a,  a, -a };
                    const float sz[4] = { -c, -c,  c,  c };
                    const Vector3 localUp = QuatRotateVector(primRot, Vector3(0.0f, 1.0f, 0.0f));
                    const float upB = (localUp.m_Y >= 0.0f) ? b : -b;
                    for (int e = 0; e < 4; ++e)
                    {
                        const Vector3 rt = QuatRotateVector(primRot, Vector3(sx[e],  upB, sz[e]));
                        const Vector3 rb = QuatRotateVector(primRot, Vector3(sx[e], -upB, sz[e]));
                        top[e] = Vector3(primPos.m_X + rt.m_X, primPos.m_Y + rt.m_Y, primPos.m_Z + rt.m_Z);
                        bot[e] = Vector3(primPos.m_X + rb.m_X, primPos.m_Y + rb.m_Y, primPos.m_Z + rb.m_Z);
                    }
                }

                for (int e = 0; e < 4; ++e)
                {
                    const int e2 = (e + 1) % 4;
                    const Vector3 faces[2][3] = {
                        { bot[e], bot[e2], top[e2] },
                        { bot[e], top[e2], top[e]  },
                    };
                    for (int f = 0; f < 2; ++f)
                    {
                        CollisionSegment seg;
                        seg.localA = faces[f][0];
                        seg.localB = faces[f][1];
                        seg.localC = faces[f][2];
                        seg.isTri = true;
                        seg.localMinY = fminf(faces[f][0].m_Y, fminf(faces[f][1].m_Y, faces[f][2].m_Y));
                        seg.localMaxY = fmaxf(faces[f][0].m_Y, fmaxf(faces[f][1].m_Y, faces[f][2].m_Y));
                        out.collisionSegments.push_back(seg);
                    }
                }

                {
                    out.floorTris.push_back(CollisionFloorTri{ top[0], top[1], top[2] });
                    out.floorTris.push_back(CollisionFloorTri{ top[0], top[2], top[3] });

                    { ModelData::SolidBox sb; for (int k = 0; k < 4; ++k) { sb.top[k] = top[k]; sb.bot[k] = bot[k]; } out.solidBoxes.push_back(sb); }
                    out.solidTris.push_back(CollisionFloorTri{ top[0], top[1], top[2] });
                    out.solidTris.push_back(CollisionFloorTri{ top[0], top[2], top[3] });
                    out.solidTris.push_back(CollisionFloorTri{ bot[0], bot[2], bot[1] });
                    out.solidTris.push_back(CollisionFloorTri{ bot[0], bot[3], bot[2] });
                    for (int e = 0; e < 4; ++e)
                    {
                        const int e2 = (e + 1) % 4;
                        out.solidTris.push_back(CollisionFloorTri{ bot[e], bot[e2], top[e2] });
                        out.solidTris.push_back(CollisionFloorTri{ bot[e], top[e2], top[e] });
                    }
                }
            }
            else
            {
                continue;
            }
        }

        {
            const CollisionMesh& cm = model.GetCollisionMesh();
            uint32_t cmVCount = 0;
            Vector3* cmVerts = nullptr;
            uint32_t cmICount = 0;
            uint16_t* cmIndices = nullptr;
            const int meshSel = layers != nullptr ? layers->Select("collisionmesh") : -1;
            if (meshSel == 1 || (meshSel < 0 && IsSoldierCollisionMask(cm.GetMaskFlags())))
            {
                cm.GetVertexBuffer(cmVCount, cmVerts);
                cm.GetIndexBuffer(ETopology::TriangleList, cmICount, cmIndices);
            }

            uint32_t anyMaskVerts = 0; { Vector3* av = nullptr; cm.GetVertexBuffer(anyMaskVerts, av); }
            if (worldFloorFallback && anyMaskVerts == 0)
            {
                const List<Segment>& fsegs = model.GetSegments();
                size_t added = 0;
                for (size_t fs = 0; fs < fsegs.Size(); ++fs)
                {
                    uint32_t fvc = 0, fic = 0; Vector3* fv = nullptr; uint16_t* fi = nullptr;
                    fsegs[fs].GetVertexBuffer(fvc, fv); fsegs[fs].GetIndexBuffer(fic, fi);
                    if (fv == nullptr || fi == nullptr) continue;
                    if (((uint32_t)fsegs[fs].GetMaterial().GetFlags() & (uint32_t)EMaterialFlags::Transparent) != 0) continue;
                    const bool strip = fsegs[fs].GetTopology() == ETopology::TriangleStrip;
                    for (uint32_t i = 0; i + 2 < fic; i += strip ? 1 : 3)
                    {
                        const uint16_t a = fi[i], b = fi[i + 1], c = fi[i + 2];
                        if (a >= fvc || b >= fvc || c >= fvc || a == b || b == c || a == c) continue;
                        const Vector3& ta = fv[a]; const Vector3& tb = fv[b]; const Vector3& tc = fv[c];
                        const float e1x = tb.m_X - ta.m_X, e1y = tb.m_Y - ta.m_Y, e1z = tb.m_Z - ta.m_Z;
                        const float e2x = tc.m_X - ta.m_X, e2y = tc.m_Y - ta.m_Y, e2z = tc.m_Z - ta.m_Z;
                        const float nx = e1y * e2z - e1z * e2y, ny = e1z * e2x - e1x * e2z, nz = e1x * e2y - e1y * e2x;
                        const float nlen = sqrtf(nx * nx + ny * ny + nz * nz);
                        if (nlen < 0.00001f) continue;
                        if (fabsf(ny) / nlen <= 0.5f) { visWallCand.push_back(CollisionFloorTri{ ta, tb, tc }); continue; }
                        visCand.push_back(CollisionFloorTri{ ta, tb, tc });
                        ++added;
                    }
                }
                (void)added;
            }

            if (cmICount >= 3 && cmIndices != nullptr && cmVCount > 0 && cmVerts != nullptr)
            {
                const float WALL_NORMAL_Y_MAX = 0.5f;
                for (uint32_t i = 0; i + 2 < cmICount; i += 3)
                {
                    if (cmIndices[i] >= cmVCount || cmIndices[i + 1] >= cmVCount || cmIndices[i + 2] >= cmVCount) continue;
                    const Vector3& ta = cmVerts[cmIndices[i]];
                    const Vector3& tb = cmVerts[cmIndices[i + 1]];
                    const Vector3& tc = cmVerts[cmIndices[i + 2]];
                    const float e1x = tb.m_X - ta.m_X, e1y = tb.m_Y - ta.m_Y, e1z = tb.m_Z - ta.m_Z;
                    const float e2x = tc.m_X - ta.m_X, e2y = tc.m_Y - ta.m_Y, e2z = tc.m_Z - ta.m_Z;
                    const float nx = e1y * e2z - e1z * e2y;
                    const float ny = e1z * e2x - e1x * e2z;
                    const float nz = e1x * e2y - e1y * e2x;
                    const float nlen = sqrtf(nx * nx + ny * ny + nz * nz);
                    if (nlen < 0.00001f) continue;

                    out.solidTris.push_back(CollisionFloorTri{ ta, tb, tc });

                    if (fabsf(ny) / nlen > WALL_NORMAL_Y_MAX)
                    {
                        out.floorTris.push_back(CollisionFloorTri{ ta, tb, tc });
                        continue;
                    }

                    const float triMinY = fminf(ta.m_Y, fminf(tb.m_Y, tc.m_Y));
                    const float triMaxY = fmaxf(ta.m_Y, fmaxf(tb.m_Y, tc.m_Y));
                    {
                        CollisionSegment seg;
                        seg.localA = ta;
                        seg.localB = tb;
                        seg.localC = tc;
                        seg.isTri = true;
                        seg.localMinY = triMinY;
                        seg.localMaxY = triMaxY;
                        out.collisionSegments.push_back(seg);
                    }
                }
            }

            static const bool s_meshCircleOld = getenv("SWBF2_MESHCIRCLE") != nullptr;
            const bool noTriangles = !(cmICount >= 3 && cmIndices != nullptr);
            if (!noTriangles && out.collisionCircles.empty() && out.collisionSegments.empty() && cmVCount > 0)
                logf("C10 MESHCIRCLE \"%s\": floor-only collision mesh - its enclosing circle is AI-nav only\n", model.GetName().Buffer());
            if (out.collisionCircles.empty() && out.collisionSegments.empty() && cmVCount > 0 && cmVerts != nullptr)
            {
                Vector3 cMin = cmVerts[0], cMax = cmVerts[0];
                for (uint32_t v = 1; v < cmVCount; ++v)
                {
                    cMin.m_X = fminf(cMin.m_X, cmVerts[v].m_X); cMax.m_X = fmaxf(cMax.m_X, cmVerts[v].m_X);
                    cMin.m_Y = fminf(cMin.m_Y, cmVerts[v].m_Y); cMax.m_Y = fmaxf(cMax.m_Y, cmVerts[v].m_Y);
                    cMin.m_Z = fminf(cMin.m_Z, cmVerts[v].m_Z); cMax.m_Z = fmaxf(cMax.m_Z, cmVerts[v].m_Z);
                }
                CollisionCircle cc;
                cc.localCenter = Vector3((cMin.m_X + cMax.m_X) * 0.5f, (cMin.m_Y + cMax.m_Y) * 0.5f, (cMin.m_Z + cMax.m_Z) * 0.5f);
                float hx = (cMax.m_X - cMin.m_X) * 0.5f, hz = (cMax.m_Z - cMin.m_Z) * 0.5f;
                cc.radius = sqrtf(hx * hx + hz * hz);
                cc.localMinY = cMin.m_Y;
                cc.localMaxY = cMax.m_Y;
                cc.navOnly = !noTriangles && !s_meshCircleOld;
                out.collisionCircles.push_back(cc);
            }
        }
    }

    {
        struct MissingSoldierWall { const char* model; float v[3][3]; };
        static const MissingSoldierWall kMissingSoldierWalls[] = {
            { "geo_bldg_bunker_2", { {-9.4916f, -3.5417f, 10.0063f}, {-9.4916f, -3.5417f, 15.9455f}, {-9.4916f, -1.5000f, 10.0063f} } },
            { "geo_bldg_bunker_2", { {-9.4916f, -1.5000f, 10.0063f}, {-9.4916f, -3.5417f, 15.9455f}, {-9.4916f, -1.5000f, 15.9455f} } },
        };
        const std::string mname = model.GetName().Buffer();
        uint32_t patched = 0;
        for (const MissingSoldierWall& w : kMissingSoldierWalls)
        {
            if (mname != w.model) continue;
            const Vector3 a(w.v[0][0], w.v[0][1], w.v[0][2]);
            const Vector3 b(w.v[1][0], w.v[1][1], w.v[1][2]);
            const Vector3 c(w.v[2][0], w.v[2][1], w.v[2][2]);
            out.solidTris.push_back(CollisionFloorTri{ a, b, c });
            out.solidTris.push_back(CollisionFloorTri{ a, c, b });
            CollisionSegment seg;
            seg.localA = a; seg.localB = b; seg.localC = c;
            seg.isTri = true;
            seg.localMinY = fminf(a.m_Y, fminf(b.m_Y, c.m_Y));
            seg.localMaxY = fmaxf(a.m_Y, fmaxf(b.m_Y, c.m_Y));
            out.collisionSegments.push_back(seg);
            ++patched;
        }
        if (patched > 0)
            logf("MILESTONE 321: %s - added %u measured wall triangle(s) missing from the shipped soldier collision\n",
                mname.c_str(), (unsigned)patched);
    }

    bmdProf.Mark(4);
    for (uint32_t si = 0; si < (uint32_t)out.collisionSegments.size(); ++si)
    {
        const CollisionSegment& seg = out.collisionSegments[si];
        float minX = fminf(seg.localA.m_X, seg.localB.m_X);
        float maxX = fmaxf(seg.localA.m_X, seg.localB.m_X);
        float minZ = fminf(seg.localA.m_Z, seg.localB.m_Z);
        float maxZ = fmaxf(seg.localA.m_Z, seg.localB.m_Z);
        if (seg.isTri)
        {
            minX = fminf(minX, seg.localC.m_X); maxX = fmaxf(maxX, seg.localC.m_X);
            minZ = fminf(minZ, seg.localC.m_Z); maxZ = fmaxf(maxZ, seg.localC.m_Z);
        }
        int32_t cx0 = (int32_t)floorf(minX / SEGMENT_GRID_CELL);
        int32_t cx1 = (int32_t)floorf(maxX / SEGMENT_GRID_CELL);
        int32_t cz0 = (int32_t)floorf(minZ / SEGMENT_GRID_CELL);
        int32_t cz1 = (int32_t)floorf(maxZ / SEGMENT_GRID_CELL);
        for (int32_t cz = cz0; cz <= cz1; ++cz)
        for (int32_t cx = cx0; cx <= cx1; ++cx)
        {
            out.segmentGrid.Add(PackGridCell(cx, cz), si);
        }
    }

    for (uint32_t ti = 0; ti < (uint32_t)out.floorTris.size(); ++ti)
    {
        const CollisionFloorTri& tri = out.floorTris[ti];
        float minX = fminf(tri.localA.m_X, fminf(tri.localB.m_X, tri.localC.m_X));
        float maxX = fmaxf(tri.localA.m_X, fmaxf(tri.localB.m_X, tri.localC.m_X));
        float minZ = fminf(tri.localA.m_Z, fminf(tri.localB.m_Z, tri.localC.m_Z));
        float maxZ = fmaxf(tri.localA.m_Z, fmaxf(tri.localB.m_Z, tri.localC.m_Z));
        int32_t cx0 = (int32_t)floorf(minX / SEGMENT_GRID_CELL);
        int32_t cx1 = (int32_t)floorf(maxX / SEGMENT_GRID_CELL);
        int32_t cz0 = (int32_t)floorf(minZ / SEGMENT_GRID_CELL);
        int32_t cz1 = (int32_t)floorf(maxZ / SEGMENT_GRID_CELL);
        for (int32_t cz = cz0; cz <= cz1; ++cz)
        for (int32_t cx = cx0; cx <= cx1; ++cx)
        {
            out.floorGrid.Add(PackGridCell(cx, cz), ti);
        }
    }

    for (uint32_t ti = 0; ti < (uint32_t)out.solidTris.size(); ++ti)
    {
        const CollisionFloorTri& tri = out.solidTris[ti];
        float minX = fminf(tri.localA.m_X, fminf(tri.localB.m_X, tri.localC.m_X));
        float maxX = fmaxf(tri.localA.m_X, fmaxf(tri.localB.m_X, tri.localC.m_X));
        float minZ = fminf(tri.localA.m_Z, fminf(tri.localB.m_Z, tri.localC.m_Z));
        float maxZ = fmaxf(tri.localA.m_Z, fmaxf(tri.localB.m_Z, tri.localC.m_Z));
        int32_t cx0 = (int32_t)floorf(minX / SEGMENT_GRID_CELL);
        int32_t cx1 = (int32_t)floorf(maxX / SEGMENT_GRID_CELL);
        int32_t cz0 = (int32_t)floorf(minZ / SEGMENT_GRID_CELL);
        int32_t cz1 = (int32_t)floorf(maxZ / SEGMENT_GRID_CELL);
        for (int32_t cz = cz0; cz <= cz1; ++cz)
        for (int32_t cx = cx0; cx <= cx1; ++cx)
        {
            out.solidGrid.Add(PackGridCell(cx, cz), ti);
        }
    }

    out.segmentGrid.Freeze(); out.floorGrid.Freeze(); out.solidGrid.Freeze();
    bmdProf.Mark(5);
    if (!visCand.empty())
    {
        auto triYAt = [](const CollisionFloorTri& t, float x, float z, float& y) {
            const Vector3 &a = t.localA, &b = t.localB, &c = t.localC;
            const float d = (b.m_Z - c.m_Z) * (a.m_X - c.m_X) + (c.m_X - b.m_X) * (a.m_Z - c.m_Z);
            if (fabsf(d) < 1e-9f) return false;
            const float l1 = ((b.m_Z - c.m_Z) * (x - c.m_X) + (c.m_X - b.m_X) * (z - c.m_Z)) / d;
            const float l2 = ((c.m_Z - a.m_Z) * (x - c.m_X) + (a.m_X - c.m_X) * (z - c.m_Z)) / d;
            const float l3 = 1.0f - l1 - l2;
            if (l1 < -1e-4f || l2 < -1e-4f || l3 < -1e-4f) return false;
            y = l1 * a.m_Y + l2 * b.m_Y + l3 * c.m_Y; return true; };
        const size_t collFloors = out.floorTris.size();
        unsigned kept = 0;
        for (const CollisionFloorTri& v : visCand)
        {
            const float cx = (v.localA.m_X + v.localB.m_X + v.localC.m_X) / 3.0f, cy = (v.localA.m_Y + v.localB.m_Y + v.localC.m_Y) / 3.0f, cz = (v.localA.m_Z + v.localB.m_Z + v.localC.m_Z) / 3.0f;
            bool covered = false; float y;
            const int32_t gx = (int32_t)floorf(cx / SEGMENT_GRID_CELL), gz = (int32_t)floorf(cz / SEGMENT_GRID_CELL);
            for (int32_t dz = -1; dz <= 1 && !covered; ++dz)
            for (int32_t dx = -1; dx <= 1 && !covered; ++dx)
            {
                const auto git = out.floorGrid.find(PackGridCell(gx + dx, gz + dz));
                if (git == out.floorGrid.end()) continue;
                for (uint32_t k : git->second)
                    if (k < collFloors && triYAt(out.floorTris[k], cx, cz, y) && y >= cy - 0.25f && y <= cy + 1.0f) { covered = true; break; }
            }
            if (!covered) { out.floorTris.push_back(v); ++kept; }
        }
        unsigned walls = 0;
        if (false && kept > 0)
        {
            for (const CollisionFloorTri& w : visWallCand)
            {
                const float wMinX = fminf(w.localA.m_X, fminf(w.localB.m_X, w.localC.m_X)), wMaxX = fmaxf(w.localA.m_X, fmaxf(w.localB.m_X, w.localC.m_X));
                const float wMinZ = fminf(w.localA.m_Z, fminf(w.localB.m_Z, w.localC.m_Z)), wMaxZ = fmaxf(w.localA.m_Z, fmaxf(w.localB.m_Z, w.localC.m_Z));
                const float wMinY = fminf(w.localA.m_Y, fminf(w.localB.m_Y, w.localC.m_Y)), wMaxY = fmaxf(w.localA.m_Y, fmaxf(w.localB.m_Y, w.localC.m_Y));
                bool near = false;
                for (size_t k = collFloors; k < out.floorTris.size() && !near; ++k)
                {
                    const CollisionFloorTri& f = out.floorTris[k];
                    const float fMinX = fminf(f.localA.m_X, fminf(f.localB.m_X, f.localC.m_X)) - 0.05f, fMaxX = fmaxf(f.localA.m_X, fmaxf(f.localB.m_X, f.localC.m_X)) + 0.05f;
                    const float fMinZ = fminf(f.localA.m_Z, fminf(f.localB.m_Z, f.localC.m_Z)) - 0.05f, fMaxZ = fmaxf(f.localA.m_Z, fmaxf(f.localB.m_Z, f.localC.m_Z)) + 0.05f;
                    const float fY = (f.localA.m_Y + f.localB.m_Y + f.localC.m_Y) / 3.0f;
                    if (wMaxX < fMinX || wMinX > fMaxX || wMaxZ < fMinZ || wMinZ > fMaxZ) continue;
                    if (wMaxY > fY + 0.3f || wMaxY < fY - 3.0f) continue;
                    near = true;
                }
                if (!near) continue;
                CollisionSegment seg;
                seg.localA = w.localA; seg.localB = w.localB; seg.localC = w.localC; seg.isTri = true;
                seg.localMinY = wMinY; seg.localMaxY = wMaxY;
                out.collisionSegments.push_back(seg);
                ++walls;
            }
        }
        if (kept > 0) logf("M496 visible floors: \"%s\" - %u of %u drawn floor tri(s) walkable (rest covered by its collision), %u drawn stair wall(s)\n", model.GetName().Buffer(), kept, (unsigned)visCand.size(), walls);
    }
    {
        float mnx = 1e30f, mxx = -1e30f, mnz = 1e30f, mxz = -1e30f;
        auto acc = [&](const Vector3& p)
        {
            if (p.m_X < mnx) mnx = p.m_X; if (p.m_X > mxx) mxx = p.m_X;
            if (p.m_Z < mnz) mnz = p.m_Z; if (p.m_Z > mxz) mxz = p.m_Z;
        };
        for (const CollisionCircle& cc : out.collisionCircles)
        {
            acc(Vector3(cc.localCenter.m_X - cc.radius, 0.0f, cc.localCenter.m_Z - cc.radius));
            acc(Vector3(cc.localCenter.m_X + cc.radius, 0.0f, cc.localCenter.m_Z + cc.radius));
        }
        for (const CollisionSegment& s : out.collisionSegments) { acc(s.localA); acc(s.localB); if (s.isTri) acc(s.localC); }
        for (const CollisionFloorTri& t : out.floorTris) { acc(t.localA); acc(t.localB); acc(t.localC); }
        if (mnx <= mxx && mnz <= mxz)
        {
            out.collHalfX = (mxx - mnx) * 0.5f; out.collHalfZ = (mxz - mnz) * 0.5f;
            out.collOffX = (mxx + mnx) * 0.5f; out.collOffZ = (mxz + mnz) * 0.5f;
            out.collValid = true;
            float mny = 1e30f, mxy = -1e30f;
            for (const CollisionFloorTri& t : out.solidTris)
                for (int k = 0; k < 3; ++k)
                {
                    const Vector3& p = (k == 0) ? t.localA : (k == 1) ? t.localB : t.localC;
                    if (p.m_Y < mny) mny = p.m_Y;
                    if (p.m_Y > mxy) mxy = p.m_Y;
                }
            if (mny <= mxy && mxy - mny > 0.01f)
            { out.collHalfY = (mxy - mny) * 0.5f; out.collOffY = (mxy + mny) * 0.5f; }
            else { out.collHalfY = 0.0f; out.collOffY = 0.0f; }
        }
    }
    if (!out.collisionCircles.empty() || !out.collisionSegments.empty() || !out.floorTris.empty())
    {
        logf("BuildModelData: \"%s\" real collision: %u circle(s), %u wall segment(s), %u floor tri(s)\n",
            model.GetName().Buffer(), (unsigned)out.collisionCircles.size(), (unsigned)out.collisionSegments.size(),
            (unsigned)out.floorTris.size());
    }

    bmdProf.Mark(1);
    bool hasSkeleton = model.IsSkeletalMesh() && !model.IsSkeletonBroken();
    if (!hasSkeleton && !model.IsSkeletonBroken()) model.GetSkeleton(out.rigidBones);
    const std::vector<BoneWorldTransform> rigidWorld = out.rigidBones.Size() > 0 ? ComputeBoneWorldTransforms(out.rigidBones) : std::vector<BoneWorldTransform>();
    List<Bone> bones;
    std::vector<BoneWorldTransform> boneWorld;
    if (hasSkeleton)
    {
        model.GetSkeleton(bones);
        out.bindBones = bones;
        if (animBank != nullptr)
        {
            ApplyAnimationToSkeleton(bones, *animBank, animCRC, animFrame);
            out.isAnimated = true;
            out.animBank = animBank;
            out.animCRC = animCRC;
            uint32_t numFrames = 0, numBones = 0;
            animBank->GetAnimationMetadata(animCRC, numFrames, numBones);
            out.animFrameCount = numFrames;
        }
        boneWorld = ComputeBoneWorldTransforms(bones);
    }

    const List<Segment>& segs = model.GetSegments();
    for (size_t i = 0; i < segs.Size(); ++i)
    try
    {
        const Segment& s = segs[i];
        SegmentData sd;
        sd.tag = s.GetTag().Buffer();
        if (!hasSkeleton) sd.rigidBone = s.GetBone().Buffer();

        uint32_t rawVCount = 0; Vector3* rawVerts = nullptr;
        s.GetVertexBuffer(rawVCount, rawVerts);
        uint32_t rawICount = 0; uint16_t* rawIndices = nullptr;
        s.GetIndexBuffer(rawICount, rawIndices);
        if (rawVerts == nullptr || rawIndices == nullptr || rawVCount == 0 || rawICount == 0)
        {
            continue;
        }
        sd.vCount = rawVCount;
        sd.verts = new Vector3[rawVCount];
        memcpy(sd.verts, rawVerts, sizeof(Vector3) * rawVCount);

        sd.iCount = rawICount;
        sd.indices = new uint16_t[rawICount];
        memcpy(sd.indices, rawIndices, sizeof(uint16_t) * rawICount);

        {
            uint32_t rawUVCount = 0; Vector2* rawUVs = nullptr;
            s.GetUVBuffer(rawUVCount, rawUVs);
            if (rawUVs != nullptr && rawUVCount > 0)
            {
                sd.uvCount = rawUVCount;
                sd.uvs = new Vector2[rawUVCount];
                memcpy(sd.uvs, rawUVs, sizeof(Vector2) * rawUVCount);
            }
        }

        {
            String tn;
            std::string tl;
            if (s.GetMaterial().GetTextureName(0, tn)) { tl = tn.Buffer(); for (char& ch : tl) ch = (char)tolower((unsigned char)ch); }
            uint32_t cc = 0; LibSWBF2::Types::Color4u8* cols = nullptr;
            const bool hudSeg = (tl.compare(0, 4, "hud_") == 0 || tl == "white");
            if (!hudSeg && s.GetVertexColors(cc, cols) && cc == sd.vCount)
            {
                sd.bakedColors.resize((size_t)cc * 4);
                const bool keepAlpha = ((uint32_t)s.GetMaterial().GetFlags() & (uint32_t)EMaterialFlags::Transparent) != 0;
                for (uint32_t k = 0; k < cc; ++k)
                {
                    sd.bakedColors[k * 4 + 0] = cols[k].m_Red;  sd.bakedColors[k * 4 + 1] = cols[k].m_Green;
                    sd.bakedColors[k * 4 + 2] = cols[k].m_Blue; sd.bakedColors[k * 4 + 3] = keepAlpha ? cols[k].m_Alpha : 255;
                }
            }
            if (hudSeg && s.GetVertexColors(cc, cols) && cc == sd.vCount)
            {
                sd.hudColors.resize((size_t)cc * 4);
                for (uint32_t k = 0; k < cc; ++k)
                {
                    sd.hudColors[k * 4 + 0] = cols[k].m_Red;   sd.hudColors[k * 4 + 1] = cols[k].m_Green;
                    sd.hudColors[k * 4 + 2] = cols[k].m_Blue;  sd.hudColors[k * 4 + 3] = cols[k].m_Alpha;
                }
            }
        }

        {
            uint32_t nCount = 0;
            Vector3* rawNormals = nullptr;
            s.GetNormalBuffer(nCount, rawNormals);
            if (rawNormals != nullptr && nCount == sd.vCount)
            {
                sd.normals = new Vector3[nCount];
                memcpy(sd.normals, rawNormals, sizeof(Vector3) * nCount);
            }
        }
        if (!hasSkeleton && !sd.rigidBone.empty() && out.rigidBones.Size() > 0)
        {
            const std::vector<BoneWorldTransform>& s_rw = rigidWorld;
            for (size_t b = 0; b < out.rigidBones.Size() && b < s_rw.size(); ++b)
            {
                if (strcasecmp(out.rigidBones[b].m_BoneName.Buffer(), sd.rigidBone.c_str()) != 0) continue;
                const Vector4& q = s_rw[b].rotation; const Vector3& t = s_rw[b].position;
                const bool ident = fabsf(q.m_X) < 1e-5f && fabsf(q.m_Y) < 1e-5f && fabsf(q.m_Z) < 1e-5f && fabsf(t.m_X) < 1e-5f && fabsf(t.m_Y) < 1e-5f && fabsf(t.m_Z) < 1e-5f;
                if (ident) break;
                for (uint32_t k = 0; k < sd.vCount; ++k)
                {
                    const Vector3 r = QuatRotateVector(q, sd.verts[k]);
                    sd.verts[k] = Vector3(r.m_X + t.m_X, r.m_Y + t.m_Y, r.m_Z + t.m_Z);
                }
                if (sd.normals != nullptr) for (uint32_t k = 0; k < sd.vCount; ++k) sd.normals[k] = QuatRotateVector(q, sd.normals[k]);
                logf("M530 \"%s\" seg %u: placed by its bone \"%s\" (bind rotation %.3f %.3f %.3f %.3f, offset %.2f %.2f %.2f)\n",
                     model.GetName().Buffer(), (unsigned)i, sd.rigidBone.c_str(), q.m_X, q.m_Y, q.m_Z, q.m_W, t.m_X, t.m_Y, t.m_Z);
                break;
            }
        }

        if (hasSkeleton)
        {
            uint32_t wCount = 0;
            VertexWeight* weights = nullptr;
            bool hasWeights = s.GetVertexWeights(wCount, weights);

            std::vector<uint8_t> perVertexBone;
            if (hasWeights && wCount == sd.vCount)
            {
                perVertexBone.resize(sd.vCount);
                for (uint32_t v = 0; v < sd.vCount; ++v) perVertexBone[v] = weights[v].m_BoneIndex;
            }
            else
            {
                String boneName = s.GetBone();
                if (boneName.Length() > 0)
                {
                    for (size_t bi = 0; bi < bones.Size(); ++bi)
                    {
                        if (bones[bi].m_BoneName == boneName)
                        {
                            perVertexBone.assign(sd.vCount, (uint8_t)bi);
                            break;
                        }
                    }
                    if (perVertexBone.empty())
                    {
                        logf("  segment attached to bone \"%s\" but no matching bone found in skeleton - leaving unpositioned\n",
                            boneName.Buffer());
                    }
                }
            }

            if (!perVertexBone.empty())
            {
                Vector3* localVerts = new Vector3[sd.vCount];
                uint8_t* boneIndices = new uint8_t[sd.vCount];
                for (uint32_t v = 0; v < sd.vCount; ++v)
                {
                    localVerts[v] = sd.verts[v];
                    boneIndices[v] = perVertexBone[v];
                }

                Vector3* skinned = new Vector3[sd.vCount];
                for (uint32_t v = 0; v < sd.vCount; ++v)
                {
                    uint8_t bi = perVertexBone[v];
                    if (bi >= boneWorld.size())
                    {
                        skinned[v] = sd.verts[v];
                        continue;
                    }
                    Vector3 rotated = QuatRotateVector(boneWorld[bi].rotation, sd.verts[v]);
                    skinned[v] = Vector3(
                        rotated.m_X + boneWorld[bi].position.m_X,
                        rotated.m_Y + boneWorld[bi].position.m_Y,
                        rotated.m_Z + boneWorld[bi].position.m_Z);
                }
                sd.verts = skinned;
                sd.localVerts = localVerts;
                sd.vertexBoneIndices = boneIndices;

                if (sd.normals != nullptr)
                {
                    Vector3* localNormals = new Vector3[sd.vCount];
                    Vector3* skinnedNormals = new Vector3[sd.vCount];
                    for (uint32_t v = 0; v < sd.vCount; ++v)
                    {
                        localNormals[v] = sd.normals[v];
                        uint8_t bi = perVertexBone[v];
                        skinnedNormals[v] = (bi < boneWorld.size())
                            ? QuatRotateVector(boneWorld[bi].rotation, sd.normals[v])
                            : sd.normals[v];
                    }
                    sd.normals = skinnedNormals;
                    sd.localNormals = localNormals;
                }
            }
        }

        const ETopology topo = s.GetTopology();
        sd.glMode = (topo == ETopology::TriangleStrip) ? GL_TRIANGLE_STRIP : GL_TRIANGLES;

        const Material& mat = s.GetMaterial();
        {
            String tn;
            if (mat.GetTextureName(0, tn)) { sd.texName = tn.Buffer(); for (char& ch : sd.texName) ch = (char)tolower((unsigned char)ch); }
        }
        const Texture* tex = mat.GetTexture(0);
        if (tex != nullptr)
        {
            static const uint8_t kTextureMipDrop = 1;
            const uint8_t availableMips = (uint8_t)tex->GetNumMipMaps();
            uint16_t l0w = 0, l0h = 0; uint32_t l0f = 0; const uint8_t* l0s = nullptr; size_t l0z = 0;
            const bool smallTex = tex->GetRawImageData(0, l0w, l0h, l0f, l0s, l0z) && (l0w < 64 || l0h < 64);
            const uint8_t useMip = (!smallTex && availableMips > kTextureMipDrop) ? kTextureMipDrop : 0;
            const uint8_t* rawPixels = nullptr;
            uint16_t dw = 0, dh = 0; uint32_t dfmt = 0; const uint8_t* dsrc = nullptr; size_t dsz = 0;
            if (g_modelTexturesDxt && !smallTex && tex->GetRawImageData(useMip, dw, dh, dfmt, dsrc, dsz) && (dw % 4) == 0 && (dh % 4) == 0)
            {
                auto lv = std::make_shared<std::vector<std::vector<uint8_t>>>();
                lv->emplace_back(dsrc, dsrc + dsz);
                for (uint8_t m = (uint8_t)(useMip + 1); m < availableMips; ++m)
                {
                    uint16_t mw = 0, mh = 0; uint32_t mf = 0; const uint8_t* ms = nullptr; size_t mz = 0;
                    if (!tex->GetRawImageData(m, mw, mh, mf, ms, mz) || mf != dfmt) break;
                    lv->emplace_back(ms, ms + mz);
                }
                sd.dxtLevels = lv; sd.tw = dw; sd.th = dh;
                sd.dxtFormat = (dfmt == 0x31545844u  ) ? GL_COMPRESSED_RGBA_S3TC_DXT1_EXT
                             : (dfmt == 0x33545844u  ) ? GL_COMPRESSED_RGBA_S3TC_DXT3_EXT : GL_COMPRESSED_RGBA_S3TC_DXT5_EXT;
                ++g_dxtSegments;
            }
            else if (tex->GetImageData(ETextureFormat::R8_G8_B8_A8, useMip, sd.tw, sd.th, rawPixels) && rawPixels != nullptr && (++g_rgbaSegments, true))
            {
                size_t byteCount = (size_t)sd.tw * (size_t)sd.th * 4;
                uint8_t* ownedPixels = new uint8_t[byteCount];
                memcpy(ownedPixels, rawPixels, byteCount);
                sd.pixels = ownedPixels;
                if (useMip == 0 && kTextureMipDrop > 0) ++g_texMipDropSkipped;
                else if (useMip > 0)                    ++g_texMipDropApplied;
            }
        }

        {
            EMaterialFlags flags = mat.GetFlags();
            sd.doubleSided = (flags & EMaterialFlags::Doublesided) != 0;
            sd.hardedged = (flags & EMaterialFlags::Hardedged) != 0;
            sd.transparent = (flags & EMaterialFlags::Transparent) != 0;
            sd.glow = (flags & EMaterialFlags::Glow) != 0;
            sd.scrolling = (flags & EMaterialFlags::Scrolling) != 0;
            if ((flags & EMaterialFlags::Specular) != 0 && !sd.transparent && !sd.glow)
            {
                const auto& sc = mat.GetSpecularColor();
                sd.spec[0] = sc.m_Red / 255.0f; sd.spec[1] = sc.m_Green / 255.0f; sd.spec[2] = sc.m_Blue / 255.0f;
                sd.spec[3] = (float)mat.GetSpecularExponent();
                sd.glossmap = (flags & EMaterialFlags::Glossmap) != 0;
            }
            if (sd.scrolling)
            {
                sd.scrollU = ZeroScrollRate(mat.GetFirstParameter());
                sd.scrollV = ZeroScrollRate(mat.GetSecondParameter());
            }
        }

        if (getenv("SWBF2_BOUNDCHECK") && out.boundRadius > 0.0f && sd.verts != nullptr)
        {
            uint32_t outside = 0; float worst = 0.0f;
            for (uint32_t k = 0; k < sd.vCount; ++k)
            {
                const float dx = sd.verts[k].m_X - out.boundCenter.m_X, dy = sd.verts[k].m_Y - out.boundCenter.m_Y, dz = sd.verts[k].m_Z - out.boundCenter.m_Z;
                const float d = sqrtf(dx * dx + dy * dy + dz * dz) - out.boundRadius;
                if (d > 0.5f) { ++outside; if (d > worst) worst = d; }
            }
            if (outside) logf("BOUNDCHECK \"%s\" seg %u: %u of %u verts outside the vis sphere (worst %.1f m, r %.1f) tex %s\n",
                              out.debugName.c_str(), (unsigned)i, outside, sd.vCount, worst, out.boundRadius, sd.texName.c_str());
        }
        out.segments.push_back(sd);
    }
    catch (const std::bad_alloc&)
    {
        logf("BuildModelData: segment %u ran out of memory copying its buffers - skipping just this segment\n", (unsigned)i);
        continue;
    }
    catch (const std::exception& e)
    {
        logf("BuildModelData: segment %u threw an exception (%s) - skipping just this segment\n", (unsigned)i, e.what());
        continue;
    }
}

static const int GPU_SKIN_MAX_BONES = 64;
static GLuint g_skinProg = 0;
static bool g_gpuSkinOk = false;
struct SkProgLocs
{
    GLint mv = -1, proj = -1, bones = -1, lightDir = -1, light2Dir = -1, light2Col = -1,
          lightAmb = -1, lightDiff = -1, topAmb = -1, upEye = -1, globalAmb = -1, color = -1,
          lit = -1, uvOff = -1, tex = -1, useTex = -1, spec = -1, gloss = -1,
          alphaCut = -1, fade = -1, fogColor = -1, fogRange = -1, fogFar = -1, fogOn = -1,
          dynPos = -1, dynCol = -1, lvlPos = -1, lvlCol = -1, shadowMvp = -1, shadowP = -1, shadowTex = -1, skyFar = -1, skyTex = -1, alphaOut = -1, fogBand = -1,
          glowGain = -1;
};
static SkProgLocs g_skloc;
static SkProgLocs g_sklocOpaque;
static SkProgLocs* g_sklocCur = &g_skloc;
static GLuint g_skinOpaqueProg = 0; static bool g_skinOpaqueOk = false;
static float g_sunEyeDir[3] = { 0.0f, 1.0f, 0.0f };
static float g_sunAmbient[4] = { 0, 0, 0, 1 }, g_sunDiffuse[4] = { 1, 1, 1, 1 };
float g_fogColor[4] = { 0, 0, 0, 1 };
float g_fogStart = 0.0f, g_fogEnd = 1.0f;
float g_skyFarU[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
float g_fogBand[2] = { 0.0f, 0.0f };
static GLuint g_skyFarTex = 0, g_skyFarFbo = 0;
static float g_skyClearCol[3] = { 0.0f, 0.0f, 0.0f };
static bool g_skyClearSet = false;
static std::string g_skyClearTex;
struct FarSceneRule { bool on = false, fogOn = false; float b = 0.0f, c = 0.0f, far = 0.0f, fogNear = 0.0f, fogFar = 0.0f; };
static FarSceneRule g_farScene;
static bool g_skyDateMask = false;
static bool g_farSceneEnabled = true;
static bool g_alphaLeakDbg = false;
static bool g_glowOldDbg = false;
static bool g_ewokParkDbg = false;
static bool g_blastGlowDbg = false;
bool g_taunRateOldDbg = false;
bool g_taunSeatStaticDbg = false;
bool g_taunAiSeatDbg = false;
bool g_riderExposeOldDbg = false;
bool g_taunRideDbg = false;
bool g_walkRampDbg = false;
static int g_cullDbg = 0;
static int g_farDbg = 0;
static bool g_texSortOpaque = true;
static uint32_t g_farSceneItems = 0;
static uint32_t g_farSheetPatches = 0;
static uint32_t g_farSoldiers = 0;
static float g_nearFfpFog[2] = { 1.0e5f, 1.0e5f + 1.0f };
static int g_skyFarW = 0, g_skyFarH = 0;
static bool g_skyFadeEnabled = true;
static uint32_t g_gpuSkinDraws = 0, g_gpuSkinModels = 0;

static const int DYN_LIGHTS = 2;
struct DynLight { Vector3 pos; float radius; float r, g, b; float age, life; float raw = 1.0f; };
static std::vector<DynLight> g_dynLights;
struct LevelOmniLight { Vector3 pos; float radius, r, g, b; std::string src; };
static std::vector<LevelOmniLight> g_levelOmniLights;
static float g_dynWorld[DYN_LIGHTS][4] = {};
static float g_dynCol[DYN_LIGHTS][4] = {};
static float g_dynEye[DYN_LIGHTS][4] = {};
static void AddDynLight(const Vector3& pos, float radius, const float rgba[4], float life)
{
    if (radius <= 0.0f || life <= 0.0f) return;
    if (g_dynLights.size() >= 16) g_dynLights.erase(g_dynLights.begin());
    const float a = rgba[3] / 255.0f;
    g_dynLights.push_back(DynLight{ pos, radius, rgba[0] / 255.0f * a, rgba[1] / 255.0f * a, rgba[2] / 255.0f * a, 0.0f, life, a > 0.0f ? 1.0f / a : 1.0f });
}
static const float SHAKE_DEG_PER_UNIT = 4.0f;
static float g_camShakeAmp = 0.0f, g_camShakeLeft = 0.0f, g_camShakeLen = 0.0f;
static void AddCameraShake(float amount, float length)
{
    if (amount <= 0.0f || length <= 0.0f) return;
    const float cur = (g_camShakeLen > 0.0f) ? g_camShakeAmp * (g_camShakeLeft / g_camShakeLen) : 0.0f;
    if (amount < cur) return;
    g_camShakeAmp = amount; g_camShakeLeft = length; g_camShakeLen = length;
}
static void DynLightsToEye(const float view[16])
{
    for (int i = 0; i < DYN_LIGHTS; ++i)
    {
        const float* w = g_dynWorld[i];
        g_dynEye[i][0] = view[0] * w[0] + view[4] * w[1] + view[8]  * w[2] + view[12];
        g_dynEye[i][1] = view[1] * w[0] + view[5] * w[1] + view[9]  * w[2] + view[13];
        g_dynEye[i][2] = view[2] * w[0] + view[6] * w[1] + view[10] * w[2] + view[14];
        g_dynEye[i][3] = w[3];
    }
}
static const int LVL_LIGHTS = 3;
static float g_lvlWorld[LVL_LIGHTS][4] = {};
static float g_lvlCol[LVL_LIGHTS][4] = {};
static float g_lvlEye[LVL_LIGHTS][4] = {};
static void LvlLightsToEye(const float view[16])
{
    for (int i = 0; i < LVL_LIGHTS; ++i)
    {
        const float* w = g_lvlWorld[i];
        g_lvlEye[i][0] = view[0] * w[0] + view[4] * w[1] + view[8]  * w[2] + view[12];
        g_lvlEye[i][1] = view[1] * w[0] + view[5] * w[1] + view[9]  * w[2] + view[13];
        g_lvlEye[i][2] = view[2] * w[0] + view[6] * w[1] + view[10] * w[2] + view[14];
        g_lvlEye[i][3] = w[3];
    }
}
#define DYN_LIGHT_CG \
"uniform float4 UdynPos[2];\n" \
"uniform float4 UdynCol[2];\n" \
"uniform float4 UlvlPos[3];\n" \
"uniform float4 UlvlCol[3];\n" \
"float3 DynLight(float3 p, float3 n)\n" \
"{\n" \
"    float3 sum = float3(0.0f, 0.0f, 0.0f);\n" \
"    for (int i = 0; i < 2; i++)\n" \
"    {\n" \
"        float3 L = UdynPos[i].xyz - p;\n" \
"        float d = length(L);\n" \
"        float att = clamp(1.0f - d / max(UdynPos[i].w, 0.001f), 0.0f, 1.0f);\n" \
"        sum += UdynCol[i].rgb * (att * max(0.0f, dot(n, L / max(d, 0.001f))));\n" \
"    }\n" \
"    return sum;\n" \
"}\n" \
"float3 LvlLight(float3 p, float3 n)\n" \
"{\n" \
"    float3 sum = float3(0.0f, 0.0f, 0.0f);\n" \
"    for (int i = 0; i < 3; i++)\n" \
"    {\n" \
"        if (UlvlPos[i].w <= 0.0f) continue;\n" \
"        float3 L = UlvlPos[i].xyz - p;\n" \
"        float d2 = max(dot(L, L), 0.0001f);\n" \
"        float f = 1.0f - saturate(d2 / (UlvlPos[i].w * UlvlPos[i].w));\n" \
"        float nl = (1.0f + dot(n, normalize(L))) * 0.5f;\n" \
"        sum += UlvlCol[i].rgb * (nl * nl * f * f);\n" \
"    }\n" \
"    return sum;\n" \
"}\n"

static const int SHADOW_MAP_SIZE = 1024;
static const float SHADOW_MAP_HALF_M = 18.0f;
static const float SHADOW_MAP_BIAS = 0.006f;
static GLuint g_smTex = 0, g_smFbo = 0, g_smRb = 0, g_smProg = 0;
static bool g_smOk = false, g_smActive = false;
static GLint g_uSmMvp = -1, g_uSmBones = -1, g_uSmReach = -1;
static float g_smTexVP[16];
static uint32_t g_smCastersDrawn = 0;
static bool g_smDebugDraw = false;
static bool g_smSampleOff = false;
static bool g_smDebugTerrain = false;
static uint64_t g_smUs = 0;
static float g_shadowFactorForMap = 0.6f;
void Mat4MultiplySm(const float a[16], const float b[16], float out[16])
{
    for (int c = 0; c < 4; ++c)
        for (int r = 0; r < 4; ++r)
            out[c * 4 + r] = a[0 * 4 + r] * b[c * 4 + 0] + a[1 * 4 + r] * b[c * 4 + 1] + a[2 * 4 + r] * b[c * 4 + 2] + a[3 * 4 + r] * b[c * 4 + 3];
}
static void BindShadowReceiver(GLint pLoc, GLint texLoc, bool receive = true)
{
    const float p[4] = { (g_smActive && !g_smSampleOff && receive) ? 1.0f : 0.0f, g_shadowFactorForMap, SHADOW_MAP_BIAS, 1.0f / (float)SHADOW_MAP_SIZE };
    if (pLoc >= 0) glUniform4fv(pLoc, 1, p);
    if (texLoc >= 0) glUniform1i(texLoc, 1);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, g_smActive ? g_smTex : 0);
    glActiveTexture(GL_TEXTURE0);
}
static void SetShadowReceiverModel(GLint mvpLoc, const float model[16])
{
    if (mvpLoc < 0) return;
    float m[16]; Mat4MultiplySm(g_smTexVP, model, m);
    glUniformMatrix4fv(mvpLoc, 1, GL_FALSE, m);
}
static const char* kSkinVertCg = DYN_LIGHT_CG R"(
uniform float4x4 Umv;
uniform float4x4 Uproj;
uniform float4 Ubones[192];
uniform float3 UlightDir;
uniform float3 Ulight2Dir;  // M496: the level's Light2 (cor1 "BACK"), eye space
uniform float4 Ulight2Col;
uniform float4 UlightAmb;   // M457: Bottom ambient
uniform float4 UlightDiff;  // M457: sun colour
uniform float4 UlightDiff2; // M457: Top ambient
uniform float3 UupEye;      // M457: world +Y in eye space
uniform float4 UglobalAmb;
uniform float4 Ucolor;
uniform float Ulit;
uniform float2 UuvOff;
uniform float4x4 UshadowMvp; // M473: model -> shadow-map texture space
uniform float4 Uspec;        // M485: specular colour x sun (rgb), exponent (a)
void main(float3 aPos, float3 aNormal, float2 aUV, float aBone,
    float4 out vColor : COLOR, float2 out vUV : TEXCOORD0, float4 out vShadow : TEXCOORD1, float3 out vSpec : TEXCOORD2, float4 out gl_Position : POSITION)
{
    int b = (int)aBone * 3;
    float4 p4 = float4(aPos, 1.0f);
    float3 p = float3(dot(Ubones[b], p4), dot(Ubones[b + 1], p4), dot(Ubones[b + 2], p4));
    float3 n = float3(dot(Ubones[b].xyz, aNormal), dot(Ubones[b + 1].xyz, aNormal), dot(Ubones[b + 2].xyz, aNormal));
    float4 mvPos = mul(float4(p, 1.0f), Umv);
    gl_Position = mul(mvPos, Uproj);
    float3 en = normalize(mul(float4(n, 0.0f), Umv).xyz);
    float ndl = max(0.0f, dot(en, UlightDir));
    // MILESTONE 457: the real directional ambient - Bottom..Top by how far
    // the normal faces world-up (UupEye: world +Y in eye space) - plus the
    // real sun. The old vitaGL-default 0.2 global ambient is gone.
    float t = dot(en, UupEye) * 0.5f + 0.5f;
    float4 amb = lerp(UlightAmb, UlightDiff2, t);
    float4 lit = amb * Ucolor + UlightDiff * Ucolor * ndl;
    lit.rgb += Ulight2Col.rgb * Ucolor.rgb * max(0.0f, dot(en, Ulight2Dir)); // M496
    lit.rgb += DynLight(mvPos.xyz, en) * Ucolor.rgb; // M462
    lit.rgb += LvlLight(mvPos.xyz, en) * Ucolor.rgb; // ROOMLIGHT: the level's own point lights (T1p)
    lit.rgb /= max(max(lit.r, max(lit.g, lit.b)), 1.0f); // M530: T1 lighting_diffuse.h - scaled by its brightest channel, not clamped per channel
    vColor = lerp(Ucolor, clamp(lit, 0.0f, 1.0f), Ulit);
    vUV = aUV + UuvOff;
    vShadow = mul(float4(p, 1.0f), UshadowMvp);
    float3 hv = normalize(UlightDir + normalize(-mvPos.xyz));
    vSpec = (ndl > 0.0f) ? Uspec.rgb * pow(max(0.0f, dot(en, hv)), max(Uspec.a, 1.0f)) : float3(0.0f, 0.0f, 0.0f); // M485
}
)";
static const char* kSkinFragCg = R"(
uniform sampler2D Utex;
uniform float UuseTex;
uniform float UalphaCut;
uniform float4 UfogColor;
uniform float UfogRange;
uniform float UfogFar;
uniform float UfogOn;
uniform sampler2D UshadowMap : TEXUNIT1; // M473: the shadow map (packed depth, see kShadowCasterFragCg)
uniform float4 UshadowP;                 // x on, y lit-to-shadow factor, z depth bias, w texel size
uniform float Ugloss;                    // M485: 1 = the specular is masked by the texture alpha (Glossmap)
uniform float2 Ufade;                    // M486: keep the pixel when x <= dither < 1 - y (distance fade, LOD crossfade); (0,0) keeps all
uniform sampler2D UskyTex : TEXUNIT7;    // M541 (FOG): the sky alone (g_skyFarTex) - what the PS2's near scene fades into
uniform float4 UskyFar;                  // x on, yz 1 / the target's size (WPOS -> uv)
uniform float UalphaOut;                 // M541: x the alpha written (0 = "does not glow" for an opaque draw, see g_worldAlphaMask)
uniform float2 UfogBand;                 // M541: the far-scene fog's near/far band (g_fogBand)
uniform float UglowGain;                 // SPACEFX: 1 = a self-lit Glow segment (T1p openbf re-glow.md 1.1) - Cv = Cs + Cs*As/128
float4 main(float4 vColor : COLOR, float2 vUV : TEXCOORD0, float4 vShadow : TEXCOORD1, float3 vSpec : TEXCOORD2, float4 coords : WPOS) : COLOR
{
    // PERF: the dither only exists for a fade (distance fade / LOD crossfade).
    // (0,0) keeps every pixel and the test below can never fire, so the 3 ALU
    // ops of the noise are skipped for every non-fading draw - trees, props,
    // most of the screen on a foliage map.
    if (Ufade.x > 0.0f || Ufade.y > 0.0f)
    {
        float dith = frac(52.9829189f * frac(dot(coords.xy, float2(0.06711056f, 0.00583715f)))); // interleaved gradient noise
        if (dith < Ufade.x || dith >= 1.0f - Ufade.y) discard;
    }
    float4 c = vColor;
    float4 t = float4(1.0f, 1.0f, 1.0f, 1.0f);
    if (UuseTex > 0.5f) { t = tex2D(Utex, vUV); c *= t; }
    // SPACEFX (T1p openbf re-glow.md 1.1-1.2): a Glow material WITHOUT Transparent (MTRL 0x10,
    // not 0x04) is self-lit on the PS2: the pass takes GS ALPHA 8, Cv = Cs + Cs*As/128, so the
    // texel is scaled by 1 + As/128 (up to x2.98 at As 255) - the texture's alpha is the glow mask.
    // The port drew it at x1 (a flat, dark surface: "the electricity is not rendered"). "glowold" = x1.
    if (UglowGain > 0.5f) c.rgb += c.rgb * (t.a * (1.0f / 128.0f));
    if (c.a <= UalphaCut) discard;
    c.rgb += vSpec * ((Ugloss > 0.5f) ? t.a : 1.0f); // M485: the real material highlight
    if (Ugloss > 0.5f) c.a = vColor.a;              // the alpha was the gloss mask, not coverage
    if (UshadowP.x > 0.5f && vShadow.w > 0.0f)      // PERF: w = sun-facing; at 0 the shade is multiplied by 0 (exact skip)
    {
        float3 sc = vShadow.xyz;
        float edge = saturate(min(min(sc.x, 1.0f - sc.x), min(sc.y, 1.0f - sc.y)) * 20.0f);
        if (edge > 0.0f && sc.z < 1.0f)
        {
            // M474: filtered coverage, gated by the coarse depth (a wall in
            // FRONT of a caster, nearer the light, stays lit)
            float3 e = tex2D(UshadowMap, sc.xy).rgb;
            float shadowed = (1.0f - e.x) * ((sc.z - UshadowP.z > e.y) ? 1.0f : 0.0f);
            shadowed *= (sc.z <= e.z) ? 1.0f : 0.0f; // M530: within the caster's reach (not through the floor below)
            shadowed *= saturate(vShadow.w);         // M530: only surfaces facing the sun (not undersides)
            c.rgb *= lerp(1.0f, UshadowP.y, shadowed * edge);
        }
    }
    // PERF: no fog at all, or fully fogged past the far distance, means the
    // result is c.rgb unchanged - so the sky fetch (TEXUNIT7) and the two lerps
    // are skipped. Exact: f == 1 gives lerp(fogc, c, 1) == c for any fogc.
    if (UfogOn > 0.5f)
    {
        float fog_dist = coords.z / coords.w;
        float f = clamp((UfogFar - fog_dist) / UfogRange, 0.0f, 1.0f);
        if (UfogBand.y > 0.0f) f = 1.0f - (1.0f - f) * saturate((fog_dist - UfogBand.x) * UfogBand.y); // M541: no fog in the near scene
        if (f < 1.0f)
        {
            float3 fogc = UfogColor.rgb;
            if (UskyFar.x > 0.5f) fogc = tex2D(UskyTex, coords.xy * UskyFar.yz).rgb; // M541: fade into the sky behind, not a colour
            c.rgb = lerp(fogc, c.rgb, f); // M541 (fix 2026-10-28): f is VISIBILITY (1 near, 0 at the end) - the old order fogged the near scene and left the far one clear
        }
    }
    c.a *= UalphaOut;
    return c;
}
)";

static bool OpaqueFragCg(std::string& out)
{
    static const char* const kDropDither =
        "    if (Ufade.x > 0.0f || Ufade.y > 0.0f)\n"
        "    {\n"
        "        float dith = frac(52.9829189f * frac(dot(coords.xy, float2(0.06711056f, 0.00583715f)))); // interleaved gradient noise\n"
        "        if (dith < Ufade.x || dith >= 1.0f - Ufade.y) discard;\n"
        "    }";
    static const char* const kDropAlpha = "    if (c.a <= UalphaCut) discard;";
    out.assign(kSkinFragCg);
    const size_t pd = out.find(kDropDither), pa = out.find(kDropAlpha);
    if (pd == std::string::npos || pa == std::string::npos) return false;
    out.replace(pd, strlen(kDropDither), "    // M533 opaque variant: no dither discard");
    const size_t pa2 = out.find(kDropAlpha);
    if (pa2 == std::string::npos) return false;
    out.replace(pa2, strlen(kDropAlpha), "    // M533 opaque variant: no alpha-test discard");
    return true;
}

static const char* kWorldSimpleFragCg = R"(
float4 main(float4 vColor : COLOR) : COLOR
{
    return float4(1.0f, 0.0f, 1.0f, 1.0f);
}
)";

static bool WorldFragVariant(std::string& out, bool noShadow, bool noTex)
{
    static const char* const kTexBlock = "    if (UuseTex > 0.5f) { t = tex2D(Utex, vUV); c *= t; }";
    static const char* const kShadowHead = "    if (UshadowP.x > 0.5f && vShadow.w > 0.0f)";
    static const char* const kShadowTail = "    if (UfogOn > 0.5f)";
    out.assign(kSkinFragCg);
    if (noTex)
    {
        const size_t p = out.find(kTexBlock);
        if (p == std::string::npos) return false;
        out.replace(p, strlen(kTexBlock), "    // M533 fragab: no texture fetch");
    }
    if (noShadow)
    {
        const size_t a = out.find(kShadowHead), b = out.find(kShadowTail);
        if (a == std::string::npos || b == std::string::npos || b <= a) return false;
        out.erase(a, b - a);
    }
    return true;
}

static const char kShaderCacheDir[] = "ux0:data/swbf2/cache/shaders";
static const char kShaderCacheTag[] = "M532 cg fast/fm1/fp0/fi1";
static bool g_sharkReady = false;
static int g_shaderCacheState = -1;
static unsigned g_shaderCacheHits = 0, g_shaderCacheMisses = 0, g_shaderCacheFails = 0;
static uint64_t g_shaderCacheUs = 0;

static uint64_t ShaderFnv1a(const void* p, size_t n, uint64_t h)
{
    const uint8_t* b = (const uint8_t*)p;
    for (size_t i = 0; i < n; ++i) { h ^= b[i]; h *= 0x100000001b3ull; }
    return h;
}

static bool CompileCgCached(GLuint sh, const char* src, GLint len)
{
    const uint64_t t0 = sceKernelGetProcessTimeWide();
    if (g_shaderCacheState < 0)
    {
        sceIoMkdir("ux0:data/swbf2/cache", 0777);
        sceIoMkdir(kShaderCacheDir, 0777);
        SceIoStat st;
        g_shaderCacheState = sceIoGetstat("ux0:data/swbf2/cache/shaders/off", &st) < 0 ? 1 : 0;
        checkpointf("M532 shader cache: %s (%s)", g_shaderCacheState ? "on" : "OFF by kill-switch file", kShaderCacheDir);
    }
    GLint type = 0; glGetShaderiv(sh, GL_SHADER_TYPE, &type);
    const bool frag = type == GL_FRAGMENT_SHADER;
    bool ok = false;
    if (g_shaderCacheState == 1 && g_sharkReady)
    {
        uint64_t h = ShaderFnv1a(kShaderCacheTag, sizeof(kShaderCacheTag), 0xcbf29ce484222325ull);
        h = ShaderFnv1a(frag ? "f" : "v", 1, h);
        h = ShaderFnv1a(src, (size_t)len, h);
        char path[96];
        snprintf(path, sizeof(path), "%s/%016llx.gxp", kShaderCacheDir, (unsigned long long)h);
        SceUID fd = sceIoOpen(path, SCE_O_RDONLY, 0);
        if (fd >= 0)
        {
            const SceOff sz = sceIoLseek(fd, 0, SCE_SEEK_END);
            sceIoLseek(fd, 0, SCE_SEEK_SET);
            std::vector<uint8_t> buf(sz > 0 && sz < (1 << 20) ? (size_t)sz : 0);
            const bool read = !buf.empty() && sceIoRead(fd, buf.data(), (SceSize)buf.size()) == (int)buf.size();
            sceIoClose(fd);
            if (read && buf.size() > 4 && memcmp(buf.data(), "GXP", 3) == 0)
            {
                vglShaderGxpBinary(1, &sh, buf.data(), (GLsizei)buf.size());
                ++g_shaderCacheHits;
                g_shaderCacheUs += sceKernelGetProcessTimeWide() - t0;
                return true;
            }
            ++g_shaderCacheFails;
        }
        const std::string text(src, (size_t)len);
        uint32_t gxpSize = (uint32_t)text.size();
        const SceGxmProgram* gxp = shark_compile_shader_extended(text.c_str(), &gxpSize,
            frag ? SHARK_FRAGMENT_SHADER : SHARK_VERTEX_SHADER, SHARK_OPT_FAST, 1, 0, 1);
        if (gxp && gxpSize > 4)
        {
            fd = sceIoOpen(path, SCE_O_WRONLY | SCE_O_CREAT | SCE_O_TRUNC, 0777);
            if (fd >= 0) { sceIoWrite(fd, gxp, gxpSize); sceIoClose(fd); }
            vglShaderGxpBinary(1, &sh, gxp, (GLsizei)gxpSize);
            shark_clear_output();
            ++g_shaderCacheMisses;
            g_shaderCacheUs += sceKernelGetProcessTimeWide() - t0;
            return true;
        }
        shark_clear_output();
        ++g_shaderCacheFails;
        checkpointf("M540 shader cache: %s shader failed to compile (see the shark lines above)", frag ? "fragment" : "vertex");
        g_shaderCacheUs += sceKernelGetProcessTimeWide() - t0;
        return false;
    }
    glShaderSource(sh, 1, &src, &len);
    glCompileShader(sh);
    GLint st = 0; glGetShaderiv(sh, GL_COMPILE_STATUS, &st);
    ok = st != 0;
    if (!ok) checkpointf("M532 shader cache: %s shader failed in vitaGL's own compile too (shark %s, GL error 0x%x)",
                         frag ? "fragment" : "vertex", g_sharkReady ? "up" : "DOWN", (unsigned)glGetError());
    g_shaderCacheUs += sceKernelGetProcessTimeWide() - t0;
    return ok;
}

bool CompileSkinShader(GLuint sh, const char* src, const char* what)
{
    const GLint len = (GLint)strlen(src);
    CompileCgCached(sh, src, len);
    GLint ok = 0;
    glGetShaderiv(sh, GL_COMPILE_STATUS, &ok);
    if (!ok)
    {
        char log[512] = { 0 }; GLsizei n = 0;
        glGetShaderInfoLog(sh, sizeof(log) - 1, &n, log);
        checkpointf("M364 GPU skinning: %s shader FAILED to compile: %s", what, log);
        return false;
    }
    return true;
}

static bool InitSkinProgVariant(GLuint& prog, SkProgLocs& L, const char* fragSrc, const char* label)
{
    GLuint vs = glCreateShader(GL_CG_VERTEX_SHADER_EXT);
    GLuint fs = glCreateShader(GL_CG_FRAGMENT_SHADER_EXT);
    if (!CompileSkinShader(vs, kSkinVertCg, "vertex") || !CompileSkinShader(fs, fragSrc, label)) return false;
    prog = glCreateProgram();
    glAttachShader(prog, vs);
    glAttachShader(prog, fs);
    glBindAttribLocation(prog, 0, "aPos");
    glBindAttribLocation(prog, 1, "aNormal");
    glBindAttribLocation(prog, 2, "aUV");
    glBindAttribLocation(prog, 3, "aBone");
    glLinkProgram(prog);
    GLint linked = 0;
    glGetProgramiv(prog, GL_LINK_STATUS, &linked);
    if (!linked) return false;
    L.mv = glGetUniformLocation(prog, "Umv");
    L.proj = glGetUniformLocation(prog, "Uproj");
    L.bones = glGetUniformLocation(prog, "Ubones");
    L.lightDir = glGetUniformLocation(prog, "UlightDir");
    L.light2Dir = glGetUniformLocation(prog, "Ulight2Dir"); L.light2Col = glGetUniformLocation(prog, "Ulight2Col");
    L.lightAmb = glGetUniformLocation(prog, "UlightAmb");
    L.lightDiff = glGetUniformLocation(prog, "UlightDiff");
    L.topAmb = glGetUniformLocation(prog, "UlightDiff2");
    L.upEye = glGetUniformLocation(prog, "UupEye");
    L.globalAmb = glGetUniformLocation(prog, "UglobalAmb");
    L.color = glGetUniformLocation(prog, "Ucolor");
    L.lit = glGetUniformLocation(prog, "Ulit");
    L.uvOff = glGetUniformLocation(prog, "UuvOff");
    L.spec = glGetUniformLocation(prog, "Uspec"); L.gloss = glGetUniformLocation(prog, "Ugloss");
    L.tex = glGetUniformLocation(prog, "Utex");
    L.useTex = glGetUniformLocation(prog, "UuseTex");
    L.alphaCut = glGetUniformLocation(prog, "UalphaCut");
    L.fade = glGetUniformLocation(prog, "Ufade");
    L.fogColor = glGetUniformLocation(prog, "UfogColor");
    L.fogRange = glGetUniformLocation(prog, "UfogRange");
    L.fogFar = glGetUniformLocation(prog, "UfogFar");
    L.fogOn = glGetUniformLocation(prog, "UfogOn");
    L.skyFar = glGetUniformLocation(prog, "UskyFar"); L.skyTex = glGetUniformLocation(prog, "UskyTex");
    L.alphaOut = glGetUniformLocation(prog, "UalphaOut"); L.fogBand = glGetUniformLocation(prog, "UfogBand");
    L.glowGain = glGetUniformLocation(prog, "UglowGain");
    L.dynPos = glGetUniformLocation(prog, "UdynPos"); L.dynCol = glGetUniformLocation(prog, "UdynCol");
    L.lvlPos = glGetUniformLocation(prog, "UlvlPos"); L.lvlCol = glGetUniformLocation(prog, "UlvlCol");
    L.shadowMvp = glGetUniformLocation(prog, "UshadowMvp"); L.shadowP = glGetUniformLocation(prog, "UshadowP");
    L.shadowTex = glGetUniformLocation(prog, "UshadowMap");
    return L.mv >= 0 && L.proj >= 0 && L.bones >= 0;
}

static void InitGpuSkinning(const float sunDir[4], const float sunAmbient[4], const float sunDiffuse[4],
                            const float fogColor[3], float fogStart, float fogEnd)
{
    float mv[16]; glGetFloatv(GL_MODELVIEW_MATRIX, mv);
    float ex = mv[0] * sunDir[0] + mv[4] * sunDir[1] + mv[8] * sunDir[2];
    float ey = mv[1] * sunDir[0] + mv[5] * sunDir[1] + mv[9] * sunDir[2];
    float ez = mv[2] * sunDir[0] + mv[6] * sunDir[1] + mv[10] * sunDir[2];
    const float el = sqrtf(ex * ex + ey * ey + ez * ez);
    if (el > 1e-6f) { g_sunEyeDir[0] = ex / el; g_sunEyeDir[1] = ey / el; g_sunEyeDir[2] = ez / el; }
    for (int i = 0; i < 4; ++i) { g_sunAmbient[i] = sunAmbient[i]; g_sunDiffuse[i] = sunDiffuse[i]; }
    g_fogColor[0] = fogColor[0]; g_fogColor[1] = fogColor[1]; g_fogColor[2] = fogColor[2]; g_fogColor[3] = 1.0f;
    g_fogStart = fogStart; g_fogEnd = fogEnd;

    if (!InitSkinProgVariant(g_skinProg, g_skloc, kSkinFragCg, "fragment"))
    {
        checkpoint("M364 GPU skinning: program FAILED to build - CPU skinning stays in use");
        return;
    }
    g_sklocCur = &g_skloc;
    g_gpuSkinOk = true;
    checkpointf("M364 GPU skinning: program READY (mv=%d proj=%d bones=%d light=%d fog=%d) sunEye=(%.2f,%.2f,%.2f)",
        (int)g_skloc.mv, (int)g_skloc.proj, (int)g_skloc.bones, (int)g_skloc.lightDir, (int)g_skloc.fogFar,
        g_sunEyeDir[0], g_sunEyeDir[1], g_sunEyeDir[2]);
    std::string src;
    if (OpaqueFragCg(src) && InitSkinProgVariant(g_skinOpaqueProg, g_sklocOpaque, src.c_str(), "fragment (opaque)"))
    {
        g_skinOpaqueOk = true;
        checkpointf("M534 skinned opaque program READY (fade=%d alphaCut=%d, both expected -1)",
                    (int)g_sklocOpaque.fade, (int)g_sklocOpaque.alphaCut);
    }
    else checkpoint("M534 skinned opaque program NOT available - every skinned segment keeps the discard path");
}

static GLuint g_worldProg = 0; static bool g_worldProgOk = false;
struct WorldProgLocs
{
    GLint mv = -1, proj = -1, sun = -1, sunCol = -1, light2Dir = -1, light2Col = -1,
          ambTop = -1, ambBot = -1, up = -1, color = -1, mode = -1, uvOff = -1,
          tex = -1, useTex = -1, alphaCut = -1, fade = -1, spec = -1, gloss = -1,
          fogColor = -1, fogRange = -1, fogFar = -1, fogOn = -1, dynPos = -1, dynCol = -1, lvlPos = -1, lvlCol = -1,
          shadowMvp = -1, shadowP = -1, shadowTex = -1, skyFar = -1, skyTex = -1, alphaOut = -1, fogBand = -1,
          glowGain = -1;
};
static WorldProgLocs g_wloc;
static WorldProgLocs g_wlocOpaque;
static WorldProgLocs g_wlocSimple;
static WorldProgLocs g_wlocNoShadow;
static WorldProgLocs g_wlocNoTex;
static WorldProgLocs g_wlocGateShadow;
static WorldProgLocs* g_wlocCur = &g_wloc;
static GLuint g_worldOpaqueProg = 0; static bool g_worldOpaqueOk = false;
static GLuint g_worldSimpleProg = 0; static bool g_worldSimpleOk = false;
static GLuint g_worldNoShadowProg = 0; static bool g_worldNoShadowOk = false;
static GLuint g_worldNoTexProg = 0; static bool g_worldNoTexOk = false;
static GLuint g_worldGateShadowProg = 0; static bool g_worldGateShadowOk = false;
static int g_fragab = -1;
static uint32_t g_opaqueDraws = 0, g_fadeDraws = 0;
static uint32_t g_alphaCutDraws = 0, g_skinOpaqueDraws = 0;
static const char* kWorldVertCg = DYN_LIGHT_CG R"(
uniform float4x4 Umv;
uniform float4x4 Uproj;
uniform float3 Usun;     // toward the sun, eye space
uniform float4 UsunCol;
uniform float3 Ulight2Dir;  // M496
uniform float4 Ulight2Col;
uniform float4 UambTop;
uniform float4 UambBot;
uniform float3 UupEye;   // world +Y, eye space
uniform float4 Ucolor;   // instance tint (CP team colour) - white otherwise
uniform float Umode;     // 0 lit, 1 prelit (baked colour), 2 unlit
uniform float2 UuvOff;
uniform float4x4 UshadowMvp; // M473
uniform float4 Uspec;        // M485: specular colour x sun (rgb), exponent (a)
void main(float3 aPos, float3 aNormal, float2 aUV, float4 aColor,
    float4 out vColor : COLOR, float2 out vUV : TEXCOORD0, float4 out vShadow : TEXCOORD1, float3 out vSpec : TEXCOORD2, float4 out gl_Position : POSITION)
{
    float4 mvPos = mul(float4(aPos, 1.0f), Umv);
    gl_Position = mul(mvPos, Uproj);
    float3 en = normalize(mul(float4(aNormal, 0.0f), Umv).xyz);
    float ndl = max(0.0f, dot(en, Usun));
    float t = dot(en, UupEye) * 0.5f + 0.5f;
    float4 lit = lerp(UambBot, UambTop, t) + UsunCol * ndl + Ulight2Col * max(0.0f, dot(en, Ulight2Dir)); // M496: + Light2
    lit = clamp(float4(lit.rgb / max(max(lit.r, max(lit.g, lit.b)), 1.0f), lit.a), 0.0f, 1.0f); // M530: T1 lighting_diffuse.h (colour kept)
    // M496: x1 again - user: x2 (M495) was "too bright", "bring it down to the
    // correct halved value". The x1 shot before M495 predates the StaticLighting
    // fix (cor1's bake was mostly missing), so x1 with the bake is the real look.
    float4 baked = aColor; // M485: alpha too (255 except Transparent segments - myg1's mist)
    float4 c = (Umode < 0.5f) ? lit : ((Umode < 1.5f) ? baked : float4(1.0f, 1.0f, 1.0f, 1.0f));
    if (Umode < 1.5f) c.rgb = min(c.rgb + DynLight(mvPos.xyz, en) + LvlLight(mvPos.xyz, en), float3(1.0f, 1.0f, 1.0f)); // M462 / ROOMLIGHT: lit and prelit take dynamic lights, and the level's own omnis (T1p)
    vColor = c * Ucolor;
    vUV = aUV + UuvOff;
    vShadow = mul(float4(aPos, 1.0f), UshadowMvp);
    vShadow.w = saturate(dot(en, Usun) * 8.0f); // M530: sun-facing (an ortho map's w is 1, unused) - fades over ~7 deg
    float3 hv = normalize(Usun + normalize(-mvPos.xyz));
    vSpec = (ndl > 0.0f) ? Uspec.rgb * pow(max(0.0f, dot(en, hv)), max(Uspec.a, 1.0f)) : float3(0.0f, 0.0f, 0.0f); // M485
}
)";
static bool InitWorldProgVariant(GLuint& prog, WorldProgLocs& L, const char* fragSrc, const char* label)
{
    GLuint vs = glCreateShader(GL_CG_VERTEX_SHADER_EXT);
    GLuint fs = glCreateShader(GL_CG_FRAGMENT_SHADER_EXT);
    if (!CompileSkinShader(vs, kWorldVertCg, "world vertex") || !CompileSkinShader(fs, fragSrc, label)) return false;
    prog = glCreateProgram();
    glAttachShader(prog, vs);
    glAttachShader(prog, fs);
    glBindAttribLocation(prog, 0, "aPos");
    glBindAttribLocation(prog, 1, "aNormal");
    glBindAttribLocation(prog, 2, "aUV");
    glBindAttribLocation(prog, 3, "aColor");
    glLinkProgram(prog);
    GLint linked = 0; glGetProgramiv(prog, GL_LINK_STATUS, &linked);
    if (!linked) return false;
    L.mv = glGetUniformLocation(prog, "Umv");       L.proj = glGetUniformLocation(prog, "Uproj");
    L.sun = glGetUniformLocation(prog, "Usun");     L.sunCol = glGetUniformLocation(prog, "UsunCol");
    L.light2Dir = glGetUniformLocation(prog, "Ulight2Dir"); L.light2Col = glGetUniformLocation(prog, "Ulight2Col");
    L.ambTop = glGetUniformLocation(prog, "UambTop"); L.ambBot = glGetUniformLocation(prog, "UambBot");
    L.up = glGetUniformLocation(prog, "UupEye");    L.color = glGetUniformLocation(prog, "Ucolor");
    L.mode = glGetUniformLocation(prog, "Umode");   L.uvOff = glGetUniformLocation(prog, "UuvOff");
    L.spec = glGetUniformLocation(prog, "Uspec"); L.gloss = glGetUniformLocation(prog, "Ugloss");
    L.tex = glGetUniformLocation(prog, "Utex");     L.useTex = glGetUniformLocation(prog, "UuseTex");
    L.alphaCut = glGetUniformLocation(prog, "UalphaCut");
    L.fade = glGetUniformLocation(prog, "Ufade");
    L.fogColor = glGetUniformLocation(prog, "UfogColor"); L.fogRange = glGetUniformLocation(prog, "UfogRange");
    L.fogFar = glGetUniformLocation(prog, "UfogFar");     L.fogOn = glGetUniformLocation(prog, "UfogOn");
    L.skyFar = glGetUniformLocation(prog, "UskyFar");     L.skyTex = glGetUniformLocation(prog, "UskyTex");
    L.alphaOut = glGetUniformLocation(prog, "UalphaOut"); L.fogBand = glGetUniformLocation(prog, "UfogBand");
    L.glowGain = glGetUniformLocation(prog, "UglowGain");
    L.dynPos = glGetUniformLocation(prog, "UdynPos");     L.dynCol = glGetUniformLocation(prog, "UdynCol");
    L.lvlPos = glGetUniformLocation(prog, "UlvlPos");     L.lvlCol = glGetUniformLocation(prog, "UlvlCol");
    L.shadowMvp = glGetUniformLocation(prog, "UshadowMvp"); L.shadowP = glGetUniformLocation(prog, "UshadowP");
    L.shadowTex = glGetUniformLocation(prog, "UshadowMap");
    return L.mv >= 0 && L.proj >= 0 && L.mode >= 0;
}

static void InitWorldProgram()
{
    if (!InitWorldProgVariant(g_worldProg, g_wloc, kSkinFragCg, "world fragment"))
    { checkpoint("M458 world program FAILED to link - fixed function stays in use"); return; }
    g_worldProgOk = true;
    checkpointf("M458 world program READY (mv=%d mode=%d sun=%d)", (int)g_wloc.mv, (int)g_wloc.mode, (int)g_wloc.sun);
    std::string src;
    if (OpaqueFragCg(src) && InitWorldProgVariant(g_worldOpaqueProg, g_wlocOpaque, src.c_str(), "world fragment (opaque)"))
    {
        g_worldOpaqueOk = true;
        checkpointf("M533 world opaque program READY (fade=%d alphaCut=%d, both expected -1)",
                    (int)g_wlocOpaque.fade, (int)g_wlocOpaque.alphaCut);
    }
    else checkpoint("M533 world opaque program NOT available - every static keeps the discard path");
}

static bool g_worldDiagTried = false;
static void InitWorldDiagProgs()
{
    if (g_worldDiagTried || !g_worldProgOk) return;
    g_worldDiagTried = true;
    if (InitWorldProgVariant(g_worldSimpleProg, g_wlocSimple, kWorldSimpleFragCg, "world fragment (flat, diagnostic)"))
        g_worldSimpleOk = true;
    else checkpoint("M533 flat world fragment NOT available - \"simplefrag\" stays off");
    std::string v;
    if (WorldFragVariant(v, true, false) && InitWorldProgVariant(g_worldNoShadowProg, g_wlocNoShadow, v.c_str(), "world fragment (no shadow, diagnostic)"))
        g_worldNoShadowOk = true;
    if (WorldFragVariant(v, false, true) && InitWorldProgVariant(g_worldNoTexProg, g_wlocNoTex, v.c_str(), "world fragment (no texture, diagnostic)"))
        g_worldNoTexOk = true;
    g_worldGateShadowOk = false;
    checkpointf("M533 fragab programs: noshadow %d notex %d gated-shadow %d (gate is in the base program now)",
                (int)g_worldNoShadowOk, (int)g_worldNoTexOk, (int)g_worldGateShadowOk);
}

static GLuint WorldProgForVar(int v)
{
    if (v == 1) return g_worldOpaqueProg;
    if (v == 2) return g_worldNoShadowProg;
    if (v == 3) return g_worldNoTexProg;
    if (v == 4) return g_worldSimpleProg;
    if (v == 5) return g_worldGateShadowProg;
    return g_worldProg;
}
static void Mat4Multiply(const float a[16], const float b[16], float out[16]);
static uint64_t g_shadowUs = 0;
static GLuint g_shadowProg = 0; static bool g_shadowProgOk = false;
static GLint g_uShMv = -1, g_uShProj = -1, g_uShBones = -1, g_uShLight = -1, g_uShExt = -1, g_uShPlane = -1, g_uShColor = -1;
static const float SHADOW_EXTRUDE_M = 25.0f;
static const float SHADOW_CAST_RANGE_M = 34.0f;
struct ShadowCaster { const ModelData* md; float model[16]; float groundY; float reach = 1.0f; };
static std::vector<ShadowCaster> g_shadowCasters;
static const char* kShadowVertCg = R"(
uniform float4x4 Umv;
uniform float4x4 Uproj;
uniform float4 Ubones[192];
uniform float3 Ulight;   // toward the light, MODEL space
uniform float Uext;
uniform float4 Uplane;   // M459b: the ground plane under the caster, MODEL space (n.xyz, d: n.p + d = 0)
float3 skin(float bone, float3 p)
{
    int b = (int)bone * 3;
    float4 p4 = float4(p, 1.0f);
    return float3(dot(Ubones[b], p4), dot(Ubones[b + 1], p4), dot(Ubones[b + 2], p4));
}
void main(float3 aA, float3 aB, float3 aC, float3 aBone, float aCorner, float4 out gl_Position : POSITION)
{
    // aA/aB/aC: the face's corners in ONE canonical order (identical on all
    // three of its vertices); aCorner: which of them this vertex is.
    float3 P0 = skin(aBone.x, aA);
    float3 P1 = skin(aBone.y, aB);
    float3 P2 = skin(aBone.z, aC);
    float3 n = cross(P1 - P0, P2 - P0);
    float3 P = (aCorner < 0.5f) ? P0 : ((aCorner < 1.5f) ? P1 : P2);
    // M459b: PROJECTED onto the ground plane along the light - a flat
    // silhouette on the ground (user: "a flat thing on the ground projected
    // from the object"). The stencil volume path (extrude when dot(n,L) < 0)
    // stays in the history: the retail volumes do not behave as one closed
    // solid under extrusion (tools/check_shadow_volumes SIMULATE).
    float denom = dot(Uplane.xyz, Ulight);
    float k = (dot(Uplane.xyz, P) + Uplane.w) / ((abs(denom) > 0.05f) ? denom : 0.05f);
    P = P - Ulight * k;
    gl_Position = mul(mul(float4(P, 1.0f), Umv), Uproj);
}
)";
static const char* kShadowFragCg = R"(
uniform float4 Ucolor;
float4 main() : COLOR { return Ucolor; }
)";
static void InitShadowProgram()
{
    GLuint vs = glCreateShader(GL_CG_VERTEX_SHADER_EXT);
    GLuint fs = glCreateShader(GL_CG_FRAGMENT_SHADER_EXT);
    if (!CompileSkinShader(vs, kShadowVertCg, "shadow vertex") || !CompileSkinShader(fs, kShadowFragCg, "shadow fragment")) return;
    g_shadowProg = glCreateProgram();
    glAttachShader(g_shadowProg, vs);
    glAttachShader(g_shadowProg, fs);
    glBindAttribLocation(g_shadowProg, 0, "aA");
    glBindAttribLocation(g_shadowProg, 1, "aB");
    glBindAttribLocation(g_shadowProg, 2, "aC");
    glBindAttribLocation(g_shadowProg, 3, "aBone");
    glBindAttribLocation(g_shadowProg, 4, "aCorner");
    glLinkProgram(g_shadowProg);
    GLint linked = 0; glGetProgramiv(g_shadowProg, GL_LINK_STATUS, &linked);
    if (!linked) { checkpoint("M459 shadow program FAILED to link - no shadows"); return; }
    g_uShMv = glGetUniformLocation(g_shadowProg, "Umv");     g_uShProj = glGetUniformLocation(g_shadowProg, "Uproj");
    g_uShBones = glGetUniformLocation(g_shadowProg, "Ubones"); g_uShLight = glGetUniformLocation(g_shadowProg, "Ulight");
    g_uShExt = glGetUniformLocation(g_shadowProg, "Uext");
    g_uShPlane = glGetUniformLocation(g_shadowProg, "Uplane");
    g_uShColor = glGetUniformLocation(g_shadowProg, "Ucolor");
    g_shadowProgOk = (g_uShMv >= 0 && g_uShProj >= 0 && g_uShBones >= 0 && g_uShLight >= 0);
    checkpointf("M459 shadow program %s", g_shadowProgOk ? "READY" : "missing uniforms");
}
static void UploadShadowCasters(ShadowCasterSet& set)
{
    for (ShadowCasterSet::Part& p : set.parts)
    {
        glGenBuffers(1, &p.vbo);
        glBindBuffer(GL_ARRAY_BUFFER, p.vbo);
        glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(p.verts.size() * sizeof(float)), p.verts.data(), GL_STATIC_DRAW);
        glGenBuffers(1, &p.ibo);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, p.ibo);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, (GLsizeiptr)(p.tris.size() * sizeof(uint16_t)), p.tris.data(), GL_STATIC_DRAW);
        g_gpuVboBytes += p.verts.size() * sizeof(float) + p.tris.size() * sizeof(uint16_t);
        std::vector<float>().swap(p.verts); std::vector<uint16_t>().swap(p.tris);
    }
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    set.uploaded = true;
}
static uint32_t g_shadowCastersDrawn = 0;
static void DrawShadowVolumes(const float view[16])
{
    g_shadowCastersDrawn = 0;
    if (!g_shadowProgOk || g_shadowCasters.empty()) return;
    const uint64_t shT0 = sceKernelGetProcessTimeWide();
    float proj[16]; glGetFloatv(GL_PROJECTION_MATRIX, proj);
    glClearStencil(0);
    glClear(GL_STENCIL_BUFFER_BIT);
    glEnable(GL_STENCIL_TEST);
    glStencilMask(0xFF);
    glStencilFunc(GL_EQUAL, 0, 0xFF);
    glStencilOp(GL_KEEP, GL_KEEP, GL_INCR);
    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, g_worldAlphaMask ? GL_FALSE : GL_TRUE);
    glEnable(GL_POLYGON_OFFSET_FILL);
    glPolygonOffset(-1.0f, -64.0f);
    glUseProgram(g_shadowProg);
    glUniformMatrix4fv(g_uShProj, 1, GL_FALSE, proj);
    glUniform1f(g_uShExt, SHADOW_EXTRUDE_M);
    const float shadowCol[4] = { 0.0f, 0.0f, 0.0f, 1.0f - g_shadowFactor };
    glUniform4fv(g_uShColor, 1, shadowCol);
    glEnableVertexAttribArray(0); glEnableVertexAttribArray(1); glEnableVertexAttribArray(2); glEnableVertexAttribArray(3); glEnableVertexAttribArray(4);
    const float* L = g_shadowLightDir;
    for (const ShadowCaster& c : g_shadowCasters)
    {
        ShadowCasterSet& set = *c.md->shadow;
        if (!set.uploaded) UploadShadowCasters(set);
        float mv[16]; Mat4Multiply(view, c.model, mv);
        glUniformMatrix4fv(g_uShMv, 1, GL_FALSE, mv);
        auto toModelDir = [&](const float w[3], float o[3]) {
            o[0] = c.model[0] * w[0] + c.model[1] * w[1] + c.model[2] * w[2];
            o[1] = c.model[4] * w[0] + c.model[5] * w[1] + c.model[6] * w[2];
            o[2] = c.model[8] * w[0] + c.model[9] * w[1] + c.model[10] * w[2]; };
        float lm[3]; toModelDir(L, lm);
        glUniform3fv(g_uShLight, 1, lm);
        const float up[3] = { 0.0f, 1.0f, 0.0f };
        float nm[3]; toModelDir(up, nm);
        const float rel[3] = { 0.0f - c.model[12] * 0.0f, c.groundY - c.model[13], 0.0f };
        float pm[3]; toModelDir(rel, pm);
        const float plane[4] = { nm[0], nm[1], nm[2], -(nm[0] * pm[0] + nm[1] * pm[1] + nm[2] * pm[2]) };
        glUniform4fv(g_uShPlane, 1, plane);
        glUniform4fv(g_uShBones, (GLsizei)(c.md->bonePalette.size() / 4), c.md->bonePalette.data());
        for (const ShadowCasterSet::Part& p : set.parts)
        {
            glBindBuffer(GL_ARRAY_BUFFER, p.vbo);
            glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 52, (const void*)0);
            glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 52, (const void*)12);
            glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, 52, (const void*)24);
            glVertexAttribPointer(3, 3, GL_FLOAT, GL_FALSE, 52, (const void*)36);
            glVertexAttribPointer(4, 1, GL_FLOAT, GL_FALSE, 52, (const void*)48);
            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, p.ibo);
            glDrawElements(GL_TRIANGLES, p.indexCount, GL_UNSIGNED_SHORT, (const void*)0);
        }
        ++g_shadowCastersDrawn;
    }
    glDisableVertexAttribArray(0); glDisableVertexAttribArray(1); glDisableVertexAttribArray(2); glDisableVertexAttribArray(3); glDisableVertexAttribArray(4);
    glBindBuffer(GL_ARRAY_BUFFER, 0); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    glUseProgram(0);
    glDisable(GL_POLYGON_OFFSET_FILL);
    glPolygonOffset(0.0f, 0.0f);
    glDisable(GL_STENCIL_TEST);
    glDepthMask(GL_TRUE);
    ApplyPass(PASS_INSTANCES);
    g_shadowUs += sceKernelGetProcessTimeWide() - shT0;
}

static const char* kShadowCasterVertCg = R"(
uniform float4x4 Umvp;
uniform float4 Ubones[192];
void main(float3 aPos, float3 aNormal, float2 aUV, float aBone,
    float out vDepth : TEXCOORD0, float4 out gl_Position : POSITION)
{
    int b = (int)aBone * 3;
    float4 p4 = float4(aPos, 1.0f);
    float3 p = float3(dot(Ubones[b], p4), dot(Ubones[b + 1], p4), dot(Ubones[b + 2], p4));
    gl_Position = mul(float4(p, 1.0f), Umvp);
    vDepth = gl_Position.z * 0.5f + 0.5f;
}
)";
static const char* kShadowCasterFragCg = R"(
uniform float Ureach;
float4 main(float vDepth : TEXCOORD0) : COLOR
{
    // M474: R = coverage (0 = a caster), G = depth over the tight 79 m
    // light range (8 bits, ~0.3 m). Both FILTER smoothly: the edge ramps.
    // M530: B = the farthest depth this caster's shadow reaches (its own height along the light,
    // OURS) - a receiver beyond it (the floor BELOW a ledge the unit stands on) stays lit.
    float d = clamp(vDepth, 0.0f, 1.0f);
    return float4(0.0f, d, clamp(d + Ureach, 0.0f, 1.0f), 1.0f);
}
)";
static void InitShadowMap()
{
    GLuint vs = glCreateShader(GL_CG_VERTEX_SHADER_EXT), fs = glCreateShader(GL_CG_FRAGMENT_SHADER_EXT);
    if (!CompileSkinShader(vs, kShadowCasterVertCg, "shadow caster vertex") || !CompileSkinShader(fs, kShadowCasterFragCg, "shadow caster fragment"))
    { checkpoint("M473 shadow map: caster program FAILED - projected shadows stay"); return; }
    g_smProg = glCreateProgram();
    glAttachShader(g_smProg, vs); glAttachShader(g_smProg, fs);
    glBindAttribLocation(g_smProg, 0, "aPos"); glBindAttribLocation(g_smProg, 1, "aNormal");
    glBindAttribLocation(g_smProg, 2, "aUV");  glBindAttribLocation(g_smProg, 3, "aBone");
    glLinkProgram(g_smProg);
    GLint linked = 0; glGetProgramiv(g_smProg, GL_LINK_STATUS, &linked);
    if (!linked) { checkpoint("M473 shadow map: caster program did not link - projected shadows stay"); return; }
    g_uSmMvp = glGetUniformLocation(g_smProg, "Umvp"); g_uSmBones = glGetUniformLocation(g_smProg, "Ubones");
    g_uSmReach = glGetUniformLocation(g_smProg, "Ureach");
    glGenTextures(1, &g_smTex);
    glBindTexture(GL_TEXTURE_2D, g_smTex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, SHADOW_MAP_SIZE, SHADOW_MAP_SIZE, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glGenFramebuffers(1, &g_smFbo);
    glBindFramebuffer(GL_FRAMEBUFFER, g_smFbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, g_smTex, 0);
    glGenRenderbuffers(1, &g_smRb);
    glBindRenderbuffer(GL_RENDERBUFFER, g_smRb);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, SHADOW_MAP_SIZE, SHADOW_MAP_SIZE);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, g_smRb);
    glBindRenderbuffer(GL_RENDERBUFFER, 0);
    g_smOk = (glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glBindTexture(GL_TEXTURE_2D, 0);
    checkpointf("M473 shadow map: %s (%dx%d, +-%.0f m)", g_smOk ? "READY" : "framebuffer INCOMPLETE - projected shadows stay",
        SHADOW_MAP_SIZE, SHADOW_MAP_SIZE, SHADOW_MAP_HALF_M);
}
static const int STATIC_SM_SIZE = 1024;
static GLuint g_staticSmTex = 0;
static float g_staticSmMat[16];
static bool g_staticSmOn = false;
static bool g_staticSmDebugDraw = false;
static const char* kStaticCasterVertCg = R"(
uniform float4x4 Umvp;
void main(float3 aPos, float4 out gl_Position : POSITION) { gl_Position = mul(float4(aPos, 1.0f), Umvp); }
)";
static const char* kStaticCasterFragCg = R"(
float4 main() : COLOR { return float4(0.0f, 0.0f, 0.0f, 1.0f); }
)";
static void BuildStaticShadowMap(const std::vector<PlacedInstance>& placed, const std::vector<ModelData>& uniqueModels,
                                 const Vector3& bmin, const Vector3& bmax)
{
    if (g_sunStatic) { checkpoint("M485 static shadows: the sun is baked (Static) - none"); return; }
    const uint64_t t0 = sceKernelGetProcessTimeWide();
    GLuint vs = glCreateShader(GL_CG_VERTEX_SHADER_EXT), fs = glCreateShader(GL_CG_FRAGMENT_SHADER_EXT);
    if (!CompileSkinShader(vs, kStaticCasterVertCg, "static caster vertex") || !CompileSkinShader(fs, kStaticCasterFragCg, "static caster fragment"))
    { checkpoint("M485 static shadows: caster program FAILED"); return; }
    GLuint prog = glCreateProgram();
    glAttachShader(prog, vs); glAttachShader(prog, fs);
    glBindAttribLocation(prog, 0, "aPos");
    glLinkProgram(prog);
    GLint linked = 0; glGetProgramiv(prog, GL_LINK_STATUS, &linked);
    if (!linked) { checkpoint("M485 static shadows: caster program did not link"); return; }
    const GLint uMvp = glGetUniformLocation(prog, "Umvp");
    const float* L = g_sunWorldDir;
    const float f[3] = { -L[0], -L[1], -L[2] };
    float sx = -f[2], sy = 0.0f, sz = f[0];
    const float sl = sqrtf(sx * sx + sz * sz); if (sl < 1e-4f) { sx = 1.0f; sz = 0.0f; } else { sx /= sl; sz /= sl; }
    const float ux = sy * f[2] - sz * f[1], uy = sz * f[0] - sx * f[2], uz = sx * f[1] - sy * f[0];
    float lo[3] = { 1e30f, 1e30f, 1e30f }, hi[3] = { -1e30f, -1e30f, -1e30f };
    for (int c = 0; c < 8; ++c)
    {
        const float px = (c & 1) ? bmax.m_X : bmin.m_X, py = (c & 2) ? bmax.m_Y : bmin.m_Y, pz = (c & 4) ? bmax.m_Z : bmin.m_Z;
        const float v[3] = { sx * px + sy * py + sz * pz, ux * px + uy * py + uz * pz, f[0] * px + f[1] * py + f[2] * pz };
        for (int k = 0; k < 3; ++k) { lo[k] = fminf(lo[k], v[k]); hi[k] = fmaxf(hi[k], v[k]); }
    }
    lo[2] -= 1.0f; hi[2] += 1.0f;
    const float view[16] = { sx, ux, -f[0], 0,  sy, uy, -f[1], 0,  sz, uz, -f[2], 0,  0, 0, 0, 1 };
    const float n = lo[2], fa = hi[2];
    const float ortho[16] = { 2.0f / (hi[0] - lo[0]), 0, 0, 0,  0, 2.0f / (hi[1] - lo[1]), 0, 0,  0, 0, -2.0f / (fa - n), 0,
                              -(hi[0] + lo[0]) / (hi[0] - lo[0]), -(hi[1] + lo[1]) / (hi[1] - lo[1]), -(fa + n) / (fa - n), 1 };
    const float bias[16] = { 0.5f, 0, 0, 0,  0, 0.5f, 0, 0,  0, 0, 0.5f, 0,  0.5f, 0.5f, 0.5f, 1 };
    float vp[16]; Mat4MultiplySm(ortho, view, vp);
    Mat4MultiplySm(bias, vp, g_staticSmMat);
    glGenTextures(1, &g_staticSmTex);
    glBindTexture(GL_TEXTURE_2D, g_staticSmTex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, STATIC_SM_SIZE, STATIC_SM_SIZE, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    GLuint fbo = 0, rb = 0;
    glGenFramebuffers(1, &fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, g_staticSmTex, 0);
    glGenRenderbuffers(1, &rb);
    glBindRenderbuffer(GL_RENDERBUFFER, rb);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, STATIC_SM_SIZE, STATIC_SM_SIZE);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, rb);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
    {
        checkpoint("M485 static shadows: framebuffer INCOMPLETE");
        glBindFramebuffer(GL_FRAMEBUFFER, 0); glDeleteFramebuffers(1, &fbo); glDeleteRenderbuffers(1, &rb);
        glDeleteTextures(1, &g_staticSmTex); g_staticSmTex = 0; return;
    }
    glViewport(0, 0, STATIC_SM_SIZE, STATIC_SM_SIZE);
    glDisable(GL_BLEND); glDisable(GL_ALPHA_TEST); glDisable(GL_STENCIL_TEST); glDisable(GL_CULL_FACE);
    glDisable(GL_LIGHTING); glDisable(GL_FOG);
    glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LEQUAL); glDepthMask(GL_TRUE); glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    GLfloat prevClear[4]; glGetFloatv(GL_COLOR_CLEAR_VALUE, prevClear);
    glClearColor(1.0f, 1.0f, 1.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glUseProgram(prog);
    glEnableVertexAttribArray(0);
    uint32_t casters = 0, tris = 0;
    for (const PlacedInstance& pi : placed)
    {
        if (pi.isSoldier || pi.isVehicle || pi.isActiveOrdnance || pi.modelIndex >= uniqueModels.size()) continue;
        const ModelData& md = uniqueModels[pi.modelIndex];
        if (md.boundRadius > 300.0f) continue;
        float model[16]; QuatToMatrix(pi.rotation, model);
        model[12] = pi.position.m_X; model[13] = pi.position.m_Y; model[14] = pi.position.m_Z;
        float mvp[16]; Mat4MultiplySm(vp, model, mvp);
        glUniformMatrix4fv(uMvp, 1, GL_FALSE, mvp);
        bool any = false;
        for (const SegmentData& sd : md.segments)
        {
            if (sd.interleavedVbo == 0 || sd.indexVbo == 0 || sd.transparent || sd.glow) continue;
            glBindBuffer(GL_ARRAY_BUFFER, sd.interleavedVbo);
            glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 32, (const void*)0);
            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, sd.indexVbo);
            glDrawElements(sd.glMode, sd.iCount, GL_UNSIGNED_SHORT, (const void*)0);
            tris += sd.iCount / 3; any = true;
        }
        if (any) ++casters;
    }
    glDisableVertexAttribArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    glUseProgram(0);
    glFinish();
    glClearColor(prevClear[0], prevClear[1], prevClear[2], prevClear[3]);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, SCREEN_W, SCREEN_H);
    glDeleteFramebuffers(1, &fbo); glDeleteRenderbuffers(1, &rb);
    glBindTexture(GL_TEXTURE_2D, 0);
    g_staticSmOn = true;
    checkpointf("M485 static shadows: %u casters (%u tris) into %dx%d over %.0f x %.0f m (light space), %.1f ms",
                casters, tris, STATIC_SM_SIZE, STATIC_SM_SIZE, hi[0] - lo[0], hi[1] - lo[1],
                (sceKernelGetProcessTimeWide() - t0) / 1000.0f);
}
static void RenderShadowMap(const Vector3& centre)
{
    g_smActive = false; g_smCastersDrawn = 0; g_smUs = 0;
    if (!g_smOk || g_shadowCasters.empty()) return;
    const uint64_t t0 = sceKernelGetProcessTimeWide();
    g_shadowFactorForMap = g_shadowFactor;
    const float* L = g_shadowLightDir;
    const float f[3] = { -L[0], -L[1], -L[2] };
    float sx = f[1] * 0.0f - f[2] * 1.0f, sy = f[2] * 0.0f - f[0] * 0.0f, sz = f[0] * 1.0f - f[1] * 0.0f;
    const float sl = sqrtf(sx * sx + sy * sy + sz * sz); sx /= sl; sy /= sl; sz /= sl;
    const float ux = sy * f[2] - sz * f[1], uy = sz * f[0] - sx * f[2], uz = sx * f[1] - sy * f[0];
    const float ex = centre.m_X + L[0] * 40.0f, ey = centre.m_Y + L[1] * 40.0f, ez = centre.m_Z + L[2] * 40.0f;
    float view[16] = { sx, ux, -f[0], 0,  sy, uy, -f[1], 0,  sz, uz, -f[2], 0,
                       -(sx * ex + sy * ey + sz * ez), -(ux * ex + uy * ey + uz * ez), (f[0] * ex + f[1] * ey + f[2] * ez), 1 };
    const float texel = 2.0f * SHADOW_MAP_HALF_M / (float)SHADOW_MAP_SIZE;
    view[12] = floorf(view[12] / texel + 0.5f) * texel;
    view[13] = floorf(view[13] / texel + 0.5f) * texel;
    const float n = 1.0f, fa = 80.0f, h = SHADOW_MAP_HALF_M;
    const float ortho[16] = { 1.0f / h, 0, 0, 0,  0, 1.0f / h, 0, 0,  0, 0, -2.0f / (fa - n), 0,  0, 0, -(fa + n) / (fa - n), 1 };
    const float bias[16] = { 0.5f, 0, 0, 0,  0, 0.5f, 0, 0,  0, 0, 0.5f, 0,  0.5f, 0.5f, 0.5f, 1 };
    float vp[16]; Mat4MultiplySm(ortho, view, vp);
    Mat4MultiplySm(bias, vp, g_smTexVP);
    glBindFramebuffer(GL_FRAMEBUFFER, g_smFbo);
    glViewport(0, 0, SHADOW_MAP_SIZE, SHADOW_MAP_SIZE);
    glDisable(GL_BLEND); glDisable(GL_ALPHA_TEST); glDisable(GL_STENCIL_TEST); glDisable(GL_CULL_FACE);
    glDisable(GL_LIGHTING); glDisable(GL_FOG); glDisable(GL_POLYGON_OFFSET_FILL);
    glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LEQUAL); glDepthMask(GL_TRUE);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    GLfloat prevClear[4]; glGetFloatv(GL_COLOR_CLEAR_VALUE, prevClear);
    glClearColor(1.0f, 1.0f, 1.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glClearColor(prevClear[0], prevClear[1], prevClear[2], prevClear[3]);
    glUseProgram(g_smProg);
    glEnableVertexAttribArray(0); glEnableVertexAttribArray(1); glEnableVertexAttribArray(2); glEnableVertexAttribArray(3);
    for (const ShadowCaster& c : g_shadowCasters)
    {
        const ModelData& md = *c.md;
        if (!md.gpuSkin || md.bonePalette.empty()) continue;
        float mvp[16]; Mat4MultiplySm(vp, c.model, mvp);
        glUniformMatrix4fv(g_uSmMvp, 1, GL_FALSE, mvp);
        glUniform1f(g_uSmReach, c.reach);
        glUniform4fv(g_uSmBones, (GLsizei)(md.bonePalette.size() / 4), md.bonePalette.data());
        for (const SegmentData& sd : md.segments)
        {
            if (sd.skinVbo == 0 || sd.skinIbo == 0 || sd.transparent) continue;
            glBindBuffer(GL_ARRAY_BUFFER, sd.skinVbo);
            glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 36, (const void*)0);
            glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 36, (const void*)12);
            glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 36, (const void*)24);
            glVertexAttribPointer(3, 1, GL_FLOAT, GL_FALSE, 36, (const void*)32);
            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, sd.skinIbo);
            glDrawElements(sd.glMode, sd.iCount, GL_UNSIGNED_SHORT, (const void*)0);
        }
        ++g_smCastersDrawn;
    }
    glDisableVertexAttribArray(0); glDisableVertexAttribArray(1); glDisableVertexAttribArray(2); glDisableVertexAttribArray(3);
    glBindBuffer(GL_ARRAY_BUFFER, 0); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    glUseProgram(0);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, SCREEN_W, SCREEN_H);
    g_smActive = g_smCastersDrawn > 0;
    g_smUs = sceKernelGetProcessTimeWide() - t0;
}

static void BeginWorldBatch(const float proj[16], bool fogOn, int variant)
{
    g_wlocCur = (variant == 1) ? &g_wlocOpaque : (variant == 2) ? &g_wlocNoShadow : (variant == 3) ? &g_wlocNoTex : (variant == 4) ? &g_wlocSimple : (variant == 5) ? &g_wlocGateShadow : &g_wloc;
    const WorldProgLocs& L = *g_wlocCur;
    glUseProgram(WorldProgForVar(variant));
    glUniformMatrix4fv(L.proj, 1, GL_FALSE, proj);
    glUniform3fv(L.sun, 1, g_sunEyeDir);
    if (L.light2Dir >= 0) { const float c2[4] = { g_light2Color[0], g_light2Color[1], g_light2Color[2], 0.0f }; glUniform3fv(L.light2Dir, 1, g_light2EyeDir); glUniform4fv(L.light2Col, 1, c2); }
    if (L.dynPos >= 0) glUniform4fv(L.dynPos, DYN_LIGHTS, &g_dynEye[0][0]);
    if (L.dynCol >= 0) glUniform4fv(L.dynCol, DYN_LIGHTS, &g_dynCol[0][0]);
    if (L.lvlPos >= 0) glUniform4fv(L.lvlPos, LVL_LIGHTS, &g_lvlEye[0][0]);
    if (L.lvlCol >= 0) glUniform4fv(L.lvlCol, LVL_LIGHTS, &g_lvlCol[0][0]);
    const float sun[4] = { g_sunColor[0] * StaticSunK(), g_sunColor[1] * StaticSunK(), g_sunColor[2] * StaticSunK(), 1.0f };
    const float flat[4] = { 0.5f * (g_ambTop[0] + g_ambBottom[0]), 0.5f * (g_ambTop[1] + g_ambBottom[1]), 0.5f * (g_ambTop[2] + g_ambBottom[2]), 1.0f };
    glUniform4fv(L.sunCol, 1, sun);
    glUniform4fv(L.ambTop, 1, flat);
    glUniform4fv(L.ambBot, 1, flat);
    glUniform3fv(L.up, 1, g_viewUpEye);
    glUniform1i(L.tex, 0);
    glUniform4fv(L.fogColor, 1, g_fogColor);
    glUniform1f(L.fogRange, g_fogEnd - g_fogStart);
    glUniform1f(L.fogFar, g_fogEnd);
    glUniform1f(L.fogOn, fogOn ? 1.0f : 0.0f);
    if (L.skyFar >= 0) glUniform4fv(L.skyFar, 1, g_skyFarU);
    if (L.skyTex >= 0) glUniform1i(L.skyTex, 7);
    if (L.alphaOut >= 0) glUniform1f(L.alphaOut, 1.0f);
    if (L.glowGain >= 0) glUniform1f(L.glowGain, 0.0f);
    if (L.fogBand >= 0) glUniform2fv(L.fogBand, 1, g_fogBand);
    BindShadowReceiver(L.shadowP, L.shadowTex);
    glEnableVertexAttribArray(0);
    glEnableVertexAttribArray(1);
    glEnableVertexAttribArray(2);
    glEnableVertexAttribArray(3);
}
static void DrawWorldSegment(const SegmentData& sd, const float mv[16], const float col[4], float animClockSec)
{
    const WorldProgLocs& L = *g_wlocCur;
    const bool prelit = (sd.bakedColorVbo != 0);
    glUniformMatrix4fv(L.mv, 1, GL_FALSE, mv);
    glUniform4fv(L.color, 1, col);
    glUniform1f(L.mode, sd.glow ? 2.0f : (prelit ? 1.0f : 0.0f));
    const float uvOff[2] = { (sd.scrolling ? sd.scrollU * animClockSec : 0.0f) + sd.uvOffU, (sd.scrolling ? sd.scrollV * animClockSec : 0.0f) + sd.uvOffV };
    glUniform2fv(L.uvOff, 1, uvOff);
    glUniform1f(L.useTex, (sd.texId != 0 && !(g_dbgSkip & 8192)) ? 1.0f : 0.0f);
    if (L.glowGain >= 0) glUniform1f(L.glowGain, (sd.glow && !sd.transparent && !g_glowOldDbg) ? 1.0f : 0.0f);
    glUniform1f(L.alphaCut, sd.hardedged ? 0.5f : -1.0f);
    {
        const float sp[4] = { sd.spec[0] * g_sunColor[0], sd.spec[1] * g_sunColor[1], sd.spec[2] * g_sunColor[2], sd.spec[3] };
        glUniform4fv(L.spec, 1, sp); glUniform1f(L.gloss, sd.glossmap ? 1.0f : 0.0f);
    }
    glBindBuffer(GL_ARRAY_BUFFER, prelit ? sd.bakedColorVbo : sd.interleavedVbo);
    glVertexAttribPointer(3, 4, GL_UNSIGNED_BYTE, GL_TRUE, prelit ? 0 : 32, (const void*)0);
    glBindBuffer(GL_ARRAY_BUFFER, sd.interleavedVbo);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 32, (const void*)0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 32, (const void*)12);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 32, (const void*)24);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, sd.indexVbo);
    const bool emissive = g_worldAlphaMask && sd.glow;
    const bool opaqueWrite = g_worldAlphaMask && g_opaqueAlphaWrite && g_wlocCur == &g_wlocOpaque;
    const bool cutout = g_worldAlphaMask && g_opaqueAlphaWrite && sd.hardedged && !sd.transparent;
    if (g_alphaLeakDbg) { if ((opaqueWrite || cutout || emissive) && L.alphaOut >= 0) glUniform1f(L.alphaOut, sd.glow ? 1.0f : 0.0f); }
    else if (L.alphaOut >= 0) glUniform1f(L.alphaOut, (opaqueWrite || cutout || emissive) ? (sd.glow ? 1.0f : 0.0f) : 1.0f);
    if (cutout) glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    if (emissive && !opaqueWrite) glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glDrawElements(sd.glMode, sd.iCount, GL_UNSIGNED_SHORT, (const void*)0);
    if (emissive && !opaqueWrite) glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_FALSE);
    if (cutout) glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_FALSE);
}

static void EnsureGpuSkinning(std::vector<ModelData>& uniqueModels)
{
    if (!g_gpuSkinOk) return;
    static int s_apOld = -1;
    if (s_apOld < 0) { s_apOld = 0; char b[256] = {}; if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); if (strstr(b, "armposeold")) s_apOld = 1; } }
    static std::map<const void*, std::pair<GLuint, GLuint>> s_bufByMesh;
    for (ModelData& md : uniqueModels)
    {
        if (md.gpuSkinChecked) continue;
        md.gpuSkinChecked = true;
        if (!md.isAnimated || md.bindBones.Size() == 0 || md.bindBones.Size() > (size_t)GPU_SKIN_MAX_BONES) continue;
        bool any = false, ok = true;
        for (SegmentData& sd : md.segments)
        {
            if (sd.localVerts == nullptr || sd.vertexBoneIndices == nullptr) continue;
            if (sd.indices == nullptr || sd.iCount == 0 || sd.vCount == 0) { ok = false; break; }
            auto it = s_bufByMesh.find((const void*)sd.localVerts);
            if (it == s_bufByMesh.end())
            {
                std::vector<float> v((size_t)sd.vCount * 9);
                for (uint32_t i = 0; i < sd.vCount; ++i)
                {
                    float* o = &v[(size_t)i * 9];
                    o[0] = sd.localVerts[i].m_X; o[1] = sd.localVerts[i].m_Y; o[2] = sd.localVerts[i].m_Z;
                    if (sd.localNormals) { o[3] = sd.localNormals[i].m_X; o[4] = sd.localNormals[i].m_Y; o[5] = sd.localNormals[i].m_Z; }
                    else { o[3] = 0.0f; o[4] = 1.0f; o[5] = 0.0f; }
                    if (sd.uvs && i < sd.uvCount) { o[6] = sd.uvs[i].m_X; o[7] = sd.uvs[i].m_Y; } else { o[6] = 0.0f; o[7] = 0.0f; }
                    uint8_t bi = sd.vertexBoneIndices[i];
                    if (bi >= GPU_SKIN_MAX_BONES) bi = 0;
                    o[8] = (float)bi;
                }
                GLuint vbo = 0, ibo = 0;
                glGenBuffers(1, &vbo);
                glBindBuffer(GL_ARRAY_BUFFER, vbo);
                glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(v.size() * sizeof(float)), v.data(), GL_STATIC_DRAW);
                glGenBuffers(1, &ibo);
                glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ibo);
                glBufferData(GL_ELEMENT_ARRAY_BUFFER, (GLsizeiptr)(sd.iCount * sizeof(uint16_t)), sd.indices, GL_STATIC_DRAW);
                glBindBuffer(GL_ARRAY_BUFFER, 0);
                glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
                it = s_bufByMesh.emplace((const void*)sd.localVerts, std::make_pair(vbo, ibo)).first;
            }
            sd.skinVbo = it->second.first;
            sd.skinIbo = it->second.second;
            any = true;
        }
        md.gpuSkin = any && ok;
        if (md.gpuSkin) ++g_gpuSkinModels;
        if (md.gpuSkin && md.bonePalette.empty() && !s_apOld && md.animBank != nullptr && md.bindBones.Size() > 0)
        {
            List<Bone> bones = md.bindBones;
            ApplyAnimationToSkeleton(bones, *md.animBank, md.animCRC, 0, nullptr, md.rootScale != 1.0f ? md.rootScale : 0.0f, true);
            ReskinModelFromBones(md, bones, 0, nullptr, nullptr);
        }
    }
}
static uint64_t g_drawStatUs[3] = { 0, 0, 0 }; static uint32_t g_drawStatN[3] = { 0, 0, 0 };

static void BeginSkinnedBatch(const float proj[16], bool fogOn, bool opaque)
{
    g_sklocCur = opaque ? &g_sklocOpaque : &g_skloc;
    const SkProgLocs& L = *g_sklocCur;
    glUseProgram(opaque ? g_skinOpaqueProg : g_skinProg);
    glUniformMatrix4fv(L.proj, 1, GL_FALSE, proj);
    glUniform3fv(L.lightDir, 1, g_sunEyeDir);
    if (L.light2Dir >= 0) { const float c2[4] = { g_light2Color[0], g_light2Color[1], g_light2Color[2], 1.0f }; glUniform3fv(L.light2Dir, 1, g_light2EyeDir); glUniform4fv(L.light2Col, 1, c2); }
    if (L.dynPos >= 0) glUniform4fv(L.dynPos, DYN_LIGHTS, &g_dynEye[0][0]);
    if (L.dynCol >= 0) glUniform4fv(L.dynCol, DYN_LIGHTS, &g_dynCol[0][0]);
    if (L.lvlPos >= 0) glUniform4fv(L.lvlPos, LVL_LIGHTS, &g_lvlEye[0][0]);
    if (L.lvlCol >= 0) glUniform4fv(L.lvlCol, LVL_LIGHTS, &g_lvlCol[0][0]);
    const float bottom[4] = { g_ambBottom[0], g_ambBottom[1], g_ambBottom[2], 1.0f };
    const float top[4]    = { g_ambTop[0], g_ambTop[1], g_ambTop[2], 1.0f };
    const float sun[4]    = { g_sunColor[0], g_sunColor[1], g_sunColor[2], 1.0f };
    glUniform4fv(L.lightAmb, 1, bottom);
    glUniform4fv(L.topAmb, 1, top);
    glUniform4fv(L.lightDiff, 1, sun);
    glUniform3fv(L.upEye, 1, g_viewUpEye);
    glUniform1i(L.tex, 0);
    glUniform4fv(L.fogColor, 1, g_fogColor);
    glUniform1f(L.fogRange, g_fogEnd - g_fogStart);
    glUniform1f(L.fogFar, g_fogEnd);
    glUniform1f(L.fogOn, fogOn ? 1.0f : 0.0f);
    if (L.skyFar >= 0) glUniform4fv(L.skyFar, 1, g_skyFarU);
    if (L.skyTex >= 0) glUniform1i(L.skyTex, 7);
    if (L.alphaOut >= 0) glUniform1f(L.alphaOut, 1.0f);
    if (L.glowGain >= 0) glUniform1f(L.glowGain, 0.0f);
    if (L.fogBand >= 0) glUniform2fv(L.fogBand, 1, g_fogBand);
    BindShadowReceiver(L.shadowP, L.shadowTex,  false);
    glEnableVertexAttribArray(0);
    glEnableVertexAttribArray(1);
    glEnableVertexAttribArray(2);
    glEnableVertexAttribArray(3);
}
static void DrawSkinnedSegmentBatched(const ModelData& md, const SegmentData& sd, const float mv[16], const float col[4], float animClockSec)
{
    const SkProgLocs& L = *g_sklocCur;
    glUniformMatrix4fv(L.mv, 1, GL_FALSE, mv);
    glUniform4fv(L.bones, (GLsizei)(md.bonePalette.size() / 4), md.bonePalette.data());
    glUniform4fv(L.color, 1, col);
    glUniform1f(L.lit, sd.glow ? 0.0f : 1.0f);
    const float uvOff[2] = { (sd.scrolling ? sd.scrollU * animClockSec : 0.0f) + sd.uvOffU, (sd.scrolling ? sd.scrollV * animClockSec : 0.0f) + sd.uvOffV };
    glUniform2fv(L.uvOff, 1, uvOff);
    glUniform1f(L.useTex, sd.texId != 0 ? 1.0f : 0.0f);
    if (L.glowGain >= 0) glUniform1f(L.glowGain, (sd.glow && !sd.transparent && !g_glowOldDbg) ? 1.0f : 0.0f);
    glUniform1f(L.alphaCut, sd.hardedged ? 0.5f : -1.0f);
    {
        const float sp[4] = { sd.spec[0] * g_sunColor[0], sd.spec[1] * g_sunColor[1], sd.spec[2] * g_sunColor[2], sd.spec[3] };
        glUniform4fv(L.spec, 1, sp); glUniform1f(L.gloss, sd.glossmap ? 1.0f : 0.0f);
    }
    glBindBuffer(GL_ARRAY_BUFFER, sd.skinVbo);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 36, (const void*)0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 36, (const void*)12);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 36, (const void*)24);
    glVertexAttribPointer(3, 1, GL_FLOAT, GL_FALSE, 36, (const void*)32);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, sd.skinIbo);
    glDrawElements(sd.glMode, sd.iCount, GL_UNSIGNED_SHORT, (const void*)0);
    ++g_gpuSkinDraws;
}
static void EndSkinnedBatch()
{
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glDisableVertexAttribArray(0);
    glDisableVertexAttribArray(1);
    glDisableVertexAttribArray(2);
    glDisableVertexAttribArray(3);
    glUseProgram(0);
}

void ReskinModelFromBones(ModelData& md, const List<Bone>& bones,
    CRCChecksum attachBoneCRC, BoneWorldTransform* outAttachTransform, bool* outFound,
    CRCChecksum extraBoneCRC, BoneWorldTransform* outExtra, bool* outExtraFound)
{
    if (outFound != nullptr) *outFound = false;
    if (outExtraFound != nullptr) *outExtraFound = false;
    if (!md.boneCacheBuilt) BuildBoneCache(md, attachBoneCRC);
    static std::vector<BoneWorldTransform> boneWorld;
    PoseSkeletonCached(md, bones, boneWorld);
    if (md.headBoneIdx == -2)
    {
        md.headBoneIdx = -1;
        static const CRCChecksum kHead = CRC::CalcLowerCRC("bone_head");
        for (size_t bi = 0; bi < md.bindBones.Size(); ++bi)
            if (CRC::CalcLowerCRC(md.bindBones[bi].m_BoneName.Buffer()) == kHead) { md.headBoneIdx = (int)bi; break; }
    }
    md.headY = (md.headBoneIdx >= 0 && (size_t)md.headBoneIdx < boneWorld.size()) ? boneWorld[(size_t)md.headBoneIdx].position.m_Y : -1.0f;

    if (outAttachTransform != nullptr && md.attachBoneIdx >= 0
        && (size_t)md.attachBoneIdx < boneWorld.size())
    {
        *outAttachTransform = boneWorld[(size_t)md.attachBoneIdx];
        if (outFound != nullptr) *outFound = true;
    }
    if (outExtra != nullptr && extraBoneCRC != 0)
    {
        if (md.extraBoneIdx == -2)
        {
            md.extraBoneIdx = -1;
            for (size_t bi = 0; bi < md.bindBones.Size(); ++bi)
                if (CRC::CalcLowerCRC(md.bindBones[bi].m_BoneName.Buffer()) == extraBoneCRC) { md.extraBoneIdx = (int)bi; break; }
        }
        if (md.extraBoneIdx >= 0 && (size_t)md.extraBoneIdx < boneWorld.size())
        {
            *outExtra = boneWorld[(size_t)md.extraBoneIdx];
            if (outExtraFound != nullptr) *outExtraFound = true;
        }
    }
    for (ModelData::WantBone& wb : md.wantBones)
    {
        if (wb.idx == -2)
        {
            wb.idx = -1;
            for (size_t bi = 0; bi < md.bindBones.Size(); ++bi)
                if (CRC::CalcLowerCRC(md.bindBones[bi].m_BoneName.Buffer()) == wb.crc) { wb.idx = (int)bi; break; }
        }
        wb.valid = wb.idx >= 0 && (size_t)wb.idx < boneWorld.size();
        if (wb.valid) wb.xf = boneWorld[(size_t)wb.idx];
    }

    static std::vector<float> boneMat;
    if (boneMat.size() < boneWorld.size() * 12) boneMat.resize(boneWorld.size() * 12);
    for (size_t b = 0; b < boneWorld.size(); ++b)
    {
        const Vector4& q = boneWorld[b].rotation;
        const float x = q.m_X, y = q.m_Y, z = q.m_Z, w = q.m_W;
        const float xx = x * x, yy = y * y, zz = z * z, xy = x * y, xz = x * z, yz = y * z, wx = w * x, wy = w * y, wz = w * z;
        float* m = &boneMat[b * 12];
        m[0] = 1.0f - 2.0f * (yy + zz); m[1] = 2.0f * (xy - wz);        m[2] = 2.0f * (xz + wy);
        m[3] = 2.0f * (xy + wz);        m[4] = 1.0f - 2.0f * (xx + zz); m[5] = 2.0f * (yz - wx);
        m[6] = 2.0f * (xz - wy);        m[7] = 2.0f * (yz + wx);        m[8] = 1.0f - 2.0f * (xx + yy);
        m[9] = boneWorld[b].position.m_X; m[10] = boneWorld[b].position.m_Y; m[11] = boneWorld[b].position.m_Z;
    }

    if (md.gpuSkin)
    {
        md.bonePalette.resize(boneWorld.size() * 12);
        for (size_t b = 0; b < boneWorld.size(); ++b)
        {
            const float* m = &boneMat[b * 12];
            float* o = &md.bonePalette[b * 12];
            o[0] = m[0]; o[1] = m[1]; o[2] = m[2];  o[3] = m[9];
            o[4] = m[3]; o[5] = m[4]; o[6] = m[5];  o[7] = m[10];
            o[8] = m[6]; o[9] = m[7]; o[10] = m[8]; o[11] = m[11];
        }
        return;
    }

    for (size_t si = 0; si < md.segments.size(); ++si)
    {
        SegmentData& sd = md.segments[si];
        if (sd.localVerts == nullptr || sd.vertexBoneIndices == nullptr) continue;

        const size_t nBones = boneWorld.size();
        {
            const Vector3* lv = sd.localVerts;
            Vector3* ov = sd.verts;
            for (uint32_t v = 0; v < sd.vCount; ++v)
            {
                const uint8_t bi = sd.vertexBoneIndices[v];
                if (bi >= nBones) { ov[v] = lv[v]; continue; }
                const float* m = &boneMat[(size_t)bi * 12];
                const float x = lv[v].m_X, y = lv[v].m_Y, z = lv[v].m_Z;
                ov[v].m_X = m[0] * x + m[1] * y + m[2] * z + m[9];
                ov[v].m_Y = m[3] * x + m[4] * y + m[5] * z + m[10];
                ov[v].m_Z = m[6] * x + m[7] * y + m[8] * z + m[11];
            }
        }

        if (sd.normals != nullptr && sd.localNormals != nullptr)
        {
            const Vector3* ln = sd.localNormals;
            Vector3* on = sd.normals;
            for (uint32_t v = 0; v < sd.vCount; ++v)
            {
                const uint8_t bi = sd.vertexBoneIndices[v];
                if (bi >= nBones) { on[v] = ln[v]; continue; }
                const float* m = &boneMat[(size_t)bi * 12];
                const float x = ln[v].m_X, y = ln[v].m_Y, z = ln[v].m_Z;
                on[v].m_X = m[0] * x + m[1] * y + m[2] * z;
                on[v].m_Y = m[3] * x + m[4] * y + m[5] * z;
                on[v].m_Z = m[6] * x + m[7] * y + m[8] * z;
            }
        }
    }
}

static uint64_t g_skinUs[3] = { 0, 0, 0 };
static uint32_t g_skinCalls = 0, g_skinBones = 0, g_skinVerts = 0;
static void UpdateAnimatedModel(ModelData& md, float frame,
    CRCChecksum attachBoneCRC = 0, BoneWorldTransform* outAttachTransform = nullptr, bool* outFound = nullptr,
    CRCChecksum extraBoneCRC = 0, BoneWorldTransform* outExtra = nullptr, bool* outExtraFound = nullptr)
{
    if (outFound != nullptr) *outFound = false;
    if (!md.isAnimated || md.animBank == nullptr) return;

    const uint64_t t0 = sceKernelGetProcessTimeWide();
    List<Bone> bones = md.bindBones;
    const uint64_t t1 = sceKernelGetProcessTimeWide();
    ApplyAnimationToSkeleton(bones, *md.animBank, md.animCRC, frame, nullptr, md.rootScale != 1.0f ? md.rootScale : 0.0f, true);
    BoneLensTrace(bones, md.debugName.c_str());
    const uint64_t t2 = sceKernelGetProcessTimeWide();
    ReskinModelFromBones(md, bones, attachBoneCRC, outAttachTransform, outFound, extraBoneCRC, outExtra, outExtraFound);
    const uint64_t t3 = sceKernelGetProcessTimeWide();
    g_skinUs[0] += t1 - t0; g_skinUs[1] += t2 - t1; g_skinUs[2] += t3 - t2; ++g_skinCalls;
    g_skinBones += (uint32_t)bones.Size();
    uint32_t verts = 0; for (const SegmentData& sd : md.segments) verts += sd.vCount;
    g_skinVerts += verts;
}

enum AnimLodClass { ANIMLOD_LOW = 0, ANIMLOD_MEDIUM, ANIMLOD_HIGH };
static uint32_t AnimLodPeriodVblanks(AnimLodClass c, float dist2, bool inFrustum)
{
    if (!inFrustum) return 30;
    const float d = sqrtf(dist2);
    switch (c)
    {
    case ANIMLOD_LOW:    return d <= 10.0f ? 2 : d <= 15.0f ? 4 : d <= 60.0f ? 6 : d <= 1000.0f ? 30 : 4;
    case ANIMLOD_MEDIUM: return d <= 10.0f ? 2 : d <= 60.0f ? 6 : 15;
    default:             return d <= 45.0f ? 2 : d <= 100.0f ? 4 : 15;
    }
}
static uint32_t g_animFrameCounter = 0;
static void UpdateAnimatedModelBlended(ModelData& md, float frame, List<Bone>& blendState, float blendWeight,
    CRCChecksum attachBoneCRC = 0, BoneWorldTransform* outAttachTransform = nullptr, bool* outFound = nullptr,
    const AnimationBank* upperBank = nullptr, CRCChecksum upperCRC = 0, float upperFrame = 0, float torsoTwist = 0.0f,
    CRCChecksum extraBoneCRC = 0, BoneWorldTransform* outExtra = nullptr, bool* outExtraFound = nullptr)
{
    if (outFound != nullptr) *outFound = false;
    if (!md.isAnimated || md.animBank == nullptr) return;

    if (!md.boneCacheBuilt) BuildBoneCache(md, attachBoneCRC);
    List<Bone>& targetBones = md.poseScratch;
    for (size_t bi = 0; bi < targetBones.Size() && bi < md.bindBones.Size(); ++bi)
    {
        targetBones[bi].m_Position = md.bindBones[bi].m_Position;
        targetBones[bi].m_Rotation = md.bindBones[bi].m_Rotation;
    }
    ApplyAnimationToSkeleton(targetBones, *md.animBank, md.animCRC, frame, &md.boneCRCs, md.rootScale != 1.0f ? md.rootScale : 0.0f, true);
    BoneLensTrace(targetBones, md.debugName.c_str());

    if (blendState.Size() != targetBones.Size())
    {
        blendState = targetBones;
    }
    else if (blendWeight < 0.9999f)
    {
        for (size_t i = 0; i < blendState.Size(); ++i)
        {
            blendState[i].m_Position = Lerp3(blendState[i].m_Position, targetBones[i].m_Position, blendWeight);
            blendState[i].m_Rotation = QuatSlerp(blendState[i].m_Rotation, targetBones[i].m_Rotation, blendWeight);
        }
    }
    else
    {
        for (size_t i = 0; i < blendState.Size(); ++i)
        {
            blendState[i].m_Position = targetBones[i].m_Position;
            blendState[i].m_Rotation = targetBones[i].m_Rotation;
        }
    }

    if (upperBank != nullptr && upperCRC != 0)
    {
        if (md.upperPoseScratch.Size() != md.bindBones.Size()) md.upperPoseScratch = md.bindBones;
        for (size_t bi = 0; bi < md.upperPoseScratch.Size() && bi < md.bindBones.Size(); ++bi)
        {
            md.upperPoseScratch[bi].m_Position = md.bindBones[bi].m_Position;
            md.upperPoseScratch[bi].m_Rotation = md.bindBones[bi].m_Rotation;
        }
        ApplyAnimationToSkeleton(md.upperPoseScratch, *upperBank, upperCRC, upperFrame, &md.boneCRCs, md.rootScale != 1.0f ? md.rootScale : 0.0f, true);
        BlendAnimChannelOnto(blendState, md.upperPoseScratch, 1.0f, MaskForScope(md, AS_UPPER));
    }

    if (fabsf(torsoTwist) > 0.001f)
    {
        int spine = -1;
        for (size_t bi = 0; bi < blendState.Size() && spine < 0; ++bi) { const char* bn = blendState[bi].m_BoneName.Buffer(); if (bn && strcmp(bn, "bone_a_spine") == 0) spine = (int)bi; }
        for (size_t bi = 0; bi < blendState.Size() && spine < 0; ++bi) { const char* bn = blendState[bi].m_BoneName.Buffer(); if (bn && strcmp(bn, "bone_b_spine") == 0) spine = (int)bi; }
        for (size_t bi = 0; bi < blendState.Size() && spine < 0; ++bi) { const char* bn = blendState[bi].m_BoneName.Buffer(); if (bn && strcmp(bn, "bone_abdomen") == 0) spine = (int)bi; }
        if (spine >= 0 && md.poseScratch.Size() == blendState.Size())
        {
            List<Bone>& tw = md.poseScratch;
            for (size_t i = 0; i < tw.Size(); ++i) { tw[i].m_Position = blendState[i].m_Position; tw[i].m_Rotation = blendState[i].m_Rotation; }
            const float tws = fmaxf(-0.96f, fminf(0.96f, torsoTwist));
            const std::vector<BoneWorldTransform> wt = ComputeBoneWorldTransforms(tw);
            const Vector4 yawQ(0.0f, sinf(tws * 0.5f), 0.0f, cosf(tws * 0.5f));
            const Vector4 desiredWorld = QuatMultiply(yawQ, wt[(size_t)spine].rotation);
            Vector4 parentWorldRot(0.0f, 0.0f, 0.0f, 1.0f);
            const char* parentName = tw[(size_t)spine].m_Parent.Buffer();
            if (parentName != nullptr && parentName[0] != '\0')
                for (size_t bi = 0; bi < tw.Size(); ++bi) { const char* bn3 = tw[bi].m_BoneName.Buffer(); if (bn3 && strcmp(bn3, parentName) == 0) { parentWorldRot = wt[bi].rotation; break; } }
            const Vector4 parentInv(-parentWorldRot.m_X, -parentWorldRot.m_Y, -parentWorldRot.m_Z, parentWorldRot.m_W);
            tw[(size_t)spine].m_Rotation = QuatMultiply(parentInv, desiredWorld);
            ReskinModelFromBones(md, tw, attachBoneCRC, outAttachTransform, outFound, extraBoneCRC, outExtra, outExtraFound);
            return;
        }
    }
    ReskinModelFromBones(md, blendState, attachBoneCRC, outAttachTransform, outFound, extraBoneCRC, outExtra, outExtraFound);
}

static void CreateSegmentVBOs(ModelData& md)
{
    g_gpuCostCurrentModel = md.debugName;
    if (md.isAnimated) return;

    for (size_t si = 0; si < md.segments.size(); ++si)
    {
        SegmentData& sd = md.segments[si];
        if (sd.verts == nullptr || sd.indices == nullptr || sd.vCount == 0 || sd.iCount == 0) continue;

        std::vector<float> interleaved(sd.vCount * 8);
        for (uint32_t v = 0; v < sd.vCount; ++v)
        {
            float* out = &interleaved[(size_t)v * 8];
            out[0] = sd.verts[v].m_X;
            out[1] = sd.verts[v].m_Y;
            out[2] = sd.verts[v].m_Z;
            if (sd.normals != nullptr)
            {
                out[3] = sd.normals[v].m_X;
                out[4] = sd.normals[v].m_Y;
                out[5] = sd.normals[v].m_Z;
            }
            else
            {
                out[3] = 0.0f; out[4] = 1.0f; out[5] = 0.0f;
            }
            if (sd.uvs != nullptr && v < sd.uvCount)
            {
                out[6] = sd.uvs[v].m_X;
                out[7] = sd.uvs[v].m_Y;
            }
            else
            {
                out[6] = 0.0f; out[7] = 0.0f;
            }
        }

        glGenBuffers(1, &sd.interleavedVbo);
        glBindBuffer(GL_ARRAY_BUFFER, sd.interleavedVbo);
        glBufferData(GL_ARRAY_BUFFER, (GLsizei)(interleaved.size() * sizeof(float)), interleaved.data(), GL_STATIC_DRAW);
        {
            const uint64_t b = (uint64_t)interleaved.size() * sizeof(float);
            g_gpuVboBytes += b;
            if (!g_gpuCostCurrentModel.empty()) g_modelGpuCost[g_gpuCostCurrentModel].vboBytes += b;
        }

        if (!sd.bakedColors.empty() && sd.bakedColors.size() == (size_t)sd.vCount * 4)
        {
            glGenBuffers(1, &sd.bakedColorVbo);
            glBindBuffer(GL_ARRAY_BUFFER, sd.bakedColorVbo);
            glBufferData(GL_ARRAY_BUFFER, (GLsizei)sd.bakedColors.size(), sd.bakedColors.data(), GL_STATIC_DRAW);
            g_gpuVboBytes += sd.bakedColors.size();
        }

        glGenBuffers(1, &sd.indexVbo);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, sd.indexVbo);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, (GLsizei)(sd.iCount * sizeof(uint16_t)), sd.indices, GL_STATIC_DRAW);
        {
            const uint64_t b = (uint64_t)sd.iCount * sizeof(uint16_t);
            g_gpuVboBytes += b;
            if (!g_gpuCostCurrentModel.empty()) g_modelGpuCost[g_gpuCostCurrentModel].vboBytes += b;
        }
    }
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
}

static const AnimationBank* LoadExternalAnimationBank(const std::string& lvlPath, const char* bankName,
    const std::vector<std::string>& restrictClassNames = {})
{
    checkpoint(("checkpoint: about to load external animation bank \"" + std::string(bankName) + "\" from " + lvlPath).c_str());

    if (!FileExists(lvlPath.c_str()))
    {
        checkpoint(("checkpoint: " + lvlPath + " does not exist - skipping").c_str());
        logf("external level \"%s\" not found - skipping (animation bank \"%s\")\n", lvlPath.c_str(), bankName);
        return nullptr;
    }

    List<String> subLvls;
    if (restrictClassNames.empty())
    {
        subLvls.Add(String(bankName));
    }
    else
    {
        for (const std::string& cls : restrictClassNames) subLvls.Add(String(cls.c_str()));
    }

    Level* extLvl = nullptr;
    try
    {
        extLvl = TimedLevelFromFile(lvlPath.c_str(), &subLvls);
    }
    catch (const std::exception& e)
    {
        checkpoint(("checkpoint: " + lvlPath + " Level::FromFile THREW: " + std::string(e.what())).c_str());
        logf("external level \"%s\" threw an exception while loading (%s) - skipping (animation bank \"%s\")\n",
            lvlPath.c_str(), e.what(), bankName);
        return nullptr;
    }
    if (extLvl == nullptr)
    {
        logf("external level \"%s\" Level::FromFile returned null - skipping (animation bank \"%s\")\n", lvlPath.c_str(), bankName);
        return nullptr;
    }
    checkpoint(("checkpoint: " + lvlPath + " loaded successfully (restricted to \"" + bankName + "\")").c_str());
    logMallinfo(("after restricted-load of animation bank \"" + std::string(bankName) + "\" from " + lvlPath).c_str());

    const AnimationBank* bank = extLvl->GetAnimationBank(String(bankName));
    if (bank == nullptr)
    {
        ReleaseLevel(extLvl);
        {
            long bytes = 0;
            if (FILE* bf = fopen(lvlPath.c_str(), "rb")) { fseek(bf, 0, SEEK_END); bytes = ftell(bf); fclose(bf); }
            if (bytes <= 0 || bytes >= 16L * 1024 * 1024)
            {
                logf("M488 animation bank \"%s\" not in %s (%ld KB) - none shipped; the class uses its parent's (human) clips\n", bankName, lvlPath.c_str(), bytes / 1024);
                return nullptr;
            }
        }
        logf("animation bank \"%s\" not found in %s under sub-LVL restriction - falling back to unrestricted load\n", bankName, lvlPath.c_str());
        checkpoint(("checkpoint: falling back to UNRESTRICTED load of " + lvlPath + " for animation bank \"" + std::string(bankName) + "\"").c_str());
        try
        {
            extLvl = TimedLevelFromFile(lvlPath.c_str());
        }
        catch (const std::exception& e)
        {
            checkpoint(("checkpoint: " + lvlPath + " unrestricted Level::FromFile THREW: " + std::string(e.what())).c_str());
            logf("external level \"%s\" threw an exception while loading unrestricted (%s) - skipping (animation bank \"%s\")\n",
                lvlPath.c_str(), e.what(), bankName);
            return nullptr;
        }
        if (extLvl == nullptr)
        {
            logf("external level \"%s\" unrestricted Level::FromFile returned null - skipping (animation bank \"%s\")\n", lvlPath.c_str(), bankName);
            return nullptr;
        }
        logMallinfo(("after UNRESTRICTED fallback load for animation bank \"" + std::string(bankName) + "\" from " + lvlPath).c_str());
        bank = extLvl->GetAnimationBank(String(bankName));
        if (bank == nullptr)
        {
            logf("animation bank \"%s\" not found in %s even unrestricted - skipping\n", bankName, lvlPath.c_str());
            return nullptr;
        }
    }
    logf("animation bank \"%s\" loaded from %s\n", bankName, lvlPath.c_str());
    return bank;
}

struct LuaBufferReaderState
{
    const char* data;
    size_t size;
    bool done;
};

static int RunScriptChunkAndCallbacks(lua_State* L, Level* lvl, const char* scriptName, std::set<std::string>& alreadyHandled);
static void CacheDoFileResult(lua_State* L, const char* name, int nret);
static Level* g_doFileLvl = nullptr;
static lua_State* g_doFileL = nullptr;
static std::set<std::string>* g_doFileAlreadyHandled = nullptr;
static std::map<std::string, int> g_doFileCachedRef;

static std::set<const void*> g_timerCallbackPointers;

static lua_State* g_missionLuaState = nullptr;

static int GenericScriptCBStub(lua_State* L)
{
    const char* name = lua_tostring(L, lua_upvalueindex(1));
    int nargs = lua_gettop(L) - 1;
    std::string msg = "Lua API stub called: ";
    msg += (name != nullptr) ? name : "?";
    msg += "(" + std::to_string(nargs) + " arg(s)):";
    for (int i = 2; i <= nargs + 1; ++i)
    {
        int t = lua_type(L, i);
        msg += " ";
        if (t == LUA_TNUMBER) msg += "num=" + std::to_string(lua_tonumber(L, i));
        else if (t == LUA_TSTRING) msg += std::string("str=\"") + lua_tostring(L, i) + "\"";
        else if (t == LUA_TBOOLEAN) msg += std::string("bool=") + (lua_toboolean(L, i) ? "true" : "false");
        else if (t == LUA_TNIL) msg += "nil";
        else msg += "type#" + std::to_string(t);
    }
    logf("%s\n", msg.c_str());
    checkpoint(("checkpoint: MILESTONE 16 - " + msg).c_str());
    return 0;
}

static bool IsIncludeGuardName(const char* key)
{
    if (key == nullptr) return false;
    size_t len = strlen(key);
    if (len < 5) return false;
    if (key[0] != '_' || key[1] != '_') return false;
    return key[len - 1] == '_' && key[len - 2] == '_';
}

static int GlobalIndexHandler(lua_State* L)
{
    const char* key = lua_tostring(L, 2);

    if (IsIncludeGuardName(key))
    {
        logf("Lua: undefined global \"%s\" matches the real \"__..._LUA__\" include-guard shape - returning real nil (MILESTONE 44), not a truthy stub\n", key);
        lua_pushnil(L);
        return 1;
    }
    if (key != nullptr && key[0] != '\0')
    {
        bool caps = true;
        for (const char* c = key; *c; ++c)
            if (!((*c >= 'A' && *c <= 'Z') || (*c >= '0' && *c <= '9') || *c == '_')) { caps = false; break; }
        if (caps) { lua_pushnil(L); return 1; }
    }

    if (key != nullptr && g_doFileLvl != nullptr && g_doFileAlreadyHandled != nullptr
        && g_doFileCachedRef.find(key) == g_doFileCachedRef.end())
    {
        const Script* maybeScript = g_doFileLvl->GetScript(String(key));
        if (maybeScript != nullptr)
        {
            logf("Lua: undefined global \"%s\" matches a real script name - auto-loading it (real same-name auto-resolution, not a generic stub)\n", key);
            int nret = RunScriptChunkAndCallbacks(L, g_doFileLvl, key, *g_doFileAlreadyHandled);
            CacheDoFileResult(L, key, nret);

            lua_getglobal(L, key);
            if (lua_type(L, -1) != LUA_TNIL) return 1;
            lua_pop(L, 1);

            auto justCached = g_doFileCachedRef.find(key);
            if (justCached != g_doFileCachedRef.end() && justCached->second != LUA_NOREF)
            {
                lua_rawgeti(L, LUA_REGISTRYINDEX, justCached->second);
                return 1;
            }
        }
    }

    lua_newtable(L);
    lua_newtable(L);
    lua_pushstring(L, "__call");
    lua_pushstring(L, key != nullptr ? key : "?");
    lua_pushcclosure(L, GenericScriptCBStub, 1);
    lua_rawset(L, -3);
    lua_setmetatable(L, -2);
    return 1;
}

static void InstallGenericAPIStubs(lua_State* L)
{
    lua_pushvalue(L, LUA_GLOBALSINDEX);
    lua_newtable(L);
    lua_pushstring(L, "__index");
    lua_pushcfunction(L, GlobalIndexHandler);
    lua_rawset(L, -3);
    lua_setmetatable(L, -2);
    lua_pop(L, 1);
}

std::vector<TeamInfo> g_teams;
static int g_assaultScoreLimit = 180;
static int g_huntScoreLimit = 50;
static int g_huntShowScoreLimit = 0;
static int g_uberScoreLimit = 400;
static bool HuntOldRule()
{
    static int s_old = -1;
    if (s_old < 0)
    {
        s_old = 0; char tb[256] = {};
        if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(tb, 1, sizeof(tb) - 1, f); tb[n] = 0; fclose(f); if (strstr(tb, "tdmoptsold")) s_old = 1; }
    }
    return s_old == 1;
}
static bool g_teamScoreActive = false;
static std::vector<std::pair<int, int>> g_teamEnemyPairs;
static std::vector<std::pair<int, int>> g_teamFriendPairs;

static std::string Team1PrimaryClass()
{
    if (g_teams.size() > 1 && !g_teams[1].unitClasses.empty() && !g_teams[1].unitClasses[0].empty()) return g_teams[1].unitClasses[0];
    return "rep_inf_ep2_rifleman";
}
static TeamInfo& GetOrAddTeam(int teamIdx)
{
    if (teamIdx < 0) teamIdx = 0;
    if ((size_t)teamIdx >= g_teams.size()) g_teams.resize(teamIdx + 1);
    return g_teams[(size_t)teamIdx];
}

struct CameraShot { float qw, qx, qy, qz; Vector3 pos; };
static std::vector<CameraShot> g_cameraShots;
static int Lua_AddCameraShot(lua_State* L)
{
    if (lua_gettop(L) < 7) return 0;
    CameraShot c;
    c.qw = (float)lua_tonumber(L, 1); c.qx = (float)lua_tonumber(L, 2); c.qy = (float)lua_tonumber(L, 3); c.qz = (float)lua_tonumber(L, 4);
    c.pos = Vector3((float)lua_tonumber(L, 5), (float)lua_tonumber(L, 6), (float)lua_tonumber(L, 7));
    if (g_map.code == "uta1" && fabsf(c.pos.m_X - 162.7f) < 0.5f && fabsf(c.pos.m_Z - 40.6f) < 0.5f)
    {
        logf("N16: uta1 AddCameraShot at (%.1f %.1f %.1f) skipped - outside the cliff ring\n", c.pos.m_X, c.pos.m_Y, c.pos.m_Z);
        return 0;
    }
    g_cameraShots.push_back(c);
    logf("MILESTONE 453: AddCameraShot #%u q(%.3f %.3f %.3f %.3f) pos (%.1f %.1f %.1f)\n", (unsigned)g_cameraShots.size(),
         c.qw, c.qx, c.qy, c.qz, c.pos.m_X, c.pos.m_Y, c.pos.m_Z);
    return 0;
}

static int Lua_SetTeamName(lua_State* L)
{
    int teamIdx = (int)lua_tonumber(L, 1);
    const char* name = lua_tostring(L, 2);
    GetOrAddTeam(teamIdx).name = (name != nullptr) ? name : "";
    logf("Lua: SetTeamName(%d, \"%s\")\n", teamIdx, name != nullptr ? name : "");
    checkpoint(("checkpoint: MILESTONE 17 - SetTeamName(" + std::to_string(teamIdx) + ", \"" + std::string(name ? name : "") + "\")").c_str());
    return 0;
}

static int Lua_SetTeamAsEnemy(lua_State* L)
{
    int a = (int)lua_tonumber(L, 1);
    int b = (int)lua_tonumber(L, 2);
    g_teamEnemyPairs.push_back({a, b});
    logf("Lua: SetTeamAsEnemy(%d, %d)\n", a, b);
    checkpoint(("checkpoint: MILESTONE 17 - SetTeamAsEnemy(" + std::to_string(a) + ", " + std::to_string(b) + ")").c_str());
    return 0;
}

static int Lua_SetTeamAsFriend(lua_State* L)
{
    int a = (int)lua_tonumber(L, 1);
    int b = (int)lua_tonumber(L, 2);
    g_teamFriendPairs.push_back({a, b});
    logf("Lua: SetTeamAsFriend(%d, %d)\n", a, b);
    checkpoint(("checkpoint: MILESTONE 17 - SetTeamAsFriend(" + std::to_string(a) + ", " + std::to_string(b) + ")").c_str());
    return 0;
}

bool IsFriend(int a, int b)
{
    if (a == b) return true;
    for (const auto& p : g_teamFriendPairs)
    {
        if (p.first == a && p.second == b) return true;
    }
    return false;
}
bool IsHostile(int a, int b)
{
    return a >= 1 && b >= 1 && !IsFriend(a, b);
}
bool IsCombatTeam(int team)
{
    return team >= 1 && team <= 3;
}

static bool g_huntUnitsOld = false;
static bool g_campUnitsOld = false;
static int Lua_SetUnitCount(lua_State* L)
{
    { char kb[512] = {}; if (FILE* kf = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t kn = fread(kb, 1, sizeof(kb) - 1, kf); kb[kn] = 0; fclose(kf); } g_huntUnitsOld = strstr(kb, "huntunitsold") != nullptr; g_campUnitsOld = strstr(kb, "campunitold") != nullptr; }
    int teamIdx = (int)lua_tonumber(L, 1);
    int numUnits = (int)lua_tonumber(L, 2);
    bool perTeamAnswered = false;
    if (g_consoleOverlay && !g_campUnitsOld)
    {
        struct TeamUnits { const char* mission; int team; int units; };
        static const TeamUnits kCampTeamUnits[] = {
            { "geo1c_c", 1, 23 },
            { "geo1c_c", 2, 25 },
        };
        for (const TeamUnits& tu : kCampTeamUnits)
            if (strcasecmp(g_map.mission.c_str(), tu.mission) == 0 && teamIdx == tu.team)
            {
                perTeamAnswered = true;
                if (numUnits != tu.units)
                { logf("CONSOLE DATA: %s team %d units %d (PS2 script, per team) instead of %d\n", tu.mission, teamIdx, tu.units, numUnits); numUnits = tu.units; }
            }
    }
    if (!perTeamAnswered && g_consoleOverlay && (teamIdx == 1 || teamIdx == 2))
    {
        auto it = g_consoleMissionUnits.find(g_map.mission);
        if (it != g_consoleMissionUnits.end() && it->second > 0 && it->second != numUnits)
        { logf("CONSOLE DATA: %s team %d units %d (PS2 script) instead of %d (PC script)\n", g_map.mission.c_str(), teamIdx, it->second, numUnits); numUnits = it->second; }
    }
    if (g_consoleOverlay && !g_huntUnitsOld)
    {
        struct TeamUnits { const char* mission; int team; int units; };
        static const TeamUnits kPs2TeamUnits[] = { { "hot1g_hunt", 1, 8 } };
        for (const TeamUnits& tu : kPs2TeamUnits)
            if (strcasecmp(g_map.mission.c_str(), tu.mission) == 0 && teamIdx == tu.team && numUnits != tu.units)
            { logf("CONSOLE DATA: %s team %d units %d (PS2 live capture) instead of %d\n", tu.mission, teamIdx, tu.units, numUnits); numUnits = tu.units; }
    }
    GetOrAddTeam(teamIdx).unitCount = numUnits;
    logf("Lua: SetUnitCount(%d, %d)\n", teamIdx, numUnits);
    checkpoint(("checkpoint: MILESTONE 17 - SetUnitCount(" + std::to_string(teamIdx) + ", " + std::to_string(numUnits) + ")").c_str());
    return 0;
}

float g_aiViewMultiplierLua = 1.0f;
static int Lua_SetAIViewMultiplier(lua_State* L)
{
    g_aiViewMultiplierLua = (float)lua_tonumber(L, 1);
    logf("Lua: SetAIViewMultiplier(%.2f)\n", g_aiViewMultiplierLua);
    return 0;
}
static int Lua_AddUnitClass(lua_State* L)
{
    int teamIdx = (int)lua_tonumber(L, 1);
    const char* className = lua_tostring(L, 2);
    {
        std::string cn = className != nullptr ? className : "";
        for (char& ch : cn) ch = (char)tolower((unsigned char)ch);
        std::vector<std::string>& uc = GetOrAddTeam(teamIdx).unitClasses;
        auto at = std::find(uc.begin(), uc.end(), cn);
        if (at == uc.end()) { uc.push_back(cn); at = uc.end() - 1; }
        {
            TeamInfo& ti = GetOrAddTeam(teamIdx);
            const size_t ci = (size_t)(at - uc.begin());
            if (ti.classMin.size() < uc.size()) ti.classMin.resize(uc.size(), 0);
            if (ti.classMax.size() < uc.size()) ti.classMax.resize(uc.size(), 0x7fffffff);
            ti.classMin[ci] = lua_isnumber(L, 3) ? (int)lua_tonumber(L, 3) : 0;
            ti.classMax[ci] = lua_isnumber(L, 4) ? (int)lua_tonumber(L, 4) : 0x7fffffff;
        }
        lua_pushnumber(L, (lua_Number)(at - uc.begin()));
    }
    logf("Lua: AddUnitClass(%d, \"%s\")\n", teamIdx, className != nullptr ? className : "");
    checkpoint(("checkpoint: MILESTONE 17 - AddUnitClass(" + std::to_string(teamIdx) + ", \"" + std::string(className ? className : "") + "\")").c_str());
    return 1;
}

static bool g_classPickOld = false;
static uint32_t g_shotsAtDeka = 0, g_shotsAtOther = 0, g_losSelfHits = 0, g_dekaOffered = 0, g_dekaRayTried = 0, g_dekaRayPassed = 0;
static uint32_t g_teamShots[4] = {}; static std::map<std::string, uint32_t> g_shotsAtClass; static std::map<std::string, double> g_shotDistAtClass; static std::map<std::string, std::array<uint32_t, 4>> g_shotOutcome; extern std::map<std::string, uint32_t> g_hitsOnClass; extern uint32_t g_teamHits[4]; extern double g_teamDmg[4];
static std::set<size_t> g_classlessPlaced;
static int TeamPickRandomClassIndex(const TeamInfo& t, const std::vector<int>& counts, bool reserve)
{
    const size_t n = t.unitClasses.size();
    if (n == 0) return -1;
    std::vector<size_t> order(n);
    for (size_t i = 0; i < n; ++i) order[i] = i;
    for (size_t k = n; k > 1; --k) { const size_t j = (size_t)rand() % k; std::swap(order[j], order[k - 1]); }
    auto cnt = [&](size_t i) { return i < counts.size() ? counts[i] : 0; };
    auto mn = [&](size_t i) { return i < t.classMin.size() ? t.classMin[i] : 0; };
    auto mx = [&](size_t i) { return i < t.classMax.size() ? t.classMax[i] : 0x7fffffff; };
    auto hero = [&](size_t i) { return !t.heroClass.empty() && strcasecmp(t.heroClass.c_str(), t.unitClasses[i].c_str()) == 0; };
    auto room = [&](size_t i) { return !reserve || (long long)cnt(i) < (long long)mx(i) - 1; };
    for (size_t k = 0; k < n; ++k) { const size_t i = order[k]; if (!hero(i) && room(i) && cnt(i) < mn(i)) return (int)i; }
    for (size_t k = 0; k < n; ++k) { const size_t i = order[k]; if (!hero(i) && room(i) && cnt(i) < mx(i)) return (int)i; }
    return -1;
}

static int Lua_ScriptCB_GetAutoAssignTeams(lua_State* L)
{
    checkpoint("checkpoint: MILESTONE 17 - ScriptCB_GetAutoAssignTeams() called, returning false (matches PhxLuaAPI.cs's own real value)");
    lua_pushboolean(L, 0);
    return 1;
}

static void FireTicketCountChangeEvent(int team, int newCount);

static int Lua_SetReinforcementCount(lua_State* L)
{
    int teamIdx = (int)lua_tonumber(L, 1);
    int count = (int)lua_tonumber(L, 2);
    TeamInfo& team = GetOrAddTeam(teamIdx);
    if (count < 0)
    {
        team.reinforcementCount = -1;
        team.startingReinforcementCount = -1;
        logf("Lua: SetReinforcementCount(%d, %d) -> UNLIMITED (no ticket event)\n", teamIdx, count);
        checkpoint(("checkpoint: MILESTONE 28 - SetReinforcementCount(" + std::to_string(teamIdx) + ", " + std::to_string(count) + ") = unlimited").c_str());
        return 0;
    }
    {
        static bool s_old = false, s_read = false;
        static std::string s_mission;
        static uint32_t s_multSet = 0;
        if (!s_read)
        {
            s_read = true;
            if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r"))
            {
                char b[2048] = {}; const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f);
                s_old = strstr(b, "conmultold") != nullptr;
            }
        }
        if (s_mission != g_map.mission) { s_mission = g_map.mission; s_multSet = 0; }
        const char* us = strrchr(g_map.mission.c_str(), '_');
        const bool isCon = us != nullptr && strcasecmp(us, "_con") == 0;
        if (!s_old && isCon && (s_multSet & (1u << (teamIdx & 31))) == 0)
        {
            const int mult = ConOptionReinforcementMult();
            s_multSet |= 1u << (teamIdx & 31);
            if (mult != 100)
            {
                const int before = count;
                count = count * mult / 100;
                checkpointf("MODEAUDIT3 CON mult: team %d reinforcements %d -> %d (shell iCONMult %d%%, T1d 0x0058ba90)", teamIdx, before, count, mult);
            }
        }
    }
    team.reinforcementCount = count;
    if (team.startingReinforcementCount < 0) team.startingReinforcementCount = count;
    logf("Lua: SetReinforcementCount(%d, %d)\n", teamIdx, count);
    checkpoint(("checkpoint: MILESTONE 28 - SetReinforcementCount(" + std::to_string(teamIdx) + ", " + std::to_string(count) + ")").c_str());
    FireTicketCountChangeEvent(teamIdx, count);
    return 0;
}

static int Lua_AddReinforcements(lua_State* L)
{
    int teamIdx = (int)lua_tonumber(L, 1);
    int count = (int)lua_tonumber(L, 2);
    TeamInfo& team = GetOrAddTeam(teamIdx);
    if (team.reinforcementCount < 0)
    {
        logf("Lua: AddReinforcements(%d, %d) -> still UNLIMITED\n", teamIdx, count);
        return 0;
    }
    team.reinforcementCount += count;
    logf("Lua: AddReinforcements(%d, %d) -> total %d\n", teamIdx, count, team.reinforcementCount);
    checkpoint(("checkpoint: MILESTONE 28 - AddReinforcements(" + std::to_string(teamIdx) + ", " + std::to_string(count) + ")").c_str());
    FireTicketCountChangeEvent(teamIdx, team.reinforcementCount);
    return 0;
}

