
local function U(s) return ScriptCB_tounicode(s) end

local function lan()
  ScriptCB_SetConnectType("lan")
  gOnlineServiceStr = "LAN"
end

local function inet()
  ScriptCB_StartLogin()
  ScriptCB_SetConnectType("wan")
  gOnlineServiceStr = "GameSpy"
end

local hub_layout = {
  ySpacing = 5, width = 360, font = gMenuButtonFont, title = "ifs.main.mp",
  buttonlist = { { tag = "join", string = "common.join" }, { tag = "create", string = "ifs.profile.create" } },
}

local bOnline

local function golink(this, s)
  if this.fLinked then
    this.fLinked = this.fLinked + 1
    if this.fLinked > 5 then this.fLinked = nil; R0_Link(nil) end
    return
  end
  if s ~= 3 and s ~= 4 then R0_Link(nil); return end
  local phase, code = R0_Link(1)
  if phase == 4 then this.fLinked = 0; inet(); return end
  return phase, code
end
local function netnote(this)
  if not this.bNet then return "No WiFi connection" end
  if not bOnline then return "Local network games" end
  local s, _, _, e = R0_GogState()
  local phase, code = golink(this, s)
  if code then return "Code " .. code .. "\nIf the PC shows the same code, press Enter there." end
  if s == 3 or s == 4 then
    local how = phase == 5 and "Copy gog_login.txt from swbf2-link to ux0:data/swbf2." or "Start swbf2-link on a PC in the same network."
    return (s == 3 and "This Vita is not linked for Internet games yet. " or "GOG refused the login. ") .. how
  end
  return s == 2 and "Internet games" or s == 5 and "Could not reach GOG. Check the Wi-Fi." or s == 6 and "Internet play could not start. Error " .. (-e) .. "." or s == 7 and "GOG's certificate was refused. Check this Vita's date and time." or "Connecting to GOG..."
end

local function showlaunch(this, on)
  IFObj_fnSetVis(this.buttons, not on)
  IFObj_fnSetVis(this.launching, on)
  IFObj_fnSetVis(this.Helptext_Accept, not on)
end

local function maps_done()
  if not ifs_missionselect.SelectedMap then return end
  ifs_r0net.bAutoLaunch = 1
  ScriptCB_BeginLobby()
  ScriptCB_PopScreen("ifs_r0net")
end

local function stop_lobby(this)
  this.bAutoLaunch = nil
  ScriptCB_CancelLobby()
  ScriptCB_SetAmHost(nil)
  ScriptCB_SetInNetGame(nil)
  showlaunch(this, nil)
  SetCurButton(this.CurButton)
end

