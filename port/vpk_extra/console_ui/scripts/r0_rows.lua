
local function ustr(s) return ScriptCB_tounicode(s) end
local function loc(k) return ScriptCB_getlocalizestr(k) end

local function newrows(name, title, buildrows, setup, most)
  local font = "gamefont_medium"
  local layout = { showcount = 8, yHeight = 30, ySpacing = 0, width = 600, x = 0, slider = 1, SelectedIdx = 1, FirstShownIdx = 1, CursorIdx = 1 }
  local w, h = ScriptCB_GetSafeScreenInfo()
  layout.width = w * 0.8
  layout.yHeight = math.floor(ScriptCB_GetFontHeight(font) * 1.55)
  layout.showcount = math.max(5, math.floor((h - 130) / layout.yHeight))
  if most and layout.showcount > most then layout.showcount = most end
  layout.CreateFn = function(l)
    local t = NewIFContainer { x = l.x - 0.5 * l.width, y = l.y }
    t.a = NewIFText { x = 10, y = l.height * -0.5 + 2, halign = "left", valign = "vcenter", font = font, flashy = 0,
      textw = l.width * 0.55, texth = l.height, nocreatebackground = 1 }
    t.b = NewIFText { x = l.width * 0.55, y = l.height * -0.5 + 2, halign = "right", valign = "vcenter", font = font, flashy = 0,
      textw = l.width * 0.45 - 15, texth = l.height, nocreatebackground = 1 }
    return t
  end
  layout.PopulateFn = function(d, r, sel, cr, cg, cb, al)
    if r then
      IFText_fnSetUString(d.a, r.label)
      IFText_fnSetUString(d.b, r.value and r.value() or ustr(""))
      IFObj_fnSetColor(d.a, cr, cg, cb); IFObj_fnSetAlpha(d.a, al)
      IFObj_fnSetColor(d.b, cr, cg, cb); IFObj_fnSetAlpha(d.b, al)
    end
    IFObj_fnSetVis(d.a, r); IFObj_fnSetVis(d.b, r)
  end
  local s
  local function refill(rebuild)
    if rebuild then s.R0Rows = buildrows() end
    if layout.SelectedIdx > table.getn(s.R0Rows) then layout.SelectedIdx = table.getn(s.R0Rows) end
    layout.CursorIdx = layout.SelectedIdx
    ListManager_fnFillContents(s.listbox, s.R0Rows, layout)
    ListManager_fnSetFocus(s.listbox)
  end
  local function change(this, dir)
    local r = this.R0Rows[layout.SelectedIdx]
    if not r then return end
    ifelm_shellscreen_fnPlaySound(this.acceptSound)
    if r.change then r.change(dir) elseif dir > 0 and r.act then r.act() end
    refill(r.rebuild)
  end
  s = r0cs.ps2.NewIFShellScreen {
    nologo = 1, bDimBackdrop = 1, bNohelptext_accept = 1,
    Enter = function(this, bFwd)
      gIFShellScreenTemplate_fnEnter(this, bFwd)
      if bFwd then layout.SelectedIdx = 1; layout.FirstShownIdx = 1 end
      refill(1)
    end,
    Update = function(this, fDt)
      gIFShellScreenTemplate_fnUpdate(this, fDt)
      if this.R0Popup and not gCurPopup then this.R0Popup = nil; refill(1) end
    end,
    Input_GeneralUp = function(this) ListManager_fnNavUp(this.listbox, this.R0Rows, layout) end,
    Input_GeneralDown = function(this) ListManager_fnNavDown(this.listbox, this.R0Rows, layout) end,
    Input_LTrigger = function(this) ListManager_fnPageUp(this.listbox, this.R0Rows, layout) end,
    Input_RTrigger = function(this) ListManager_fnPageDown(this.listbox, this.R0Rows, layout) end,
    Input_GeneralLeft = function(this) change(this, -1) end,
    Input_GeneralRight = function(this) change(this, 1) end,
    Input_Accept = function(this)
      local r = this.R0Rows[layout.SelectedIdx]
      if r and r.act then ifelm_shellscreen_fnPlaySound(this.acceptSound); r.act(); if not this.R0Popup then refill(r.rebuild) end
      else change(this, 1) end
    end,
    Input_Back = function(this) ScriptCB_PopScreen() end,
  }
  s.listbox = NewButtonWindow { ZPos = 200, x = 0, ScreenRelativeX = 0.5, ScreenRelativeY = 0.5,
    width = layout.width + 40, height = layout.showcount * layout.yHeight + 30, titleText = title }
  ListManager_fnInitList(s.listbox, layout)
  _G[name] = s
  if setup then setup(s, layout) end
  AddIFScreen(s, name)
  return s
