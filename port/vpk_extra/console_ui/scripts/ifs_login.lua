
function ifs_login_listbox_CreateItem(layout)

	local Temp = NewIFContainer {
		x = layout.x - 0.5 * layout.width, y=layout.y - 10
	}

	if(gPlatformStr == "XBox") then
		Temp.NumberStr = NewIFText{
			x = 10, y = 2, halign = "left", font = "gamefont_tiny",
			textw = ifs_login_listbox_layout.fNumberWidth,
			nocreatebackground = 1, startdelay=math.random()*0.5,
		}

		Temp.NameStr = NewIFText{
			x = 20 + ifs_login_listbox_layout.fNumberWidth, y = 0,
			halign = "left", font = ifs_login_listbox_layout.Font, textw = 220,
			nocreatebackground = 1, startdelay=math.random()*0.5,
		}
	else
		Temp.NameStr = NewIFText{
			x = 10, y = 0, halign = "left", font = ifs_login_listbox_layout.Font, textw = 220,
			nocreatebackground = 1, startdelay=math.random()*0.5,
		}
	end
	return Temp
end

function ifs_login_listbox_PopulateItem(Dest, Data, bSelected, iColorR, iColorG, iColorB, fAlpha)
	if(Data) then

		IFText_fnSetUString(Dest.NameStr,Data.showstr)

		if(gPlatformStr == "XBox") then
			IFText_fnSetString(Dest.NumberStr, string.format("%d", Data.iFileNum))
			IFObj_fnSetColor(Dest.NumberStr, iColorR, iColorG, iColorB)
			IFObj_fnSetAlpha(Dest.NumberStr, fAlpha)
		end

		IFObj_fnSetColor(Dest.NameStr, iColorR, iColorG, iColorB)
		IFObj_fnSetAlpha(Dest.NameStr, fAlpha)
	else

		IFText_fnSetString(Dest.NameStr,"")
		if(gPlatformStr == "XBox") then
			IFText_fnSetString(Dest.NumberStr,"")
		end
	end

	IFObj_fnSetVis(Dest.NameStr, Data)
end

ifs_login_listbox_contents = {
}

ifs_login_listbox_layout = {
	showcount = 5,
	yHeight = 34,
	ySpacing  = 0,
	width = 260,

	slider = 1,
	CreateFn = ifs_login_listbox_CreateItem,
	PopulateFn = ifs_login_listbox_PopulateItem,
	Font = gListboxItemFont,
	fNumberWidth = 40,
}

function ifs_login_SetHilight(this,aListIndex)
	if(gNoNewProfiles or aListIndex) then

		if(gCurHiliteButton) then
			IFButton_fnSelect(gCurHiliteButton,nil)
			gCurHiliteButton = nil
			this.CurButton = nil
		end
	else

		this.CurButton = "new"
		gCurHiliteButton = this.buttons[this.CurButton]
		IFButton_fnSelect(gCurHiliteButton,1)
	end

	IFObj_fnSetVis(this.Helptext_Delete,aListIndex and (not gNoNewProfiles))
	IFObj_fnSetVis(this.Helptext_Accept,1)

	ifs_login_listbox_layout.SelectedIdx = aListIndex
	ifs_login_listbox_layout.CursorIdx = aListIndex
	ListManager_fnFillContents(this.listbox,ifs_login_listbox_contents,ifs_login_listbox_layout)

end

function ifs_login_fnNotUniqueOk()

	IFObj_fnSetVis(ifs_vkeyboard.deletegroup,1)
	IFObj_fnSetVis(ifs_vkeyboard.modegroup,1)

	IFObj_fnSetVis(ifs_vkeyboard.buttons,1)
end

function ifs_login_fnListFullOk()
	local this = ifs_login
	ifs_login_fnSetPieceVis(this, 1)
end

function ifs_login_fnIsAcceptable()
	return (string.len(ifs_vkeyboard.CurString) > 2),"ifs.vkeyboard.tooshort"
end

function ifs_login_fnDifficultyDone()

	ifs_difficulty.LogoutOnCancel = nil

	ifs_login.SaveAndExit = 1
	ScriptCB_PopScreen()
	ScriptCB_PopScreen()
end