ifs_r0net = r0cs.ps2.NewIFShellScreen {
  nologo = 1, bAcceptIsSelect = 1,
  buttons = NewIFContainer { ScreenRelativeX = 0.5, ScreenRelativeY = gDefaultButtonScreenRelativeY },
  launching = NewIFText { string = "common.launching", font = "gamefont_large", textw = 460, flashy = 0,
    ScreenRelativeX = 0.5, ScreenRelativeY = 0.4, nocreatebackground = 1 },
  note = NewIFText { string = "", font = "gamefont_small", textw = 600, texth = 60, flashy = 0,
    ScreenRelativeX = 0.5, ScreenRelativeY = 0.75, nocreatebackground = 1 },

  Enter = function(this, bFwd)
    gIFShellScreenTemplate_fnEnter(this, bFwd)
    if bFwd then this.bAutoLaunch = nil end
    if not bFwd then
      local lev = ScriptCB_GetError()
      if lev and lev >= 6 then ScriptCB_ClearError(); this.bAutoLaunch = nil end
    end
    ifs_missionselect.fnCancel = nil
    if not this.bAutoLaunch then
      ScriptCB_CancelSessionList()
      ScriptCB_SetAmHost(nil)
      ScriptCB_SetDedicated(nil)
      ScriptCB_SetInNetGame(nil)
      if bOnline then inet() else lan() end
    end
    this.fNet = 0
    this.CurButton = ShowHideVerticalButtons(this.buttons, hub_layout) or "join"
    if r0con_titlecase then r0con_titlecase(this.buttons, hub_layout) end
    IFText_fnSetUString(this.buttons._titlebar_, U(bOnline and "Internet" or "LAN"))
    SetCurButton(this.CurButton)
    showlaunch(this, this.bAutoLaunch)
  end,
  Exit = function(this, bFwd)
    this.fLinked = nil
    R0_Link(nil)
    if not bFwd then
      R0_SetOnline(0)
      ScriptCB_SetInNetGame(nil)
      ifs_missionselect.bForMP = nil
      ScriptCB_SetGameRules("instantaction")
    end
  end,
  Update = function(this, fDt)
    gIFShellScreenTemplate_fnUpdate(this, fDt)
    if this.bAutoLaunch then
      ScriptCB_UpdateLobby(nil)
      ScriptCB_LaunchLobby()
      return
    end
    this.fNet = this.fNet - fDt
    if this.fNet < 0 then
      this.fNet = 1
      this.bNet = R0_HasNetwork()
      IFText_fnSetUString(this.note, U(r0cs.T(netnote(this))))
    end
  end,
  Input_Accept = function(this)
    if this.bAutoLaunch then return end
    if not R0_HasNetwork() then ifelm_shellscreen_fnPlaySound(this.errorSound); return end
    if bOnline and (R0_GogState() ~= 2 or this.CurButton ~= "join") then
      ifelm_shellscreen_fnPlaySound(this.errorSound)
      if this.CurButton ~= "join" then this.fNet = 5; IFText_fnSetUString(this.note, U(r0cs.T("Hosting internet games is not possible yet"))) end
      return
    end
    ifelm_shellscreen_fnPlaySound(this.acceptSound)
    if bOnline then inet() else lan() end
    if this.CurButton == "join" then
      ScriptCB_SetAmHost(nil)
      ifs_movietrans_PushScreen(ifs_r0join)
    elseif this.CurButton == "create" then
      ScriptCB_SetAmHost(1)
      ScriptCB_SetGameName(ScriptCB_ununicode(ScriptCB_GetCurrentProfileNetName()))
      ifs_missionselect.fnDone = maps_done
      ifs_missionselect.fnCancel = nil
      ifs_missionselect.bForMP = 1
      ScriptCB_SetGameRules("mp")
      ifs_movietrans_PushScreen(ifs_missionselect)
    end
  end,
  Input_Back = function(this)
    if this.bAutoLaunch then stop_lobby(this) else ScriptCB_PopScreen() end
  end,
  fnPostError = function(this, yes, lev)
    ScriptCB_ClearError()
    if this.bAutoLaunch then stop_lobby(this) end
  end,
}
ifs_r0net.CurButton = AddVerticalButtons(ifs_r0net.buttons, hub_layout)
AddIFScreen(ifs_r0net, "ifs_r0net")

local mp_layout = {
  ySpacing = 5, width = 360, font = gMenuButtonFont, title = "ifs.main.mp",
  buttonlist = { { tag = "lan", string = "common.join" }, { tag = "inet", string = "common.join" } },
}
ifs_r0mp = r0cs.ps2.NewIFShellScreen {
  nologo = 1, bAcceptIsSelect = 1,
  buttons = NewIFContainer { ScreenRelativeX = 0.5, ScreenRelativeY = gDefaultButtonScreenRelativeY },
  note = NewIFText { string = "", font = "gamefont_small", textw = 600, texth = 60, flashy = 0,
    ScreenRelativeX = 0.5, ScreenRelativeY = 0.75, nocreatebackground = 1 },
  Enter = function(this, bFwd)
    gIFShellScreenTemplate_fnEnter(this, bFwd)
    if not bFwd then
      local lev = ScriptCB_GetError()
      if lev and lev >= 6 then ScriptCB_ClearError() end
    end
    bOnline = nil
    R0_SetOnline(0)

    ScriptCB_CancelSessionList()
    ScriptCB_SetAmHost(nil)
    ScriptCB_SetDedicated(nil)
    ScriptCB_SetInNetGame(nil)
    lan()
    this.fNet = 0
    this.CurButton = ShowHideVerticalButtons(this.buttons, mp_layout) or "lan"
    if r0con_titlecase then r0con_titlecase(this.buttons, mp_layout) end
    IFText_fnSetUString(this.buttons.lan.label, U("LAN"))
    IFText_fnSetUString(this.buttons.inet.label, U("Internet"))
    SetCurButton(this.CurButton)
  end,
  Exit = function(this, bFwd)
    if not bFwd then
      R0_SetOnline(0)
      ScriptCB_SetInNetGame(nil)
      ifs_missionselect.bForMP = nil
      ScriptCB_SetGameRules("instantaction")
    end
  end,
  Update = function(this, fDt)
    gIFShellScreenTemplate_fnUpdate(this, fDt)
    this.fNet = this.fNet - fDt
    if this.fNet < 0 then
      this.fNet = 1
      IFText_fnSetUString(this.note, U(R0_HasNetwork() and "" or r0cs.T("No WiFi connection")))
    end
  end,
  Input_Accept = function(this)
    if not R0_HasNetwork() then ifelm_shellscreen_fnPlaySound(this.errorSound); return end
    ifelm_shellscreen_fnPlaySound(this.acceptSound)
    bOnline = this.CurButton == "inet"
    ifs_movietrans_PushScreen(ifs_r0net)
  end,
  Input_Back = function(this) ScriptCB_PopScreen() end,
  fnPostError = function(this) ScriptCB_ClearError() end,
}
ifs_r0mp.CurButton = AddVerticalButtons(ifs_r0mp.buttons, mp_layout)
AddIFScreen(ifs_r0mp, "ifs_r0mp")

