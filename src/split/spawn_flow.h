
extern std::string g_playerLoadoutClass;

static void UiBlitRotated(GLuint tex, float cx, float cy, float size, float ang, float r, float g, float b, float a)
{
    if (tex == 0) return;
    const float h = size * 0.5f, c = cosf(ang), sn = sinf(ang);
    const float cs[4][2] = { { -h, -h }, { h, -h }, { h, h }, { -h, h } }, uv[4][2] = { { 0, 0 }, { 1, 0 }, { 1, 1 }, { 0, 1 } };
    float px[4], py[4];
    for (int k = 0; k < 4; ++k) { px[k] = cx + cs[k][0] * c - cs[k][1] * sn; py[k] = cy + cs[k][0] * sn + cs[k][1] * c; }
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, tex);
    glColor4f(r, g, b, a);
    glBegin(GL_TRIANGLES);
    const int order[6] = { 0, 1, 2, 0, 2, 3 };
    for (int k = 0; k < 6; ++k) { glTexCoord2f(uv[order[k]][0], uv[order[k]][1]); glVertex2f(px[order[k]], py[order[k]]); }
    glEnd();
    glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
    glDisable(GL_TEXTURE_2D);
}

struct MapUnitDot { float x, z, yaw; int team; };
static void CollectMapUnits(std::vector<MapUnitDot>& out)
{
    out.clear();
    if (g_placedForScripts == nullptr) return;
    for (const AIUnitState& au : g_aiUnits)
    {
        if (au.life != AI_LIFE_ALIVE || au.placedIndex >= g_placedForScripts->size()) continue;
        const PlacedInstance& pi = (*g_placedForScripts)[au.placedIndex];
        if (pi.team < 1 || pi.inVehicle) continue;
        const Vector3 f = QuatRotateVector(pi.rotation, Vector3(0.0f, 0.0f, 1.0f));
        out.push_back({ pi.position.m_X, pi.position.m_Z, atan2f(-f.m_X, -f.m_Z), pi.team });
    }
}

static const int UI_POST_WALKER_BASE = 10000;

static bool g_laatSpawnOldDbg = false;
static bool g_laatSpawnDbg = false;
static bool VehicleSpawnPostUsable(const VehicleState& v, const VehicleClassDef& d)
{
    if (!v.alive || d.spawnPoints.empty()) return false;
    if (g_laatSpawnOldDbg) return true;
    if (d.label != "commandflyer") return true;
    if (v.flyState != 0) return false;
    return !g_landingRegionsExist || v.flyLandFactor > 0.0f;
}
static int UiPostWalker(int rowValue)
{
    if (rowValue < UI_POST_WALKER_BASE) return -1;
    const size_t vi = (size_t)(rowValue - UI_POST_WALKER_BASE);
    return (vi < g_vehicles.size() && g_vehicles[vi].alive) ? (int)vi : -1;
}

static bool UiMapProject(float wx, float wz, float cx, float cy, float radius, float& sx, float& sy)
{
    if (!g_mapBoundsValid) return false;
    const float u = (wx - g_mapMinX) / g_mapSizeX, v = (wz - g_mapMinZ) / g_mapSizeZ;
    sx = cx + (u - 0.5f) * 2.0f * radius;
    sy = cy + (v - 0.5f) * 2.0f * radius;
    return true;
}

static void UiBorder9(GLuint tex, float x, float y, float w, float h, float corner, float a)
{
    if (tex == 0) return;
    const float xs[4] = { x, x + corner, x + w - corner, x + w }, ys[4] = { y, y + corner, y + h - corner, y + h };
    const float us[4] = { 0.0f, 0.25f, 0.75f, 1.0f };
    ++g_uiDrawSeq;
    UiBlkProbe("inherit", "border", tex, x, y, w, h, a);
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, tex);
    glColor4f(1.0f, 1.0f, 1.0f, a);
    glBegin(GL_TRIANGLES);
    for (int j = 0; j < 3; ++j)
        for (int i = 0; i < 3; ++i)
        {
            glTexCoord2f(us[i], us[j]);         glVertex2f(xs[i], ys[j]);
            glTexCoord2f(us[i + 1], us[j]);     glVertex2f(xs[i + 1], ys[j]);
            glTexCoord2f(us[i + 1], us[j + 1]); glVertex2f(xs[i + 1], ys[j + 1]);
            glTexCoord2f(us[i], us[j]);         glVertex2f(xs[i], ys[j]);
            glTexCoord2f(us[i + 1], us[j + 1]); glVertex2f(xs[i + 1], ys[j + 1]);
            glTexCoord2f(us[i], us[j + 1]);     glVertex2f(xs[i], ys[j + 1]);
        }
    glEnd();
    glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
    glDisable(GL_TEXTURE_2D);
}

static void UiTextCentered(const char* t, float cx, float baseline, float scale, float r, float g, float b, float a)
{
    const float w = RealTextWidth(g_uiFont, t, scale);
    DrawRealText(g_uiFont, t, cx - w * 0.5f, baseline, scale, r, g, b, a, "ui");
}

static void UiTeamColour(int team, float& r, float& g, float& b)
{
    if (team <= 0)                 { r = 230.0f / 255.0f; g = 230.0f / 255.0f; b = 230.0f / 255.0f; }
    else if (team == g_playerTeam) { r = 1.0f / 255.0f;   g = 86.0f / 255.0f;  b = 213.0f / 255.0f; }
    else                           { r = 210.0f / 255.0f; g = 26.0f / 255.0f;  b = 34.0f / 255.0f; }
}

static void DrawCpCaptureIndicator(const Vector3& playerPos, bool canCapture, float dt)
{
    static float s_alpha = 0.0f, s_t = 0.0f, s_frac = 0.0f, s_r = 1.0f, s_g = 1.0f, s_b = 1.0f;
    static bool s_disputed = false;
    s_t += dt;
    const CommandPostState* in = nullptr;
    if (canCapture)
        for (const CommandPostState& cp : g_commandPosts)
            if (cp.hasCaptureRegion && PointInRegion(cp.captureRegionPos, cp.captureRegionRot, cp.captureRegionSize, cp.captureRegionType, playerPos)) { in = &cp; break; }
    if (in != nullptr)
    {
        int colourTeam = in->team;
        float frac = 1.0f;
        if (in->team <= 0)
        {
            colourTeam = in->captureTeam;
            const float ct = in->captureTime >= 0.0f ? in->captureTime : g_commandPostCaptureTime;
            frac = ct > 0.0f ? fminf(1.0f, in->captureTimer / ct) : 0.0f;
        }
        else if (in->captureTeam > 0 && in->captureTeam != in->team)
        {
            const float nt = in->neutralizeTime >= 0.0f ? in->neutralizeTime : g_commandPostNeutralizeTime;
            frac = nt > 0.0f ? fmaxf(0.0f, 1.0f - in->captureTimer / nt) : 1.0f;
        }
        s_frac = frac; s_disputed = in->captureDisputed;
        UiTeamColour(colourTeam, s_r, s_g, s_b);
        s_alpha = fminf(1.0f, s_alpha + dt / 1.0f);
    }
    else s_alpha = fmaxf(0.0f, s_alpha - dt / 1.0f);
    const GLuint icon = g_uiChrome.cpTimer != 0 ? g_uiChrome.cpTimer : g_uiChrome.flag;
    if (s_alpha <= 0.0f || icon == 0) return;
    const float sz = 0.14f * SCREEN_H;
    const float x0 = 0.915f * SCREEN_W - sz * 0.5f, y0 = 0.50f * SCREEN_H - sz * 0.5f;
    const float flash = s_disputed ? (0.35f + 0.65f * (0.5f + 0.5f * cosf(s_t * 6.2831853f * 4.0f))) : 1.0f;
    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity(); glOrtho(0, SCREEN_W, SCREEN_H, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();
    ApplyPass(PASS_HUD_2D);
    glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, icon);
    glEnableClientState(GL_VERTEX_ARRAY); glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    auto quad = [&](float vTop, float r, float g, float b, float a) {
        const float yt = y0 + sz * vTop, x1 = x0 + sz, y1 = y0 + sz;
        const float v[12] = { x0,yt, x1,yt, x1,y1,  x0,yt, x1,y1, x0,y1 };
        const float uv[12] = { 0,vTop, 1,vTop, 1,1,  0,vTop, 1,1, 0,1 };
        glVertexPointer(2, GL_FLOAT, 0, v); glTexCoordPointer(2, GL_FLOAT, 0, uv);
        glColor4f(r, g, b, a); glDrawArrays(GL_TRIANGLES, 0, 6);
    };
    quad(0.0f, 0.9f, 0.9f, 0.9f, 0.55f * s_alpha);
    if (s_frac > 0.0f) quad(1.0f - s_frac, s_r, s_g, s_b, 0.95f * s_alpha * flash);
    glDisableClientState(GL_TEXTURE_COORD_ARRAY); glDisableClientState(GL_VERTEX_ARRAY);
    ApplyPass(PASS_WORLD_BASELINE);
    glMatrixMode(GL_PROJECTION); glPopMatrix();
    glMatrixMode(GL_MODELVIEW); glPopMatrix();
}

static void UiFooter(bool back, bool select, float anim)
{
    const float sc = 0.62f, base = 0.957f * SCREEN_H;
    if (back)
        DrawRealText(g_uiFont, LocString("common.back", "Back").c_str(), 0.069f * SCREEN_W, base, sc,
                     UI_UNSEL_R, UI_UNSEL_G, UI_UNSEL_B, 0.9f * anim, "spawn");
    if (select)
    {
        const std::string t = LocString("common.select", "Select");
        DrawRealText(g_uiFont, t.c_str(), 0.930f * SCREEN_W - RealTextWidth(g_uiFont, t.c_str(), sc), base, sc,
                     UI_UNSEL_R, UI_UNSEL_G, UI_UNSEL_B, 0.9f * anim, "spawn");
    }
}