end

local function G() return ScriptCB_GetGeneralOptions() end
local function onoff(b, y, n) return loc(b and (y or "common.on") or (n or "common.off")) end
newrows("r0c_opt_general", "ifs.GameOpt.title", function()
  local rows = {}
  local shell, net = ScriptCB_GetShellActive(), ScriptCB_IsNetworkOn()
  local function tog(key, field, y, n)
    table.insert(rows, { label = loc(key), value = function() return onoff(G()[field], y, n) end,
      change = function() local o = G(); o[field] = not o[field]; ScriptCB_SetGeneralOptions(o) end })
  end
  tog("ifs.gameopt.camera", "bFirstPerson", "ifs.GameOpt.cam_cockpit", "ifs.GameOpt.cam_forward")
  if not net then
    if shell then
      table.insert(rows, { label = loc("ifs.gameopt.friendlyfire"), value = function() return onoff(G().iFriendlyFire >= 1) end,
        change = function() local o = G(); o.iFriendlyFire = o.iFriendlyFire >= 1 and 0 or 100; ScriptCB_SetGeneralOptions(o) end })
    end
    tog("ifs.gameopt.autoaim", "bAutoAim")
    tog("ifs.gameopt.aimassist", "bAimAssist")
    tog("ifs.gameopt.stickyreticule", "bStickyReticule")
    tog("ifs.gameopt.soldierhint", "bSoldierHints")
    table.insert(rows, { label = loc("ifs.gameopt.difficulty"),
      value = function() local d = G().iDifficulty; return loc(d == 1 and "ifs.difficulty.easy" or d == 2 and "ifs.difficulty.medium" or "ifs.difficulty.hard") end,

      change = function() ScriptCB_SetDifficulty(G().iDifficulty < 3 and 3 or 2, true) end })
  end
  table.insert(rows, { label = loc("ifs.gameopt.ttstate"),
    value = function() local o = G(); return loc(o.bToolTips and "ifs.GameOpt.tt_on" or o.bToolTipAuto and "ifs.GameOpt.tt_auto" or "ifs.GameOpt.tt_off") end,
    change = function(dir) if dir > 0 then ScriptCB_NextToolTipState() else ScriptCB_PrevToolTipState() end end })
  if not net then tog("ifs.gameopt.moviesubtitles", "bMovieSubtitles") end
  if shell and R0_GetMenuBg then
    local names = { [0] = "Still image", "PC movies", "Console" }
    table.insert(rows, { label = ustr(r0cs.T("Menu background")),
      value = function() return ustr(r0cs.T(names[R0_GetMenuBg()])) end,
      change = function(dir)
        local mode, console = R0_GetMenuBg()
        local n = console and 3 or 2
        R0_SetMenuBg(math.mod(mode + dir + n, n))
      end })
  end
  return rows
end)

local volnames = { { "ifs.soundopt.mastervol", 6 }, { "ifs.soundopt.musicvol", 1 }, { "ifs.soundopt.sfxvol", 2 },
  { "ifs.soundopt.speechvol", 3 }, { "ifs.soundopt.battlespeechvol", 4 } }
