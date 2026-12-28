
ifs_ms_state = {
   map = 0,
   mode = 1,
   era = 2,
   command = 3,
   playlist = 4,
}

function ifs_ms_MapList_CreateItem(layout)

	local Temp = NewIFContainer {
		x = layout.x - 0.5 * layout.width,
		y = layout.y,
	}

	Temp.map = NewIFText {
		x = 8,
		y = layout.height * -0.5 + 5,
		halign = "left", valign = "top",
		font = ifs_missionselect.listboxfont,
		textw = layout.width - 10, texth = layout.height,
		startdelay=math.random()*0.5, nocreatebackground=1,
	}

	return Temp
end

function ifs_ms_ModeList_CreateItem(layout)

	local Temp = NewIFContainer {
		x = layout.x - 0.5 * layout.width,
		y = layout.y,
	}

	local IconHeight = layout.height * 0.75
	if ( gLangStr ~= "english" and gLangStr ~= "uk_english" ) then
	   IconHeight = 0.5 * IconHeight
	end

	Temp.mode = NewIFText {
		x = 8,
		y = layout.height * -0.5 + 5,
		halign = "left", valign = "top",
		font = ifs_missionselect.listboxfont,
		textw = layout.width - IconHeight - 10, texth = layout.height,
		startdelay=math.random()*0.5, nocreatebackground=1,
	}

	Temp.icon = NewIFImage {
		ZPos = 240,
		localpos_l = layout.width - 5 - IconHeight,
		localpos_r = layout.width - 5,
		localpos_t = (IconHeight * -0.5) + 2,
		localpos_b = (IconHeight * 0.5) + 2,
	}

	return Temp
end

function ifs_ms_EraList_CreateItem(layout)

	local Temp = NewIFContainer {
		x = layout.x - 0.5 * layout.width,
		y = layout.y,
	}

	local IconHeight = layout.height * 0.375

	Temp.era = NewIFText {
		x = 8,
		y = -0.5 * layout.height + 4,
		halign = "left", valign = "top",
		font = ifs_missionselect.listboxfont,
		textw = layout.width - IconHeight - 10, texth = layout.height,
		startdelay=math.random()*0.5, nocreatebackground=1,
	}

	Temp.icon1 = NewIFImage {
		ZPos = 240,
		localpos_l = layout.width - 5 - IconHeight,
		localpos_r = layout.width - 5,
		localpos_t = (IconHeight * -0.5) + 2,
		localpos_b = (IconHeight * 0.5) + 2,
		ColorR = 128,
		ColorG = 128,
		ColorB = 128,
	}

	return Temp
end

function ifs_ms_PlayList_CreateItem(layout)

	local Temp = NewIFContainer {
		x = layout.x - 0.5 * layout.width,
		y = layout.y,
	}

	local HAlign = "left"
	local WidthAdj = -10

	local IconHeight = layout.height * 0.75
	if ( gLangStr ~= "english" and gLangStr ~= "uk_english" ) then
	   IconHeight = 0.5 * IconHeight
	end

	Temp.map = NewIFText {
		x = 8,
		y = layout.height * -0.5 + 5,
		halign = "left", valign = "top",
		font = ifs_missionselect.listboxfont,
		textw = layout.width - 2 * IconHeight + WidthAdj, texth = layout.height,
		startdelay=math.random()*0.5,
		nocreatebackground=1,
	}

	Temp.icon = NewIFImage {
		ZPos = 240,
		localpos_l = layout.width - 5 - IconHeight,
		localpos_r = layout.width - 5,
		localpos_t = (IconHeight * -0.5) + 2,
		localpos_b = (IconHeight * 0.5) + 2,
	}

	Temp.icon1 = NewIFImage {
		ZPos = 240,
		localpos_l = layout.width - 3 - IconHeight - 5 - IconHeight,
		localpos_r = layout.width - 3 - IconHeight - 5,
		localpos_t = (IconHeight * -0.5) + 2,
		localpos_b = (IconHeight * 0.5) + 2,
		ColorR = 128,
		ColorG = 128,
		ColorB = 128,
	}

	return Temp
end

function ifs_ms_MapList_PopulateItem(Dest, Data, bSelected, iColorR, iColorG, iColorB, fAlpha)
	if(Data) then
	   IFObj_fnSetColor(Dest.map, iColorR, iColorG, iColorB)
	   IFObj_fnSetAlpha(Dest.map, fAlpha)

	   local DisplayUStr,iSource = missionlist_GetLocalizedMapName(Data.mapluafile)

	   IFText_fnSetUString(Dest.map,DisplayUStr)
	end

	IFObj_fnSetVis(Dest.map,Data)