function ifs_login_fnKeyboardDone()
	if(string.len(ifs_vkeyboard.CurString) > 2) then

		local CurString = ifs_vkeyboard.WorkString
		local LastByte
		repeat
			local l = string.len(CurString)
			LastByte = string.byte(string.sub(CurString,-1))
			if(LastByte == 32) then
				CurString = string.sub(CurString, 1, l - 1)

			end
		until (LastByte ~= 32)

		local UCurString = ScriptCB_tounicode(CurString)

		if(ScriptCB_IsUniqueLoginName(UCurString)) then
			ScriptCB_AddProfile(UCurString)
			ifs_difficulty.fnDone = ifs_login_fnDifficultyDone
			ifs_difficulty.LogoutOnCancel = 1
			ifs_movietrans_PushScreen(ifs_difficulty)
		else

			IFObj_fnSetVis(ifs_vkeyboard.deletegroup,nil)
			IFObj_fnSetVis(ifs_vkeyboard.modegroup,nil)

			IFObj_fnSetVis(ifs_vkeyboard.buttons,nil)

			Popup_Ok.fnDone = ifs_login_fnNotUniqueOk
			Popup_Ok:fnActivate(1)
			gPopup_fnSetTitleStr(Popup_Ok, "ifs.Profile.dupname")
		end
	end
end

function ifs_login_fnSetPieceVis(this,bNormalVis)
	IFObj_fnSetVis(this.listbox,bNormalVis)

	IFObj_fnSetVis(this.buttons,bNormalVis and (not gNoNewProfiles))

	IFObj_fnSetVis(this.Helptext_Delete,bNormalVis and (not gNoNewProfiles))
	IFObj_fnSetVis(this.Helptext_Accept,bNormalVis)
	IFObj_fnSetVis(this.Helptext_Back,bNormalVis and (gPlatformStr ~= "XBox"))

	if(bNormalVis) then
		ifs_login_fnRegetListbox(this)

	end

end

function ifs_login_fnRegetListbox(this)

	local MaxCount = ScriptCB_GetLoginList("ifs_login_listbox_contents")
	local ListCount = table.getn(ifs_login_listbox_contents)

	this.ListFull = (ListCount >= MaxCount)

	ifs_login_listbox_layout.FirstShownIdx = 1
	if(ListCount > 0) then

		local iSel, i = 1
		for i = 1, ListCount do
			if(this.R0LastName and ifs_login_listbox_contents[i].showstr == this.R0LastName) then iSel = i end
		end
		ifs_login_listbox_layout.FirstShownIdx = math.max(iSel + 1 - ifs_login_listbox_layout.showcount,1)
		ifs_login_SetHilight(this,iSel)
	else

		ifs_login_SetHilight(this,nil)
	end
	ListManager_fnFillContents(this.listbox,ifs_login_listbox_contents,ifs_login_listbox_layout)
end

function ifs_login_StartLoadFileList()

	ifs_saveop.doOp = "LoadFileList"
	ifs_saveop.OnSuccess = ifs_login_LoadFileListSuccess
	ifs_saveop.OnCancel = ifs_login_LoadFileListCancel
	ifs_login.bNoInputs = 1
	ifs_movietrans_PushScreen(ifs_saveop);

end

function ifs_login_LoadFileListSuccess()

	if(ScriptCB_SkipToNTGUI()) then
		ifs_login.SkipToNTGUI = 1
	else
		ifs_login.EnterDoNothing = 1
	end

	ScriptCB_PopScreen()

end

function ifs_login_LoadFileListCancel()

	ifs_login.EnterDoNothing = 1
	ScriptCB_PopScreen()

end

function ifs_login_StartLoadProfile(profile1,profile2)

	ifs_saveop.doOp = "LoadProfile"
	ifs_saveop.OnSuccess = ifs_login_LoadProfileSuccess
	ifs_saveop.OnCancel = ifs_login_LoadProfileCancel
	ifs_saveop.profile1 = nil
	ifs_saveop.profile2 = nil
	ifs_saveop.profile3 = nil
	ifs_saveop.profile4 = nil
	local iPrimaryController = ScriptCB_GetPrimaryController()
	if (iPrimaryController == 0) then
		ifs_saveop.profile1 = profile1
	elseif (iPrimaryController == 1) then
		ifs_saveop.profile2 = profile1
	elseif (iPrimaryController == 2) then
		ifs_saveop.profile3 = profile1
	elseif (iPrimaryController == 3) then
		ifs_saveop.profile4 = profile1
	end
	ifs_login.bNoInputs = 1
	ifs_movietrans_PushScreen(ifs_saveop)
