
gPCSinglePlayerTabsLayout = {
	{ tag = "_tab_campaign",	string = "ifs.sp.campaign",			screen = "ifs_sp_campaign",		xPos = 350, width = 350, },
	{ tag = "_tab_instant",		string = "ifs.sp.ia",				screen = "ifs_missionselect",	xPos = 700, width = 350, },
}

ifs_sp_campaign_vbutton_layout = {

	xWidth = 460,
	width = 460,
	xSpacing = 10,
	ySpacing = 5,
	font = gMenuButtonFont,
	bLeftJustifyButtons = 1,
	buttonlist = {
		{ tag = "1", string = "ifs.meta.Configs.1", },
		{ tag = "2", string = "ifs.meta.Configs.2", },
		{ tag = "3", string = "ifs.meta.Configs.3", },
		{ tag = "4", string = "ifs.meta.Configs.4", },
		{ tag = "custom", string = "ifs.meta.Configs.custom", },
		{ tag = "campaign", string = "ifs.sp.campaign1.title", },
		{ tag = "load", string = "ifs.meta.load.btnload", },
	},
	title = "ifs.sp.meta",

}

AskHistorical_Button_Layout = {
	yTop = 0,
	width = 300,
	font = gPopupButtonFont,
	buttonlist = {
		{ tag = "yes", string = "ifs.sp.play", },
		{ tag = "no", string = "ifs.sp.skip", },
	},

}

Popup_Ask_Historical = NewPopup {
	ScreenRelativeX = 0.5,
	ScreenRelativeY = 0.5,
	height = 240,
	width = 400,
	ZPos = 50,
	ButtonHeightHint = 70,

	title = NewIFText {
		font = gPopupTextFont,
		textw = 370,
		texth = 160,
		y2 = -110,
		flashy=0,
	},

	buttons = NewIFContainer {
		y = 50,
	},

	fnSetMode = gPopup_YesNo_fnSetMode,
	fnActivate = gPopup_YesNo_fnActivate,
	Input_Accept = gPopup_YesNo_fnInput_Accept,
	Input_GeneralRight = gPopup_YesNo_fnInput_GeneralRight,
	Input_GeneralLeft = gPopup_YesNo_fnInput_GeneralLeft,

	Input_GeneralUp = gPopup_YesNo_fnInput_GeneralUp,
	Input_GeneralDown = gPopup_YesNo_fnInput_GeneralDown,

	Input_Back = function(this)
		ifs_sp_campaign.bCancelAsk = 1
		this.CurButton = "no"
		gPopup_YesNo_fnInput_Accept(this)
	end,
}

function ifs_sp_campaign_StartSaveProfile()

	ifs_saveop.doOp = "SaveProfile"
	ifs_saveop.OnSuccess = ifs_sp_campaign_SaveProfileSuccess
	ifs_saveop.OnCancel = ifs_sp_campaign_SaveProfileCancel
	local iProfileIdx = 1 + ScriptCB_GetPrimaryController()
	ifs_saveop.saveName = ScriptCB_GetProfileName(iProfileIdx)
	ifs_saveop.saveProfileNum = iProfileIdx
	ifs_movietrans_PushScreen(ifs_saveop)
end

function ifs_sp_campaign_SaveProfileSuccess()

	local this = ifs_sp_campaign

	ScriptCB_PopScreen()

	if(this.NextScreenAfterSave) then

	else

		ScriptCB_PopScreen()
	end
end

function ifs_sp_campaign_SaveProfileCancel()

	local this = ifs_sp_campaign

	ScriptCB_PopScreen()

	if(this.NextScreenAfterSave) then

	else

		ScriptCB_PopScreen()
	end
end

function ifs_sp_campaign_fnUpdateButtonVis(this)
	local bIsSplit = ScriptCB_IsSplitscreen()

	this.buttons.custom.hidden = not bIsSplit
	this.buttons.campaign.hidden = gFinalBuild

	local bCompletedTraining = 1
	local bCompletedRise = 1

	this.buttons["1"].bDimmed = (not bCompletedRise) and (not bIsSplit)
	this.buttons["2"].bDimmed = (not bCompletedRise) and (not bIsSplit)
	this.buttons["3"].bDimmed = (not bCompletedRise) and (not bIsSplit)
	this.buttons["4"].bDimmed = (not bCompletedRise) and (not bIsSplit)
	this.buttons.load.bDimmed = (not bCompletedTraining) and (not bIsSplit)
	return ShowHideVerticalButtons(this.buttons,ifs_sp_campaign_vbutton_layout)