end

function ifs_ms_ModeList_PopulateItem(Dest, Data, bSelected, iColorR, iColorG, iColorB, fAlpha)
	local bShowIcon = Data and (Data.icon)

	if(Data) then
	   IFObj_fnSetColor(Dest.mode, iColorR, iColorG, iColorB)
	   IFObj_fnSetAlpha(Dest.mode, fAlpha)

	   local DisplayUStr = ScriptCB_getlocalizestr(Data.showstr)

	   if(bShowIcon) then
	      IFImage_fnSetTexture(Dest.icon, Data.icon)
	   end

	   IFText_fnSetUString(Dest.mode, DisplayUStr)
	end

	IFObj_fnSetVis(Dest.mode,Data)
	IFObj_fnSetVis(Dest.icon,bShowIcon)
end

function ifs_ms_EraList_PopulateItem(Dest, Data, bSelected, iColorR, iColorG, iColorB, fAlpha)
	local bShowIcon = Data and (Data.icon1)
	if(Data) then
	   IFObj_fnSetColor(Dest.era, iColorR, iColorG, iColorB)
	   IFObj_fnSetAlpha(Dest.era, fAlpha)

	   local DisplayUStr = ScriptCB_getlocalizestr(Data.showstr)

	   if(bShowIcon) then
	      IFImage_fnSetTexture(Dest.icon1, Data.icon1)
	      IFObj_fnSetColor(Dest.icon1, iColorR, iColorG, iColorB)
	      IFObj_fnSetAlpha(Dest.icon1, fAlpha)
	   end

	   IFText_fnSetUString(Dest.era, DisplayUStr)
	end

	IFObj_fnSetVis(Dest.era,Data)
	IFObj_fnSetVis(Dest.icon1,bShowIcon)
end

function ifs_ms_PlayList_PopulateItem(Dest, Data, bSelected, iColorR, iColorG, iColorB, fAlpha)
	local bShowIcon = Data
	local bShowIcon1 = Data

	if(Data) then
	   IFObj_fnSetColor(Dest.map, iColorR, iColorG, iColorB)
	   IFObj_fnSetAlpha(Dest.map, fAlpha)

	   local DisplayUStr,iSource = missionlist_GetLocalizedMapName(Data.Map)
	   IFText_fnSetUString(Dest.map,DisplayUStr)

	   local MapMode = missionlist_GetMapMode(Data.Map)
	   if((MapMode) and (MapMode.icon)) then
	      IFImage_fnSetTexture(Dest.icon, MapMode.icon)
	      IFObj_fnSetColor(Dest.icon, iColorR, iColorG, iColorB)
	      IFObj_fnSetAlpha(Dest.icon, fAlpha)
	   else
	      bShowIcon = nil
	   end

	   local MapEra = missionlist_GetMapEra(Data.Map)
	   if((MapEra) and (MapEra.icon1)) then
	      IFImage_fnSetTexture(Dest.icon1, MapEra.icon1)
	      IFObj_fnSetColor(Dest.icon1, iColorR, iColorG, iColorB)
	      IFObj_fnSetAlpha(Dest.icon1, fAlpha)
	   else
	      bShowIcon1 = nil
	   end

	end

	IFObj_fnSetVis(Dest.map,Data)
	IFObj_fnSetVis(Dest.icon,bShowIcon)
	IFObj_fnSetVis(Dest.icon1,bShowIcon1)
end

ifs_ms_MapList_layout = {
	showcount = 10,

	yHeight = 20,
	ySpacing  = 0,

	x = 0,
	slider = 1,
	CreateFn = ifs_ms_MapList_CreateItem,
	PopulateFn = ifs_ms_MapList_PopulateItem,
}

ifs_ms_ModeList_layout = {
	showcount = 10,

	yHeight = 20,
	ySpacing  = 0,

	x = 0,
	slider = 1,
	CreateFn = ifs_ms_ModeList_CreateItem,
	PopulateFn = ifs_ms_ModeList_PopulateItem,
}

ifs_ms_EraList_layout = {
	showcount = 10,

	yHeight = 20,
	ySpacing  = 0,

	x = 0,
	slider = 1,
	CreateFn = ifs_ms_EraList_CreateItem,
	PopulateFn = ifs_ms_EraList_PopulateItem,
}

ifs_ms_PlayList_layout = {
	showcount = 7,

	yHeight = 22,
	ySpacing  = 0,

	x = 0,
	slider = 1,
	CreateFn = ifs_ms_PlayList_CreateItem,
	PopulateFn = ifs_ms_PlayList_PopulateItem,
}