static void UiDrawConsoleScreen(const UiScreenState& scr, float anim)
{
    const float W = (float)SCREEN_W, H = (float)SCREEN_H;
    UiDrawQuad(0.0f, 0.0f, W, H, 0.0f, 0.0f, 0.0f, 0.30f * anim);

    if (scr.id == UI_SCREEN_FACTION)
    {
        const float x0 = 0.584f * W, w = 0.294f * W, rh = 0.061f * H, pitch = 0.0715f * H;
        float y = 0.373f * H;
        UiDrawRowStrip(g_uiChrome.topL, g_uiChrome.titleC, g_uiChrome.topR, x0, y, w, rh, 0.95f * anim);
        MenuTextProbe("faction title strip");
        UiTextCentered(scr.title.c_str(), x0 + w * 0.5f, y + rh * 0.74f, 0.82f, UI_TITLE_R, UI_TITLE_G, UI_TITLE_B, anim);
        for (size_t i = 0; i < scr.rows.size(); ++i)
        {
            y += pitch;
            const bool focused = ((int)i == scr.cursor), last = (i + 1 == scr.rows.size());
            UiDrawRowStrip(last ? g_uiChrome.botL : g_uiChrome.midL, g_uiChrome.itemsC, last ? g_uiChrome.botR : g_uiChrome.midR,
                           x0, y, w, rh, (focused ? 1.0f : 0.75f) * anim);
            float r = UI_UNSEL_R, g = UI_UNSEL_G, b = UI_UNSEL_B;
            if (focused) { r = UI_SEL_R; g = UI_SEL_G; b = UI_SEL_B; }
            UiTextCentered(scr.rows[i].label.c_str(), x0 + w * 0.5f, y + rh * 0.74f, 0.82f, r, g, b, anim);
        }
        return;
    }

    if (scr.id == UI_SCREEN_POST)
    {
        const float cx = 0.303f * W, cy = 0.471f * H, R = 0.265f * H;
        if (g_mapTex != 0)
        {
            glEnable(GL_TEXTURE_2D);
            glBindTexture(GL_TEXTURE_2D, g_mapTex);
            glColor4f(1.0f, 1.0f, 1.0f, 0.6f * anim);
            glBegin(GL_TRIANGLES);
            const int N = 48;
            for (int k = 0; k < N; ++k)
            {
                const float a0 = 6.2831853f * k / N, a1 = 6.2831853f * (k + 1) / N;
                const float img = g_mapNorthSmall ? 0.0f : g_mapNorthRad;
                const float t0 = a0 + img, t1 = a1 + img;
                glTexCoord2f(0.5f, 0.5f); glVertex2f(cx, cy);
                glTexCoord2f(0.5f + 0.5f * cosf(t0), 0.5f + 0.5f * sinf(t0)); glVertex2f(cx + R * cosf(a0), cy + R * sinf(a0));
                glTexCoord2f(0.5f + 0.5f * cosf(t1), 0.5f + 0.5f * sinf(t1)); glVertex2f(cx + R * cosf(a1), cy + R * sinf(a1));
            }
            glEnd();
            glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
            glDisable(GL_TEXTURE_2D);
        }
        UiBlit(g_uiChrome.north, cx - 12.0f, 0.191f * H - 12.0f, 24.0f, 24.0f, 1, 1, 1, 0.95f * anim);
        for (size_t i = 0; i < scr.rows.size() && i < scr.mapX.size(); ++i)
        {
            float sx, sy;
            const int cpi = (i < g_uiPostRows.size()) ? g_uiPostRows[i] : -1;
            const int walker = UiPostWalker(cpi);
            float wx = scr.mapX[i], wz = scr.mapZ[i];
            if (walker >= 0 && g_placedForScripts != nullptr && g_vehicles[(size_t)walker].placedIndex < g_placedForScripts->size())
            {
                wx = (*g_placedForScripts)[g_vehicles[(size_t)walker].placedIndex].position.m_X;
                wz = (*g_placedForScripts)[g_vehicles[(size_t)walker].placedIndex].position.m_Z;
            }
            if (!UiMapProject(wx, wz, cx, cy, R, sx, sy)) continue;
            const int team = (walker >= 0) ? g_vehicles[(size_t)walker].team
                           : (cpi >= 0 && (size_t)cpi < g_commandPosts.size()) ? g_commandPosts[(size_t)cpi].team : 0;
            float r, g, b; UiTeamColour(team, r, g, b);
            const float is = 20.0f;
            if (walker >= 0)
                UiBlitRotated(g_uiChrome.atte, sx, sy, is * 2.2f / 2.5f, -g_vehicles[(size_t)walker].yaw, r, g, b, anim);
            else
                UiBlit(g_uiChrome.flag, sx - is * 0.5f, sy - is * 0.5f, is, is, r, g, b, anim);
            if ((int)i == scr.cursor)
            {
                const float fs = 30.0f;
                UiBlit(g_uiChrome.flash, sx - fs * 0.5f, sy - fs * 0.5f, fs, fs, r, g, b, anim);
            }
            if (!scr.rows[i].detail.empty())
                UiTextCentered(scr.rows[i].detail.c_str(), sx, sy - is * 0.55f, 0.5f, 1.0f, 1.0f, 1.0f, 0.95f * anim);
        }
        {
            std::vector<MapUnitDot> units; CollectMapUnits(units);
            for (const MapUnitDot& u : units)
            {
                if (u.team != g_playerTeam) continue;
                float sx, sy;
                if (!UiMapProject(u.x, u.z, cx, cy, R, sx, sy)) continue;
                UiBlitRotated(g_uiChrome.troop, sx, sy, 9.0f, -u.yaw, 1.0f / 255.0f, 86.0f / 255.0f, 213.0f / 255.0f, 0.95f * anim);
            }
        }
        if (scr.cursor >= 0 && (size_t)scr.cursor < g_uiPostRows.size())
        {
            const int cpi = g_uiPostRows[(size_t)scr.cursor];
            const int walker = UiPostWalker(cpi);
            const int team = (walker >= 0) ? g_vehicles[(size_t)walker].team
                           : (cpi >= 0 && (size_t)cpi < g_commandPosts.size()) ? g_commandPosts[(size_t)cpi].team : 0;
            float r, g, b; UiTeamColour(team, r, g, b);
            const float ls = 30.0f;
            if (walker >= 0) UiBlitRotated(g_uiChrome.atte, 0.166f * W, 0.775f * H, ls, 0.0f, r, g, b, anim);
            else UiBlit(g_uiChrome.flag, 0.166f * W - ls * 0.5f, 0.775f * H - ls * 0.5f, ls, ls, r, g, b, anim);
            const std::string legend = (walker >= 0) ? LocString(LocKeyForClass(g_vehicles[(size_t)walker].cls, false), "AT-TE")
                                                     : LocString("game.spawndisplay.spawnpointtitle", "Command Post");
            DrawRealText(g_uiFont, legend.c_str(), 0.194f * W, 0.775f * H + 6.0f, 0.6f, 1.0f, 1.0f, 1.0f, 0.9f * anim, "spawn");
            {
                const float gx = 0.142071f, gy = 0.682009f + 0.069934f;
                const float base = (0.775f * H + 6.0f) - 0.758680f * H;
                const GLuint dp = ButtonGlyphTex("dpad").tex;
                const float ds = 0.053168f * 0.81f * H;
                if (dp != 0) UiBlit(dp, (gx + 0.010315f) * W, (gy + 0.051341f) * H, ds, ds, 1.0f, 1.0f, 1.0f, anim);
                const std::string ch = LocString("game.spawndisplay.cpchange", "Change Command Post");
                DrawRealText(g_uiFont, ch.c_str(), (gx + 0.052729f) * W, (gy + 0.054129f) * H + base, 0.6f, 1.0f, 1.0f, 1.0f, 0.9f * anim, "spawn");
                const std::string nx = LocString("game.spawndisplay.spawndisplay.promptNext", "{btna} Select Command Post");
                DrawRealText(g_uiFont, nx.c_str(), (gx + 0.014572f) * W, (gy + 0.103588f) * H + base, 0.6f, 1.0f, 1.0f, 1.0f, 0.9f * anim, "spawn");
                static bool s_keyLogged = false;
                if (!s_keyLogged) { s_keyLogged = true; checkpointf("SPAWNKEY rows: \"%s\" | \"%s\" (dpad glyph %s)", ch.c_str(), nx.c_str(), dp ? "ok" : "MISSING"); }
            }
        }
        std::string objText;
        for (auto it = g_campObjectives.rbegin(); g_gameRules == 2 && it != g_campObjectives.rend() && objText.empty(); ++it)
            if (it->state == 1 && (it->team == 0 || it->team == g_playerTeam)) objText = CampLocText(it->text);
        if (objText.empty()) objText = LocString(MapObjectiveKey().c_str(), "Capture all the Enemy CPs");
        { const size_t nl = objText.find_first_of("\r\n"); if (nl != std::string::npos) objText = objText.substr(0, nl); }
        DrawRealText(g_uiFont, objText.c_str(), 0.569f * W, 0.197f * H, 0.72f, UI_TITLE_R, UI_TITLE_G, UI_TITLE_B, 0.95f * anim, "spawn");
        UiFooter(false, true, anim);
        return;
    }

    if (scr.id == UI_SCREEN_UNIT && !scr.rows.empty())
    {
        const size_t sel = (size_t)scr.cursor;
        const std::string cls = (sel < g_uiUnitRoster.size()) ? g_uiUnitRoster[sel] : std::string();
        const float tx = 0.460f * W, tw = 0.499f * W, th = 0.055f * H, ty = 0.203f * H;
        UiDrawRowStrip(g_uiChrome.topL, g_uiChrome.titleC, g_uiChrome.topR, tx, ty, tw, th, 0.95f * anim);
        UiTextCentered(scr.rows[sel].label.c_str(), tx + tw * 0.5f, ty + th * 0.76f, 0.78f, UI_TITLE_R, UI_TITLE_G, UI_TITLE_B, anim);
        UiBorder9(g_uiChrome.border3, 0.461f * W, 0.271f * H, 0.493f * W, 0.507f * H, 18.0f, 0.85f * anim);

        std::vector<std::string> lines;
        {
            if (UiUnitClassLocked(cls))
            {
                std::string nfmt = LocString("game.spawndisplay.needmorepoints", "Get %d more points to unlock!");
                const std::string n = std::to_string(UiUnitClassLockedPointsLeft(cls));
                const size_t np = nfmt.find("%d");
                if (np != std::string::npos) nfmt = nfmt.substr(0, np) + n + nfmt.substr(np + 2);
                while (!nfmt.empty() && (nfmt.back() == '\n' || nfmt.back() == '\r')) nfmt.pop_back();
                lines.push_back(nfmt);
                static std::string s_lastNeed;
                if (s_lastNeed != cls + "|" + n)
                {
                    s_lastNeed = cls + "|" + n;
                    checkpointf("UNLOCK panel: \"%s\" locked - showing \"%s\" (points %d, cost %d)",
                        cls.c_str(), nfmt.c_str(), UiPlayerPoints(), UiUnlockCostOf(cls));
                }
            }
            int count = 0;
            if (g_placedForScripts != nullptr)
                for (const AIUnitState& au : g_aiUnits)
                    if (au.life == AI_LIFE_ALIVE && au.placedIndex < g_placedForScripts->size()
                        && (*g_placedForScripts)[au.placedIndex].team == g_playerTeam
                        && (*g_placedForScripts)[au.placedIndex].unitClass == cls) ++count;
            std::string fmt = LocString("game.spawndisplay.unitcount", "Unit Count: %d");
            const size_t pc = fmt.find("%d");
            if (pc != std::string::npos) fmt = fmt.substr(0, pc) + std::to_string(count) + fmt.substr(pc + 2);
            lines.push_back(fmt);
        }
        auto lo = g_unitClassLoadout.find(cls);
        if (lo != g_unitClassLoadout.end())
            for (size_t si2 = 0; si2 < lo->second.slotWeapon.size(); ++si2)
            {
                const int wi = lo->second.slotWeapon[si2];
                if (wi < 0 || (size_t)wi >= g_weaponTable.size()) continue;
                if (IsAwardSlot(lo->second, si2) && !g_awardUnlocked[cls]) continue;
                const std::string& wn = g_weaponTable[(size_t)wi].name;
                const std::string nm = LocString(LocKeyForClass(wn, true), wn);
                if (std::find(lines.begin(), lines.end(), nm) == lines.end()) lines.push_back(nm);
            }
        for (size_t i = 0; i < lines.size(); ++i)
            DrawRealText(g_uiFont, lines[i].c_str(), 0.469f * W, (0.380f + 0.0467f * i) * H, 0.66f, 1.0f, 1.0f, 1.0f, anim, "spawn");
        UiFooter(true, true, anim);
        return;
    }
}

