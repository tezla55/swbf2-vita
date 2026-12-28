
if Popup_LoadSave2 and not r0save_popup then
  r0save_popup = 1
  local order = { "A", "B", "C" }
  local function step(this, d)
    local usable = {}
    for i = 1, 3 do
      local b = this.buttons and this.buttons[order[i]]
      if b and not b.hidden and b.label and IFObj_fnGetVis(b.label) then table.insert(usable, i) end
    end
    local n = table.getn(usable)
    if n < 2 then return end

    table.sort(usable, function(p, q)
      local yp, yq = this.buttons[order[p]].y or 0, this.buttons[order[q]].y or 0
      if yp == yq then return p < q end
      return yp < yq
    end)
    local cur = 1
    for k = 1, n do if order[usable[k]] == this.CurButton then cur = k end end
    cur = cur + d
    if cur < 1 then cur = n elseif cur > n then cur = 1 end
    Popup_LoadSave2_SelectButton(usable[cur])
    ScriptCB_SndPlaySound("shell_select_change")
  end
  gPopup_LoadSave2_fnInput_GeneralUp = function(this) step(this, -1) end
  gPopup_LoadSave2_fnInput_GeneralDown = function(this) step(this, 1) end
  Popup_LoadSave2.Input_GeneralUp = gPopup_LoadSave2_fnInput_GeneralUp
  Popup_LoadSave2.Input_GeneralDown = gPopup_LoadSave2_fnInput_GeneralDown
end

if Popup_YesNo and gPopup_YesNo_fnInput_Accept and not Popup_YesNo.R0Back then
  Popup_YesNo.R0Back = 1
  Popup_YesNo.Input_Back = function(this)
    this.CurButton = "no"
    gPopup_YesNo_fnInput_Accept(this)
  end
end