end

function ifs_login_LoadProfileSuccess()

	ifs_login.SaveAndExit = 1
	ScriptCB_PopScreen()
end

function ifs_login_LoadProfileCancel()

	ifs_login.EnterDoNothing = 1
	ScriptCB_PopScreen()
end

function ifs_login_fnDeletePopupDone(bResult)
	local this = ifs_login
	if(bResult) then

		ScriptCB_Logout()
		local Selection = ifs_login_listbox_contents[ifs_login_listbox_layout.SelectedIdx]

		ifs_saveop.doOp = "DeleteProfile"
		ifs_saveop.OnSuccess = ifs_login_DeleteProfileSuccess
		ifs_saveop.OnCancel = ifs_login_DeleteProfileCancel
		ifs_saveop.profile1 = Selection.showstr
		ifs_saveop.saveName = Selection.showstr
		ifs_login.bNoInputs = 1
		ifs_movietrans_PushScreen(ifs_saveop)

	else

		ifs_login_fnSetPieceVis(this, 1)
	end
end

function ifs_login_DeleteProfileSuccess()

	Popup_LoadSave2:fnActivate(nil)

	ScriptCB_PopScreen()
end

function ifs_login_DeleteProfileCancel()

	Popup_LoadSave2:fnActivate(nil)

	ScriptCB_PopScreen()
end

function ifs_login_SaveAndExit()

	local this = ifs_login

	ifs_saveop.doOp = "SaveProfile"
	ifs_saveop.OnSuccess = ifs_login_SaveProfile1Success
	ifs_saveop.OnCancel = ifs_login_SaveProfile1Cancel
	ifs_saveop.saveName = ScriptCB_GetProfileName(1)
	ifs_saveop.saveProfileNum = 1
	ifs_login.bNoInputs = 1
	ifs_movietrans_PushScreen(ifs_saveop)

	this.EnterDoNothing = 1
end

function ifs_login_SaveProfile1Success()

	ifs_login.GotoSaveProfile2 = 1
	ScriptCB_PopScreen()
end

function ifs_login_SaveProfile1Cancel()

	ifs_login.GotoSaveProfile2 = 1
	ScriptCB_PopScreen()
end

function ifs_login_SaveAndExit2()

	local this = ifs_login

	ifs_saveop.doOp = "SaveProfile"
	ifs_saveop.OnSuccess = ifs_login_SaveProfile2Success
	ifs_saveop.OnCancel = ifs_login_SaveProfile2Cancel
	ifs_saveop.saveName = ScriptCB_GetProfileName(2)
	ifs_saveop.saveProfileNum = 2
	ifs_login.bNoInputs = 1
	ifs_movietrans_PushScreen(ifs_saveop)

	this.EnterDoNothing = 1
end

function ifs_login_SaveProfile2Success()

	ifs_login.GotoSaveProfile3 = 1
	ScriptCB_PopScreen()
end

function ifs_login_SaveProfile2Cancel()

	ifs_login.GotoSaveProfile3 = 1
	ScriptCB_PopScreen()
end

function ifs_login_SaveAndExit3()

	local this = ifs_login

	ifs_saveop.doOp = "SaveProfile"
	ifs_saveop.OnSuccess = ifs_login_SaveProfile3Success
	ifs_saveop.OnCancel = ifs_login_SaveProfile3Cancel
	ifs_saveop.saveName = ScriptCB_GetProfileName(3)
	ifs_saveop.saveProfileNum = 3
	ifs_login.bNoInputs = 1
	ifs_movietrans_PushScreen(ifs_saveop)

	this.EnterDoNothing = 1
end

function ifs_login_SaveProfile3Success()

	ifs_login.GotoSaveProfile4 = 1
	ScriptCB_PopScreen()
end