static bool g_mmArrowDbg = false;
static bool g_mmArrowFlatDbg = false;
static uint32_t s_campMarkerDrawn = 0;
static void DrawMiniMap(const Vector3& pos, float yaw)
{
    if (!g_mapBoundsValid || g_mapTex == 0) return;
    if (!std::isfinite(pos.m_X) || !std::isfinite(pos.m_Z) || !std::isfinite(yaw))
    {
        static int s_n = 0; if (s_n++ < 5) checkpointf("M467 minimap: non-finite centre (%f,%f) yaw %f - not drawn", pos.m_X, pos.m_Z, yaw);
        return;
    }
    const float W = (float)SCREEN_W, H = (float)SCREEN_H;
    const float cx = 0.838962f * W, cy = 0.186248f * H, R = 0.089f * H;
    const float worldR = 50.0f;
    const float ppm = R / worldR;
    const float c = cosf(yaw), sn = sinf(yaw);
    const float mapNorthImg = (g_mapNorthRad != 0.0f && !g_mapNorthSmall) ? g_mapNorthRad : 0.0f;
    const float mapRot = yaw - mapNorthImg;
    glDisableClientState(GL_VERTEX_ARRAY); glDisableClientState(GL_NORMAL_ARRAY);
    glDisableClientState(GL_TEXTURE_COORD_ARRAY); glDisableClientState(GL_COLOR_ARRAY);
    auto toScreen = [&](float wx, float wz, float& sx, float& sy) {
        const float dx = (wx - pos.m_X) * ppm, dy = (wz - pos.m_Z) * ppm;
        sx = cx + dx * c - dy * sn; sy = cy + dx * sn + dy * c;
    };
    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity(); glOrtho(0, W, H, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW);  glPushMatrix(); glLoadIdentity();
    ApplyPass(PASS_HUD_2D);
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, g_mapTex);
    glBegin(GL_TRIANGLES);
    const int N = 40;
    auto uvAt = [&](float ox, float oy, float& u, float& v) {
        const float dx = (ox * c + oy * sn) / ppm, dz = (-ox * sn + oy * c) / ppm;
        u = (pos.m_X + dx - g_mapMinX) / g_mapSizeX; v = (pos.m_Z + dz - g_mapMinZ) / g_mapSizeZ;
        if (mapNorthImg != 0.0f)
        { const float nc = cosf(mapNorthImg), ns = sinf(mapNorthImg), du = u - 0.5f, dv = v - 0.5f; u = 0.5f + du * nc - dv * ns; v = 0.5f + du * ns + dv * nc; }
    };
    float u0, v0; uvAt(0.0f, 0.0f, u0, v0);
    for (int k = 0; k < N; ++k)
    {
        const float a0 = 6.2831853f * k / N, a1 = 6.2831853f * (k + 1) / N;
        float ua, va, ub, vb;
        uvAt(R * cosf(a0), R * sinf(a0), ua, va); uvAt(R * cosf(a1), R * sinf(a1), ub, vb);
        glColor4f(1.0f, 1.0f, 1.0f, 0.5f * 0.85f);
        glTexCoord2f(u0, v0); glVertex2f(cx, cy);
        glTexCoord2f(ua, va); glVertex2f(cx + R * cosf(a0), cy + R * sinf(a0));
        glTexCoord2f(ub, vb); glVertex2f(cx + R * cosf(a1), cy + R * sinf(a1));
    }
    glEnd();
    glDisable(GL_TEXTURE_2D);
    glColor4f(0.85f, 0.85f, 0.85f, 0.7f);
    glBegin(GL_TRIANGLES);
    for (int k = 0; k < N; ++k)
    {
        const float a0 = 6.2831853f * k / N, a1 = 6.2831853f * (k + 1) / N, r0 = R, r1 = R + 1.5f;
        glVertex2f(cx + r0 * cosf(a0), cy + r0 * sinf(a0)); glVertex2f(cx + r1 * cosf(a0), cy + r1 * sinf(a0)); glVertex2f(cx + r1 * cosf(a1), cy + r1 * sinf(a1));
        glVertex2f(cx + r0 * cosf(a0), cy + r0 * sinf(a0)); glVertex2f(cx + r1 * cosf(a1), cy + r1 * sinf(a1)); glVertex2f(cx + r0 * cosf(a1), cy + r0 * sinf(a1));
    }
    glEnd();
    glColor4f(1.0f, 1.0f, 1.0f, 0.8f);
    glBegin(GL_TRIANGLES);
    for (int side = -1; side <= 1; side += 2)
    {
        const float ang = -1.5707963f + side * 0.5235988f, ex = cx + R * 0.85f * cosf(ang), ey = cy + R * 0.85f * sinf(ang);
        const float nx = -sinf(ang) * 0.8f, ny = cosf(ang) * 0.8f;
        glVertex2f(cx - nx, cy - ny); glVertex2f(cx + nx, cy + ny); glVertex2f(ex + nx, ey + ny);
        glVertex2f(cx - nx, cy - ny); glVertex2f(ex + nx, ey + ny); glVertex2f(ex - nx, ey - ny);
    }
    glEnd();
    glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
    for (const CommandPostState& cp : g_commandPosts)
    {
        if (!cp.mapIcon) continue;
        float sx, sy; toScreen(cp.position.m_X, cp.position.m_Z, sx, sy);
        if (!std::isfinite(sx) || !std::isfinite(sy)) continue;
        const float ox = sx - cx, oy = sy - cy, d = sqrtf(ox * ox + oy * oy);
        if (d > R - 5.0f && d > 0.001f) { sx = cx + ox * (R - 5.0f) / d; sy = cy + oy * (R - 5.0f) / d; }
        float r, g, b; UiTeamColour(cp.team, r, g, b);
        const float is = 12.0f;
        UiBlit(g_uiChrome.flag, sx - is * 0.5f, sy - is * 0.5f, is, is, r, g, b, 0.9f);
    }
    for (const VehicleState& v : g_vehicles)
    {
        if (!v.alive || g_placedForScripts == nullptr || v.placedIndex >= g_placedForScripts->size()) continue;
        auto dit = g_vehicleClassDefs.find(v.cls);
        if (dit == g_vehicleClassDefs.end() || dit->second.mapTexture.empty()) continue;
        const GLuint tex = LvlTex(dit->second.mapTexture.c_str());
        if (tex == 0)
        {
            static std::set<std::string> s_mmvMissing;
            if (s_mmvMissing.insert(v.cls).second) checkpointf("MMVEH \"%s\": MapTexture \"%s\" not loaded - no icon", v.cls.c_str(), dit->second.mapTexture.c_str());
            continue;
        }
        const Vector3& vp = (*g_placedForScripts)[v.placedIndex].position;
        if (vp.m_Y < VEHICLE_PARK_Y + 100.0f) continue;
        float sx, sy; toScreen(vp.m_X, vp.m_Z, sx, sy);
        if (!std::isfinite(sx) || !std::isfinite(sy)) continue;
        const float ox = sx - cx, oy = sy - cy, d = sqrtf(ox * ox + oy * oy);
        if (d > R - 4.0f) continue;
        if (v.team > 0 && v.team != g_playerTeam && (fabsf(atan2f(ox, -oy)) > 0.5235988f || d < 1.0f)) continue;
        float r, g, b; UiTeamColour(v.team, r, g, b);
        const float is = 4.8f * (dit->second.mapScale > 0.1f ? dit->second.mapScale : 2.5f);
        UiBlitRotated(tex, sx, sy, is, yaw - v.yaw, r, g, b, 0.95f);
        static std::set<std::string> s_mmvLogged;
        if (s_mmvLogged.insert(v.cls).second) checkpointf("MMVEH minimap icon \"%s\" (%s, %.0f px, team %d)", v.cls.c_str(), dit->second.mapTexture.c_str(), is, v.team);
    }
    {
        std::vector<MapUnitDot> units; CollectMapUnits(units);
        const float coneHalf = 0.5235988f;
        for (const MapUnitDot& u : units)
        {
            float sx, sy; toScreen(u.x, u.z, sx, sy);
            if (!std::isfinite(sx) || !std::isfinite(sy) || !std::isfinite(u.yaw))
            { static int s_bad = 0; if (s_bad++ < 5) checkpointf("M467 minimap: unit dot not finite (%f,%f yaw %f team %d)", u.x, u.z, u.yaw, u.team); continue; }
            const float ox = sx - cx, oy = sy - cy, d = sqrtf(ox * ox + oy * oy);
            if (d > R - 3.0f) continue;
            const bool friendly = (u.team == g_playerTeam);
            if (!friendly)
            {
                const float angFromUp = atan2f(ox, -oy);
                if (fabsf(angFromUp) > coneHalf || d < 1.0f) continue;
            }
            float r, g, b; UiTeamColour(u.team, r, g, b);
            UiBlitRotated(g_uiChrome.troop, sx, sy, 7.0f, yaw - u.yaw, r, g, b, 0.95f);
        }
    }
    {
        const float bear = g_mmArrowFlatDbg ? yaw : mapRot;
        const float ox = sinf(bear), oy = -cosf(bear);
        const float px = cx + ox * (R + 4.0f), py = cy + oy * (R + 4.0f);
        if (g_mmArrowFlatDbg) UiBlit(g_uiChrome.north, px - 7.0f, py - 7.0f, 14.0f, 14.0f, 1, 1, 1, 0.9f);
        else UiBlitRotated(g_uiChrome.north, px, py, 14.0f, bear, 1, 1, 1, 0.9f);
        if (g_mmArrowDbg)
        {
            static int s_mmN = 0;
            if (s_mmN++ % 30 == 0)
                checkpointf("MMARROW maprot=%.4f rad (%.1f deg) arrow=%.4f rad (%.1f deg) northimg=%.4f yaw=%.4f "
                            "rim=(%.1f,%.1f) r=%.1f flat=%d (%s)",
                            mapRot, mapRot * 57.2958f, bear, bear * 57.2958f, mapNorthImg, yaw, px, py, R,
                            (int)g_mmArrowFlatDbg, fabsf(bear - mapRot) < 0.002f ? "arrow==map" : "arrow!=map");
        }
    }
    for (const CampMarker& m : g_campMarkers)
    {
        if ((m.teamMask & (1u << g_playerTeam)) == 0) continue;
        std::vector<Vector3> pts; CampMarkerPositions(m, pts);
        const GLuint tex = m.texture.empty() ? 0 : LvlTex(m.texture.c_str());
        for (const Vector3& wp : pts)
        {
            float sx, sy; toScreen(wp.m_X, wp.m_Z, sx, sy);
            if (!std::isfinite(sx) || !std::isfinite(sy)) continue;
            const float ox = sx - cx, oy = sy - cy, d = sqrtf(ox * ox + oy * oy);
            if (d > R - 5.0f && d > 0.001f) { sx = cx + ox * (R - 5.0f) / d; sy = cy + oy * (R - 5.0f) / d; }
            static int s_mpOld = -1;
            if (s_mpOld < 0) { char ab[512] = {}; if (FILE* af = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t an = fread(ab, 1, sizeof(ab) - 1, af); ab[an] = 0; fclose(af); } s_mpOld = strstr(ab, "mappulseold") ? 1 : 0; }
            const float mt = fmodf(MissionClockSec(), 1.0f);
            const float msc = (!s_mpOld && m.pulse) ? (1.0f - mt) * m.scale + m.pulseStartScale : m.scale;
            const float ma = (!s_mpOld && m.flash) ? 0.95f * (1.0f - mt) : 0.95f;
            const float is = fmaxf(6.0f, 4.8f * msc);
            if (tex != 0) UiBlit(tex, sx - is * 0.5f, sy - is * 0.5f, is, is, m.r, m.g, m.b, ma);
            else UiBlit(g_uiChrome.flag, sx - is * 0.5f, sy - is * 0.5f, is, is, m.r, m.g, m.b, ma);
            if (s_campMarkerDrawn++ < 64)
                checkpointf("CAMP2 marker drawn %s \"%s\" at (%.1f, %.1f) tex %s scale %.2f team mask 0x%x",
                            m.kind == 0 ? "entity" : (m.kind == 1 ? "region" : "class"),
                            (m.kind == 2) ? m.className.c_str()
                              : (m.kind == 0 ? (m.entityIndex < g_scriptEntities.size() ? g_scriptEntities[m.entityIndex].name.c_str() : "?")
                                             : g_scriptRegions[(size_t)m.regionIndex].name.c_str()),
                            wp.m_X, wp.m_Z, tex != 0 ? m.texture.c_str() : "MISSING (flag icon)", m.scale, m.teamMask);
        }
    }
    ApplyPass(PASS_WORLD_BASELINE);
    glMatrixMode(GL_MODELVIEW); glPopMatrix();
    glMatrixMode(GL_PROJECTION); glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
}