local font = "gamefont_medium"
local w, h = ScriptCB_GetSafeScreenInfo()
local L = { ySpacing = 0, width = w * 0.85, x = 0, slider = 1, SelectedIdx = 1, FirstShownIdx = 1, CursorIdx = 1 }
L.yHeight = math.floor(ScriptCB_GetFontHeight(font) * 1.55)
L.showcount = math.max(4, math.floor((h - 190) / L.yHeight))
L.CreateFn = function(l)
  local t = NewIFContainer { x = l.x - 0.5 * l.width, y = l.y }
  local function col(x, wd, al)
    return NewIFText { x = l.width * x + 10, y = l.height * -0.5 + 2, halign = al, valign = "vcenter", font = font, flashy = 0,
      textw = l.width * wd - 20, texth = l.height, nocreatebackground = 1 }
  end
  t.a, t.b, t.c, t.d = col(0, 0.34, "left"), col(0.34, 0.33, "left"), col(0.67, 0.2, "left"), col(0.87, 0.13, "right")
  return t
end

local function mapinfo(name)
  local ok, map = pcall(missionlist_GetLocalizedMapName, name)
  local ok2, mode = pcall(missionlist_GetMapMode, name)
  return ok and map or nil, ok2 and mode or nil
end
L.PopulateFn = function(d, r, sel, cr, cg, cb, al)
  if r then
    local map, mode = mapinfo(r.mapname)
    IFText_fnSetString(d.a, r.namestr)
    IFText_fnSetUString(d.b, map or U(r.mapname))
    IFText_fnSetString(d.c, mode and mode.showstr or "")
    IFText_fnSetString(d.d, r.numplayers)
    local k, v
    for k, v in pairs({ d.a, d.b, d.c, d.d }) do IFObj_fnSetColor(v, cr, cg, cb); IFObj_fnSetAlpha(v, al) end
  end
  IFObj_fnSetVis(d, r)
end

local function rows() return mpsessionlist_listbox_contents or {} end
local function paint(this)
  local n = table.getn(rows())
  if L.SelectedIdx > n then L.SelectedIdx = n end
  if L.SelectedIdx < 1 then L.SelectedIdx = 1 end
  L.CursorIdx = L.SelectedIdx
  if mpsessionlist_listbox_layout then
    mpsessionlist_listbox_layout.SelectedIdx = n > 0 and L.SelectedIdx or nil
  end
  ListManager_fnFillContents(this.listbox, rows(), L)
  ListManager_fnSetFocus(this.listbox)
  IFObj_fnSetVis(this.empty, n == 0)
end
local function emptytext(this)
  local ip = R0_GetJoinIP()
  if bOnline then
    local _, _, n = R0_GogState()
    if n == this.nLists then return r0cs.T("Searching for internet games") .. "..." end
    return n < 0 and r0cs.T("Could not get the game list. Refresh to try again.") or r0cs.T("No internet games are open. Refresh to look again.")
  end
  local s = r0cs.T("Searching for games on your network") .. (ip ~= "" and (r0cs.T(" and at ") .. ip) or "") .. "..."
  if this.fWait > 6 then s = s .. "\n\n" .. r0cs.T("PC hosts: set the game to LAN, not Internet") end
  return s
end
local function search(this)
  this.fWait = 0
  local _; _, _, this.nLists = R0_GogState(); this.nSaid = this.nLists
  IFText_fnSetUString(this.empty, U(emptytext(this)))
  ScriptCB_CancelSessionList()
  ScriptCB_SetInNetGame(nil)
  if bOnline then inet() else lan() end
  ScriptCB_BeginSessionList()
  L.SelectedIdx, L.FirstShownIdx = 1, 1
  paint(this)
