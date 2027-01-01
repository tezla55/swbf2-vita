
if not r0cs then
r0cs = { private = nil }
r0cs.version = "1.0.2"

r0cs.bg = "iface_bg_1"

gHelptextIconWidth, gHelptextIconHeight = 18, 18

gTitleTextColor = { 246, 235, 20 }
gSelectedTextColor = { 138, 160, 244 }
gUnselectedTextColor = { 240, 240, 240 }

local oldBg = ifelem_shellscreen_fnAddBackground
ifelem_shellscreen_fnAddBackground = function(this, tex)
  oldBg(this, tex)
  if this.bg and (string.find(tex, "iface_bg_", 1, 1) or string.find(tex, "single_player_", 1, 1) or tex == "profile_manager") then
    this.bg.localpos_r = (ScriptCB_GetScreenInfo())
    this.bg.uvs_t = 0.108
    this.bg.uvs_b = 0.895
  end
end

r0cs.lists = function()
  local oldMove = ListManager_fnMoveCursor
  ListManager_fnMoveCursor = function(Dest, Layout)
    if not r0cs.touch and Layout.CursorIdx and gCurScreenTable and gCurScreenTable.R0Console then
      Layout.CursorIdx = Layout.SelectedIdx
    end
    return oldMove(Dest, Layout)
  end
end

local function pressstart(tab)
  tab.Helptext_Back = nil
  local oldEnter = tab.Enter
  local function wanted(bFwd)
    return not (bFwd and ScriptCB_IsPlayerLoggedIn())
      and not (ScriptCB_IsErrorBoxOpen() or ScriptCB_IsAutoNet() or ScriptCB_SkipToNTGUI()
        or ScriptCB_IsCmdlineJoinPending() or ScriptCB_IsSpecialJoinPending() or ScriptCB_InMultiplayer()
        or ScriptCB_IsMetagameStateSaved() or ScriptCB_IsCampaignStateSaved() or ScriptCB_GetInTrainingMission())
  end
  tab.Enter = function(this, bFwd)
    this.R0Wait = nil
    if not wanted(bFwd) then return oldEnter(this, bFwd) end
    gIFShellScreenTemplate_fnEnter(this, bFwd)
    IFObj_fnSetVis(this.invitetitle, nil)
    IFObj_fnSetVis(this.title, 1)
    ScriptCB_srand()
    if bFwd then ScriptCB_OpenNetShell(0) end
    this.Demomode_Delay = 1000000000
    this.R0Wait = 1
    print("R0PRESSSTART shown")
  end
  tab.Input_Start = function(this)
    if not this.R0Wait then return end
    this.R0Wait = nil
    ifelm_shellscreen_fnPlaySound(this.acceptSound)
    ifs_start_OnDone()
  end
  tab.Input_Accept = tab.Input_Start
end

local function hint(right, tex, str)
  return NewHelptext { ScreenRelativeX = right and 1.0 or 0.0, ScreenRelativeY = 1.0, y = -15, x = 0,
    buttonicon = tex, string = str, bRightJustify = right }
end
local function resultshints(tab, name)
  local left, right = "_back", "quit"
  if name == "ifs_teamstats" then
    left, right = "quit", "details"
    tab.quit = hint(nil, "btnmisc", "ifs.stats.done")
    tab.buttonNextPage = hint(1, "btna", "ifs.stats.personalstatstitle")
  else
    tab.Helptext_Back = hint(nil, "btnb", "common.back")
    if name == "ifs_careerstats" then
      tab.quit = hint(1, "btnmisc", "ifs.stats.done")
    else

      tab.buttonsNextPage = hint(1, "btna", "ifs.stats.careerstatstitle")
      tab.R0Done = hint(1, "btnmisc", "ifs.stats.done")
      local oldEnter, oldAccept = tab.Enter, tab.Input_Accept
      tab.Enter = function(this, bFwd)
        oldEnter(this, bFwd)

        local m = this.IconModel
        if m and this.fTeam == 2 then
          local x = -0.25 * ScriptCB_GetSafeScreenInfo()
          if m.fStartX then m.fStartX, m.fEndX = x, x * 1.6 end
          IFObj_fnSetPos(m, x, 0)
        end
        right = ScriptCB_GetPlayerIDAtRank(this.fTeam, this.fIdx) >= 0 and "nextPage" or "quit"
        IFObj_fnSetVis(this.R0Done, right == "quit" and ScriptCB_CanClientLeaveStats() and 1 or nil)
      end

      local oldUpdate = tab.Update
      tab.Update = function(this, fDt)
        if oldUpdate then oldUpdate(this, fDt) end
        IFObj_fnSetVis(this.R0Done, right == "quit" and ScriptCB_CanClientLeaveStats() and 1 or nil)
      end
      tab.Input_Accept = function(this, joy)
        if this.CurButton ~= "quit" then return oldAccept(this, joy) end
        if not ScriptCB_CanClientLeaveStats() then return end
        ScriptCB_QuitFromStats()
        ScriptCB_SndPlaySound("shell_menu_exit")
      end
    end
  end
  local oldMouse = tab.HandleMouse
  tab.HandleMouse = function(this, x, y)
    oldMouse(this, x, y)
    local w, h = ScriptCB_GetScreenInfo()
    if y > h * 0.89 and (x < w * 0.3 or x > w * 0.7) then this.CurButton = x < w * 0.5 and left or right end
  end