static bool g_largeMapOn = false;
static bool  g_lmProbeDbg = false;
static float g_lmProbeNext = 5.0f;
static int   g_lmProbeWhich = 0;
static void LMProbeTick(float missionSec)
{
    if (!g_lmProbeDbg || missionSec < g_lmProbeNext) return;
    g_lmProbeNext += 2.0f;
    if (g_largeMapOn) { g_largeMapOn = false; checkpointf("LMPROBE open #%d closed at t=%.2f", g_lmProbeWhich, missionSec); return; }
    g_largeMapOn = true;
    ++g_lmProbeWhich;
    checkpointf("LMPROBE open #%d at t=%.2f", g_lmProbeWhich, missionSec);
}
static uint64_t g_lmSec[8] = {};
static uint64_t g_lmSecT0 = 0;
static inline void LmSec(int i) { const uint64_t t = PerfRealUs(); g_lmSec[i] = t - g_lmSecT0; g_lmSecT0 = t; }
static void DrawLargeMap(const Vector3& playerPos, float playerYaw)
{
    const bool lmT = g_lmProbeDbg;
    if (lmT) g_lmSecT0 = PerfRealUs();
    const float W = (float)SCREEN_W, H = (float)SCREEN_H;
    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity(); glOrtho(0, W, H, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW);  glPushMatrix(); glLoadIdentity();
    ApplyPass(PASS_HUD_2D);
    glDisableClientState(GL_VERTEX_ARRAY); glDisableClientState(GL_NORMAL_ARRAY);
    glDisableClientState(GL_TEXTURE_COORD_ARRAY); glDisableClientState(GL_COLOR_ARRAY);
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    UiDrawQuad(0.0f, 0.0f, W, H, 0.0f, 0.0f, 0.0f, 0.5f);
    if (lmT) LmSec(0);
    const float cx = 0.3086f * W, cy = 0.5568f * H, R = 0.333f * H;
    if (g_mapTex != 0 && g_mapBoundsValid)
    {
        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, g_mapTex);
        glColor4f(0.55f, 0.55f, 0.55f, 0.55f);
        glBegin(GL_TRIANGLES);
        const int N = 64;
        for (int k = 0; k < N; ++k)
        {
            const float a0 = 6.2831853f * k / N, a1 = 6.2831853f * (k + 1) / N;
            const float img = g_mapNorthSmall ? 0.0f : g_mapNorthRad;
            const float t0 = a0 + img, t1 = a1 + img;
            glTexCoord2f(0.5f, 0.5f); glVertex2f(cx, cy);
            glTexCoord2f(0.5f + 0.5f * cosf(t0), 0.5f + 0.5f * sinf(t0)); glVertex2f(cx + R * cosf(a0), cy + R * sinf(a0));
            glTexCoord2f(0.5f + 0.5f * cosf(t1), 0.5f + 0.5f * sinf(t1)); glVertex2f(cx + R * cosf(a1), cy + R * sinf(a1));
        }
        glEnd();
        glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
        glDisable(GL_TEXTURE_2D);
    }
    UiBlit(g_uiChrome.north, cx - 0.032f * H, cy - R - 0.07f * H, 0.064f * H, 0.064f * H, 1, 1, 1, 0.95f);
    if (lmT) LmSec(1);
    for (const CommandPostState& cp : g_commandPosts)
    {
        if (!cp.mapIcon) continue;
        float sx, sy; if (!UiMapProject(cp.position.m_X, cp.position.m_Z, cx, cy, R, sx, sy)) continue;
        float r, g, b; UiTeamColour(cp.team, r, g, b);
        const float is = 0.037f * H;
        UiBlit(g_uiChrome.flag, sx - is * 0.5f, sy - is * 0.5f, is, is, r, g, b, 0.95f);
        if (cp.hudIndex > 0) { char n[8]; snprintf(n, sizeof(n), "%d", cp.hudIndex); UiTextCentered(n, sx, sy - is * 0.55f, 0.5f, 1.0f, 1.0f, 1.0f, 0.95f); }
    }
    {
        std::vector<MapUnitDot> units; CollectMapUnits(units);
        for (const MapUnitDot& u : units)
        {
            if (!std::isfinite(u.x) || !std::isfinite(u.z) || !std::isfinite(u.yaw)) continue;
            if (u.team != g_playerTeam)
            {
                const float dx = u.x - playerPos.m_X, dz = u.z - playerPos.m_Z, d = sqrtf(dx * dx + dz * dz);
                const Vector3 f = GetForward(playerYaw, 0.0f);
                if (d > 50.0f || d < 0.5f || (dx * f.m_X + dz * f.m_Z) / d < cosf(0.5235988f)) continue;
            }
            float sx, sy; if (!UiMapProject(u.x, u.z, cx, cy, R, sx, sy)) continue;
            float r, g, b; UiTeamColour(u.team, r, g, b);
            UiBlitRotated(g_uiChrome.troop, sx, sy, 0.018f * H, -u.yaw, r, g, b, 0.95f);
        }
    }
    if (lmT) LmSec(2);
    {
        float sx, sy;
        if (UiMapProject(playerPos.m_X, playerPos.m_Z, cx, cy, R, sx, sy))
        {
            const float lenPx = 50.0f / fmaxf(1.0f, g_mapSizeX) * 2.0f * R;
            glColor4f(1.0f / 255.0f, 86.0f / 255.0f, 213.0f / 255.0f, 0.35f);
            glBegin(GL_TRIANGLES);
            for (int k = 0; k < 8; ++k)
            {
                const float a0 = -0.5235988f + 1.0471976f * k / 8, a1 = -0.5235988f + 1.0471976f * (k + 1) / 8;
                const Vector3 f0 = GetForward(playerYaw + a0, 0.0f), f1 = GetForward(playerYaw + a1, 0.0f);
                glVertex2f(sx, sy);
                glVertex2f(sx + f0.m_X * lenPx, sy + f0.m_Z * lenPx);
                glVertex2f(sx + f1.m_X * lenPx, sy + f1.m_Z * lenPx);
            }
            glEnd();
            glColor4f(1, 1, 1, 1);
            UiBlitRotated(g_uiChrome.troop, sx, sy, 0.026f * H, -playerYaw, 1.0f, 1.0f, 1.0f, 1.0f);
        }
    }
    if (lmT) LmSec(3);
    for (const CampMarker& m : g_campMarkers)
    {
        if ((m.teamMask & (1u << g_playerTeam)) == 0) continue;
        std::vector<Vector3> pts; CampMarkerPositions(m, pts);
        const GLuint tex = m.texture.empty() ? 0 : LvlTex(m.texture.c_str());
        for (const Vector3& wp : pts)
        {
            float sx, sy; if (!UiMapProject(wp.m_X, wp.m_Z, cx, cy, R, sx, sy)) continue;
            const float is = fmaxf(0.02f * H, 0.009f * H * m.scale);
            UiBlit(tex != 0 ? tex : g_uiChrome.flag, sx - is * 0.5f, sy - is * 0.5f, is, is, m.r, m.g, m.b, 0.95f);
        }
    }
    if (lmT) LmSec(4);
    {
        const float x = 0.552f * W, wrapW = 0.3487f * W, sc = 0.85f, lh = (float)g_uiFont.lineHeight * sc + 2.0f;
        float y = 0.058f * H + (float)g_uiFont.lineHeight * sc;
        for (size_t i = g_campObjectives.size(); i-- > 0;)
        {
            const CampObjective& o = g_campObjectives[i];
            if (o.team != g_playerTeam || o.state == 0) continue;
            const float r = o.state == 1 ? 1.0f : 0.5f, g = o.state == 1 ? 1.0f : 0.5f, b = o.state == 1 ? 0.0f : 0.5f;
            std::string text = CampLocText(o.text);
            if (text.empty()) text = LocString(o.text, o.text);
            std::string line, word; std::vector<std::string> lines;
            for (size_t k = 0; k <= text.size(); ++k)
            {
                const char ch = k < text.size() ? text[k] : ' ';
                if (ch == ' ' || ch == '\n')
                {
                    const std::string t = line.empty() ? word : line + " " + word;
                    if (!line.empty() && RealTextWidth(g_uiFont, t.c_str(), sc) > wrapW) { lines.push_back(line); line = word; } else line = t;
                    word.clear();
                    if (ch == '\n') { lines.push_back(line); line.clear(); }
                }
                else word += ch;
            }
            if (!line.empty()) lines.push_back(line);
            for (const std::string& ln : lines)
            {
                if (y > 0.5f * H) break;
                DrawHudText(ln.c_str(), x + 1.0f, y + 1.0f, sc, 0.0f, 0.0f, 0.0f, 0.8f);
                DrawHudText(ln.c_str(), x, y, sc, r, g, b, 1.0f);
                y += lh;
            }
        }
    }
    if (lmT) LmSec(5);
    {
        const std::string t = LocString("game.mapdisplay.pressToReturn", "Return to Game");
        const float sc = 0.9f, tw = RealTextWidth(g_uiFont, t.c_str(), sc);
        const float p = 0.5f + 0.5f * cosf(MissionClockSec() * 0.75f * 6.2831853f);
        const float r = 1.0f + (150.0f / 255.0f - 1.0f) * p, b = 1.0f - p;
        DrawHudText(t.c_str(), 0.973f * W - tw + 1.0f, 0.873f * H + 1.0f, sc, 0.0f, 0.0f, 0.0f, 0.8f);
        DrawHudText(t.c_str(), 0.973f * W - tw, 0.873f * H, sc, r, r, b, 1.0f);
        static bool s_told = false; if (!s_told) { s_told = true; checkpointf("LARGEMAP open: return text \"%s\", %u objective(s)", t.c_str(), (unsigned)g_campObjectives.size()); }
        static float s_openAt = -1.0f; static bool s_shot = false;
        if (s_openAt < 0.0f) s_openAt = MissionClockSec();
        if (!s_shot && MissionClockSec() - s_openAt > 2.0f && g_shotRequest.empty())
        { char b[512] = {}; if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); }
          s_shot = true; if (strstr(b, "campshot")) g_shotRequest = "largemap"; }
    }
    glMatrixMode(GL_PROJECTION); glPopMatrix();
    glMatrixMode(GL_MODELVIEW); glPopMatrix();
    ApplyPass(PASS_WORLD_BASELINE);
    if (lmT)
    {
        LmSec(6);
        static int s_lmFrames = 0;
        if (s_lmFrames++ < 24 || g_lmSec[5] > 1000 || g_lmSec[6] > 1000)
            checkpointf("LMSEC open #%d f%u dim=%.2f north=%.2f posts+units=%.2f player=%.2f markers=%.2f objectives=%.2f return=%.2f (ms)",
                        g_lmProbeWhich, (unsigned)s_lmFrames, g_lmSec[0] / 1000.0f, g_lmSec[1] / 1000.0f, g_lmSec[2] / 1000.0f,
                        g_lmSec[3] / 1000.0f, g_lmSec[4] / 1000.0f, g_lmSec[5] / 1000.0f, g_lmSec[6] / 1000.0f);
    }
}