function ifs_login_SaveProfile3Cancel()

	ifs_login.GotoSaveProfile4 = 1
	ScriptCB_PopScreen()
end

function ifs_login_SaveAndExit4()

	local this = ifs_login

	ifs_saveop.doOp = "SaveProfile"
	ifs_saveop.OnSuccess = ifs_login_SaveProfile4Success
	ifs_saveop.OnCancel = ifs_login_SaveProfile4Cancel
	ifs_saveop.saveName = ScriptCB_GetProfileName(4)
	ifs_saveop.saveProfileNum = 4
	ifs_login.bNoInputs = 1
	ifs_movietrans_PushScreen(ifs_saveop)

	this.EnterDoNothing = 1
end

function ifs_login_SaveProfile4Success()

	ifs_login.EnterThenExit = 1
	ScriptCB_PopScreen()
end

function ifs_login_SaveProfile4Cancel()

	ifs_login.EnterThenExit = 1
	ScriptCB_PopScreen()
end

function ifs_login_Done()

	if(ScriptCB_SetProfileAsDefault) then
		ScriptCB_SetProfileAsDefault()
	end

	ifs_login.R0LastName = ScriptCB_GetCurrentProfileName()
	if(ifs_login.fnDone) then
		ifs_login.fnDone()
	else

		print("ERROR login exit function (ifs_login.fnDone) not set")
	end
end

