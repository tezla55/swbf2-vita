
ifs_campaign_battle = NewIFShellScreen {
	nologo = 1,
	movieIntro      = nil,
	movieBackground = nil,
	bNohelptext_accept = 1,
	bNohelptext_back = 1,
	bNohelptext_backPC = 1,

	Enter = function(this, bFwd)
		gIFShellScreenTemplate_fnEnter(this, bFwd)

		if(this.action.misc) then
			IFButton_fnSelect(this.action.misc, nil)
		end
		if(this.action.help) then
			IFButton_fnSelect(this.action.help, nil)
		end
		if(this.action.accept) then
			IFButton_fnSelect(this.action.accept, nil)
		end
		if(this.action.back) then
			IFButton_fnSelect(this.action.back, nil)
		end

		if bFwd then
			ifs_campaign_main:SetZoom(2)

			MoveCameraToEntity(ifs_campaign_main.planetSelected .. "_camera")
			SnapMapCamera()

			IFObj_fnSetVis(this.title, nil)

			IFObj_fnSetVis(this.player, nil)

			IFObj_fnSetVis(this.info.caption, 1)
			IFText_fnSetString(this.info.caption, "ifs.campaignname." .. ifs_campaign_main.turnNumber)
			IFText_fnSetString(this.info.text, "ifs.campaigndesc." .. ifs_campaign_main.turnNumber)
			if ifs_campaign_mission[ifs_campaign_main.turnNumber].space then
				ifs_freeform_SetButtonVis(this, "misc", true)
				ifs_freeform_SetButtonName(this, "misc", "ifs.freeform.skipspace")
			else
				ifs_freeform_SetButtonVis(this, "misc", false)
			end

			this.allowBack = ScriptCB_IsScreenInStack("ifs_campaign_overview")

			ifs_freeform_SetButtonVis( this, "back", this.allowBack )
			ifs_freeform_SetButtonName( this, "accept", "ifs.freeform.attack" )
			ifs_freeform_SetButtonVis(this, "help", nil)
		end

		ifs_campaign_main:PromptSave()
	end,

	Exit = function(this, bFwd)
	end,

	Update = function(this, fDt)
		gIFShellScreenTemplate_fnUpdate(this, fDt)

		ifs_campaign_main:UpdateZoom()
	end,

	Input_KeyDown = function(this, iKey)
		if iKey == 8 then

			this.CurButton = "_back"
			this:Input_Accept(-1)
		elseif iKey == 10 or iKey == 13 then

			this.CurButton = "_accept"
			this:Input_Accept(-1)
		elseif iKey == 32 then

			this.CurButton = "_next"
			this:Input_Accept(-1)
		end
	end,

	Input_Accept = function(this, joystick)
		if(gPlatformStr == "PC") then

			if( this.CurButton == "_accept" ) then

			elseif( this.CurButton == "_back" ) then

				this:Input_Back(joystick, true)
				return
			elseif( this.CurButton == "_next" ) then
				this:Input_Misc(joystick, true)
				return
			else
				return
			end
		end

 		ifelm_shellscreen_fnPlaySound(this.acceptSound)

		local mission = ifs_campaign_mission[ifs_campaign_main.turnNumber]

		for controller, team in pairs(ifs_campaign_main.controllerTeam) do
			ScriptCB_MetagameSetSide(ifs_campaign_main.controllerPlayer[controller], mission.side)
		end

		ScriptCB_SetDifficulty(ScriptCB_GetDifficulty())

		ScriptCB_SetMissionNames(mission.space or mission.level, nil)

		ScriptCB_PushScreen("ifs_campaign_battle_card")
	end,

	Input_Misc = function(this, joystick, button)
		if gPlatformStr == "PC" and not button then return end
		if ifs_campaign_mission[ifs_campaign_main.turnNumber].space then

			ifs_campaign_main:NextTurn()
		end

	end,

	Input_Back = function(this, joystick, button)
		if gPlatformStr == "PC" and not button then return end
		if this.allowBack then

			ScriptCB_PopScreen()
		end
	end,

	Input_Start = function(this, joystick)

		ScriptCB_PushScreen("ifs_campaign_menu")
	end,
}

ifs_freeform_AddCommonElements(ifs_campaign_battle)
AddIFScreen(ifs_campaign_battle,"ifs_campaign_battle")