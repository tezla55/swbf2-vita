
static UiScreenState UiBuildDebugOptions(bool inMatch, bool freeCamOn, bool collisionOn)
{
    UiScreenState dbg;
    dbg.id = UI_SCREEN_DEBUG; dbg.title = "Debug Options"; dbg.pausesGame = true;
    UiRow r;
    if (inMatch && FileExists("ux0:data/swbf2/autotest.txt"))
    { r = UiRow{}; r.label = "Collision Overlay"; r.detail = collisionOn ? "On" : "Off"; r.action = UI_ACT_TOGGLE_COLLISION; dbg.rows.push_back(r); }
    if (inMatch) { r = UiRow{}; r.label = "Free Camera"; r.detail = freeCamOn ? "On" : "Off"; r.action = UI_ACT_TOGGLE_FREECAM; dbg.rows.push_back(r); }
    if (inMatch && FileExists("ux0:data/swbf2/autotest.txt"))
    { r = UiRow{}; r.label = "Auto Menu Press";   r.detail = g_autoPressEnabled ? "On" : "Off"; r.action = UI_ACT_TOGGLE_AUTOPRESS; dbg.rows.push_back(r); }
    r = UiRow{}; r.label = "AI Rules";          r.detail = AiRulesMode() == AI_RULES_PC ? "PC" : "PS2"; r.action = UI_ACT_TOGGLE_AIRULES; dbg.rows.push_back(r);
    r = UiRow{}; r.label = "Anti-Aliasing";     r.detail = AaLabel(); r.action = UI_ACT_CYCLE_AA; dbg.rows.push_back(r);
    r = UiRow{}; r.label = "FPS Cap";           r.detail = g_fpsCap30 ? "30" : "Off"; r.action = UI_ACT_TOGGLE_FPSCAP; dbg.rows.push_back(r);
    r = UiRow{}; r.label = "Show FPS";          r.detail = g_showFps ? "On" : "Off"; r.action = UI_ACT_TOGGLE_SHOWFPS; dbg.rows.push_back(r);

    r = UiRow{}; r.label = "Mist"; r.detail = g_mistPs2 ? "PS2" : "Light"; r.action = UI_ACT_TOGGLE_MIST; dbg.rows.push_back(r);
    r = UiRow{}; r.label = "Campaign"; r.detail = g_roteEnabled ? "On (experimental)" : "Off"; r.action = UI_ACT_TOGGLE_ROTE; dbg.rows.push_back(r);
    r = UiRow{}; r.label = "Heroes";            r.detail = g_heroesEnabled ? "On" : "Off"; r.action = UI_ACT_TOGGLE_HEROES; dbg.rows.push_back(r);
    r = UiRow{}; r.label = "Difficulty";        r.detail = kDifficultyName[AiDifficultyLevel()]; r.action = UI_ACT_CYCLE_DIFFICULTY; dbg.rows.push_back(r);
    r = UiRow{}; r.label = "Light / Shadows";   r.detail = LightShadowLabel(); r.action = UI_ACT_CYCLE_LIGHTSHADOW; dbg.rows.push_back(r);
    r = UiRow{}; r.label = "Soldier Detail";    r.detail = !g_soldierLodOn ? "All High" : g_soldierLodAll ? "All Low" : "PS2"; r.action = UI_ACT_CYCLE_SOLDIERLOD; dbg.rows.push_back(r);
    if (inMatch) { r = UiRow{}; r.label = "Far Scene"; r.detail = !g_farScene.on ? "None on this map" : g_farSceneEnabled ? "On" : "Off"; r.action = UI_ACT_TOGGLE_FARSCENE; dbg.rows.push_back(r); }
    r = UiRow{}; r.label = "Back";              r.action = UI_ACT_BACK;             dbg.rows.push_back(r);
    return dbg;
}