ifs_login = NewIFShellScreen {
	bAcceptIsSelect = 1,

	buttons = NewIFContainer {
		ScreenRelativeX = 0.5,
		ScreenRelativeY = 0.5,
		y = 80,
	},

	movieIntro      = nil,
    movieBackground = "shell_main",
    enterSound      = "",
    exitSound       = "",

	Helptext_Delete = NewHelptext {
		ScreenRelativeX = 1.0,
		ScreenRelativeY = 1.0,
		y = -40,
		buttonicon = "btnmisc",
		string = "ifs.profile.delete",
		bRightJustify = 1,
	},

	Enter = function(this, bFwd)

		gIFShellScreenTemplate_fnEnter(this, bFwd)

		gHelptext_fnMoveIcon(this.Helptext_Delete)

		ifs_login.bNoInputs = nil

		if(this.GotoSaveProfile2) then

			this.GotoSaveProfile2 = nil
			ifs_login_SaveAndExit2()
			return
		end

		if(this.GotoSaveProfile3) then

			this.GotoSaveProfile3 = nil
			ifs_login_SaveAndExit3()
			return
		end

		if(this.GotoSaveProfile4) then

			this.GotoSaveProfile4 = nil
			ifs_login_SaveAndExit4()
			return
		end

		ifs_login_fnSetPieceVis(this, nil)
		gIFShellScreenTemplate_fnEnter(this, bFwd)

		local ListboxHeight = this.listbox.height * 0.5
		IFObj_fnSetPos(this.buttons,this.listbox.width * -0.5 + 16, -(ListboxHeight + 30) + 12)
		AnimationMgr_AddAnimation(this.Helptext_Delete, {fStartAlpha = 0, fEndAlpha = 1,})

		ifs_difficulty.LogoutOnCancel = nil

		if(this.EnterThenExit) then

			this.EnterThenExit = nil
			ifs_login_Done()
			return
		end

		if(this.SaveAndExit) then

			this.SaveAndExit = nil
			ifs_login_SaveAndExit()
			return
		end

		if(this.SkipToNTGUI) then
			this.SkipToNTGUI = nil

			ifs_login_StartLoadProfile(ScriptCB_GetSkipToNTGUIProfileName(),nil)
			return
		end

		if(this.EnterDoNothing) then

			this.EnterDoNothing = nil

			ifs_login_fnSetPieceVis(this, 1)
			return
		end

		local CurPlayerIdx = ScriptCB_IsPlayerLoggedIn()
		if(CurPlayerIdx) then

			if(not bFwd) then

				assert(false)
			end

			if(ScriptCB_GetInTrainingMission()) then
				ScriptCB_SetSPProgress(1,1)
			end

			if(ScriptCB_IsCampaignStateSaved()  or ScriptCB_InNetGame()) then
				ifs_login_Done()
				return
			end

			ifs_login_SaveAndExit()
			return
		end

		ifs_login_StartLoadFileList()

		if(gPlatformStr == "XBox") then
			ifs_XLive_fnUpdateSilentLoginBox(this)
		end

		IFObj_fnSetVis(this.LoginInfoWindow, (gPlatformStr == "XBox"))
		if((gDemoBuild) and (not gDemoHasMP)) then
			IFObj_fnSetVis(this.LoginInfoWindow, nil)
		end

	end,

 	Exit = function(this, bFwd)
		if(not bFwd) then

			ScriptCB_ResetSkipToNTGUI()

		end
	end,

	Input_Back = function(this)

		if(ifs_login.bNoInputs) then
			return
		end

		if(gPlatformStr ~= "XBox") then
			ScriptCB_PopScreen()
		end
	end,

	Input_GeneralUp = function(this)

		if(ifs_login.bNoInputs) then
			return
		end

		if(gCurHiliteButton) then

			local ListCount = table.getn(ifs_login_listbox_contents)
			if(ListCount > 0) then

				ifs_login_listbox_layout.FirstShownIdx = math.max(ListCount + 1 - ifs_login_listbox_layout.showcount,1)
				ifs_login_SetHilight(this,ListCount)
                ifelm_shellscreen_fnPlaySound(this.selectSound)
			end
		else

			if((not gNoNewProfiles) and (ifs_login_listbox_layout.SelectedIdx < 2)) then

				ifs_login_SetHilight(this,nil)
                ifelm_shellscreen_fnPlaySound(this.selectSound)
			else

				ListManager_fnNavUp(this.listbox,ifs_login_listbox_contents,ifs_login_listbox_layout)
			end
		end
	end,

	Input_LTrigger = function(this)
		if(not gCurHiliteButton) then
			ListManager_fnPageUp(this.listbox,ifs_login_listbox_contents,ifs_login_listbox_layout)
		end
	end,

	Input_GeneralDown = function(this)

		if(ifs_login.bNoInputs) then
			return
		end

		local ListCount = table.getn(ifs_login_listbox_contents)
		if(gCurHiliteButton) then

			if(ListCount > 0) then

				ifs_login_listbox_layout.FirstShownIdx = 1

				ifs_login_SetHilight(this,1)
                ifelm_shellscreen_fnPlaySound(this.selectSound)
			end
		else

			if((not gNoNewProfiles) and (ifs_login_listbox_layout.SelectedIdx >= ListCount)) then

				ifs_login_SetHilight(this,nil)
                ifelm_shellscreen_fnPlaySound(this.selectSound)
			else

				ListManager_fnNavDown(this.listbox,ifs_login_listbox_contents,ifs_login_listbox_layout)
			end
		end
	end,

	Input_RTrigger = function(this)
		if(not gCurHiliteButton) then
			ListManager_fnPageDown(this.listbox,ifs_login_listbox_contents,ifs_login_listbox_layout)
		end
	end,

	Input_GeneralLeft = function(this)
  end,
	Input_GeneralRight = function(this)
  end,

	Input_Accept = function(this)

		if(ifs_login.bNoInputs) then
			return
		end
		if(this.CurButton == "new") then
			if(this.ListFull) then
				ifs_login_fnSetPieceVis(this, nil)
				Popup_Ok_Large.fnDone = ifs_login_fnListFullOk
				Popup_Ok_Large:fnActivate(1)
				gPopup_fnSetTitleStr(Popup_Ok_Large, "ifs.Profile.listfull")
				return
			end

			ifelm_shellscreen_fnPlaySound(this.acceptSound)
			ifs_vkeyboard.CurString = ScriptCB_GetUniqueLoginName() or ""

			local w,h = ScriptCB_GetSafeScreenInfo()
			vkeyboard_specs.MaxWidth = (w * 0.32)

			if(gPlatformStr == "PS2") then
				vkeyboard_specs.MaxLen = 10
			else
				vkeyboard_specs.MaxLen = 14
			end
			vkeyboard_specs.fnDone = ifs_login_fnKeyboardDone
			vkeyboard_specs.fnIsOk = ifs_login_fnIsAcceptable
			IFText_fnSetString(ifs_vkeyboard.title,"ifs.vkeyboard.title_login")
			ifs_movietrans_PushScreen(ifs_vkeyboard)

		else

            ifelm_shellscreen_fnPlaySound(this.acceptSound)

			local Selection = ifs_login_listbox_contents[ifs_login_listbox_layout.SelectedIdx]
			ifs_login_StartLoadProfile(Selection.showstr,nil)
		end
	end,

	Input_Misc = function(this)

		if(ifs_login.bNoInputs) then
			return
		end

		if((not this.CurButton) and (not gNoNewProfiles)) then
            ifelm_shellscreen_fnPlaySound(this.acceptSound)
			Popup_YesNo.CurButton = "no"
			Popup_YesNo.fnDone = ifs_login_fnDeletePopupDone
			ifs_login_fnSetPieceVis(this, nil)
			Popup_YesNo:fnActivate(1)
			gPopup_fnSetTitleStr(Popup_YesNo, "ifs.Profile.confirm_delete")
		end
	end,

	fSilentLoginTimer = 0,
	Update = function(this,fDt)

		gIFShellScreenTemplate_fnUpdate(this, fDt)

		if(gPlatformStr == "XBox") then
			this.fSilentLoginTimer = this.fSilentLoginTimer - fDt
			if(this.fSilentLoginTimer < 0) then
				ifs_XLive_fnUpdateSilentLoginBox(this)
			end
		end
	end,
}