static void UiDrawMissionEnd(float anim)
{
    const float W = (float)SCREEN_W, H = (float)SCREEN_H;
    UiDrawQuad(0.0f, 0.0f, W, H, 0.0f, 0.0f, 0.0f, 0.35f * anim);
    const GLuint tex = LvlTex("_localize_english_ig_victory_defeat");
    const bool won = (g_missionWinningTeam == g_playerTeam);
    float r, g, b; UiTeamColour(g_missionWinningTeam, r, g, b);
    const float w = 256.0f * (W / 640.0f), h = 64.0f * (W / 640.0f);
    const float x = (W - w) * 0.5f, y = (H - h) * 0.5f;
    if (tex != 0)
    {
        const float v0 = won ? 0.0f : 0.5f, v1 = won ? 0.5f : 1.0f;
        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, tex);
        glColor4f(r, g, b, anim);
        glBegin(GL_TRIANGLES);
        glTexCoord2f(0, v0); glVertex2f(x, y);     glTexCoord2f(1, v0); glVertex2f(x + w, y); glTexCoord2f(1, v1); glVertex2f(x + w, y + h);
        glTexCoord2f(0, v0); glVertex2f(x, y);     glTexCoord2f(1, v1); glVertex2f(x + w, y + h); glTexCoord2f(0, v1); glVertex2f(x, y + h);
        glEnd();
        glColor4f(1, 1, 1, 1);
        glDisable(GL_TEXTURE_2D);
    }
    else UiTextCentered(won ? "VICTORY" : "DEFEAT", W * 0.5f, H * 0.5f, 1.4f, r, g, b, anim);
}

static bool g_teamLabelOldDbg = false;
static std::string TeamDisplayName(int team)
{
    const std::string key = (team >= 1 && (size_t)team < g_teams.size() && !g_teams[(size_t)team].name.empty())
        ? g_teams[(size_t)team].name : (team == 1 ? "rep" : "cis");
    const std::string fb = (team == 1) ? "Republic" : "CIS";
    std::string k = key; for (char& c : k) c = (char)tolower((unsigned char)c);
    if (g_teamLabelOldDbg) return LocString("common.sides." + key + ".name", fb);
    static const char* kAlias[][2] = { {"all","all"}, {"alliance","all"}, {"imp","imp"}, {"empire","imp"}, {"rep","rep"},
        {"republic","rep"}, {"cis","cis"}, {"her","heroes"}, {"hero","heroes"}, {"heroes","heroes"},
        {"vil","villains"}, {"villain","villains"}, {"villains","villains"} };
    for (const auto& a : kAlias) if (k == a[0]) return LocString(std::string("common.sides.") + a[1] + ".name", fb);
    const std::string world = g_mapWorldName.empty() ? g_map.code : g_mapWorldName;
    std::string n = LocString("level." + world + "." + key, "");
    if (n.empty()) n = LocString("level." + world + ".locals", "");
    if (n.empty() && !g_mapTerrainName.empty()) n = LocString("level." + g_mapTerrainName + ".locals", "");
    if (n.empty()) n = LocString("common.sides." + key + ".name", "");
    return n.empty() ? key : n;
}
static bool g_changeClassInPlace = false;
static bool g_autoTriPress = false;
static std::string g_ccPrevClass;
static Vector3 g_ccSavePos; static float g_ccSaveYaw = 0.0f, g_ccSaveHpFrac = 1.0f;
static void UiOpenFactionSelect()
{
    UiScreenState scr;
    scr.id = UI_SCREEN_FACTION;
    scr.title = LocString("ifs.sideselect.chooseteam", "Select a Team");
    scr.prompt = "";
    scr.pausesGame = false;
    UiRow rep; rep.label = TeamDisplayName(1); rep.action = UI_ACT_PICK_FACTION; scr.rows.push_back(rep);
    UiRow cis; cis.label = TeamDisplayName(2); cis.action = UI_ACT_PICK_FACTION; scr.rows.push_back(cis);
    { static bool s_once = false; if (!s_once) { s_once = true; checkpointf("TEAMLABEL faction select: \"%s\" / \"%s\"", rep.label.c_str(), cis.label.c_str()); } }
    UiRow aut; aut.label = LocString("ifs.sideselect.autoassign", "Auto Assign"); aut.action = UI_ACT_PICK_FACTION; scr.rows.push_back(aut);
    UiPush(scr);
    if (g_gcBattle.active && !g_gcBattle.playerSide.empty())
    {
        int row = -1;
        for (int t = 1; t <= 2 && (size_t)t < g_teams.size(); ++t)
            if (strcasecmp(g_teams[(size_t)t].name.c_str(), g_gcBattle.playerSide.c_str()) == 0) row = t - 1;
        if (row >= 0)
        {
            g_uiPendingAction = UI_ACT_PICK_FACTION; g_uiPendingRow = row;
            checkpointf("GALCON3 battle: side select skipped, the player is \"%s\" (team %d)", g_gcBattle.playerSide.c_str(), row + 1);
            return;
        }
        checkpointf("GALCON3 battle: no team named \"%s\" - side select shown", g_gcBattle.playerSide.c_str());
    }
    if (g_gameRules == 2 || g_map.mode == "c")
    {
        g_uiPendingAction = UI_ACT_PICK_FACTION;
        g_uiPendingRow = 0;
        checkpoint("CAMPSIDE campaign: side select skipped, side 1 (missionlist SPCampaign side = 1)");
    }
}