local function vols() return { ScriptCB_GetVolumes() } end
newrows("r0c_opt_sound", "ifs.SoundOpt.title", function()
  local rows = {}
  local i
  for i = 1, table.getn(volnames) do
    local idx, key = volnames[i][2], volnames[i][1]
    rows[i] = { label = loc(key),
      value = function() local v = vols(); return ustr(string.format("%d%%", v[idx] / v[5] * 100 + 0.5)) end,
      change = function(dir)
        local v = vols()
        v[idx] = math.max(0, math.min(v[5], v[idx] + dir * v[5] / 10))
        ScriptCB_SetVolumes(v[1], v[2], v[3], v[4], v[6])
        if idx == 2 or idx == 6 then ScriptCB_ShellPlayDelayedStream("shell_auditionSFX", 0, 0.0, idx == 2 and "soundfx" or "Root", 0)
        elseif idx == 3 then ScriptCB_ShellPlayDelayedStream("shell_auditionVO", 0, 0.0, "voiceover", 0)
        elseif idx == 4 then ScriptCB_ShellPlayDelayedStream("shell_auditionVO", 0, 0.0, "battlechatter", 0) end
      end }
  end
  -- the values of a new profile (tSoundOpt in PlayerProfile.cpp): music, effects, voices, battle voices, master
  table.insert(rows, { label = loc("common.reset"), act = function() ScriptCB_SetVolumes(7, 7, 9, 10, 8) end })
  return rows
end)

local modes = { [0] = "ifs.Controls.SoldierTab", "ifs.Controls.VehicleTab", "ifs.Controls.FlyerTab", "ifs.Controls.JediTab", "ifs.Controls.TurretTab" }
local function num(get, set, n)
  return function() local v = get(); return ustr(string.format("%d", v)) end,
    function(dir)
      local v, step, max = get()
      set(math.max(0, math.min(max, v + dir * math.max(step or 1, max / (n or 20)))))
    end
end
local T = r0cs.T
local function keyname(u) return ustr(r0cs.keyname(ScriptCB_ununicode(u))) end
local function gyromode(m)
  if m == 1 then return ustr(T("While Zoomed")) end
  if r0cs.lang() == 0 then return ustr(m == 0 and "Off" or "Always") end
  return loc(m == 0 and "common.off" or "common.always")
end
local controls
controls = newrows("r0c_opt_controls", "ifs.GameOpt.pc_optionstitle", function()
  local rows = {}
  local mode = ScriptCB_GetControlMode()
  local function add(r) table.insert(rows, r) end
  add { label = ustr(T("Controls For")), value = function() return loc(modes[ScriptCB_GetControlMode()]) end, rebuild = 1,
    change = function(dir) ScriptCB_SetControlMode(math.mod(ScriptCB_GetControlMode() + dir + 5, 5)) end }
  local v, c = num(function() return ScriptCB_GetJoySensitivity(0) end,
    function(x) ScriptCB_SetJoySensitivity(x, 0); ScriptCB_SetJoySensitivity(x, 1) end, 10)
  add { label = loc("ifs.GameOpt.pc_joysens"), value = v, change = c }
  v, c = num(ScriptCB_GetDeadZone, ScriptCB_SetDeadZone)
  add { label = loc("ifs.GameOpt.pc_deadzone"), value = v, change = c }
  add { label = loc(mode == 2 and "ifs.GameOpt.pc_invert2" or "ifs.GameOpt.pc_invert"),
    value = function() return loc(ScriptCB_GetYAxisFlip() == 1 and "common.yes" or "common.no") end,
    change = function() ScriptCB_SetYAxisFlip(1 - ScriptCB_GetYAxisFlip()) end }

  local onfoot = mode == 0 or mode == 3
  if onfoot and R0_GetGyro then
    add { label = ustr(T("Gyro Aim")), value = function() return gyromode(R0_GetGyro()) end,
      change = function(dir) local m, sc = R0_GetGyro(); R0_SetGyro(math.mod(m + dir + 3, 3), sc) end }
    add { label = ustr(T("Gyro Sensitivity")), value = function() local _, sc = R0_GetGyro(); return ustr(string.format("%d", sc)) end,
      change = function(dir) local m, sc = R0_GetGyro(); R0_SetGyro(m, math.mod(sc - 1 + dir + 10, 10) + 1) end }
  end
  ScriptCB_GetKeyBoardCmds()
  local i
  for i = 1, table.getn(ifs_opt_pckeyboard_listbox_contents) do
    local idx = i
    local d = ifs_opt_pckeyboard_listbox_contents[i]
    add { label = d.actionStr, value = function() return keyname(d.keyStr) end,
      act = function()
        ifs_opt_pckeyboard_listbox_layout.SelectedIdx = idx
        ifs_opt_pckeyboard_listbox_layout.CursorIdx = idx
        controls.R0Popup = 1
        ifs_opt_pckeyboard_Popup_KeyPress:fnActivate(1)
        IFText_fnSetUString(ifs_opt_pckeyboard_Popup_KeyPress.title, ustr(T("Press the new button")))
      end }
  end
  add { label = loc("common.reset"), act = function() ScriptCB_ResetControl(); if onfoot and R0_SetGyro then R0_SetGyro() end end, rebuild = 1 }
  return rows
end)

