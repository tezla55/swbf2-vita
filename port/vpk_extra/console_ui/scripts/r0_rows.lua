
local function ustr(s) return ScriptCB_tounicode(s) end
local function loc(k) return ScriptCB_getlocalizestr(k) end
-- an action of the controls list as plain text, without the colon at its end
local function actionname(d) return (string.gsub(ScriptCB_ununicode(d.actionStr), ":%s*$", "")) end
-- the line under the Controls list: yellow like its title, red to say the controller went away
local function setLost(this, u, red)
  IFText_fnSetUString(this.R0Lost, u)
  if red then IFObj_fnSetColor(this.R0Lost, 255, 64, 64)
  else IFObj_fnSetColor(this.R0Lost, gTitleTextColor[1], gTitleTextColor[2], gTitleTextColor[3]) end
end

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
    t.b = NewIFText { x = 10, y = l.height * -0.5 + 2, halign = "right", valign = "vcenter", font = font, flashy = 0,
      textw = l.width - 25, texth = l.height, nocreatebackground = 1 }
    return t
  end
  layout.PopulateFn = function(d, r, sel, cr, cg, cb, al)
    if r then
      if r.cont and r.cont == layout.SelectedIdx then
        cr, cg, cb, al = gSelectedTextColor[1], gSelectedTextColor[2], gSelectedTextColor[3], gSelectedTextAlpha
      end
      IFText_fnSetUString(d.a, r.label)
      IFText_fnSetUString(d.b, r.value and r.value() or ustr(""))
      IFObj_fnSetColor(d.a, cr, cg, cb); IFObj_fnSetAlpha(d.a, al)
      IFObj_fnSetColor(d.b, cr, cg, cb); IFObj_fnSetAlpha(d.b, al)
    end
    IFObj_fnSetVis(d.a, r); IFObj_fnSetVis(d.b, r)
  end
  local s
  local function textwidth(item, u)
    IFText_fnSetUString(item, u)
    local l, _, r = IFText_fnGetDisplayRect(item)
    return r - l
  end
  -- a value that does not fit beside its label goes on two lines: the second is a list line of its own
  -- (cont = the line it belongs to), which the cursor covers together with the first
  local function twolines(rows)
    local out, d, i = {}, s.listbox[1]
    for i = 1, table.getn(rows) do
      local r, first, second = rows[i]
      if r.keys then
        local text = ScriptCB_ununicode(r.value())
        local room = layout.width - 40 - textwidth(d.a, r.label)
        if textwidth(d.b, ustr(text)) > room then
          local at = string.find(text, ", ", 1, 1)
          first, second = "", text
          if at and textwidth(d.b, ustr(string.sub(text, 1, at))) <= room then
            first, second = string.sub(text, 1, at), string.sub(text, at + 2)
          end
        end
      end
      r.base = i
      table.insert(out, r)
      if second then
        r.two = 1
        r.value = function() return ustr(first) end
        table.insert(out, { label = ustr(""), value = function() return ustr(second) end, cont = table.getn(out), base = i })
      end
    end
    return out
  end
  -- keeps the selection on a first line, both lines in view and the cursor around both
  local function settle(dir)
    local rows, sel = s.R0Rows, layout.SelectedIdx
    local r, old = rows[sel], sel
    if r and r.cont then sel = (dir == 1 and rows[sel + 1]) and sel + 1 or r.cont end
    r = rows[sel]
    if not r then return end
    layout.SelectedIdx = sel; layout.CursorIdx = sel
    local scroll = r.two and sel + 1 == layout.FirstShownIdx + layout.showcount
    if scroll then layout.FirstShownIdx = layout.FirstShownIdx + 1 end
    if scroll or sel ~= old or layout.R0Last ~= sel then
      layout.R0Last = sel
      ListManager_fnFillContents(s.listbox, rows, layout)
    end
    ListManager_fnMoveCursor(s.listbox, layout)
    local tall = layout.yHeight * (r.two and 2 or 1) + 10
    if layout.R0Tall ~= tall then
      layout.R0Tall = tall
      gButtonWindow_fnSetSize(s.listbox.cursor, layout.width, tall)
    end
    if r.two then IFObj_fnSetPos(s.listbox.cursor, s.listbox.cursor.x2, s.listbox.cursor.y + layout.yHeight * 0.5) end
  end
  local function refill(rebuild)
    if rebuild then
      local was, i = s.R0Rows and s.R0Rows[layout.SelectedIdx]
      s.R0Rows = twolines(buildrows())
      if was then
        for i = table.getn(s.R0Rows), 1, -1 do
          if s.R0Rows[i].base == was.base then layout.SelectedIdx = i end
        end
      end
    end
    if layout.SelectedIdx > table.getn(s.R0Rows) then layout.SelectedIdx = table.getn(s.R0Rows) end
    layout.CursorIdx = layout.SelectedIdx
    ListManager_fnFillContents(s.listbox, s.R0Rows, layout)
    settle()
    ListManager_fnSetFocus(s.listbox)
  end
  local function change(this, dir)
    local r = this.R0Rows[layout.SelectedIdx]
    if not r then return end
    -- only Cross runs an action: scrolling with the stick a little to the right asked for a button by itself
    if not r.change then return end
    ifelm_shellscreen_fnPlaySound(this.acceptSound)
    r.change(dir)
    refill(r.rebuild)
  end
  -- the press that closed the button window is not also a press in the list
  local function busy(this) return this.R0Popup or this.R0Quiet end
  s = r0cs.ps2.NewIFShellScreen {
    nologo = 1, bDimBackdrop = 1, bNohelptext_accept = 1,
    Enter = function(this, bFwd)
      gIFShellScreenTemplate_fnEnter(this, bFwd)
      if bFwd then layout.SelectedIdx = 1; layout.FirstShownIdx = 1; this.R0Rows = nil end
      this.R0Popup = nil; this.R0Quiet = nil
      refill(1)
    end,
    Update = function(this, fDt)
      gIFShellScreenTemplate_fnUpdate(this, fDt)
      if this.R0Quiet then this.R0Quiet = this.R0Quiet - fDt; if this.R0Quiet <= 0 then this.R0Quiet = nil end end
      if this.R0Popup and not gCurPopup then
        this.R0Popup = nil
        this.R0Quiet = 0.3
        if R0_RearCapture then R0_RearCapture(0) end
        refill(1)
        if this.R0AfterPopup then this.R0AfterPopup(this) end
      end
      -- a screen can ask for its rows again when something outside changes (a controller starts to be used)
      if this.R0Poll and this.R0Rows and not gCurPopup and this.R0Poll(this) then refill(1) end
      if this.R0Rows and not gCurPopup then settle() end
    end,
    Input_GeneralUp = function(this) if busy(this) then return end; ListManager_fnNavUp(this.listbox, this.R0Rows, layout); settle(-1) end,
    Input_GeneralDown = function(this) if busy(this) then return end; ListManager_fnNavDown(this.listbox, this.R0Rows, layout); settle(1) end,
    Input_LTrigger = function(this) if busy(this) then return end; ListManager_fnPageUp(this.listbox, this.R0Rows, layout); settle(-1) end,
    Input_RTrigger = function(this) if busy(this) then return end; ListManager_fnPageDown(this.listbox, this.R0Rows, layout); settle(-1) end,
    Input_GeneralLeft = function(this) if busy(this) then return end; change(this, -1) end,
    Input_GeneralRight = function(this) if busy(this) then return end; change(this, 1) end,
    Input_Misc = function(this)
      if busy(this) then return end
      local r = this.R0Rows[layout.SelectedIdx]
      if r and r.clear then ifelm_shellscreen_fnPlaySound(this.acceptSound); r.clear(); refill(1) end
    end,
    Input_Accept = function(this)
      if busy(this) then return end
      local r = this.R0Rows[layout.SelectedIdx]
      if r and r.act then ifelm_shellscreen_fnPlaySound(this.acceptSound); r.act(); if not this.R0Popup then refill(r.rebuild) end
      else change(this, 1) end
    end,
    Input_Back = function(this) if busy(this) then return end; ScriptCB_PopScreen() end,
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
        v[idx] = math.max(0, math.min(v[5], v[idx] + dir * v[5] / 20))
        ScriptCB_SetVolumes(v[1], v[2], v[3], v[4], v[6])
        if idx == 2 or idx == 6 then ScriptCB_ShellPlayDelayedStream("shell_auditionSFX", 0, 0.0, idx == 2 and "soundfx" or "Root", 0)
        elseif idx == 3 then ScriptCB_ShellPlayDelayedStream("shell_auditionVO", 0, 0.0, "voiceover", 0)
        elseif idx == 4 then ScriptCB_ShellPlayDelayedStream("shell_auditionVO", 0, 0.0, "battlechatter", 0) end
      end }
  end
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
  -- only there while a wireless controller is connected
  if R0_GetWpad and R0_GetWpad() then
    add { label = ustr(T("Stick Reach (Controller)")), value = function() return ustr(string.format("%d%%", R0_GetWpad() or 100)) end,
      change = function(dir) R0_SetWpad(70 + math.mod((R0_GetWpad() or 85) - 70 + dir * 5 + 35, 35)) end, rebuild = 1 }
  end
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
  if R0_GetRear then
    local names = { [0] = "Off", "1 Zone", "2 Zones", [4] = "4 Zones" }
    local nxt, prv = { [0] = 1, 2, 4, [4] = 0 }, { [0] = 4, 0, 1, [4] = 2 }
    add { label = ustr(T("Rear Touch Pad")), rebuild = 1,
      value = function() local z = R0_GetRear(); return z == 0 and r0cs.lang() ~= 0 and loc("common.off") or ustr(T(names[z])) end,
      change = function(dir) local z, tap = R0_GetRear(); R0_SetRear(dir > 0 and nxt[z] or prv[z], tap); ScriptCB_R0ClearRear() end }
    if R0_GetRear() ~= 0 then
      add { label = ustr(T("Rear Touch Press")), value = function() local _, tap = R0_GetRear(); return ustr(T(tap == 1 and "Double Tap" or "Touch")) end,
        change = function() local z, tap = R0_GetRear(); R0_SetRear(z, 1 - tap) end }
    end
  end
  ScriptCB_GetKeyBoardCmds()
  local i
  for i = 1, table.getn(ifs_opt_pckeyboard_listbox_contents) do
    local idx = i
    local d = ifs_opt_pckeyboard_listbox_contents[i]
    -- the game's own Spanish text for the turret's zoom axis is a blank
    local bare = string.gsub(ScriptCB_ununicode(d.actionStr), "[%s:]", "")
    if bare == "" then d.actionStr = ustr(T("Zoom In/Out Axis") .. ": ") end
    add { label = d.actionStr, value = function() return keyname(d.keyStr) end,
      act = function()
        ifs_opt_pckeyboard_listbox_layout.SelectedIdx = idx
        ifs_opt_pckeyboard_listbox_layout.CursorIdx = idx
        controls.R0Popup = 1
        controls.R0Had = {}
        local n
        for n = 1, table.getn(ifs_opt_pckeyboard_listbox_contents) do controls.R0Had[n] = ScriptCB_R0Binding(n) end
        setLost(controls, ustr(""))
        if R0_RearCapture then R0_RearCapture(1) end
        ifs_opt_pckeyboard_Popup_KeyPress:fnActivate(1)
        IFText_fnSetUString(ifs_opt_pckeyboard_Popup_KeyPress.title, ustr(T("Press the new button") .. ": " ..
          actionname(d)))
      end,
      keys = 1,
      clear = ScriptCB_R0Binding(i) >= 0 and function()
        -- the roll gets Circle back while Crouch has it (R0PadMigrateBindings): nothing to say then
        local left = ScriptCB_R0Binding(idx, 1)
        local name = actionname(d)
        setLost(controls, ustr(left == 0 and T("No button now: ") .. name or ""))
      end or nil }
  end
  add { label = loc("common.reset"), act = function()
    ScriptCB_ResetControl()
    if onfoot and R0_SetGyro then R0_SetGyro() end
    if R0_SetWpad then R0_SetWpad() end
    setLost(controls, ustr(T("Default controls restored")))
  end, rebuild = 1 }
  return rows