end
local function joinfail()
  Popup_Busy:fnActivate(nil)
  ScriptCB_CancelJoin()
  IFObj_fnSetVis(ifs_r0join.listbox, 1)
  search(ifs_r0join)
end
local function startjoin(this, pass)
  IFObj_fnSetVis(this.listbox, nil)
  IFObj_fnSetVis(this.empty, nil)
  Popup_Busy.fnCheckDone = function() ScriptCB_UpdateJoin(); return ScriptCB_IsJoinDone() end
  Popup_Busy.fnOnSuccess = function()
    Popup_Busy:fnActivate(nil)
    ScriptCB_LaunchJoin()
    ifs_movietrans_PushScreen(ifs_mp_lobby_quick)
  end
  Popup_Busy.fnOnFail = joinfail
  Popup_Busy.fnOnCancel = joinfail
  Popup_Busy.bNoCancel = nil
  Popup_Busy.fTimeout = 60
  IFText_fnSetString(Popup_Busy.title, "common.mp.joining")
  Popup_Busy:fnActivate(1)
  ScriptCB_BeginJoin(pass)
end

ifs_r0join = r0cs.ps2.NewIFShellScreen {
  nologo = 1,
  empty = NewIFText { string = "", font = font, textw = w * 0.8, texth = 80, flashy = 0, ZPos = 100,
    ScreenRelativeX = 0.5, ScreenRelativeY = 0.42, nocreatebackground = 1 },
  Helptext_Refresh = NewHelptext { ScreenRelativeX = 1.0, ScreenRelativeY = 1.0, y = -40,
    buttonicon = "btnmisc", string = "ifs.mp.sessionlist.refresh", bRightJustify = 1 },

  Helptext_IP = NewHelptext { ScreenRelativeX = 1.0, ScreenRelativeY = 1.0, y = -70,
    buttonicon = "btnmisc2", string = "ifs.mp.sessionlist.refresh", bRightJustify = 1 },
  Enter = function(this, bFwd)
    gIFShellScreenTemplate_fnEnter(this, bFwd)
    gHelptext_fnMoveIcon(this.Helptext_Refresh)
    IFObj_fnSetVis(this.listbox, 1)
    local ip = R0_GetJoinIP()
    R0_SetJoinIP(ip)
    IFText_fnSetUString(this.Helptext_IP.helpstr, U(r0cs.T("Join by IP") .. (ip ~= "" and (": " .. ip) or "")))
    gHelptext_fnMoveIcon(this.Helptext_IP)
    IFObj_fnSetVis(this.Helptext_IP, not bOnline)
    if not bFwd then
      local lev = ScriptCB_GetError()
      if lev and lev >= 6 then ScriptCB_ClearError() end
    end
    if this.bPassDone then
      this.bPassDone = nil
      startjoin(this, this.LastPass)
    else
      search(this)
    end
  end,
  Exit = function(this, bFwd)
    if not bFwd then ScriptCB_CancelSessionList() end
  end,
  Update = function(this, fDt)
    gIFShellScreenTemplate_fnUpdate(this, fDt)
    ScriptCB_UpdateSessionList()
    local was = this.fWait or 0
    this.fWait = was + fDt
    if bOnline then
      local _, _, n = R0_GogState()
      if n ~= this.nSaid then this.nSaid = n; IFText_fnSetUString(this.empty, U(emptytext(this))) end
    end
    if was <= 6 and this.fWait > 6 then IFText_fnSetUString(this.empty, U(emptytext(this))) end
  end,
  Input_GeneralUp = function(this) if table.getn(rows()) > 0 then ListManager_fnNavUp(this.listbox, rows(), L); paint(this) end end,
  Input_GeneralDown = function(this) if table.getn(rows()) > 0 then ListManager_fnNavDown(this.listbox, rows(), L); paint(this) end end,
  Input_LTrigger = function(this) if table.getn(rows()) > 0 then ListManager_fnPageUp(this.listbox, rows(), L); paint(this) end end,
  Input_RTrigger = function(this) if table.getn(rows()) > 0 then ListManager_fnPageDown(this.listbox, rows(), L); paint(this) end end,
  Input_GeneralLeft = function(this) end,
  Input_GeneralRight = function(this) end,
  Input_Misc = function(this) ifelm_shellscreen_fnPlaySound(this.acceptSound); search(this) end,
  Input_Misc2 = function(this)
    if bOnline then return end
    ifelm_shellscreen_fnPlaySound(this.acceptSound)
    ifs_vkeyboard.CurString = U(R0_GetJoinIP())
    ifs_vkeyboard.bCursorOnLetters = 1
    vkeyboard_specs.bPasswordMode = nil
    vkeyboard_specs.MaxWidth, vkeyboard_specs.MaxLen = w * 0.5, 15
    IFText_fnSetUString(ifs_vkeyboard.title, U(r0cs.T("Host address (empty = local network only)")))
    vkeyboard_specs.fnIsOk = function()
      local s = ScriptCB_ununicode(ifs_vkeyboard.CurString)
      if s == "" or string.find(s, "^%d+%.%d+%.%d+%.%d+$") then return 1, "" end
      return nil, "common.error"
    end
    vkeyboard_specs.fnDone = function()
      R0_SetJoinIP(ScriptCB_ununicode(ifs_vkeyboard.CurString))
      ScriptCB_PopScreen()
    end
    ifs_movietrans_PushScreen(ifs_vkeyboard)
  end,
  R0TouchRow = function(this, idx) L.SelectedIdx = idx; paint(this) end,
  Input_Accept = function(this)
    local r = rows()[L.SelectedIdx]
    if not r or not ScriptCB_IsSessionReady() then ifelm_shellscreen_fnPlaySound(this.errorSound); return end
    ifelm_shellscreen_fnPlaySound(this.acceptSound)
    if bOnline and not mapinfo(r.mapname) then
      Popup_Ok.fnDone = function() end
      Popup_Ok:fnActivate(1)
      IFText_fnSetUString(Popup_Ok.title, U(r0cs.T("This Vita lacks this map")))
    elseif bOnline and R0_GogOwnGame(r.namestr) then
      Popup_Ok.fnDone = function() end
      Popup_Ok:fnActivate(1)
      IFText_fnSetUString(Popup_Ok.title, U(r0cs.T("Host uses this account too")))
    elseif r.bWrongVer then
      Popup_Ok.fnDone = function() end
      Popup_Ok:fnActivate(1)
      gPopup_fnSetTitleStr(Popup_Ok, "ifs.onlinelobby.wrongver")
    elseif r.bLocked then
      ifs_vkeyboard.CurString = U("")
      ifs_vkeyboard.bCursorOnLetters = 1
      vkeyboard_specs.bPasswordMode = 1
      vkeyboard_specs.MaxWidth, vkeyboard_specs.MaxLen = w * 0.5, 16
      IFText_fnSetString(ifs_vkeyboard.title, "ifs.vkeyboard.title_password")
      vkeyboard_specs.fnIsOk = function() return 1, "" end
      vkeyboard_specs.fnDone = function()
        ifs_r0join.LastPass = ScriptCB_ununicode(ifs_vkeyboard.CurString)
        ifs_r0join.bPassDone = 1
        ScriptCB_PopScreen()
      end
      ifs_movietrans_PushScreen(ifs_vkeyboard)
    else
      startjoin(this)
    end
  end,
  Input_Back = function(this) ScriptCB_PopScreen() end,
  fnPostError = function(this) ScriptCB_ClearError() end,
}
ifs_r0join.listbox = NewButtonWindow { ZPos = 200, x = 0, y = -10, ScreenRelativeX = 0.5, ScreenRelativeY = 0.5,
  width = L.width + 40, height = L.showcount * L.yHeight + 30, titleText = "common.join" }
ListManager_fnInitList(ifs_r0join.listbox, L)
AddIFScreen(ifs_r0join, "ifs_r0join")

do
  local s, oldR, oldC = ifs_mp_sessionlist, ifs_mp_sessionlist.RepaintListbox, ifs_mp_sessionlist.ClearListbox
  s.RepaintListbox = function(this)
    if gCurScreenTable == ifs_r0join then paint(ifs_r0join) else return oldR(this) end
  end
  s.ClearListbox = function(this)
    if gCurScreenTable == ifs_r0join then mpsessionlist_listbox_contents = {} else return oldC(this) end
  end
  ifs_mp_lobby_quick_fnOnCancel = function()
    Popup_Busy:fnActivate(nil)
    ScriptCB_SetInNetGame(nil)
    ScriptCB_PopScreen()
  end
end