local function r0save_screen(scrname, pfx)
  local scr = _G[scrname]
  if not scr or scr.R0Save then return end
  scr.R0Save = 1
  local layout = _G[scrname .. "_listbox_layout"]
  local cname = scrname .. "_listbox_contents"
  local function contents() return _G[cname] or {} end
  local function refill(this)
    if this.listbox and layout then ListManager_fnFillContents(this.listbox, contents(), layout) end
  end

  local visName = scrname .. "_SetVis"
  local oldVis = _G[visName]
  if oldVis then
    _G[visName] = function(this, vis)
      oldVis(this, vis)

      if this.nameedit then
        gCurEditbox = nil
        IFObj_fnSetVis(this.nameedit, nil)
        if this.nametitle then IFObj_fnSetVis(this.nametitle, nil) end
      end
    end
  end

  local listName = scrname .. "_fnGetSavedGameList"
  local oldList = _G[listName]
  if oldList then
    _G[listName] = function(this)
      oldList(this)
      if gPlatformStr ~= "PC" or this.Mode ~= "Save" or not layout then return end
      table.insert(contents(), 1, { namestr = ScriptCB_getlocalizestr("ifs.meta.load.saveasnew") })
      layout.FirstShownIdx, layout.SelectedIdx, layout.CursorIdx = 1, 1, 1
      this.bNoGames = nil
      if this.nogames then IFObj_fnSetVis(this.nogames, nil) end
      if this.Helptext_Accept then IFObj_fnSetVis(this.Helptext_Accept, 1) end
      refill(this)
      if this.Helptext_Delete then IFObj_fnSetVis(this.Helptext_Delete, _G[scrname .. "_fnGetShowDelete"](this)) end
      if R0_Log then R0_Log("r0save " .. scrname .. " save list rows=" .. table.getn(contents())) end
    end
  end

  local oldExit = scr.Exit
  scr.Exit = function(this, bFwd)
    if oldExit then oldExit(this, bFwd) end
    gMouseListBox, gCurEditbox, gMouseListBoxSlider, gMouseOverEditbox = nil, nil, nil, nil
  end

  local oldUp, oldDown, oldAccept = scr.Input_GeneralUp, scr.Input_GeneralDown, scr.Input_Accept
  scr.Input_GeneralUp = function(this, j)
    if this.Mode ~= "Save" then return oldUp(this, j) end
    gMouseListBox, gCurEditbox = nil, nil
    oldUp(this, j)
    if layout then layout.CursorIdx = layout.SelectedIdx; refill(this) end
  end
  scr.Input_GeneralDown = function(this, j)
    if this.Mode ~= "Save" then return oldDown(this, j) end
    gMouseListBox, gCurEditbox = nil, nil
    oldDown(this, j)
    if layout then layout.CursorIdx = layout.SelectedIdx; refill(this) end
  end

  local function padbutton(this, j, tag)
    local c = contents()
    local sel = layout and layout.SelectedIdx and c[layout.SelectedIdx]
    if R0_Log then R0_Log("r0save " .. scrname .. " pad " .. tag .. " mode=" .. tostring(this.Mode) .. " sel=" .. tostring(layout and layout.SelectedIdx) .. " n=" .. table.getn(c)) end
    if tag == "delete" and not (sel and sel.filename) then return end
    if tag == "accept" and table.getn(c) > 0 and not sel then return end
    gMouseListBox = nil
    if gCurEditbox and this.Mode == "Load" then gCurEditbox = nil end
    this.CurButton = tag
    oldAccept(this, j)
    if this.CurButton == tag then this.CurButton = nil end
  end
  local oldMisc = scr.Input_Misc
  scr.Input_Misc = function(this, j)
    if R0_Log then R0_Log("r0save " .. scrname .. " misc mode=" .. tostring(this.Mode) .. " popup=" .. tostring(ScriptCB_IsPopupOpen())) end
    if ScriptCB_IsPopupOpen() then return end

    if gPlatformStr == "PC" and (this.Mode == "Load" or this.Mode == "Save") then return padbutton(this, j, "delete") end
    if oldMisc then return oldMisc(this, j) end
  end
  scr.Input_Accept = function(this, j)
    if R0_Log and this.Mode == "Load" then R0_Log("r0save " .. scrname .. " accept cur=" .. tostring(this.CurButton) .. " mouselist=" .. tostring(gMouseListBox ~= nil)) end

    local cb = this.CurButton
    local footer = cb == "accept" or cb == "delete" or cb == "_back"

    local touch = true
    if R0_TouchAge then touch = R0_TouchAge() < 700 end
    if R0_Log and this.Mode == "Load" then R0_Log("r0save " .. scrname .. " touch=" .. tostring(touch)) end
    if this.Mode == "Load" and gPlatformStr == "PC" and not ScriptCB_IsPopupOpen() and not (touch and (footer or gMouseListBox)) then
      return padbutton(this, j, "accept")
    end
    if this.Mode ~= "Save" or not this.nameedit then return oldAccept(this, j) end
    if R0_Log then
      R0_Log("r0save " .. scrname .. " save accept touch=" .. tostring(touch) .. " cur=" .. tostring(cb) .. " list=" .. tostring(gMouseListBox ~= nil)
        .. " own=" .. tostring(gMouseListBox ~= nil and gMouseListBox.Layout == layout) .. " cursor=" .. tostring(layout and layout.CursorIdx) .. " sel=" .. tostring(layout and layout.SelectedIdx))
    end
    if ScriptCB_IsPopupOpen() then return oldAccept(this, j) end
    if touch and cb == "_back" then return this:Input_Back() end
    if touch and cb == "delete" then return padbutton(this, j, "delete") end

    local tapped
    if touch and R0_TouchPos and R0_TouchAge and R0_TouchAge() < 700 and this.listbox and layout then
      local x, y = R0_TouchPos()
      for r = 1, layout.showcount do
        if this.listbox[r] and IFObj_fnIsMouseOver(this.listbox[r], x, y) then tapped = (layout.FirstShownIdx or 1) + r - 1 end
      end
      if not tapped or tapped > table.getn(contents()) then return end
    end
    if tapped and tapped ~= layout.SelectedIdx then

      layout.SelectedIdx, layout.CursorIdx = tapped, tapped
      refill(this)
      if this.Helptext_Delete then IFObj_fnSetVis(this.Helptext_Delete, _G[scrname .. "_fnGetShowDelete"](this)) end
      ScriptCB_SndPlaySound("shell_select_change")
      return
    end
    gMouseListBox, gCurEditbox = nil, nil
    local c = contents()
    local sel = layout and layout.SelectedIdx and c[layout.SelectedIdx]
    if sel and not sel.filename then sel = nil end
    if not sel and this.iMaxSaves and table.getn(c) > this.iMaxSaves and _G[scrname .. "_fnListFullOk"] then
      oldVis(this, nil); gCurEditbox = nil
      Popup_Ok_Large.fnDone = _G[scrname .. "_fnListFullOk"]
      Popup_Ok_Large:fnActivate(1)
      gPopup_fnSetTitleStr(Popup_Ok_Large, "ifs.meta.load.listfull")
      return
    end
    ifelm_shellscreen_fnPlaySound(this.acceptSound)
    if sel then

      this.LastFilenameUStr, this.NewFilenameUStr = sel.filename, sel.namestr
      _G[scrname .. (pfx == "ifs_campaign" and "_StartSaveCampaign" or "_StartSaveMetagame")](sel.filename, sel.namestr)
      return
    end
    this.LastFilenameUStr = nil
    ifs_vkeyboard.CurString = ScriptCB_GetCurrentProfileName()
    local w, h = ScriptCB_GetSafeScreenInfo()
    vkeyboard_specs.MaxWidth = w * 0.45
    vkeyboard_specs.MaxLen = 28
    vkeyboard_specs.bPasswordMode = nil
    vkeyboard_specs.fnDone = _G[pfx .. "_fnKeyboardDone"]
    vkeyboard_specs.fnIsOk = _G[pfx .. "_fnIsAcceptable"]
    IFText_fnSetString(ifs_vkeyboard.title, "ifs.vkeyboard.title_rote")
    ifs_movietrans_PushScreen(ifs_vkeyboard)
  end
end

r0save_screen("ifs_freeform_load", "ifs_freeform")
r0save_screen("ifs_campaign_load", "ifs_campaign")
