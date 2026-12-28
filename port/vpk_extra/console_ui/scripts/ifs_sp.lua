
ifs_sp_vbutton_layout = {

	xWidth = 300,
	width = 300,
	xSpacing = 10,
	ySpacing = 5,
	font = gMenuButtonFont,
	bLeftJustifyButtons = 1,
	buttonlist = {
		{ tag = "training", string = "ifs.sp.training", },
		{ tag = "spacetraining", string = "ifs.sp.spacetraining", },
		{ tag = "riseempire", string = "ifs.sp.riseempire", },
		{ tag = "meta", string = "ifs.sp.meta", },
		{ tag = "ia", string = "ifs.sp.ia", },
	},
	title = "ifs.main.sp",

}

function ifs_sp_StartSaveProfile()

	ifs_saveop.doOp = "SaveProfile"
	ifs_saveop.OnSuccess = ifs_sp_SaveProfileSuccess
	ifs_saveop.OnCancel = ifs_sp_SaveProfileCancel
	local iProfileIdx = 1 + ScriptCB_GetPrimaryController()
	ifs_saveop.saveName = ScriptCB_GetProfileName(iProfileIdx)
	ifs_saveop.saveProfileNum = iProfileIdx
	ifs_movietrans_PushScreen(ifs_saveop)
end

function ifs_sp_SaveProfileSuccess()

	local this = ifs_sp

	ScriptCB_PopScreen()

	if(this.NextScreenAfterSave) then

	else

		ScriptCB_PopScreen()
	end
end

function ifs_sp_SaveProfileCancel()

	local this = ifs_sp

	ScriptCB_PopScreen()

	if(this.NextScreenAfterSave) then

	else

		ScriptCB_PopScreen()
	end
end

function ifs_sp_fnUpdateButtonVis(this)
	local bIsSplit = ScriptCB_IsSplitscreen()

	this.buttons.training.hidden = bIsSplit

	local bCompletedTraining = 1
	local bCompletedRise = 1

	this.buttons.riseempire.bDimmed = not bCompletedTraining

	return ShowHideVerticalButtons(this.buttons,ifs_sp_vbutton_layout)
end

function ifs_sp_fnPostAskTraining(bResult)
	local this = ifs_sp

	if(ifs_sp_campaign.bCancelAsk) then
		ifs_sp_campaign.bCancelAsk = nil
		ifs_sp_fnUpdateButtonVis(this)
		IFObj_fnSetVis(this.buttons, 1)
	elseif (bResult) then
		ScriptCB_SetGameRules("campaign")
		ScriptCB_ClearMissionSetup()
		ScriptCB_SetInTrainingMission(1)
		ScriptCB_SetMissionNames("geo1c_c", nil)
		ScriptCB_EnterMission()
	else

		ScriptCB_SetSPProgress(1,2)
		ifs_sp_fnUpdateButtonVis(this)
		IFObj_fnSetVis(this.buttons, 1)

		if(this.BackupCurButton) then
			this.CurButton = this.BackupCurButton
			this:Input_Accept()
		end
	end

	this.BackupCurButton = nil
end

function ifs_sp_fnAskTraining(this)
	bCompletedTraining = (ScriptCB_GetSPProgress(1) > 0) or (ScriptCB_IsSplitscreen())
	if(bCompletedTraining) then
		return 1
	end

	this.BackupCurButton = this.CurButton
	IFObj_fnSetVis(this.buttons, nil)
	Popup_Ask_Historical.CurButton = "yes"
	Popup_Ask_Historical.fnDone = ifs_sp_fnPostAskTraining
	Popup_Ask_Historical:fnActivate(1)
	gPopup_fnSetTitleStr(Popup_Ask_Historical, "ifs.sp.asktraining")
end

ifs_sp = NewIFShellScreen {
	movieIntro      = nil,
	movieBackground = "shell_sub_left",
	music           = "shell_soundtrack",
	bAcceptIsSelect = 1,

	buttons = NewIFContainer {
		ScreenRelativeX = 0.5,
		ScreenRelativeY = gDefaultButtonScreenRelativeY,
	},

	Enter = function(this, bFwd)
		gIFShellScreenTemplate_fnEnter(this, bFwd)
		gMovieDisabled = nil

		this.CurButton = ifs_sp_fnUpdateButtonVis(this)
		SetCurButton(this.CurButton)

		if(bFwd and ScriptCB_IsCampaignStateSaved()) then
			if(ScriptCB_IsCurProfileDirty()) then
				this.NextScreenAfterSave = ifs_campaign_main
				ifs_sp_StartSaveProfile()
			else
				ifs_movietrans_PushScreen(ifs_campaign_main)
			end
		end

		if(bFwd and ScriptCB_GetInTrainingMission()) then
			ScriptCB_SetSPProgress(1,1)
			ScriptCB_SetInTrainingMission(nil)
			ScriptCB_SetLastBattleVictoryValid(nil)
		end

		if(ScriptCB_IsSplitscreen()) then
			IFText_fnSetString(this.buttons._titlebar_,"ifs.main.split")
		else
			IFText_fnSetString(this.buttons._titlebar_,"ifs.main.sp")
		end

		if(bFwd) then
			ShowHideVerticalButtons(this.buttons,ifs_sp_vbutton_layout)
		end
		SetCurButton(this.CurButton)

		if((not bFwd) and (this.NextScreenAfterSave)) then
			ifs_movietrans_PushScreen(this.NextScreenAfterSave)
			this.NextScreenAfterSave = nil
		end

		gMovieAlwaysPlay = 1
	end,

	Exit = function(this, bFwd)
		if (not bFwd) then
			gMovieAlwaysPlay = nil
			ScriptCB_SetGameRules("instantaction")
		end

		gIFShellScreenTemplate_fnLeave(this, bFwd)
	end,

	Input_Accept = function(this)

		if(gShellScreen_fnDefaultInputAccept(this)) then
			return
		end

		local ScreenToPush = nil

 		ifelm_shellscreen_fnPlaySound(this.acceptSound)
		if(this.CurButton == "ia") then
			ScriptCB_SetGameRules("instantaction")
			if(this.bForSplitScreen) then
				ScreenToPush = ifs_split_map
			else
				ScreenToPush = ifs_instant_top
			end
		elseif (this.CurButton == "riseempire") then

			if(ifs_sp_fnAskTraining(this)) then
				ScreenToPush = ifs_freeform_rise_newload
			end
		elseif (this.CurButton == "training") then

			ifs_sp_fnPostAskTraining(1)
		elseif (this.CurButton == "spacetraining" ) then
			ScreenToPush = ifs_spacetraining
		elseif (this.CurButton == "meta") then
			ScreenToPush = ifs_sp_campaign
		elseif (this.CurButton == "campaign") then
			ScriptCB_SetGameRules("campaign")
			ifs_sp_briefing.era = "c1"
			ScreenToPush = ifs_sp_briefing
		end

		if(ScreenToPush) then

			if(ScriptCB_IsCurProfileDirty()) then
				this.NextScreenAfterSave = ScreenToPush
				ifs_sp_StartSaveProfile()
			else
				ifs_movietrans_PushScreen(ScreenToPush)
			end
		end

	end,

	Input_Back = function(this)
		if(ScriptCB_IsCurProfileDirty()) then
			this.NextScreenAfterSave = nil
			ifs_sp_StartSaveProfile()
		else

			ScriptCB_PopScreen()
		end
	end,
}

ifs_sp.CurButton = AddVerticalButtons(ifs_sp.buttons,ifs_sp_vbutton_layout)
AddIFScreen(ifs_sp,"ifs_sp")