static bool g_playerIsHero = false;
static bool g_playerHeroOwned[8] = {};
static bool HeroOwnOldToken()
{
    static int s = -1;
    if (s < 0) { s = 0; char b[512] = {}; if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); if (strstr(b, "ownold")) s = 1; } }
    return s == 1;
}
static int  g_gcHeroOverride = -1;
static bool g_roteEnabled = false;
static bool g_heroesEnabled = true;
static bool g_heroSwapHidden = false;
static const std::string* HeroClassForTeam(int team)
{
    if (team < 1 || (size_t)team >= g_teams.size() || g_teams[(size_t)team].heroClass.empty()) return nullptr;
    if (g_classBodyModel.find(g_teams[(size_t)team].heroClass) == g_classBodyModel.end()) return nullptr;
    return &g_teams[(size_t)team].heroClass;
}

static void UiOpenUnitSelect(int playerTeam)
{
    g_uiUnitRoster.clear();
    UiScreenState scr;
    scr.id = UI_SCREEN_UNIT;
    scr.title = "Select Character";
    scr.prompt = "";
    scr.pausesGame = false;
    const TeamInfo* team = (playerTeam >= 0 && (size_t)playerTeam < g_teams.size())
        ? &g_teams[(size_t)playerTeam] : nullptr;
    std::vector<std::string> roster;
    if (team != nullptr) roster = team->unitClasses;
    const bool heroRowShown = (playerTeam >= 1 && playerTeam < 8)
        && (HeroOwnOldToken() ? g_playerIsHero : g_playerHeroOwned[playerTeam]);
    if (heroRowShown && HeroClassForTeam(playerTeam) != nullptr) roster.insert(roster.begin(), *HeroClassForTeam(playerTeam));
    if (roster.empty())
        for (const auto& kv : g_unitClassWeapon) roster.push_back(kv.first);

    for (const std::string& cls : roster)
    {
        if (cls.empty()) continue;
        if (g_classBodyModel.find(cls) == g_classBodyModel.end()) continue;

        std::string label = cls;
        const size_t lastUnderscore = label.find_last_of('_');
        if (lastUnderscore != std::string::npos && lastUnderscore + 1 < label.size())
            label = label.substr(lastUnderscore + 1);
        if (!label.empty()) label[0] = (char)toupper((unsigned char)label[0]);
        {
            std::string p = cls; bool found = g_loc.count(LocKeyForClass(cls, false)) != 0;
            for (int g = 0; g < 6 && !found; ++g)
            {
                auto it = g_classParentOf.find(p); if (it == g_classParentOf.end()) break;
                p = it->second; if (g_loc.count(LocKeyForClass(p, false))) { label = LocString(LocKeyForClass(p, false), label); found = true; }
            }
            if (found && p == cls) label = LocString(LocKeyForClass(cls, false), label);
        }

        UiRow row;
        row.label = label;
        row.action = UI_ACT_PICK_UNIT;
        {
            auto wq = g_unitClassWeapon.find(cls);
            const char* wname = "(none)";
            int hasExpl = 0;
            if (wq != g_unitClassWeapon.end() && wq->second >= 0
                && (size_t)wq->second < g_weaponTable.size())
            {
                wname = g_weaponTable[(size_t)wq->second].name.c_str();
                hasExpl = (int)g_weaponTable[(size_t)wq->second].hasExplosion;
            }
            checkpointf("M151 roster: \"%s\" body=%u weapon=\"%s\" hasExplosion=%d",
                cls.c_str(), (unsigned)g_classBodyModel[cls], wname, hasExpl);
        }
        scr.rows.push_back(row);
        g_uiUnitRoster.push_back(cls);
    }
    if (scr.rows.empty())
    {
        UiRow row; row.label = "NO CLASSES RESOLVED"; row.selectable = false;
        scr.rows.push_back(row);
    }
    if (!g_spawnSelOldDbg && !scr.rows.empty())
    {
        int heroRow = -1, lastRow = -1;
        const std::string* hc = heroRowShown ? HeroClassForTeam(playerTeam) : nullptr;
        for (size_t r = 0; r < g_uiUnitRoster.size(); ++r)
        {
            if (hc != nullptr && heroRow < 0 && g_uiUnitRoster[r] == *hc) heroRow = (int)r;
            if (lastRow < 0 && g_uiUnitRoster[r] == g_playerLoadoutClass) lastRow = (int)r;
        }
        const int startRow = (heroRow >= 0) ? heroRow : lastRow;
        if (startRow >= 0) scr.cursor = startRow;
        checkpointf("SPAWNSEL class screen opens on row %d \"%s\" (last class \"%s\" row %d, hero row %d, hero %s; %u row(s)) t=%.2f",
                    scr.cursor, (size_t)scr.cursor < g_uiUnitRoster.size() ? g_uiUnitRoster[(size_t)scr.cursor].c_str() : "-",
                    g_playerLoadoutClass.c_str(), lastRow, heroRow,
                    heroRowShown ? "owned" : "not owned", (unsigned)g_uiUnitRoster.size(), MissionClockSec());
    }
    UiPush(scr);
}

static void UiOpenPostSelect(int playerTeam)
{
    g_uiPostRows.clear();
    UiScreenState scr;
    scr.id = UI_SCREEN_POST;
    scr.title = "Command Post";
    scr.prompt = "";
    scr.pausesGame = false;
    for (size_t i = 0; i < g_commandPosts.size(); ++i)
    {
        const CommandPostState& cp = g_commandPosts[i];
        if (!cp.mapIcon) continue;
        UiRow row;
        std::string label = cp.name;
        if (!label.empty()) label[0] = (char)toupper((unsigned char)label[0]);
        row.label = label;
        const bool friendly = (cp.team == playerTeam);
        row.selectable = friendly;
        row.enemy = (cp.team > 0 && !friendly);
        row.detail = (cp.hudIndex > 0) ? std::to_string(cp.hudIndex) : std::string();
        row.action = UI_ACT_PICK_POST;
        scr.rows.push_back(row);
        scr.mapX.push_back(cp.position.m_X); scr.mapZ.push_back(cp.position.m_Z);
        g_uiPostRows.push_back((int)i);
    }
    for (size_t vi = 0; vi < g_vehicles.size(); ++vi)
    {
        const VehicleState& v = g_vehicles[vi];
        auto dit = g_vehicleClassDefs.find(v.cls);
        if (v.team != playerTeam || dit == g_vehicleClassDefs.end() || !VehicleSpawnPostUsable(v, dit->second)) continue;
        if (g_placedForScripts == nullptr || v.placedIndex >= g_placedForScripts->size()) continue;
        const Vector3& vp = (*g_placedForScripts)[v.placedIndex].position;
        UiRow row;
        row.label = LocString(LocKeyForClass(v.cls, false), v.cls);
        row.selectable = true;
        row.action = UI_ACT_PICK_POST;
        scr.rows.push_back(row);
        scr.mapX.push_back(vp.m_X); scr.mapZ.push_back(vp.m_Z);
        g_uiPostRows.push_back(UI_POST_WALKER_BASE + (int)vi);
    }
    for (size_t r = 0; r < g_uiPostRows.size(); ++r)
        if (g_uiPostRows[r] == g_uiChosenPost && scr.rows[r].selectable) scr.cursor = (int)r;
    UiPush(scr);
}

static bool UiPostRowFriendly(int postRow, int playerTeam)
{
    const int walker = UiPostWalker(postRow);
    if (walker >= 0)
    {
        if ((size_t)walker >= g_vehicles.size()) return false;
        const VehicleState& wv = g_vehicles[(size_t)walker];
        if (!wv.alive || wv.team != playerTeam) return false;
        auto wd = g_vehicleClassDefs.find(wv.cls);
        return wd != g_vehicleClassDefs.end() && VehicleSpawnPostUsable(wv, wd->second);
    }
    return postRow >= 0 && (size_t)postRow < g_commandPosts.size() && g_commandPosts[(size_t)postRow].team == playerTeam;
}
static void UiRefreshPostScreen(UiScreenState& scr)
{
    for (size_t r = 0; r < scr.rows.size() && r < g_uiPostRows.size(); ++r)
    {
        const int pr = g_uiPostRows[r];
        scr.rows[r].selectable = UiPostRowFriendly(pr, g_playerTeam);
        if (UiPostWalker(pr) < 0 && pr >= 0 && (size_t)pr < g_commandPosts.size())
            scr.rows[r].enemy = g_commandPosts[(size_t)pr].team > 0 && !scr.rows[r].selectable;
    }
    if (!scr.rows.empty() && !scr.rows[(size_t)scr.cursor].selectable)
        for (size_t r = 0; r < scr.rows.size(); ++r) if (scr.rows[r].selectable) { scr.cursor = (int)r; break; }
}