end, function(s, layout)
  s.R0Clear = NewHelptext { ScreenRelativeX = 1.0, ScreenRelativeY = 1.0, y = -15, x = 0,
    buttonicon = "btnmisc", string = "", bRightJustify = 1 }
  -- just under the list box, in the yellow of its title
  s.R0Lost = NewIFText { string = "", font = "gamefont_medium", x = -400, y = (layout.showcount * layout.yHeight + 30) * 0.5 + 4,
    textw = 800, texth = 30, halign = "hcenter", valign = "vcenter", ColorR = gTitleTextColor[1], ColorG = gTitleTextColor[2], ColorB = gTitleTextColor[3],
    flashy = 0, ScreenRelativeX = 0.5, ScreenRelativeY = 0.5, nocreatebackground = 1 }
end)
-- a new button is taken from the action that had it: say so when that one is left with none
controls.R0AfterPopup = function(this)
  local had, lost, n = this.R0Had or {}
  for n = 1, table.getn(ifs_opt_pckeyboard_listbox_contents) do
    if had[n] and had[n] > 0 and ScriptCB_R0Binding(n) == 0 then
      local name = actionname(ifs_opt_pckeyboard_listbox_contents[n])
      lost = lost and lost .. ", " .. name or name
    end
  end
  if lost then setLost(this, ustr(T("No button now: ") .. lost)) end