if R0_LangInfo then
  local names = { [0] = "English", "Espa\241ol", "Italiano", "Fran\231ais", "Deutsch", "Japanese", "English (UK)", "Thai", "Polski" }
  local order = { 0, 6, 3, 4, 2, 1, 5, 7, 8 }
  local s, l
  s = newrows("r0c_opt_language", "ifs.GameOpt.title", function()
    local rows = {}
    local mask, active = R0_LangInfo()
    local i
    for i = 1, table.getn(order) do
      local id = order[i]
      if math.mod(math.floor(mask / 2 ^ id), 2) == 1 then
        table.insert(rows, { id = id, label = ustr(names[id]),
          value = function() return id == active and loc("common.on") or ustr("") end,
          change = function() end,
          act = function()
            s.R0Popup = 1
            R0_LangSet(id)
            if id == active then ScriptCB_PopScreen() end
          end })
      end
    end
    return rows
  end, function(s2, layout)
    l = layout
    s2.R0Hint = NewIFText { string = "", font = "gamefont_small", textw = 600, texth = 60, flashy = 0,
      ScreenRelativeX = 0.5, ScreenRelativeY = 0.8, nocreatebackground = 1 }
    s2.Helptext_Accept = NewHelptext { ScreenRelativeX = 1.0, ScreenRelativeY = 1.0, y = -15, x = 0,
      buttonicon = "btna", string = "common.select", bRightJustify = 1 }
  end, 6)
  local oldEnter, oldUpdate = s.Enter, s.Update
  s.Enter = function(this, bFwd)
    oldEnter(this, bFwd)
    IFText_fnSetUString(this.listbox.titleBarElement, ustr(T("Language")))
    if bFwd then
      local _, active, stored, system = R0_LangInfo()
      local want = stored < 0 and system or active
      local i
      for i = 1, table.getn(this.R0Rows) do if this.R0Rows[i].id == want then l.SelectedIdx = i end end
      l.CursorIdx = l.SelectedIdx
      ListManager_fnFillContents(this.listbox, this.R0Rows, l)
      ListManager_fnSetFocus(this.listbox)
    end
    this.R0HintRow = nil
  end

  s.Update = function(this, fDt)
    oldUpdate(this, fDt)
    local row = this.R0Rows[l.SelectedIdx]
    if row and row.id ~= this.R0HintRow then
      this.R0HintRow = row.id
      local _, active, _, _, voices = R0_LangInfo()
      local t = row.id ~= active and r0cs.T("The menu restarts in the new language.", row.id) or ""
      if row.id ~= 0 and row.id ~= 6 and math.mod(math.floor(voices / 2 ^ row.id), 2) == 0 then
        t = t .. (t ~= "" and " " or "") .. r0cs.T("Voices stay English.", row.id)
      end
      IFText_fnSetUString(this.R0Hint, ustr(t))
    end
  end
end
rawset(r0cs.pc, "ifs_opt_general", r0c_opt_general)
rawset(r0cs.pc, "ifs_opt_sound", r0c_opt_sound)
rawset(r0cs.pc, "ifs_opt_pccontrols", r0c_opt_controls)

if ifs_movietrans_PushScreen and not r0cs.oldPush then
  r0cs.oldPush = ifs_movietrans_PushScreen
  ifs_movietrans_PushScreen = function(s)
    if s and s == ifs_opt_general and ifs_opt_top then s = ifs_opt_top end
    return r0cs.oldPush(s)
  end
end