ifs_ms_CommandButton_layout = {
   yTop = -130,

   HardWidthMax = 80,
   font = "gamefont_tiny",
   buttonlist = {
      { tag = "launch", string = "ifs.missionselect.buttons.text.launch", },
      { tag = "add", string = "ifs.missionselect.buttons.text.add", },
      { tag = "remove", string = "ifs.missionselect.buttons.text.remove", },
      { tag = "options", string = "ifs.missionselect.buttons.text.options", },
   },
	 bAllSquareButtons = 1,
}

function ifs_missionselect_fnShowHideListboxes(this,bShowThem)
	local A1,A2
	local fAnimTime = 0.3

	if(bShowThem) then
		A1 = 0
		A2 = 1
	else
		A1 = 1
		A2 = 0
	end

	AnimationMgr_AddAnimation(this.MapListbox,  { fStartAlpha = A1, fEndAlpha = A2,})
	AnimationMgr_AddAnimation(this.ModeListbox, { fStartAlpha = A1, fEndAlpha = A2,})
	AnimationMgr_AddAnimation(this.EraListbox,  { fStartAlpha = A1, fEndAlpha = A2,})
	AnimationMgr_AddAnimation(this.PlayListbox, { fStartAlpha = A1, fEndAlpha = A2,})
end

function ifs_missionselect_fnUpdateInfoBoxes(this)
	local MapSelection = missionselect_listbox_contents[ifs_ms_MapList_layout.SelectedIdx]

	if (this.iState == ifs_ms_state.map) then
	   local DisplayUStr,iSource = missionlist_GetLocalizedMapDescr(MapSelection.mapluafile)
	   IFText_fnSetUString(this.InfoboxBot.Text1, DisplayUStr)
	elseif (this.iState == ifs_ms_state.mode) then
	   local ModeSelection = gMissionselectModes[ifs_ms_ModeList_layout.SelectedIdx]
	   IFText_fnSetString(this.InfoboxBot.Text1, ModeSelection.descstr)
	elseif (this.iState == ifs_ms_state.era) then
	   local DisplayUStr,iSource = missionlist_GetLocalizedMapName(MapSelection.mapluafile)
	   local ModeSelection = gMissionselectModes[ifs_ms_ModeList_layout.SelectedIdx]
	   local SuffixUStr = ScriptCB_getlocalizestr(ModeSelection.showstr)
	   local SpacesUStr = ScriptCB_tounicode(" ")
	   DisplayUStr = ScriptCB_usprintf("common.pctspcts", DisplayUStr, SpacesUStr)
	   DisplayUStr = ScriptCB_usprintf("common.pctspcts", DisplayUStr, SuffixUStr)

	   local EraSelection = gMissionselectEras[ifs_ms_EraList_layout.SelectedIdx]
	   IFText_fnSetString(this.InfoboxBot.Text1, EraSelection.showstr)
	elseif (this.iState == ifs_ms_state.command) then
	   IFText_fnSetString(this.InfoboxBot.Text1, "ifs.missionselect.buttons.help." .. this.CurButton)
	elseif (this.iState == ifs_ms_state.playlist) then
	   local Selection = gPickedMapList[ifs_ms_PlayList_layout.SelectedIdx]
	   if(Selection.bIsRemoveAll) then
	      IFText_fnSetString(this.InfoboxBot.Text1, "")
	   else
	      local DisplayUStr,iSource
	      DisplayUStr,iSource = missionlist_GetLocalizedMapName(Selection.Map)
	      IFText_fnSetUString(this.InfoboxBot.Text1, DisplayUStr)

	   end
	end

end

function ifs_missionselect_fnUpdateHelptext(this)
	local PlaylistSelection = gPickedMapList[ifs_ms_PlayList_layout.SelectedIdx]

	if(this.Helptext_Accept) then

			IFText_fnSetString(this.Helptext_Accept.helpstr,"common.select")

		gHelptext_fnMoveIcon(this.Helptext_Accept)
	end

end

function ifs_missionselect_fnUpdateButtons(this)
   local dimmed = this.iState ~= ifs_ms_state.command

   local button = this.buttons[ifs_ms_CommandButton_layout.buttonlist[1].tag]
   button.bDimmed = dimmed or (table.getn(gPickedMapList) < 2)

   for i = 2,table.getn(ifs_ms_CommandButton_layout.buttonlist) do
      local button = this.buttons[ifs_ms_CommandButton_layout.buttonlist[i].tag]
      button.bDimmed = dimmed
   end

   if ( this.CurButton ) then
      ShowHideVerticalButtons(this.buttons, ifs_ms_CommandButton_layout)
   else
      this.CurButton = ShowHideVerticalButtons(this.buttons, ifs_ms_CommandButton_layout)
   end

   SetCurButton(this.CurButton)