end

function ifs_sp_campaign_fnPostAskTraining(bResult)
	local this = ifs_sp_campaign

	if(ifs_sp_campaign.bCancelAsk) then
		ifs_sp_campaign.bCancelAsk = nil
		ifs_sp_campaign_fnUpdateButtonVis(this)
		IFObj_fnSetVis(this.buttons, 1)
	elseif (bResult) then
		ScriptCB_SetGameRules("campaign")
		ScriptCB_ClearMissionSetup()
		ScriptCB_SetInTrainingMission(1)
		ScriptCB_SetMissionNames("geo1c_c", nil)
		ScriptCB_EnterMission()
	else

		ScriptCB_SetSPProgress(1,2)
		ifs_sp_campaign_fnUpdateButtonVis(this)
		IFObj_fnSetVis(this.buttons, 1)

		if(this.BackupCurButton) then
			this.CurButton = this.BackupCurButton
			this:Input_Accept()
		end
	end

	this.BackupCurButton = nil
end

function ifs_sp_campaign_fnAskTraining(this)
	bCompletedTraining = (ScriptCB_GetSPProgress(1) > 0) or (ScriptCB_IsSplitscreen())
	if(bCompletedTraining) then
		return 1
	end

	this.BackupCurButton = this.CurButton
	IFObj_fnSetVis(this.buttons, nil)
	Popup_Ask_Historical.CurButton = "yes"
	Popup_Ask_Historical.fnDone = ifs_sp_campaign_fnPostAskTraining
	Popup_Ask_Historical:fnActivate(1)
	gPopup_fnSetTitleStr(Popup_Ask_Historical, "ifs.sp.asktraining")
end