static Vector3 VehiclePostSpawnPoint(const VehicleState& v, const VehicleClassDef& d,
                                     const std::vector<PlacedInstance>& placedRef, uint32_t slot, float& yaw)
{
    yaw = v.yaw;
    if (d.spawnPoints.empty() || v.placedIndex >= placedRef.size()) return placedRef.empty() ? Vector3(0, 0, 0) : placedRef[0].position;
    const Vector3 local = d.spawnPoints[(size_t)(slot % d.spawnPoints.size())];
    const Vector3 o = QuatRotateVector(VehicleYawQuat(v.yaw), local);
    const Vector3& wp = placedRef[v.placedIndex].position;
    return Vector3(wp.m_X + o.m_X, wp.m_Y + 2.0f, wp.m_Z + o.m_Z);
}

static void LaatSpawnCensus(float deltaSec, const std::vector<PlacedInstance>& placedRef,
                            const std::vector<ModelData>& uniqueModels, const TerrainData& terrainData)
{
    if (!g_laatSpawnDbg) return;
    static float s_t = 0.0f, s_clock = 0.0f;
    s_clock += deltaSec;
    s_t += deltaSec;
    if (s_t < 1.0f) return;
    s_t = 0.0f;
    int alive = 0, offered = 0;
    std::string list;
    for (size_t vi = 0; vi < g_vehicles.size(); ++vi)
    {
        const VehicleState& v = g_vehicles[vi];
        auto d = g_vehicleClassDefs.find(v.cls);
        if (d == g_vehicleClassDefs.end() || d->second.label != "commandflyer") continue;
        if (!v.alive) continue;
        ++alive;
        const bool friendly = (v.team == g_playerTeam);
        const bool use = friendly && VehicleSpawnPostUsable(v, d->second);
        if (use) { ++offered; list += (list.empty() ? "" : ",") + std::to_string(vi); }
        Vector3 pp;
        if (v.placedIndex < placedRef.size()) pp = placedRef[v.placedIndex].position;
        std::string where;
        if (use)
        {
            float spYaw = 0.0f;
            Vector3 sp = VehiclePostSpawnPoint(v, d->second, placedRef, 0u, spYaw);
            uint32_t spHint = 0; float gy = 0.0f; Vector3 gn;
            const bool floor = GetCombinedGroundHeightAt(terrainData, uniqueModels, placedRef, sp.m_X, sp.m_Y, sp.m_Z, spHint, gy, gn);
            char buf[160];
            snprintf(buf, sizeof buf, " | spawn point (%.1f,%.1f,%.1f) floor %s (%.1f)", sp.m_X, sp.m_Y, sp.m_Z, floor ? "FOUND" : "NONE", floor ? gy : 0.0f);
            where = buf;
        }
        static const char* kState[6] = { "LANDED", "TAKEOFF", "FLYING", "LANDING", "UNMANNED", "WRECK" };
        checkpointf("LAATSPAWN t %.1f #%u \"%s\" team %d %-8s landFactor %.2f pos (%.1f,%.1f,%.1f) pilot %d | %s%s",
                    s_clock, (unsigned)vi, v.cls.c_str(), v.team,
                    (v.flyState >= 0 && v.flyState < 6) ? kState[v.flyState] : "?", v.flyLandFactor,
                    pp.m_X, pp.m_Y, pp.m_Z, v.pilot,
                    use ? "SPAWN ROW" : (friendly ? "not offered" : "enemy"), where.c_str());
    }
    checkpointf("LAATSPAWN census t %.1f: %d commandflyer(s) alive, %d spawn row(s) [%s]",
                s_clock, alive, offered, list.c_str());
}

static void BuildPerUnitAnimModels(std::vector<ModelData>& uniqueModels,
                                   std::vector<PlacedInstance>& placedRef)
{
    if (g_soldierAnimBank0 == nullptr) return;
    uint32_t made = 0;
    for (size_t n = 0; n < g_aiUnits.size(); ++n)
    {
        AIUnitState& au = g_aiUnits[n];
        if (au.placedIndex >= placedRef.size()) continue;
        PlacedInstance& pi = placedRef[au.placedIndex];
        if (au.baseModelIndex >= uniqueModels.size()) continue;
        const ModelData& base = uniqueModels[au.baseModelIndex];
        if (!base.isAnimated) continue;

        ModelData clone = base;
        for (SegmentData& sd : clone.segments)
        {
            if (sd.verts != nullptr && sd.vCount > 0)
            {
                Vector3* ownVerts = new Vector3[sd.vCount];
                memcpy(ownVerts, sd.verts, sizeof(Vector3) * sd.vCount);
                sd.verts = ownVerts;
            }
            if (sd.normals != nullptr && sd.vCount > 0)
            {
                Vector3* ownNormals = new Vector3[sd.vCount];
                memcpy(ownNormals, sd.normals, sizeof(Vector3) * sd.vCount);
                sd.normals = ownNormals;
            }
        }
        clone.textureShareBase = au.baseModelIndex;
        clone.isAnimated = true;
        clone.animBank = g_soldierAnimBank0;
        clone.animCRC = AIPoseAnim(AIPOSE_IDLE);
        uint32_t f0 = 0, b0 = 0;
        g_soldierAnimBank0->GetAnimationMetadata(clone.animCRC, f0, b0);
        clone.animFrameCount = (f0 > 0) ? f0 : 1;
        clone.animLoopsFlag = true;
        clone.isNearBlendSlot = true;
        clone.lastSkinnedFrame = 0xFFFF;
        au.ownModelIndex = uniqueModels.size();
        uniqueModels.push_back(clone);
        {
            BoneWorldTransform hpX; bool hpFound = false;
            ModelData& justAdded = uniqueModels.back();
            UpdateAnimatedModel(justAdded, 0, HP_WEAPONS_BONE_CRC, &hpX, &hpFound);
            if (hpFound) { justAdded.hpWeapons = hpX; justAdded.hpWeaponsValid = true; }
            justAdded.lastSkinnedFrame = 0;
        }
        pi.modelIndex = au.ownModelIndex;
        made++;
    }
    logf("BuildPerUnitAnimModels: MILESTONE 133 - %u per-unit skinned model(s), one per AI unit\n", made);
}

static void BuildPlayerDroidekaBody(std::vector<ModelData>& uniqueModels, const std::vector<PlacedInstance>& placedRef)
{
    if (g_droidekaAnimBank == nullptr || g_classBodyModel.count("cis_inf_droideka")) return;
    for (const AIUnitState& au : g_aiUnits)
    {
        if (au.placedIndex >= placedRef.size() || !placedRef[au.placedIndex].isDroideka) continue;
        if (au.baseModelIndex >= uniqueModels.size()) continue;
        ModelData clone = uniqueModels[au.baseModelIndex];
        for (SegmentData& sd : clone.segments)
        {
            if (sd.verts != nullptr && sd.vCount > 0)
            {
                Vector3* ownVerts = new Vector3[sd.vCount];
                memcpy(ownVerts, sd.verts, sizeof(Vector3) * sd.vCount);
                sd.verts = ownVerts;
            }
            if (sd.normals != nullptr && sd.vCount > 0)
            {
                Vector3* ownNormals = new Vector3[sd.vCount];
                memcpy(ownNormals, sd.normals, sizeof(Vector3) * sd.vCount);
                sd.normals = ownNormals;
            }
        }
        clone.textureShareBase = au.baseModelIndex;
        clone.isAnimated = true;
        clone.animBank = g_droidekaAnimBank;
        clone.animCRC = ANIM_DROIDEKA_IDLE;
        uint32_t f0 = 0, b0 = 0;
        g_droidekaAnimBank->GetAnimationMetadata(clone.animCRC, f0, b0);
        clone.animFrameCount = (f0 > 0) ? f0 : 1;
        clone.animLoopsFlag = true;
        clone.isNearBlendSlot = true;
        clone.lastSkinnedFrame = 0xFFFF;
        g_classBodyModel["cis_inf_droideka"] = uniqueModels.size();
        uniqueModels.push_back(clone);
        logf("M465 player droideka body: model %u (copy of %u)\n", (unsigned)(uniqueModels.size() - 1), (unsigned)au.baseModelIndex);
        return;
    }
    logf("M465 player droideka body: no AI droideka to copy - not offered\n");
}