end

function ifs_missionselect_fnUpdateScreen(this)

	if((this.iColumn == 0) or (this.iColumn == 1)) then
		local MapSelection = missionselect_listbox_contents[ifs_ms_MapList_layout.SelectedIdx]
		gMissionselectModes = missionlist_ExpandModelist(MapSelection.mapluafile)
		local NumModes = table.getn(gMissionselectModes)
		if(ifs_ms_ModeList_layout.SelectedIdx > NumModes) then
			ifs_ms_ModeList_layout.SelectedIdx = 1
		end

		local ModeSelection = gMissionselectModes[ifs_ms_ModeList_layout.SelectedIdx]
		gMissionselectEras = missionlist_ExpandEralist(MapSelection.mapluafile, ModeSelection)
		local NumEras = table.getn(gMissionselectEras)
		if(ifs_ms_EraList_layout.SelectedIdx > NumEras) then
			ifs_ms_EraList_layout.SelectedIdx = 1
		end
	end

	if (this.iState == ifs_ms_state.map) then
	   IFObj_fnSetVis(this.MapListbox, 1)
	   ifs_ms_MapList_layout.CursorIdx = ifs_ms_MapList_layout.SelectedIdx
	   ListManager_fnFillContents(this.MapListbox,missionselect_listbox_contents,ifs_ms_MapList_layout)
	   ListManager_fnSetFocus(this.MapListbox)

	   IFObj_fnSetVis(this.ModeListbox, nil)
	   ifs_ms_ModeList_layout.CursorIdx = nil

	   IFObj_fnSetVis(this.EraListbox, nil)
	   ifs_ms_EraList_layout.CursorIdx = nil

	   ifs_ms_PlayList_layout.CursorIdx = nil
	   ListManager_fnFillContents(this.PlayListbox,gPickedMapList,ifs_ms_PlayList_layout)
	elseif (this.iState == ifs_ms_state.mode) then
	   IFObj_fnSetVis(this.MapListbox, nil)
	   ifs_ms_MapList_layout.CursorIdx = nil

	   IFObj_fnSetVis(this.ModeListbox, 1)
	   ifs_ms_ModeList_layout.CursorIdx = ifs_ms_ModeList_layout.SelectedIdx
	   ListManager_fnFillContents(this.ModeListbox,gMissionselectModes,ifs_ms_ModeList_layout)
	   ListManager_fnSetFocus(this.ModeListbox)

	   IFObj_fnSetVis(this.EraListbox, nil)
	   ifs_ms_EraList_layout.CursorIdx = nil

	   ifs_ms_PlayList_layout.CursorIdx = nil
	   ListManager_fnFillContents(this.PlayListbox,gPickedMapList,ifs_ms_PlayList_layout)
	elseif (this.iState == ifs_ms_state.era) then
	   IFObj_fnSetVis(this.MapListbox, nil)
	   ifs_ms_MapList_layout.CursorIdx = nil

	   IFObj_fnSetVis(this.ModeListbox, nil)
	   ifs_ms_ModeList_layout.CursorIdx = nil

	   IFObj_fnSetVis(this.EraListbox, 1)
	   ifs_ms_EraList_layout.CursorIdx = ifs_ms_EraList_layout.SelectedIdx
	   ListManager_fnFillContents(this.EraListbox,gMissionselectEras,ifs_ms_EraList_layout)
	   ListManager_fnSetFocus(this.EraListbox)

	   ifs_ms_PlayList_layout.CursorIdx = nil
	   ListManager_fnFillContents(this.PlayListbox,gPickedMapList,ifs_ms_PlayList_layout)
	elseif (this.iState == ifs_ms_state.command) then
	   IFObj_fnSetVis(this.MapListbox, 1)
	   ifs_ms_MapList_layout.CursorIdx = nil
	   ListManager_fnFillContents(this.MapListbox,missionselect_listbox_contents,ifs_ms_MapList_layout)

	   IFObj_fnSetVis(this.ModeListbox, nil)
	   ifs_ms_ModeList_layout.CursorIdx = nil

	   IFObj_fnSetVis(this.EraListbox, nil)
	   ifs_ms_EraList_layout.CursorIdx = nil

	   ifs_ms_PlayList_layout.CursorIdx = nil
	   ListManager_fnFillContents(this.PlayListbox,gPickedMapList,ifs_ms_PlayList_layout)

	   ListManager_fnSetFocus(nil)
	elseif (this.iState == ifs_ms_state.playlist) then
	   IFObj_fnSetVis(this.MapListbox, 1)
	   ifs_ms_MapList_layout.CursorIdx = nil
	   ListManager_fnFillContents(this.MapListbox,missionselect_listbox_contents,ifs_ms_MapList_layout)
	   ListManager_fnSetFocus(this.MapListbox)

	   IFObj_fnSetVis(this.ModeListbox, nil)
	   ifs_ms_ModeList_layout.CursorIdx = nil

	   IFObj_fnSetVis(this.EraListbox, nil)
	   ifs_ms_EraList_layout.CursorIdx = nil

	   ifs_ms_PlayList_layout.CursorIdx = ifs_ms_PlayList_layout.SelectedIdx
	   ListManager_fnFillContents(this.PlayListbox,gPickedMapList,ifs_ms_PlayList_layout)
	   ListManager_fnSetFocus(this.PlayListbox)
	end

	ifs_missionselect_fnUpdateButtons(this)
	ifs_missionselect_fnUpdateHelptext(this)
	ifs_missionselect_fnUpdateInfoBoxes(this)