ifs_sp_campaign = NewIFShellScreen {
	bAcceptIsSelect = 1,
	movieIntro      = nil,
	movieBackground = "shell_sub_left",
	music           = "shell_soundtrack",

	buttons = NewIFContainer {
		ScreenRelativeX = 0.5,
		ScreenRelativeY = 0.5,
	},

	Enter = function(this, bFwd)

		if(gPlatformStr == "PC") then
			ifelem_tabmanager_SetSelected(this, gPCSinglePlayerTabsLayout, "_tab_campaign")
		end

		gIFShellScreenTemplate_fnEnter(this, bFwd)
		gMovieDisabled = nil

		if(bFwd and ScriptCB_IsCampaignStateSaved()) then
			if(ScriptCB_IsCurProfileDirty()) then
				this.NextScreenAfterSave = ifs_campaign_main
				ifs_sp_campaign_StartSaveProfile()
			else
				ifs_movietrans_PushScreen(ifs_campaign_main)
			end
		end

		if(bFwd and ScriptCB_GetInTrainingMission()) then
			ScriptCB_SetSPProgress(1,1)
			ScriptCB_SetInTrainingMission(nil)
			ScriptCB_SetLastBattleVictoryValid(nil)
		end

		if(bFwd) then
			this.CurButton = ifs_sp_campaign_fnUpdateButtonVis(this)
		end
		SetCurButton(this.CurButton)

		if((not bFwd) and (this.NextScreenAfterSave)) then
			ifs_movietrans_PushScreen(this.NextScreenAfterSave)
			this.NextScreenAfterSave = nil
		end

		gMovieAlwaysPlay = 1
		this.iCheatState = 0
	end,

	Exit = function(this, bFwd)
		if (not bFwd) then
			gMovieAlwaysPlay = nil
			ScriptCB_SetGameRules("instantaction")
		end

		gIFShellScreenTemplate_fnLeave(this, bFwd)
	end,

	Input_Accept = function(this)
		this.iCheatState = 0
		if(gPlatformStr == "PC") then

			if(ifelem_tabmanager_HandleInputAccept(this, gPCSinglePlayerTabsLayout)) then
				return
			end
		end

		if(gShellScreen_fnDefaultInputAccept(this)) then
			return
		end

		local ScreenToPush = nil

 		ifelm_shellscreen_fnPlaySound(this.acceptSound)
		if (this.CurButton == "riseempire") then

			if(ifs_sp_campaign_fnAskTraining(this)) then
				ScreenToPush = ifs_freeform_rise_newload
			end
		elseif (this.CurButton == "meta") then
			if(ifs_sp_campaign_fnAskTraining(this)) then
				ScreenToPush = ifs_freeform_pickscenario
			end
		elseif (this.CurButton == "custom") then
			if(ifs_sp_campaign_fnAskTraining(this)) then
				ScreenToPush = ifs_freeform_customsetup
			end
		elseif (this.CurButton == "campaign") then
			ScriptCB_SetGameRules("campaign")
			ifs_sp_briefing.era = "c1"
			ScreenToPush = ifs_sp_briefing
		elseif (this.CurButton == "training") then

			ifs_sp_campaign_fnPostAskTraining(1)
		elseif (this.CurButton == "campaign") then
			ScriptCB_SetGameRules("campaign")
			ifs_sp_campaign_briefing.era = "c1"
			ScreenToPush = ifs_sp_campaign_briefing
		elseif (this.CurButton == "load") then
			ifs_freeform_load.Mode = "Load"
			ifs_freeform_load.SkipPromptSave = 1
			ScreenToPush = ifs_freeform_load
		else

			ScriptCB_SetQuitPlayer(1)
			if(ifs_sp_campaign_fnAskTraining(this)) then
				ScreenToPush = ifs_freeform_main
				if (this.CurButton == "1") then

					ifs_freeform_start_all(ifs_freeform_main)
				elseif (this.CurButton == "2") then

					ifs_freeform_start_cis(ifs_freeform_main)
				elseif (this.CurButton == "3") then

					ifs_freeform_start_rep(ifs_freeform_main)
				elseif (this.CurButton == "4") then

					ifs_freeform_start_imp(ifs_freeform_main)
				else
					ScreenToPush = nil
				end
			end
		end

		if(ScreenToPush) then

			if((ScriptCB_IsCurProfileDirty()) and (this.CurButton ~= "load")) then
				this.NextScreenAfterSave = ScreenToPush
				ifs_sp_campaign_StartSaveProfile()
			else
				ifs_movietrans_PushScreen(ScreenToPush)
			end
		end

	end,

	Input_Back = function(this)
		this.iCheatState = 0
		if(ScriptCB_IsCurProfileDirty()) then
			this.NextScreenAfterSave = nil
			ifs_sp_campaign_StartSaveProfile()
		else

			ScriptCB_PopScreen()
		end
	end,

	Input_Misc = function(this)
		if((this.iCheatState == 0) or (this.iCheatState == 2) or (this.iCheatState == 4)) then
			this.iCheatState = this.iCheatState + 1
		end
	end,

	Input_Misc2 = function(this)
		if((this.iCheatState == 1) or (this.iCheatState == 3) or (this.iCheatState == 5)) then
			this.iCheatState = this.iCheatState + 1
		end

		if(this.iCheatState == 6) then
			ScriptCB_SetSPProgress(2,2)
			ifs_sp_campaign_fnUpdateButtonVis(this)
		end
	end,

}

function ifs_sp_campaign_fnBuildScreen( this )
	if(gPlatformStr == "PC") then

		ifelem_tabmanager_Create(this, gPCSinglePlayerTabsLayout)
	end
end

ifs_sp_campaign_fnBuildScreen( ifs_sp_campaign )
ifs_sp_campaign_fnBuildScreen = nil

AddVerticalButtons(Popup_Ask_Historical.buttons,AskHistorical_Button_Layout)
CreatePopupInC(Popup_Ask_Historical,"Popup_Ask_Historical")
Popup_Ask_Historical.buttons.x2 = Popup_Ask_Historical.buttons.x

ifs_sp_campaign.CurButton = AddVerticalButtons(ifs_sp_campaign.buttons,ifs_sp_campaign_vbutton_layout)
AddIFScreen(ifs_sp_campaign,"ifs_sp_campaign")