end
-- the Vita can say a controller is connected while it is off, so its rows only come once one of its own buttons
-- is pressed: until then say so, in the same yellow line
local function wpadHint(this, state)
  if state == 1 then
    setLost(this, ustr(T("Controller found: press L2 or R2 to use its options")))
    this.R0WpadHint = 1
  elseif state == 0 and this.R0WpadWas == 2 then
    setLost(this, ustr(T("Controller disconnected")), 1)
    this.R0WpadHint = 1
  elseif this.R0WpadHint then
    setLost(this, ustr(""))
    this.R0WpadHint = nil
  end
end
controls.R0Poll = function(this)
  local state = R0_WpadState and R0_WpadState() or 0
  if state == this.R0WpadWas then return end
  -- its rows come and go at once: in use -> rows shown, gone after being used -> rows taken away
  local rows = state == 2 or this.R0WpadWas == 2
  wpadHint(this, state)
  this.R0WpadWas = state
  return rows
end
local ctlEnter = controls.Enter
controls.Enter = function(this, bFwd)
  ctlEnter(this, bFwd)
  setLost(this, ustr(""))
  this.R0WpadHint = nil
  this.R0WpadWas = R0_WpadState and R0_WpadState() or 0
  wpadHint(this, this.R0WpadWas)
  if this.R0Clear.helpstr then
    IFText_fnSetUString(this.R0Clear.helpstr, ustr(T("Remove buttons")))
    gHelptext_fnMoveIcon(this.R0Clear)
  end
end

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