end

function ifs_missionselect_fnClearPlaylist(this)
	gPickedMapList = {
		{ Map = gDelAllMapsStr, bIsRemoveAll = 1, },
	}
end

function ifs_missionselect_fnFullPopupDone()
	local this = ifs_missionselect
	ifs_missionselect_fnShowHideListboxes(this,1)
end

function ifs_missionselect_fnAddMap4(this, MapSelection, ModeSelection, EraSelection)

	assert(not MapSelection.bIsWildcard)
	assert(not ModeSelection.bIsWildcard)
	assert(not EraSelection.bIsWildcard)

	local Idx = table.getn(gPickedMapList) + 1

	if(Idx > (this.iMaxMissions+1)) then
		ifs_missionselect_fnShowHideListboxes(this,nil)
		Popup_Ok.fnDone = ifs_missionselect_fnFullPopupDone
		Popup_Ok:fnActivate(1)
		gPopup_fnSetTitleStr(Popup_Ok, "ifs.missionselect.listfull")
		return
	end

	local NewMapfile = string.format(MapSelection.mapluafile, EraSelection.subst, ModeSelection.subst)
	print("Adding map ", NewMapfile)
	gPickedMapList[Idx] = {
		Map = NewMapfile,
		mapluafile = NewMapfile,
		dnldable = MapSelection.dnldable,
		mapluafile = MapSelection.mapluafile,
		Side = 1,
		SideChar = EraSelection.tag,
		Team1 = EraSelection.Team1Name,
		Team2 = EraSelection.Team2Name,
	}

	local Count = table.getn(gPickedMapList)
	ifs_ms_PlayList_layout.SelectedIdx = Count

end

function ifs_missionselect_fnAddMap3(this, MapSelection, ModeSelection, EraSelection)

	assert(not MapSelection.bIsWildcard)
	assert(not EraSelection.bIsWildcard)

	if(ModeSelection.bIsWildcard) then

		local i
    for i = 1,table.getn(gMissionselectModes) do
			local ModeSelection2 = gMissionselectModes[i]
			if(not ModeSelection2.bIsWildcard) then

				local Key = ModeSelection2.key .. "_" .. EraSelection.subst
				if(MapSelection[Key]) then
					ifs_missionselect_fnAddMap3(this, MapSelection, ModeSelection2, EraSelection)
				end
			end
		end
	else

		local Key = ModeSelection.key .. "_" .. EraSelection.subst
		if(MapSelection[Key]) then
			ifs_missionselect_fnAddMap4(this, MapSelection, ModeSelection, EraSelection)
		end
	end
end

function ifs_missionselect_fnAddMap2(this, MapSelection, ModeSelection, EraSelection)

	assert(not MapSelection.bIsWildcard)

	if(EraSelection.bIsWildcard) then

		local i
    for i = 1,table.getn(gMissionselectEras) do
			local EraSelection2 = gMissionselectEras[i]
			if(not EraSelection2.bIsWildcard) then

				local Key = EraSelection2.key
				if(MapSelection[Key]) then
					ifs_missionselect_fnAddMap3(this, MapSelection, ModeSelection, EraSelection2)
				end
			end
		end
	else

		local Key = EraSelection.key
		if(MapSelection[Key]) then
			ifs_missionselect_fnAddMap3(this, MapSelection, ModeSelection, EraSelection)
		end
	end

end

function ifs_missionselect_fnAddMap1(this, MapSelection, ModeSelection, EraSelection)
	if(MapSelection.bIsWildcard) then

		local i
    for i = 1,table.getn(missionselect_listbox_contents) do
			local MapSelection2 = missionselect_listbox_contents[i]
			if(not MapSelection2.bIsWildcard) then
				ifs_missionselect_fnAddMap2(this, MapSelection2, ModeSelection, EraSelection)
			end
		end
	else

		ifs_missionselect_fnAddMap2(this, MapSelection, ModeSelection, EraSelection)
	end