end

local function careershell(tab)
  tab._Tabs, tab._Tabs1 = nil, nil
  if tab.bgTexture then tab.bgTexture.uvs_t, tab.bgTexture.uvs_b = 0.108, 0.895 end

  local w = ScriptCB_GetSafeScreenInfo()
  tab.title = NewIFText { string = "ifs.stats.careerstatstitle", font = "gamefont_medium", y = 0, textw = 460,
    ScreenRelativeX = 0.5, ScreenRelativeY = 0.017, ColorR = gTitleTextColor[1], ColorG = gTitleTextColor[2], ColorB = gTitleTextColor[3],
    style = "normal", halign = "hcenter", bgleft = "bf2_buttons_topleft", bgmid = "bf2_buttons_title_center", bgright = "bf2_buttons_topright",
    bg_width = w * 0.9665, bgoffsetx = w * -0.0053, bgexpandy = 4 }
  tab.Helptext_Back = hint(nil, "btnb", "common.back")
  local e = setmetatable({ gPlatformStr = "PS2" }, { __index = _G, __newindex = _G })
  setfenv(tab.Enter, e)
  setfenv(tab.Input_Accept, e)
  tab.Update = function(this, fDt)
    gIFShellScreenTemplate_fnUpdate(this, fDt)
    local l, r = CareerStats_statbox_leftcolumn_layout, CareerStats_statbox_rightcolumn_layout
    l.SelectedIdx, l.CursorIdx, r.SelectedIdx, r.CursorIdx = nil, nil, nil, nil
    ListManager_fnMoveCursor(this.statBox.leftColumn, l)
    ListManager_fnMoveCursor(this.statBox.rightColumn, r)
  end
end

local nobg = { ifs_boot = 1, ifs_legal = 1, ifs_attract = 1, ifs_credits = 1, ifs_spacetraining = 1 }

-- The console game puts iface_bgmeta_space behind its online screens. The PC shell.lvl has another picture
-- with that name, so the console one comes from console_files as r0_online_bg (drawn only once it is loaded).
-- Shown only with the "Console" menu background, over the menu movie.
local onlinebg = { ifs_r0mp = 1, ifs_r0join = 1, ifs_r0net = 1, ifs_mp_lobby = 1, ifs_mp_lobby_quick = 1, ifs_vkeyboard = 1,
  ifs_mp_main = 1, ifs_mp_sessionlist = 1, ifs_mp_gameopts = 1, ifs_mp_heroopts = 1 }
local function onlineback(tab)
  local r, b = ScriptCB_GetScreenInfo()
  tab.R0OnlineBg = NewIFImage { ScreenRelativeX = 0, ScreenRelativeY = 0, UseSafezone = 0, ZPos = 254,
    texture = "r0_online_bg", localpos_l = 0, localpos_t = 0, localpos_r = r, localpos_b = b }
  local oldEnter = tab.Enter
  tab.Enter = function(this, bFwd)
    if oldEnter then oldEnter(this, bFwd) end
    IFObj_fnSetVis(this.R0OnlineBg, R0_GetMenuBg() == 2)
  end
end

-- pause menu and Controls: battery of the wireless controller, while the screen is open (R0PadBattery.cpp)
local function padbattery(tab)
  local oldUpdate = tab.Update
  tab.Update = function(this, fDt)
    if oldUpdate then oldUpdate(this, fDt) end
    R0_PadBattery()
  end
end