ifslogin_vbutton_layout = {
	yTop = 180,
	yHeight = 50,
	ySpacing  = 5,
	width = 260,
	font = gMenuButtonFont,
	buttonlist = {
		{ tag = "new", string = "ifs.profile.create", },
	},
}

function ifs_login_fnBuildScreen(this)
	if(gPlatformStr == "XBox") then
		ifs_login_listbox_layout.width = ifs_login_listbox_layout.width + ifs_login_listbox_layout.fNumberWidth
	end

	ifslogin_vbutton_layout.width = ifs_login_listbox_layout.width

	this.CurButton = AddVerticalButtons(this.buttons,ifslogin_vbutton_layout)

	this.buttons["new"].label.bgleft = "bf2_buttons_botleft"
	this.buttons["new"].label.bgright = "bf2_buttons_botright"

	ifs_login_listbox_layout.yHeight = ScriptCB_GetFontHeight(ifs_login_listbox_layout.Font) + gButtonHeightPad
	local ListboxHeight = ifs_login_listbox_layout.showcount * (ifs_login_listbox_layout.yHeight + ifs_login_listbox_layout.ySpacing) + 30
	this.listbox = NewButtonWindow { ZPos = 100, x=0, y = -40,
		ScreenRelativeX = 0.5,
		ScreenRelativeY = 0.5,
		width = ifs_login_listbox_layout.width + 35,
		height = ListboxHeight,

		titleText = "ifs.profile.title"
	}

	if(gPlatformStr == "XBox") then
		ifs_login_listbox_layout.fXCursorOffset = ifs_login_listbox_layout.fNumberWidth
	end

	ListManager_fnInitList(this.listbox,ifs_login_listbox_layout)

	this.buttons.y = ListboxHeight * 0.5 + gButtonGutter

	local InfoWindowW = 280
	local InfoWindowH = 75

	this.LoginInfoWindow = NewIFContainer {
		ScreenRelativeY = 1.0,
		ScreenRelativeX = 0.5,
		x = 0,
		y = (InfoWindowH * -0.5) - 30,
		width = InfoWindowW,
		height = InfoWindowH,
		ZPos = 200,
	}

	this.LoginInfoWindow.ShowText = NewIFText {
		font = "gamefont_medium",
		textw = InfoWindowW - 20,
		texth = InfoWindowH - 20,
		nocreatebackground = 1,
		startdelay = math.random() * 0.5,
		valign = "vcenter",
	}

	if((gDemoBuild) and (not gDemoHasMP)) then
		IFObj_fnSetVis(this.LoginInfoWindow, nil)
	end

end

ifs_login_fnBuildScreen(ifs_login)
ifs_login_fnBuildScreen = nil

AddIFScreen(ifs_login,"ifs_login")