end

function ifs_missionselect_fnAddMap(this)
	local MapSelection = missionselect_listbox_contents[ifs_ms_MapList_layout.SelectedIdx]
	local ModeSelection = gMissionselectModes[ifs_ms_ModeList_layout.SelectedIdx]
	local EraSelection = gMissionselectEras[ifs_ms_EraList_layout.SelectedIdx]

	ifs_missionselect_fnAddMap1(this, MapSelection, ModeSelection, EraSelection)
end

function ifs_missionselect_fnDeleteMap(this, idx)
	local Count = table.getn(gPickedMapList)
	if(Count > 0) then
		local i
		local j = 1
		local NewList = {}
		for i=1,Count do
			if(i ~= idx) then
				NewList[j] = gPickedMapList[i]
				j = j + 1
			end
		end

		gPickedMapList = NewList
	end
end

function ifs_missionselect_fnLaunch(this)

	if(table.getn(gPickedMapList) > 1) then
		this.SelectedMap = 1
		ifs_missionselect_fnDeleteMap(this, 1)
		ScriptCB_SetMissionNames(gPickedMapList,ifs_instant_options_GetRandomizePlaylist())
		this.fnDone()
	else
		ifelm_shellscreen_fnPlaySound(this.errorSound)
	end
end

function HackBGTextureForWidescreen()
	local right, bottom, b, w = ScriptCB_GetScreenInfo()
	if (w ~= 1.0) then
		return "iface_instant_action_wide"
	end
	return "iface_instant_action"
end

ifs_missionselect = NewIFShellScreen {
	nologo = 1,
	bAcceptIsSelect = 1,
	bg_texture = HackBGTextureForWidescreen(),
	movieBackground = nil,

	fnDone = nil,

	iColumn = 0,
        iState = ifs_ms_state.map,

	buttons = NewIFContainer {
	   ScreenRelativeX = 0.5,
	   ScreenRelativeY = gDefaultButtonScreenRelativeY,
	},

	Enter = function(this, bFwd)
		gIFShellScreenTemplate_fnEnter(this, bFwd)

		ifs_instant_options_fnResetDefaults()

		if(not bFwd) then
			local ErrorLevel,ErrorMessage = ScriptCB_GetError()
			if(ErrorLevel >= 6) then
				ScriptCB_PopScreen()
				return
			end
		end

		this.iColumn = 0

		if(bFwd) then
			missionlist_ExpandMaplist(this.bForMP)

			this.iMaxMissions = ScriptCB_GetMaxMissionQueue()

			if(not this.bEverEntered) then
				this.bEverEntered = 1
				ifs_missionselect_fnClearPlaylist(this)
			end
		end

		this.iState = ifs_ms_state.command
		ifs_missionselect_fnUpdateScreen(this)
	end,

	Exit = function(this, bFwd)
		if(not bFwd) then
			this.SelectedMap = nil
		end
	end,

	Update = function(this, fDt)

		gIFShellScreenTemplate_fnUpdate(this, fDt)
	end,

	Input_Accept = function(this)
		local sound = this.acceptSound
		if (this.iState == ifs_ms_state.map) then
		   this.iState = ifs_ms_state.mode
		elseif (this.iState == ifs_ms_state.mode) then
		   this.iState = ifs_ms_state.era
		elseif (this.iState == ifs_ms_state.era) then
		   ifs_missionselect_fnAddMap(this)
		   this.iState = ifs_ms_state.command
		   SetCurButton("launch")
		elseif (this.iState == ifs_ms_state.command) then
		   if ( this.CurButton == "launch" ) then
		      ifs_missionselect_fnLaunch(this)
		   elseif ( this.CurButton == "add" ) then
		      this.iState = ifs_ms_state.map
		   elseif ( this.CurButton == "remove" ) then
		      this.iState = ifs_ms_state.playlist
		   elseif ( this.CurButton == "options" ) then
		      ifs_movietrans_PushScreen(ifs_instant_options_overview)
		   end
		elseif (this.iState == ifs_ms_state.playlist) then
		   local Selection = gPickedMapList[ifs_ms_PlayList_layout.SelectedIdx]
		   if (Selection.bIsRemoveAll) then
		      sound = this.errorSound
		      ifs_missionselect_fnClearPlaylist(this)
		   else
		      ifs_missionselect_fnDeleteMap(this, ifs_ms_PlayList_layout.SelectedIdx)

		      local Count = table.getn(gPickedMapList)
		      ifs_ms_PlayList_layout.SelectedIdx = math.min(ifs_ms_PlayList_layout.SelectedIdx, Count)

		      ifs_missionselect_fnUpdateScreen(this)
		   end

		   this.iState = ifs_ms_state.command
		   if ( table.getn(gPickedMapList) < 2 ) then
		      SetCurButton("add")
		   else
		      SetCurButton("launch")
		   end
		end

		ifelm_shellscreen_fnPlaySound(sound)
		ifs_missionselect_fnUpdateScreen(this)

		ScriptCB_SetSpectatorMode( 0, nil )

	end,

	Input_Back = function(this)
		if (this.iState == ifs_ms_state.map) then
		   this.iState = ifs_ms_state.command
		elseif (this.iState == ifs_ms_state.mode) then
		   this.iState = ifs_ms_state.map
		elseif (this.iState == ifs_ms_state.era) then
		   this.iState = ifs_ms_state.mode
		elseif (this.iState == ifs_ms_state.command) then
		   ScriptCB_PopScreen()
		elseif (this.iState == ifs_ms_state.playlist) then
		   this.iState = ifs_ms_state.command
		end

		ifelm_shellscreen_fnPlaySound(this.exitSound)
		ifs_missionselect_fnUpdateScreen(this)
	end,

	Input_Misc = function(this)

	end,

	Input_GeneralUp = function(this)
		local CurListbox = ListManager_fnGetFocus()
		if(CurListbox) then
			ListManager_fnNavUp(CurListbox)
			ifs_missionselect_fnUpdateScreen(this)
		end
		if ( this.iState == ifs_ms_state.command ) then
		   gDefault_Input_GeneralUp(this)
		   ifs_missionselect_fnUpdateScreen(this)
		end
	end,

	Input_GeneralDown = function(this)
		local CurListbox = ListManager_fnGetFocus()
		if(CurListbox) then
			ListManager_fnNavDown(CurListbox)
			ifs_missionselect_fnUpdateScreen(this)
		end
		if ( this.iState == ifs_ms_state.command ) then
		   gDefault_Input_GeneralDown(this)
		   ifs_missionselect_fnUpdateScreen(this)
		end
	end,

	Input_LTrigger = function(this)
		local CurListbox = ListManager_fnGetFocus()
		if(CurListbox) then
			ListManager_fnPageUp(CurListbox)
			ifs_missionselect_fnUpdateScreen(this)
		end
	end,

	Input_RTrigger = function(this)
		local CurListbox = ListManager_fnGetFocus()
		if(CurListbox) then
			ListManager_fnPageDown(CurListbox)
			ifs_missionselect_fnUpdateScreen(this)
		end
	end,
}