local oldAdd = AddIFScreen
AddIFScreen = function(tab, name)
  if name == "ifs_start" then pressstart(tab) end
  if not ScriptCB_GetShellActive() and (name == "ifs_teamstats" or name == "ifs_personalstats" or name == "ifs_careerstats") then
    resultshints(tab, name)
  end
  if ScriptCB_GetShellActive() and name == "ifs_careerstats" then careershell(tab) end
  if (not ScriptCB_GetShellActive() and name == "ifs_pausemenu") or name == "r0c_opt_controls" then padbattery(tab) end
  if ScriptCB_GetShellActive() and not tab.bg and not nobg[name]
     and not string.find(name, "ifs_freeform", 1, 1) and not string.find(name, "ifs_campaign", 1, 1) then
    ifelem_shellscreen_fnAddBackground(tab, r0cs.bg)
  end
  if ScriptCB_GetShellActive() and onlinebg[name] and R0_GetMenuBg then onlineback(tab) end
  if ScriptCB_GetShellActive() and tab.Helptext_Back and tab.Helptext_Back.tag == "_back"
     and not string.find(name, "ifs_mp", 1, 1) then
    tab.Helptext_Back = NewHelptext { ScreenRelativeX = 0.0, ScreenRelativeY = 1.0, y = -15, x = 0,
      buttonicon = "btnb", string = "common.back" }
  end

  if ScriptCB_GetShellActive() and (name == "ifs_freeform_load" or name == "ifs_campaign_load") then
    if tab.Helptext_Accept and tab.Helptext_Accept.tag == "accept" then
      tab.Helptext_Accept = NewHelptext { ScreenRelativeX = 1.0, ScreenRelativeY = 1.0, y = -15, x = 0,
        buttonicon = "btna", string = "common.accept", bRightJustify = 1 }
      tab.R0AliasAccept = 1
    end
    if tab.Helptext_Delete and tab.Helptext_Delete.tag == "delete" then
      tab.Helptext_Delete = NewHelptext { ScreenRelativeX = 1.0, ScreenRelativeY = 1.0, y = -40, x = 0,
        buttonicon = "btnmisc", string = "ifs.profile.delete", bRightJustify = 1 }
      tab.R0AliasDelete = 1
    end
  end
  local r = oldAdd(tab, name)

  if tab.R0AliasAccept then tab.R0AliasAccept = nil; tab.Helptext_Accept.label = tab.Helptext_Accept.helpstr end
  if tab.R0AliasDelete then tab.R0AliasDelete = nil; tab.Helptext_Delete.label = tab.Helptext_Delete.helpstr end
  return r
end

local function newenv(plat)
  local e = { gPlatformStr = plat }
  setmetatable(e, { __index = _G, __newindex = function(t, k, v)
    if r0cs.private then rawset(t, k, v) else _G[k] = v end
  end })

  rawset(e, "NewIFShellScreen", function(T)
    local shell = ScriptCB_GetShellActive()

    if shell and not T.bg_texture and not r0cs.nobg then T.bg_texture = r0cs.bg end
    local instant = shell and T.bg_texture and string.find(T.bg_texture, "iface_instant_action", 1, 1)
    if instant then T.bg_texture = r0cs.bg end
    if shell and not r0cs.nobg then T.bDimBackdrop = nil end
    local noh, nob, noa, sel = T.bNohelptext, T.bNohelptext_back, T.bNohelptext_accept, T.bAcceptIsSelect
    T.bNohelptext_backPC = 1
    local own = T.HandleMouse
    local s = NewIFShellScreen(T)
    s.R0Console = 1
    if instant and R0_GetMenuBg then

      local r, b = ScriptCB_GetScreenInfo()
      s.R0InstantBg = NewIFImage { ScreenRelativeX = 0, ScreenRelativeY = 0, UseSafezone = 0, ZPos = 254,
        texture = "iface_instant_action", localpos_l = 0, localpos_t = 0, localpos_r = r, localpos_b = b, inert = 1 }
    end

    s.HandleMouse = function(this, x, y)
      local prev = this.CurButton
      r0cs.touch = 1
      if own then own(this, x, y) else gIFShellScreenTemplate_fnHandleMouse(this, x, y) end
      r0cs.touch = nil
      if not this.CurButton and prev and not gMouseListBox then SetCurButton(prev) end
      local lb = gMouseListBox
      if lb and lb.Layout.CursorIdx and lb.Contents and lb.Layout.CursorIdx <= table.getn(lb.Contents)
         and (lb == this.listbox or lb == ListManager_fnGetFocus()) then
        if this.R0TouchRow then this:R0TouchRow(lb.Layout.CursorIdx)
        else
          lb.Layout.SelectedIdx = lb.Layout.CursorIdx
          ListManager_fnFillContents(lb, lb.Contents, lb.Layout)
        end
      end
    end
    if not noh and not nob and not s.Helptext_Back then
      s.Helptext_Back = NewHelptext { ScreenRelativeX = 0.0, ScreenRelativeY = 1.0, y = -15, x = 0,
        buttonicon = "btnb", string = "common.back" }
    end
    if not noh and not noa and not s.Helptext_Accept then
      s.Helptext_Accept = NewHelptext { ScreenRelativeX = 1.0, ScreenRelativeY = 1.0, y = -15, x = 0,
        buttonicon = "btna", string = sel and "common.select" or "common.accept", bRightJustify = 1 }
    end
    return s
  end)

  rawset(e, "AddIFScreen", function(tab, name)
    if r0cs.private then name = "r0c_" .. name end
    _G[name] = tab
    AddIFScreen(tab, name)
  end)

  rawset(e, "CreatePopupInC", function(tab, name)
    if r0cs.private then name = "r0c_" .. name end
    _G[name] = tab
    CreatePopupInC(tab, name)
  end)
  return e