static uint32_t g_aiDiagActive = 0;
static uint32_t g_aiDiagWithPath = 0;
static uint32_t g_aiDiagStuck = 0;
static uint32_t g_aiDiagNoGoal = 0;
static uint32_t g_aiDiagBarrierBlocked = 0;
static uint32_t g_aiDiagUsingHint = 0;
static uint32_t g_aiDiagEngaging = 0;
static uint32_t g_aiDiagReact = 0;
static uint32_t g_aiDiagYield = 0;
static uint32_t g_aiDiagBodyAvoid = 0;
static uint64_t g_combatThinkUs = 0;
static uint64_t g_combatPhaseUs[3] = { 0, 0, 0 };
static uint64_t g_combatWorstUs = 0; static size_t g_combatWorstUnit = 0; static int g_combatWorstPhase = 0;
static uint64_t g_combatFireUs = 0;
static uint32_t g_combatThinkCount = 0;
static uint32_t g_combatShotCount = 0;
static uint32_t g_aiDiagLostBelowWorld = 0;
static Vector3 g_lastPlayerAttackerPos(0.0f, 0.0f, 0.0f);
struct DeathCamState
{
    bool active = false, done = false;
    int phase = 0;
    float t = 0.0f, holdT = 0.0f;
    Vector3 pos; float yaw = 0.0f, pitch = 0.0f, zoom = 1.0f;
    int killer = -1;
};
static DeathCamState g_deathCam;
static int g_deathCamRigPose = -1;
static int g_deathCamDbg = 0;
static const float DEATHCAM_BODY_CLOSE_M = 3.5f;
static const float DEATHCAM_BODY_REST_M = 5.5f;
static const float DEATHCAM_BODY_HOLD_SEC = 1.5f;
static const float DEATHCAM_KILLER_HOLD_SEC = 3.0f;
static const float DEATHCAM_KILLER_MAX_ZOOM = 6.0f;
static float g_attackerHintTimer = 0.0f;
static int g_attackerHintAi = -1;
static Vector3 g_attackerHintPos(0.0f, 0.0f, 0.0f);
void NoteAttackerHint(int ai, const Vector3& at) { g_attackerHintTimer = 1.0f; g_attackerHintAi = ai; g_attackerHintPos = at; }
int g_lastPlayerAttackerAi = -1;
static bool g_lastPlayerKilledSelf = false;
static bool g_blastByPlayer = false;
struct EventLine { std::string text; float r, g, b, t; };
static std::vector<EventLine> g_eventLines;
static void PushEventLine(const std::string& text, int team, int viewerTeam)
{
    if (g_eventLines.size() >= 4) return;
    float r = 192.0f / 255.0f, g = 192.0f / 255.0f, b = 192.0f / 255.0f;
    if (team > 0 && team == viewerTeam) { r = 1.0f / 255.0f; g = 86.0f / 255.0f; b = 213.0f / 255.0f; }
    else if (team > 0) { r = 200.0f / 255.0f; g = 100.0f / 255.0f; b = 100.0f / 255.0f; }
    g_eventLines.push_back(EventLine{ text, r, g, b, 0.0f });
    checkpointf("EVMSG \"%s\" (team %d, viewer %d)", text.c_str(), team, viewerTeam);
}
static std::string FormatEventLine(const std::string& fmt, const std::string& a, const std::string& b = std::string())
{
    std::string out; int k = 0;
    for (size_t i = 0; i < fmt.size(); ++i)
        if (fmt[i] == '%' && i + 1 < fmt.size() && fmt[i + 1] == 's') { out += (k++ == 0) ? a : b; ++i; }
        else out += fmt[i];
    return out;
}
static std::string AiDisplayName(size_t aiIdx, int team)
{
    const std::string side = (team >= 0 && (size_t)team < g_teams.size()) ? g_teams[(size_t)team].name : std::string();
    std::vector<std::string> first, last;
    char key[96];
    for (int i = 1; i <= 64 && !side.empty(); ++i)
    {
        snprintf(key, sizeof(key), "common.sides.%s.firstnames.%02d", side.c_str(), i);
        const std::string f = LocString(key, ""); if (!f.empty()) first.push_back(f);
        snprintf(key, sizeof(key), "common.sides.%s.lastnames.%02d", side.c_str(), i);
        const std::string l = LocString(key, ""); if (!l.empty()) last.push_back(l);
    }
    uint32_t h = (uint32_t)aiIdx * 2654435761u; h ^= h >> 15; h *= 2246822519u; h ^= h >> 13;
    char buf[64];
    if (!first.empty() && !last.empty()) return first[h % first.size()] + " " + last[(h >> 8) % last.size()];
    if (!first.empty()) { snprintf(buf, sizeof(buf), "%s %u", first[h % first.size()].c_str(), 100u + (h >> 8) % 900u); return buf; }
    snprintf(buf, sizeof(buf), "%c%c %u", 'A' + (char)(h % 26), 'A' + (char)((h >> 5) % 26), 100u + (h >> 10) % 900u);
    return buf;
}
static uint32_t g_aiActiveAnimSlots = 0;
static uint32_t g_animCandCount = 0, g_animSkinCount = 0;
static uint32_t g_spawnSlotCounter = 0;
static uint32_t g_aiDiagBarrierStop = 0;
static uint32_t g_aiDiagBarrierReplan = 0;
static bool g_noBarrierStop = false;
static uint32_t g_diagShotWorldBlocked = 0;
static uint32_t g_aiShotTerrain = 0;
static bool g_terrainAnyStartDbg = getenv("SWBF2_TERRANY") != nullptr;
static uint32_t g_diagShotCharHit = 0;
static uint32_t g_diagShotClean = 0;
static bool g_atstAimDbg = false;
static uint32_t g_atstAimShots = 0, g_atstAimHullHits = 0, g_atstAimOtherVeh = 0, g_atstAimWorld = 0,
                g_atstAimNoWorld = 0, g_atstAimLines = 0, g_atstAimNoLos = 0;
static float g_atstAimMissSum = 0.0f, g_atstAimAimAboveSum = 0.0f, g_atstAimEyeAboveSum = 0.0f;

static void* AIUnitHandle(size_t aiUnitIndex) { return (void*)(uintptr_t)(aiUnitIndex + 1); }
static bool IsAIUnitHandle(void* handle, size_t& outIndex)
{
    uintptr_t v = (uintptr_t)handle;
    if (v == 0 || v > g_aiUnits.size()) return false;
    outIndex = (size_t)(v - 1);
    return true;
}
static int GetAIUnitTeamByHandle(void* handle)
{
    size_t idx;
    if (!IsAIUnitHandle(handle, idx)) return -1;
    const AIUnitState& au = g_aiUnits[idx];
    if (g_placedForScripts == nullptr || au.placedIndex >= g_placedForScripts->size()) return -1;
    return (*g_placedForScripts)[au.placedIndex].team;
}

static const float LOST_BELOW_WORLD_Y = -400.0f;

bool PointBlockedByBarrier(float x, float z, float unitRadius);

static const CommandPostState* ChooseNearestFriendlyCP(int team, const Vector3& fromPos)
{
    const CommandPostState* best = nullptr;
    float bestDistSq = 3.4e38f;
    for (const CommandPostState& cp : g_commandPosts)
    {
        if (cp.team != team) continue;
        const float dx = cp.position.m_X - fromPos.m_X;
        const float dz = cp.position.m_Z - fromPos.m_Z;
        const float d2 = dx * dx + dz * dz;
        if (d2 < bestDistSq) { bestDistSq = d2; best = &cp; }
    }
    if (best == nullptr && !g_commandPosts.empty()) best = &g_commandPosts[0];
    return best;
}

static Vector3 RetailSpawnGroundSnapAt(Vector3 p)
{
    if (g_rscTerrain == nullptr || g_uniqueModelsForSpawn == nullptr || g_placedForScripts == nullptr) return p;
    RetailSpawnGroundSnap(p, *g_rscTerrain, *g_uniqueModelsForSpawn, *g_placedForScripts);
    return p;
}

static Vector3 ChooseRealSpawnPosition(const CommandPostState& cp, uint32_t slot, float* outYaw = nullptr)
{
    uint32_t nodeSlot = slot;
    {
        Vector3 nodePos;
        if (RealSpawnPathNode(cp.spawnPath, nodeSlot, nodePos, outYaw)) return nodePos;
    }

    const float REAL_SWITCH_CLASS_RADIUS = 5.0f;
    Vector3 centre = cp.hasCaptureRegion ? cp.captureRegionPos : cp.position;
    float extentX = REAL_SWITCH_CLASS_RADIUS, extentZ = REAL_SWITCH_CLASS_RADIUS;
    if (cp.hasCaptureRegion)
    {
        extentX = fminf(REAL_SWITCH_CLASS_RADIUS, fmaxf(1.0f, cp.captureRegionSize.m_X));
        extentZ = fminf(REAL_SWITCH_CLASS_RADIUS, fmaxf(1.0f, cp.captureRegionSize.m_Z));
    }
    const float GOLDEN_ANGLE = 2.39996323f;
    for (uint32_t attempt = 0; attempt < 12; ++attempt)
    {
        const uint32_t n = slot + attempt * 7u;
        const float frac = (float)(n % 24u) / 24.0f;
        const float r = sqrtf(frac);
        const float ang = GOLDEN_ANGLE * (float)n;
        const float x = centre.m_X + cosf(ang) * r * extentX;
        const float z = centre.m_Z + sinf(ang) * r * extentZ;
        if (PointBlockedByBarrier(x, z, PLAYER_COLLISION_RADIUS)) continue;
        if (g_uniqueModelsForSpawn != nullptr && g_placedForScripts != nullptr)
        {
            Vector3 probe(x, centre.m_Y, z);
            const Vector3 before = probe;
            std::vector<PlacedInstance>& placedRW =
                const_cast<std::vector<PlacedInstance>&>(*g_placedForScripts);
            ResolveSoldierCollision(probe, probe.m_Y, probe.m_Y + 1.8f,
                *g_uniqueModelsForSpawn, placedRW, nullptr);
            const float mx = probe.m_X - before.m_X, mz = probe.m_Z - before.m_Z;
            if (mx * mx + mz * mz > 0.01f) continue;
        }
        return RetailSpawnGroundSnapAt(Vector3(x, centre.m_Y, z));
    }
    return RetailSpawnGroundSnapAt(centre);
}

void ApplyDamageToAIUnit(size_t aiUnitIndex, float damage, std::vector<PlacedInstance>& placedRef);

static float RayTerrainImpactDist(const Vector3& origin, const Vector3& dir, float maxDist,
                                  const TerrainData& terrainData, uint32_t& hint)
{
    const float STEP = 1.5f;
    float prevD = 0.0f;
    float prevY = origin.m_Y;
    float prevGround = 0.0f;
    Vector3 prevN;
    bool havePrev = GetTerrainHeightAt(terrainData, origin.m_X, origin.m_Z, prevGround, prevN, hint);
    bool prevAbove = !havePrev || (prevY >= prevGround);
    for (float d = 0.0f; d < maxDist; )
    {
        d = fminf(d + STEP, maxDist);
        const float px = origin.m_X + dir.m_X * d;
        const float py = origin.m_Y + dir.m_Y * d;
        const float pz = origin.m_Z + dir.m_Z * d;
        float ground; Vector3 gn;
        if (!GetTerrainHeightAt(terrainData, px, pz, ground, gn, hint)) { prevD = d; prevY = py; continue; }
        if (py <= ground)
        {
            if (!prevAbove && !g_terrainAnyStartDbg)
            {
                prevD = d; prevY = py; prevGround = ground; havePrev = true;
                continue;
            }
            if (havePrev && (prevY - prevGround) > 0.0f)
            {
                const float a = (prevY - prevGround);
                const float b = (ground - py);
                const float t = (a + b) > 0.0001f ? (a / (a + b)) : 0.0f;
                return fmaxf(0.0f, prevD + (d - prevD) * t);
            }
            return d;
        }
        prevD = d; prevY = py; prevGround = ground; havePrev = true;
        prevAbove = true;
    }
    return maxDist;
}

