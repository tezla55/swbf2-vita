
ifs_campaign_summary = NewIFShellScreen {
	nologo = 1,
	movieIntro      = nil,
	movieBackground = nil,
	bNohelptext_accept = 1,
	bNohelptext_back = 1,
	bNohelptext_backPC = 1,

	Enter = function(this, bFwd)
		gIFShellScreenTemplate_fnEnter(this, bFwd)

		ifs_campaign_main:SetZoom(0)

		IFText_fnSetString(this.title.text, "ifs.freeform.summary.name")

		ifs_freeform_SetButtonVis(this, "accept", nil)

		ifs_campaign_main:UpdatePlayerText(this.player)

		IFObj_fnSetVis(this.info, nil)
	end,

	Exit = function(this, bFwd)
	end,

	Input_Accept = function(this, joystick)
		if(gPlatformStr == "PC") then

			if( this.CurButton == "_accept" ) then
				return
			elseif( this.CurButton == "_back" ) then
				return
			elseif( this.CurButton == "_next" ) then

				ifs_campaign_main:NextTurn()
			else
				return
			end
		end
	end,

	Input_Misc = function(this, joystick)
		if(gPlatformStr ~= "PC") then

	 		ifelm_shellscreen_fnPlaySound(this.acceptSound)
			ifs_campaign_main:NextTurn()
		end
	end,

	Input_Back = function(this, joystick)

 		ifelm_shellscreen_fnPlaySound(this.cancelSound)
		ScriptCB_PopScreen()
	end,

	Input_Start = function(this, joystick)

		ScriptCB_PushScreen("ifs_campaign_menu")
	end,

	Update = function(this, fDt)
		gIFShellScreenTemplate_fnUpdate(this, fDt)

		ifs_campaign_main:UpdateZoom()
	end
}

ifs_freeform_AddCommonElements(ifs_campaign_summary)
AddIFScreen(ifs_campaign_summary,"ifs_campaign_summary")