end

r0cs.ps2 = newenv("PS2")

rawset(r0cs.ps2, "ScriptCB_usprintf", function(key, ...)
  local a = arg[1]
  local u = ScriptCB_usprintf(key, unpack(arg))
  if u and a then
    local plain, got, val = ScriptCB_ununicode(ScriptCB_getlocalizestr(key)), ScriptCB_ununicode(u), ScriptCB_ununicode(a)
    if got == plain and val and val ~= "" then return ScriptCB_tounicode(got .. " " .. val) end
  end
  return u
end)
r0cs.pc = newenv("PC")

function r0cs.after(name)
  if r0cs.lists and ListManager_fnMoveCursor then r0cs.lists(); r0cs.lists = nil end
  if name == "ifs_login" then
    ifs_login.R0TouchRow = function(this, idx) ifs_login_SetHilight(this, idx) end

    local old = ifs_login_SetHilight
    ifs_login_SetHilight = function(this, idx)
      old(this, idx)
      if idx then
        this.CurButton = nil
        if this.buttons.new then IFButton_fnSelect(this.buttons.new, nil) end
      end
    end
  end
  if name == "ifs_opt_general" then ifs_opt_general.Input_Accept = ifs_opt_general.Input_GeneralRight end
  if name == "ifs_sp" or name == "ifs_opt_top" or name == "ifs_instant_options_overview" then

    local s, l
    if name == "ifs_sp" then s, l = ifs_sp, ifs_sp_vbutton_layout
    elseif name == "ifs_opt_top" then s, l = ifs_opt_top, ifs_opt_top_vbutton_layout
    else s, l = rawget(r0cs.ps2, name), rawget(r0cs.ps2, "ifs_ioo_OptionButton_layout") end
    local old = s.Enter
    s.Enter = function(this, bFwd)
      old(this, bFwd)
      if r0con_titlecase then r0con_titlecase(this.buttons, l) end
    end
  end
  if name == "ifs_instant_options" then r0cs.fix_matchsettings() end
end

function r0cs.fix_matchsettings()
  local E = r0cs.ps2
  local s = rawget(E, "ifs_instant_options")
  s.Enter = function(this, bFwd)
    local l = E.ifs_instant_options_layout
    l.SelectedIdx, l.CursorIdx, l.FirstShownIdx = 1, 1, 1
    this.R0HelpTag, this.CurTags = nil, nil
    gIFShellScreenTemplate_fnEnter(this, bFwd)
    this:set_defaults()
    local k, v
    for k, v in pairs(E.ifs_io_listtags) do IFObj_fnSetVis(this.screens[k], nil) end
    IFObj_fnSetVis(this.listbox, 1)
    E.ifs_instant_options_fnSetListboxContents(this)
    IFObj_fnSetVis(this.Helptext_Password, nil)
    IFObj_fnSetVis(this.Helptext_Accept, nil)
  end
  s.Exit = function(this, bFwd) this:push_prefs() end
  s.Update = function(this, fDt)
    gIFShellScreenTemplate_fnUpdate(this, fDt)
    local tag = this.CurTags and this.CurTags[E.ifs_instant_options_layout.SelectedIdx]
    if tag ~= this.R0HelpTag then
      this.R0HelpTag = tag
      E.ifs_instant_options_fnSetHelptext(this, tag)
    end
  end
  s.Input_Accept = s.Input_GeneralRight
end
end

if R0_TestAskTrain and R0_TestAskTrain() and ScriptCB_GetSPProgress and not r0cs_asktrain then
  r0cs_asktrain = ScriptCB_GetSPProgress
  ScriptCB_GetSPProgress = function(i, ...) if i == 1 then return 0 end return r0cs_asktrain(i, unpack(arg)) end
end