static bool HandleSettingsAction(int action)
{
    switch (action)
    {
        case UI_ACT_TOGGLE_AIRULES:
            AiRulesMode() = AiRulesMode() == AI_RULES_PC ? AI_RULES_PS2 : AI_RULES_PC;
            if (UiTop()) UiTop()->rows[(size_t)g_uiPendingRow].detail = AiRulesMode() == AI_RULES_PC ? "PC" : "PS2";
            checkpointf("DEBUG: AI rules -> %s", AiRulesMode() == AI_RULES_PC ? "PC" : "PS2");
            break;
        case UI_ACT_CYCLE_MSAA:
        {
            g_msaaChosen = g_msaaChosen == 2 ? 4 : g_msaaChosen == 4 ? 0 : 2;
            if (FILE* f = fopen("ux0:data/swbf2/msaa.txt", "wb")) { fprintf(f, "%d\n", g_msaaChosen); fclose(f); }
            std::string d = MsaaLabel(g_msaaChosen);
            if (g_msaaChosen != g_msaaActive) d += " (on restart)";
            if (UiTop()) UiTop()->rows[(size_t)g_uiPendingRow].detail = d;
            checkpointf("DEBUG: MSAA -> %s at the next launch (running %s)", MsaaLabel(g_msaaChosen), MsaaLabel(g_msaaActive));
            break;
        }
        case UI_ACT_CYCLE_AA:
        {
            const int m = g_msaaChosen == 2 ? 0 : g_msaaChosen == 4 ? 1 : 2;
            const int i = (m * 2 + (g_fxaaOn ? 1 : 0) + 1) % 6;
            g_msaaChosen = (i / 2) == 0 ? 2 : (i / 2) == 1 ? 4 : 0;
            g_fxaaOn = (i % 2) == 1;
            if (FILE* f = fopen("ux0:data/swbf2/msaa.txt", "wb")) { fprintf(f, "%d\n", g_msaaChosen); fclose(f); }
            SaveDebugOptions();
            if (UiTop()) UiTop()->rows[(size_t)g_uiPendingRow].detail = AaLabel();
            checkpointf("DEBUG: anti-aliasing -> MSAA %s (running %s), FXAA %s", MsaaLabel(g_msaaChosen), MsaaLabel(g_msaaActive), g_fxaaOn ? "on" : "off");
            break;
        }
        case UI_ACT_CYCLE_LIGHTSHADOW:
        {
            const int i = ((g_ps2Lighting ? 0 : 2) + g_unitShadowMode + 1) % 4;
            g_ps2Lighting = i < 2; g_terrainPs2Light = g_ps2Lighting; g_unitShadowMode = i % 2;
            SaveDebugOptions();
            if (UiTop()) UiTop()->rows[(size_t)g_uiPendingRow].detail = LightShadowLabel();
            checkpointf("SHADOWS lighting -> %s, unit shadows -> %s", g_ps2Lighting ? "baked" : "port", g_unitShadowMode == 0 ? "PS2 blob" : "realtime map");
            break;
        }
        case UI_ACT_TOGGLE_FPSCAP:
            g_fpsCap30 = !g_fpsCap30;
            SaveDebugOptions();
            if (UiTop()) UiTop()->rows[(size_t)g_uiPendingRow].detail = g_fpsCap30 ? "30" : "Off";
            checkpointf("DEBUG: fps cap -> %s", g_fpsCap30 ? "30" : "off");
            break;
        case UI_ACT_TOGGLE_SHOWFPS:
            g_showFps = !g_showFps;
            SaveDebugOptions();
            if (UiTop()) UiTop()->rows[(size_t)g_uiPendingRow].detail = g_showFps ? "On" : "Off";
            checkpointf("DEBUG: show fps -> %s", g_showFps ? "on" : "off");
            break;
        case UI_ACT_TOGGLE_RETAILMENUS:
            g_optRetailMenus = !g_optRetailMenus;
            SaveDebugOptions();
            if (UiTop()) UiTop()->rows[(size_t)g_uiPendingRow].detail = g_optRetailMenus ? "Retail (preview)" : "Port";
            checkpointf("MENUSHOW menus -> %s (takes effect at the next shell start%s)",
                        g_optRetailMenus ? "Retail (preview)" : "Port",
                        g_optRetailMenus ? "; the retail screens do not launch a match" : "");
            break;
        case UI_ACT_TOGGLE_FXAA:
            g_fxaaOn = !g_fxaaOn;
            SaveDebugOptions();
            if (UiTop()) UiTop()->rows[(size_t)g_uiPendingRow].detail = g_fxaaOn ? "On" : "Off";
            checkpointf("DEBUG: FXAA -> %s", g_fxaaOn ? "on" : "off");
            break;
        case UI_ACT_TOGGLE_MIST:
            g_mistPs2 = !g_mistPs2;
            SaveDebugOptions();
            if (UiTop()) UiTop()->rows[(size_t)g_uiPendingRow].detail = std::string(g_mistPs2 ? "PS2" : "Light") + " (next map)";
            checkpointf("DEBUG: mist -> %s", g_mistPs2 ? "PS2" : "Light");
            break;
        case UI_ACT_TOGGLE_ROTE:
            g_roteEnabled = !g_roteEnabled;
            SaveDebugOptions();
            if (UiTop()) UiTop()->rows[(size_t)g_uiPendingRow].detail = g_roteEnabled ? "On (experimental)" : "Off";
            checkpointf("DEBUG: Campaign (Training + Rise of the Empire) -> %s", g_roteEnabled ? "on" : "off");
            break;
        case UI_ACT_TOGGLE_HEROES:
            g_heroesEnabled = !g_heroesEnabled;
            SaveDebugOptions();
            if (UiTop()) UiTop()->rows[(size_t)g_uiPendingRow].detail = g_heroesEnabled ? "On" : "Off";
            checkpointf("DEBUG: heroes -> %s", g_heroesEnabled ? "on" : "off");
            break;
        case UI_ACT_CYCLE_DIFFICULTY:
            AiDifficultyLevel() = AiDifficultyLevel() == 3 ? 2 : 3;
            g_optAimAssist = g_optAutoAim = g_optStickyReticule = AiDifficultyLevel() <= 2;
            if (UiTop()) UiTop()->rows[(size_t)g_uiPendingRow].detail = kDifficultyName[AiDifficultyLevel()];
            checkpointf("DEBUG: difficulty -> %s", kDifficultyName[AiDifficultyLevel()]);
            break;
        case UI_ACT_TOGGLE_GROUNDLIGHT:

            g_ps2Lighting = !g_ps2Lighting; g_terrainPs2Light = g_ps2Lighting;
            if (UiTop()) UiTop()->rows[(size_t)g_uiPendingRow].detail = g_ps2Lighting ? "Baked + unit shadows" : "Port (lit + shadows)";
            checkpointf("SHADOWS lighting -> %s", g_ps2Lighting ? "baked + unit shadow map" : "port (lit + shadow maps)");
            break;
        case UI_ACT_TOGGLE_UNITSHADOW:
            g_unitShadowMode = g_unitShadowMode == 0 ? 1 : 0;
            if (UiTop()) UiTop()->rows[(size_t)g_uiPendingRow].detail = g_unitShadowMode == 0 ? "PS2 Blob" : "Realtime Map";
            checkpointf("SHADOWS unit shadows -> %s", g_unitShadowMode == 0 ? "PS2 blob" : "realtime map");
            break;
        case UI_ACT_CYCLE_SOLDIERLOD:
        {

            if (g_soldierLodOn && !g_soldierLodAll) { g_soldierLodOn = false; g_soldierLodAll = false; }
            else if (!g_soldierLodOn) { g_soldierLodOn = true; g_soldierLodAll = true; }
            else { g_soldierLodOn = true; g_soldierLodAll = false; }
            const char* d = !g_soldierLodOn ? "All High" : g_soldierLodAll ? "All Low" : "PS2";
            if (UiTop()) UiTop()->rows[(size_t)g_uiPendingRow].detail = d;
            checkpointf("M541 soldier detail -> %s", d);
            break;
        }
        case UI_ACT_BACK: UiPop(); break;

        case UI_ACT_OPEN_OPTIONS:      UiPush(UiBuildOptionsTop()); break;
        case UI_ACT_OPEN_OPT_CTRLMODES: UiPush(UiBuildOptCtrlModes()); break;
        case UI_ACT_OPEN_OPT_GAME:     UiPush(UiBuildOptGame()); break;
        case UI_ACT_OPEN_OPT_CTRL:
            g_uiOptMode = (g_uiPendingRow >= 0 && g_uiPendingRow < CTRL_MODE_COUNT) ? g_uiPendingRow : 0;
            UiPush(UiBuildOptCtrl(g_uiOptMode));
            break;
        case UI_ACT_OPT_LOOKX: case UI_ACT_OPT_LOOKY: case UI_ACT_OPT_FLIPY: case UI_ACT_OPT_CTRL_RESET:
        case UI_ACT_OPT_GYROMODE: case UI_ACT_OPT_GYROSCALE:
        {
            const int m = g_uiOptMode, d = g_uiPendingDir;
            auto step10 = [d](int& v) { v += d; if (v > 10) v = 1; if (v < 1) v = 10; };
            if (g_uiPendingAction == UI_ACT_OPT_LOOKX) step10(g_optLookScaleX[m]);
            else if (g_uiPendingAction == UI_ACT_OPT_LOOKY) step10(g_optLookScaleY[m]);
            else if (g_uiPendingAction == UI_ACT_OPT_FLIPY) g_optFlipY[m] = !g_optFlipY[m];
            else if (g_uiPendingAction == UI_ACT_OPT_GYROMODE) g_optGyroMode = (g_optGyroMode + 3 + d) % 3;
            else if (g_uiPendingAction == UI_ACT_OPT_GYROSCALE) step10(g_optGyroScale);
            else
            {
                g_optLookScaleX[m] = g_optLookScaleY[m] = 4; g_optFlipY[m] = kRetailFlipY[m];
                if (m == CTRL_MODE_SOLDIER || m == CTRL_MODE_JEDI) { g_optGyroMode = 1; g_optGyroScale = 5; }
            }
            SaveDebugOptions();
            UiRefreshOptions(UiBuildOptCtrl(m));
            checkpointf("AIMPS2 options: %s look %d/%d invert %d, gyro %s x%d", kCtrlModeName[m], g_optLookScaleX[m],
                        g_optLookScaleY[m], (int)g_optFlipY[m], kGyroModeName[g_optGyroMode], g_optGyroScale);
            break;
        }
        case UI_ACT_OPT_AUTOAIM: case UI_ACT_OPT_AIMASSIST: case UI_ACT_OPT_STICKY:
            if (g_uiPendingAction == UI_ACT_OPT_AUTOAIM) g_optAutoAim = !g_optAutoAim;
            else if (g_uiPendingAction == UI_ACT_OPT_AIMASSIST) g_optAimAssist = !g_optAimAssist;
            else g_optStickyReticule = !g_optStickyReticule;
            SaveDebugOptions();
            UiRefreshOptions(UiBuildOptGame());
            checkpointf("AIMPS2 options: auto aim %d, aim assist %d, sticky %d", (int)g_optAutoAim, (int)g_optAimAssist, (int)g_optStickyReticule);
            break;
        default: return false;
    }
    return true;
}