function ifs_missionselect_fnBuildScreen(this)
	local w,h = ScriptCB_GetSafeScreenInfo()

	if(gPlatformStr == "PC") then
		this.listboxfont = "gamefont_medium"
	elseif(gPlatformStr == "PS2") then
		this.listboxfont = "gamefont_medium"
        else
		this.listboxfont = "gamefont_medium"
	end

	local ColumnWidthL = (w * 0.375)
	local ColumnWidthC = (w * 0.25)
	local ColumnWidthR = (w * 0.375)

	ifs_ms_MapList_layout.width = ColumnWidthL - 35
	ifs_ms_ModeList_layout.width = ColumnWidthL - 35
	ifs_ms_EraList_layout.width = ColumnWidthL - 35
	ifs_ms_PlayList_layout.width = ColumnWidthR - 35

	local TopBoxHeight = 78

	local yHeight
	if ( gLangStr == "english" or gLangStr == "uk_english" ) then
	   yHeight = ScriptCB_GetFontHeight(ifs_missionselect.listboxfont) + 2
	else
	   yHeight = 2 * (ScriptCB_GetFontHeight(ifs_missionselect.listboxfont) + 2)
	end

	ifs_ms_MapList_layout.yHeight = yHeight
	ifs_ms_ModeList_layout.yHeight = yHeight
	ifs_ms_EraList_layout.yHeight = 2 * (ScriptCB_GetFontHeight(ifs_missionselect.listboxfont) + 4)
	ifs_ms_PlayList_layout.yHeight = yHeight

	local ListEntryHeight = (ifs_ms_MapList_layout.yHeight + ifs_ms_MapList_layout.ySpacing)

	ifs_ms_MapList_layout.showcount = math.min(16,math.max(4, math.floor((h - 240) / ListEntryHeight)))

	ifs_ms_ModeList_layout.showcount = ifs_ms_MapList_layout.showcount
	ifs_ms_PlayList_layout.showcount = ifs_ms_MapList_layout.showcount
	ifs_ms_EraList_layout.showcount = 0.5 * ifs_ms_MapList_layout.showcount

	local EnglishEntryHeight = ScriptCB_GetFontHeight(ifs_missionselect.listboxfont) + 2 + ifs_ms_MapList_layout.ySpacing
	local ListHeightL = math.min(16,math.max(4, math.floor((h - 240) / EnglishEntryHeight))) * EnglishEntryHeight + 30

	local inherent_offcenteredness_of_the_world = 2

	this.MapListbox = NewButtonWindow {
		ZPos = 200,
		ScreenRelativeX = 0.5,
		ScreenRelativeY = 0,
		x = -((ColumnWidthR + ColumnWidthC) * 0.5) - inherent_offcenteredness_of_the_world,
		y = TopBoxHeight + ListHeightL * 0.5 + 6,
		width = ColumnWidthL,
		height = ListHeightL,
		titleText = "ifs.missionselect.selectplanet"
	}

	local ListHeightC = ifs_ms_ModeList_layout.showcount * ListEntryHeight + 30 - 4
	local ListHeightC2 = ifs_ms_EraList_layout.showcount * ListEntryHeight + 30 - 8
	this.ModeListbox = NewButtonWindow {
		ZPos = 200,
		ScreenRelativeX = 0.5,
		ScreenRelativeY = 0,
		x = -((ColumnWidthR + ColumnWidthC) * 0.5) - inherent_offcenteredness_of_the_world,
		y = TopBoxHeight + ListHeightL * 0.5 + 6,
		width = ColumnWidthL,
		height = ListHeightL,

		titleText = "ifs.missionselect.selectmode"
	}

	this.EraListbox = NewButtonWindow {
		ZPos = 200,
		ScreenRelativeX = 0.5,
		ScreenRelativeY = 0,
		x = -((ColumnWidthR + ColumnWidthC) * 0.5) - inherent_offcenteredness_of_the_world,
		y = TopBoxHeight + ListHeightL * 0.5 + 6,
		width = ColumnWidthL,
		height = ListHeightL,

		titleText = "ifs.missionselect.selectera"
	}

	local ListHeightR = ListHeightL
	this.PlayListbox = NewButtonWindow {
		ZPos = 200,
		ScreenRelativeX = 0.5,
		ScreenRelativeY = 0,
		x = (ColumnWidthR + ColumnWidthC) * 0.5 - inherent_offcenteredness_of_the_world,
		y = TopBoxHeight + ListHeightR * 0.5 + 6,
		width = ColumnWidthR,
		height = ListHeightR,
		titleText = "ifs.missionselect.playlist"
	}

	local BotBoxHeight = 76

	this.InfoboxBot = NewButtonWindow {
		ScreenRelativeX = 0.5,
		ScreenRelativeY = 0,
		x =  -inherent_offcenteredness_of_the_world,
		y = TopBoxHeight + ListHeightL + BotBoxHeight * 0.5 + 10,
		width = w,
		height = BotBoxHeight,

		Text1 = NewIFText {
			x = -0.5 * w + 15,
			y = -BotBoxHeight * 0.5 + 4,
			halign = "left", valign = "top",
			font = "gamefont_tiny",
			textw = ColumnWidthL + ColumnWidthC + ColumnWidthR - 20, texth = BotBoxHeight,
			startdelay=math.random()*0.5, nocreatebackground=1,
			textcolorr = gSelectedTextColor[1],
			textcolorg = gSelectedTextColor[2],
			textcolorb = gSelectedTextColor[3],
		},

	}

	AddVerticalButtons(this.buttons, ifs_ms_CommandButton_layout)

	local wScreen,hScreen,vScreen,widescreen = ScriptCB_GetScreenInfo()

	if(gPlatformStr == "PS2") then
		this.movieX = wScreen - 380
		this.movieY = hScreen - 260
		this.movieW = 380
		this.movieH = 310
	else
		this.movieW = 480.0
		this.movieH = 360.0
		this.movieX = wScreen - this.movieW
		this.movieY = hScreen - this.movieH + 24.0
	end

	ListManager_fnInitList(this.MapListbox,ifs_ms_MapList_layout)
	ListManager_fnInitList(this.ModeListbox,ifs_ms_ModeList_layout)
	ListManager_fnInitList(this.EraListbox,ifs_ms_EraList_layout)
	ListManager_fnInitList(this.PlayListbox,ifs_ms_PlayList_layout)
end

ifs_missionselect_fnBuildScreen(ifs_missionselect)
ifs_missionselect_fnBuildScreen = nil

AddIFScreen(ifs_missionselect,"ifs_missionselect")